#include "app_state.hpp"

#include "ha_entity_parser.hpp"
#include "json_helpers.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string_view>
#include <vector>

namespace app {
namespace {

constexpr uint32_t kStateResyncMs = 5U * 60U * 1000U;
// Periodic firmware update checks: first after boot, then every 6 hours.
// Failures retry sooner so a panel that boots before Wi-Fi is ready still
// discovers releases without waiting a full period.
constexpr uint32_t kOtaFirstCheckDelayMs = 30U * 1000U;
constexpr uint32_t kOtaCheckIntervalMs = 6U * 60U * 60U * 1000U;
constexpr uint32_t kOtaRetryIntervalMs = 10U * 60U * 1000U;
constexpr std::size_t kMaxHistoryCacheEntries = 32;

template <typename T, typename Fn>
T* find_by_id(std::vector<T>& vec, const std::string& id, Fn&& on_found) {
    for (auto& item : vec) {
        if (item.entity_id == id) {
            on_found(item);
            return &item;
        }
    }
    return nullptr;
}

template <typename T>
const T* find_const_by_id(const std::vector<T>& vec, const std::string& id) {
    for (const auto& item : vec) {
        if (item.entity_id == id) return &item;
    }
    return nullptr;
}

bool contains_word_ci(std::string_view haystack, std::string_view needle) {
    auto is_sep = [](char ch) { return !std::isalnum(static_cast<unsigned char>(ch)); };
    if (needle.empty() || haystack.size() < needle.size()) return false;
    for (std::size_t pos = 0; pos + needle.size() <= haystack.size(); ++pos) {
        if (pos > 0 && !is_sep(haystack[pos - 1])) continue;
        const std::size_t end = pos + needle.size();
        if (end < haystack.size() && !is_sep(haystack[end])) continue;
        bool match = true;
        for (std::size_t j = 0; j < needle.size(); ++j) {
            const char a = static_cast<char>(std::tolower(static_cast<unsigned char>(haystack[pos + j])));
            if (a != needle[j]) { match = false; break; }
        }
        if (match) return true;
    }
    return false;
}

bool is_outdoor_sensor(const TempSensorEntity& s) {
    static constexpr std::string_view kWords[] = {
        "ext", "out", "outdoor", "outside", "exterior", "dehors"
    };
    for (std::string_view word : kWords) {
        if (contains_word_ci(s.entity_id, word) || contains_word_ci(s.name, word)) return true;
    }
    return false;
}

bool is_valid_pin(const std::string& pin) {
    if (pin.empty()) return true; // clearing the PIN is allowed
    if (pin.size() < 4 || pin.size() > 8) return false;
    for (char ch : pin) {
        if (ch < '0' || ch > '9') return false;
    }
    return true;
}

std::string pin_digest(const std::string& pin, const std::string& salt) {
    uint64_t h = 1469598103934665603ULL;
    auto fnv_bytes = [&](const char* p, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) {
            h ^= static_cast<unsigned char>(p[i]);
            h *= 1099511628211ULL;
        }
    };
    auto fnv_char = [&](char c) {
        h ^= static_cast<unsigned char>(c);
        h *= 1099511628211ULL;
    };
    for (int round = 0; round < 2000; ++round) {
        char rbuf[16];
        const int rlen = std::snprintf(rbuf, sizeof(rbuf), "%d", round);
        fnv_bytes(salt.data(), salt.size());
        fnv_char(':');
        fnv_bytes(pin.data(), pin.size());
        fnv_char(':');
        if (rlen > 0) fnv_bytes(rbuf, static_cast<std::size_t>(rlen));
    }
    char buf[33];
    std::snprintf(buf, sizeof(buf), "%016llx%016llx",
                  static_cast<unsigned long long>(h),
                  static_cast<unsigned long long>(h ^ 0x9E3779B97F4A7C15ULL));
    return buf;
}

bool digest_equal(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (std::size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

} // namespace

AppState::AppState(ha::IHaClient& client, ISettingsStore* store, IDeviceCacheStore* cache_store)
    : client_(client),
      commands_([this](const std::string& domain, const std::string& service,
                       const std::string& entity_id, const std::string& data_json) {
          return dispatch_service(domain, service, entity_id, data_json);
      }),
      settings_store_(store ? store : &default_store_),
      cache_store_(cache_store ? cache_store : &default_cache_store_),
      settings_(settings_store_->load()) {
    attach_client();
    apply_settings(settings_);
    // Migrate a legacy plaintext PIN to the salted hash format on load.
    if (settings_.pin_hash.empty() && !settings_.settings_pin.empty()) {
        char salt[48];
        std::snprintf(salt, sizeof(salt), "%08xlegacy", static_cast<unsigned>(std::time(nullptr)));
        settings_.pin_salt = salt;
        settings_.pin_hash = pin_digest(settings_.settings_pin, settings_.pin_salt);
        settings_.settings_pin.clear();
        persist_settings();
    }
    load_device_cache();
}

void AppState::attach_client() {
    ha::IHaClient::Callbacks cb;
    cb.on_state = [this](const ha::HaEntityUpdate& u) { on_ha_entity(u); };
    cb.on_conn = [this](ha::HaConnState s, const std::string& d) { on_ha_conn(s, d); };
    cb.on_registry = [this](const std::vector<ha::HaAreaInfo>& areas,
                            const std::unordered_map<std::string, std::string>& e2a,
                            const std::unordered_set<std::string>& hidden) {
        on_ha_registry(areas, e2a, hidden);
    };
    cb.on_forecast = [this](const std::string& eid, bool is_hourly,
                            const std::vector<ha::HaForecastEntry>& entries) {
        on_weather_forecast(eid, is_hourly, entries);
    };
    cb.on_energy_prefs = [this](const std::vector<ha::HaEnergyMeterDef>& meters) {
        on_energy_prefs(meters);
    };
    cb.on_energy_stats = [this](ha::EnergyPeriod period, int day_offset, const std::vector<ha::HaEnergyDayStat>& stats) {
        on_energy_stats(period, day_offset, stats);
    };
    cb.on_history = [this](const std::string& entity_id, const std::vector<ha::HaHistoryPoint>& points) {
        on_entity_history(entity_id, points);
    };
    cb.on_error = [this](int request_id, const std::string& detail) {
        on_request_error(request_id, detail);
    };
    cb.on_service_result = [this](int, const std::string& entity_id, bool ok, const std::string& detail) {
        on_service_result(entity_id, ok, detail);
    };
    client_.set_callbacks(std::move(cb));
}

void AppState::refresh_home_layout_cache() {
    if (!home_layout_cached_ || cached_home_layout_json_ != settings_.home_layout_json) {
        cached_home_layout_ = parse_home_layout(settings_.home_layout_json);
        cached_home_layout_json_ = settings_.home_layout_json;
        home_layout_cached_ = true;
    }
}

void AppState::clear_ha_entities() {
    areas_.clear();
    entity_to_area_.clear();
    ha_hidden_entities_.clear();
    ha_names_.clear();
    known_sensors_.clear();
    lights_.clear();
    covers_.clear();
    climates_.clear();
    alarms_.clear();
    vacuums_.clear();
    actions_.clear();
    locks_.clear();
    binary_sensors_.clear();
    temp_sensors_.clear();
    humidity_sensors_.clear();
    history_ = SensorHistory{};
    history_cache_.clear();
    history_inflight_.clear();
    unavailable_entities_.clear();
    sun_known_ = false;
    sun_below_horizon_ = false;
    last_sync_epoch_ = 0;
    initial_states_requested_ = false;
    initial_states_received_ = false;
    initial_load_done_ = false;
    cache_saved_this_session_ = false;
    cache_save_attempts_ = 0;
    weather_mgr_.set_entity_id("");
    weather_mgr_.set_entity_id(settings_.ha_weather_entity);
    energy_mgr_.on_energy_prefs(
        {}, known_sensors_,
        [this](const std::string& id, const std::string& name) { return resolve_display_name(id, name); }
    );
    structure_dirty_ = true;
    devices_list_dirty_ = true;
    weather_dirty_ = true;
    energy_dirty_ = true;
    history_dirty_ = true;
    values_dirty_ = true;
}

void AppState::apply_settings(const PersistedSettings& loaded) {
    const std::string previous_url = settings_.ha_url;
    const std::string previous_token = settings_.ha_token;

    settings_ = loaded;
    refresh_home_layout_cache();
    if (settings_.wifi_profiles.empty() && !settings_.wifi_ssid.empty()) {
        settings_.wifi_profiles.push_back(WifiProfile{settings_.wifi_ssid, settings_.wifi_password});
    }
    if (!ha_config_locked_) {
        weather_mgr_.set_entity_id(settings_.ha_weather_entity);
    }
    refresh_entity_names();
    for (const auto& [eid, cname] : settings_.custom_names) {
        auto it = ha_names_.find(eid);
        const std::string ha_fallback = (it != ha_names_.end()) ? it->second : eid;
        if (!cname.empty()) {
            energy_mgr_.rename_entity(eid, resolve_display_name(eid, ha_fallback));
        }
    }
    structure_dirty_ = true;
    devices_list_dirty_ = true;
    weather_dirty_ = true;
    energy_dirty_ = true;
    history_dirty_ = true;
    values_dirty_ = true;

    if (previous_url != settings_.ha_url) {
        clear_ha_entities();
    }
    if (previous_url != settings_.ha_url || previous_token != settings_.ha_token) {
        if (!settings_.ha_url.empty() && !settings_.ha_token.empty()) {
            client_.connect(settings_.ha_url, settings_.ha_token);
        } else {
            client_.disconnect();
        }
    }
}

void AppState::refresh_entity_names() {
    auto rename = [&](auto& vec) {
        for (auto& e : vec) {
            auto it = ha_names_.find(e.entity_id);
            if (it != ha_names_.end()) {
                e.name = resolve_display_name(e.entity_id, it->second);
            }
        }
    };
    rename(lights_);
    rename(covers_);
    rename(climates_);
    rename(alarms_);
    rename(vacuums_);
    rename(actions_);
    rename(locks_);
    rename(binary_sensors_);
    rename(temp_sensors_);
    rename(humidity_sensors_);
}

void AppState::load_device_cache() {
    if (!cache_store_) return;
    DeviceCacheSnapshot snap;
    if (!deserialize_device_cache(cache_store_->load_raw(), snap)) return;

    areas_ = std::move(snap.areas);
    ha_hidden_entities_ = std::move(snap.ha_hidden_entities);
    lights_ = std::move(snap.lights);
    covers_ = std::move(snap.covers);
    locks_ = std::move(snap.locks);
    binary_sensors_ = std::move(snap.binary_sensors);
    climates_ = std::move(snap.climates);
    alarms_ = std::move(snap.alarms);
    vacuums_ = std::move(snap.vacuums);
    actions_ = std::move(snap.actions);
    temp_sensors_ = std::move(snap.temp_sensors);
    humidity_sensors_ = std::move(snap.humidity_sensors);

    auto adopt = [&](auto& vec) {
        for (auto& e : vec) {
            ha_names_[e.entity_id] = e.name; // cache stores raw HA friendly name
            e.name = resolve_display_name(e.entity_id, e.name);
        }
    };
    adopt(lights_);
    adopt(covers_);
    adopt(locks_);
    adopt(binary_sensors_);
    adopt(climates_);
    adopt(alarms_);
    adopt(vacuums_);
    adopt(actions_);
    adopt(temp_sensors_);
    adopt(humidity_sensors_);

    structure_dirty_ = true;
    devices_list_dirty_ = true;
    values_dirty_ = true;
}

void AppState::save_cache_if_ready() {
    if (!cache_store_ || cache_saved_this_session_ || cache_save_attempts_ >= 3 ||
        !states_received() || client_.load_progress().active) {
        return;
    }
    DeviceCacheSnapshot snap;
    snap.areas = areas_;
    snap.ha_hidden_entities = ha_hidden_entities_;
    snap.lights = lights_;
    snap.covers = covers_;
    snap.locks = locks_;
    snap.binary_sensors = binary_sensors_;
    snap.climates = climates_;
    snap.alarms = alarms_;
    snap.vacuums = vacuums_;
    snap.actions = actions_;
    snap.temp_sensors = temp_sensors_;
    snap.humidity_sensors = humidity_sensors_;
    if (snap.empty()) {
        cache_saved_this_session_ = true;
        return;
    }
    // Serialize raw Home Assistant names so a later custom-name reset falls back correctly.
    auto with_ha_name = [&](auto& vec) {
        for (auto& e : vec) {
            auto it = ha_names_.find(e.entity_id);
            if (it != ha_names_.end()) e.name = it->second;
        }
    };
    with_ha_name(snap.lights);
    with_ha_name(snap.covers);
    with_ha_name(snap.locks);
    with_ha_name(snap.binary_sensors);
    with_ha_name(snap.climates);
    with_ha_name(snap.alarms);
    with_ha_name(snap.vacuums);
    with_ha_name(snap.actions);
    with_ha_name(snap.temp_sensors);
    with_ha_name(snap.humidity_sensors);

    if (cache_store_->save_raw(serialize_device_cache(snap))) {
        cache_saved_this_session_ = true;
    } else {
        ++cache_save_attempts_;
    }
}

void AppState::on_ha_conn(ha::HaConnState new_state, const std::string& detail) {
    conn_state_ = new_state;
    conn_detail_ = detail;
    if (new_state == ha::HaConnState::Connected) {
        reconnect_backoff_ms_ = 2000;
        next_reconnect_ms_ = 0;
    } else if (new_state == ha::HaConnState::Disconnected || new_state == ha::HaConnState::Error) {
        next_reconnect_ms_ = now_ms_ + reconnect_backoff_ms_;
    }
    if (new_state == ha::HaConnState::Connecting || new_state == ha::HaConnState::Authenticating) {
        initial_states_requested_ = false;
        initial_states_received_ = false;
        initial_load_done_ = false;
        last_state_resync_ms_ = 0;
        weather_mgr_.invalidate_forecast();
        unavailable_entities_.clear();
        structure_dirty_ = true;
        devices_list_dirty_ = true;
    } else if (new_state == ha::HaConnState::Disconnected || new_state == ha::HaConnState::Error) {
        energy_mgr_.on_disconnected();
        energy_dirty_ = true;
        initial_load_done_ = false;
        last_state_resync_ms_ = 0;
        weather_mgr_.invalidate_forecast();
    }
    values_dirty_ = true;

    if (new_state == ha::HaConnState::Connected) {
        // Fetch registries sequentially first; get_states(), energy prefs, and
        // state_changed subscription are triggered in on_ha_registry() once registries finish.
        initial_states_requested_ = false;
        initial_states_received_ = false;
        initial_load_done_ = false;
        last_state_resync_ms_ = 0;
        weather_mgr_.invalidate_forecast();
        cache_saved_this_session_ = false;
        cache_save_attempts_ = 0;
        client_.fetch_registries();
    }
}

bool AppState::is_loading_devices() const {
    if (conn_state_ == ha::HaConnState::Connecting || conn_state_ == ha::HaConnState::Authenticating) {
        return true;
    }
    if (conn_state_ != ha::HaConnState::Connected) return false;
    const auto prog = client_.load_progress();
    if (!prog.states_received) return true;
    return !initial_load_done_ && prog.active;
}

void AppState::tick(uint32_t now_ms) {
    now_ms_ = now_ms;
    const OtaState ota_before = ota_.state();
    ota_.tick();
    const OtaState ota_after = ota_.state();
    if (ota_before == OtaState::Checking && ota_after == OtaState::Failed) {
        ota_next_check_ms_ = now_ms + kOtaRetryIntervalMs;
    }
    if (ota_.has_platform()) {
        if (!ota_auto_check_armed_) {
            ota_auto_check_armed_ = true;
            ota_next_check_ms_ = now_ms + kOtaFirstCheckDelayMs;
        }
        if (ota_after != OtaState::Checking &&
            static_cast<int32_t>(now_ms - ota_next_check_ms_) >= 0) {
            if (ota_after == OtaState::Downloading || ota_after == OtaState::Installed) {
                ota_next_check_ms_ = now_ms + kOtaRetryIntervalMs;
            } else {
                const char* url = settings_.ota_manifest_url.empty()
                    ? kDefaultOtaManifestUrl
                    : settings_.ota_manifest_url.c_str();
                ota_.begin_check(url, firmware_version_);
                values_dirty_ = true;
                ota_next_check_ms_ = now_ms +
                    (ota_.state() == OtaState::Failed ? kOtaRetryIntervalMs : kOtaCheckIntervalMs);
            }
        }
    }
    if (conn_state_ != ha::HaConnState::Connected) {
        const bool offline = conn_state_ == ha::HaConnState::Disconnected || conn_state_ == ha::HaConnState::Error;
        if (offline && !settings_.ha_url.empty() && !settings_.ha_token.empty() &&
            static_cast<int32_t>(now_ms - next_reconnect_ms_) >= 0) {
            next_reconnect_ms_ = now_ms + reconnect_backoff_ms_;
            reconnect_backoff_ms_ = reconnect_backoff_ms_ < 30000u ? reconnect_backoff_ms_ * 2 : 60000u;
            client_.reconnect();
        }
        return;
    }

    const auto prog = client_.load_progress();
    if (!initial_load_done_ && prog.states_received && !prog.active) {
        initial_load_done_ = true;
        last_state_resync_ms_ = now_ms;
    }
    if (!initial_load_done_) return;

    weather_mgr_.tick(now_ms, client_, conn_state_);

    if (now_ms - last_state_resync_ms_ < kStateResyncMs) return;
    last_state_resync_ms_ = now_ms;
    client_.get_states();
}

AppState::LoadingStatus AppState::loading_status() const {
    return compute_loading_status(conn_state_, client_.load_progress());
}

void AppState::reconnect_ha() {
    if (!client_.reconnect()) {
        conn_state_ = ha::HaConnState::Error;
        conn_detail_ = i18n::kHaConfigMissing;
        values_dirty_ = true;
    }
}

void AppState::on_request_error(int request_id, const std::string& detail) {
    std::fprintf(stderr, "HA request %d failed: %s\n", request_id, detail.c_str());
    values_dirty_ = true;
    energy_dirty_ = true;
}

void AppState::on_ha_registry(
    const std::vector<ha::HaAreaInfo>& areas,
    const std::unordered_map<std::string, std::string>& entity_to_area,
    const std::unordered_set<std::string>& ha_hidden_entities
) {
    areas_.clear();
    areas_.reserve(areas.size());
    for (const auto& a : areas) {
        areas_.push_back(AreaInfo{a.area_id, a.name});
    }
    entity_to_area_ = entity_to_area;
    ha_hidden_entities_ = ha_hidden_entities;

    for (auto& l : lights_)           l.area_id = resolve_area(l.entity_id);
    for (auto& c : covers_)           c.area_id = resolve_area(c.entity_id);
    for (auto& c : climates_)         c.area_id = resolve_area(c.entity_id);
    for (auto& a : alarms_)           a.area_id = resolve_area(a.entity_id);
    for (auto& v : vacuums_)          v.area_id = resolve_area(v.entity_id);
    for (auto& a : actions_)          a.area_id = resolve_area(a.entity_id);
    for (auto& l : locks_)            l.area_id = resolve_area(l.entity_id);
    for (auto& b : binary_sensors_)   b.area_id = resolve_area(b.entity_id);
    for (auto& s : temp_sensors_)     s.area_id = resolve_area(s.entity_id);
    for (auto& h : humidity_sensors_) h.area_id = resolve_area(h.entity_id);

    structure_dirty_ = true;
    devices_list_dirty_ = true;
    values_dirty_ = true;

    if (!initial_states_requested_ && conn_state_ == ha::HaConnState::Connected) {
        initial_states_requested_ = true;
        client_.get_states();
        client_.fetch_energy_prefs();
        client_.subscribe_state_changed();
    }
}

void AppState::on_ha_entity(const ha::HaEntityUpdate& update) {
    if (update.entity_id.empty()) return;
    if (!initial_states_received_ && states_received()) {
        initial_states_received_ = true;
        structure_dirty_ = true;
        devices_list_dirty_ = true;
    }
    if (!initial_load_done_ && states_received() && !client_.load_progress().active) {
        initial_load_done_ = true;
        last_state_resync_ms_ = now_ms_;
    }
    if (client_.load_progress().active) {
        values_dirty_ = true;
    }

    if (!parser::is_supported_domain(update.entity_id)) return;
    const std::string_view domain = util::entity_domain(update.entity_id);
    util::JsonPtr attrs(update.attributes_json.empty() ? nullptr : cJSON_Parse(update.attributes_json.c_str()));
    const std::string ha_friendly = util::json_str(attrs.get(), "friendly_name", update.entity_id.c_str());
    ha_names_[update.entity_id] = ha_friendly;
    const std::string friendly = resolve_display_name(update.entity_id, ha_friendly);
    const std::string area = resolve_area(update.entity_id);
    bool avail_changed = false;
    if (update.state == "unavailable" || update.state == "unknown") {
        avail_changed = unavailable_entities_.insert(update.entity_id).second;
    } else {
        avail_changed = (unavailable_entities_.erase(update.entity_id) > 0);
    }
    if (avail_changed) values_dirty_ = true;
    if (conn_state_ == ha::HaConnState::Connected) last_sync_epoch_ = static_cast<uint64_t>(std::time(nullptr));

    bool val_changed = false;
    auto mark_inserted = [&](bool inserted) {
        if (inserted) {
            structure_dirty_ = true;
            devices_list_dirty_ = true;
            values_dirty_ = true;
        } else if (val_changed) {
            values_dirty_ = true;
        }
    };

    if (domain == "light" || domain == "switch") {
        mark_inserted(parser::upsert_light(lights_, update, attrs.get(), domain, friendly, area, &val_changed));
        return;
    }
    if (domain == "cover") {
        mark_inserted(parser::upsert_cover(covers_, update, attrs.get(), friendly, area, &val_changed));
        return;
    }
    if (domain == "climate") {
        mark_inserted(parser::upsert_climate(climates_, update, attrs.get(), friendly, area, &val_changed));
        return;
    }
    if (domain == "alarm_control_panel") {
        mark_inserted(parser::upsert_alarm(alarms_, update, friendly, area, &val_changed));
        return;
    }
    if (domain == "vacuum") {
        mark_inserted(parser::upsert_vacuum(vacuums_, update, attrs.get(), friendly, area, &val_changed));
        return;
    }
    if (domain == "scene" || domain == "script") {
        mark_inserted(parser::upsert_action(actions_, update, attrs.get(), domain, friendly, area, &val_changed));
        return;
    }
    if (domain == "lock") {
        mark_inserted(parser::upsert_lock(locks_, update, friendly, area, &val_changed));
        return;
    }
    if (domain == "binary_sensor") {
        auto [inserted, matched] = parser::upsert_binary_sensor(binary_sensors_, update, attrs.get(), friendly, area, &val_changed);
        if (matched) mark_inserted(inserted);
        return;
    }
    if (update.entity_id == "sun.sun") {
        const bool below = (update.state == "below_horizon");
        if (!sun_known_ || below != sun_below_horizon_) values_dirty_ = true;
        sun_known_ = (update.state == "below_horizon" || update.state == "above_horizon");
        sun_below_horizon_ = below;
        return;
    }

    // Sensors may also act as weather fallback or energy meter metadata, so do not return early.
    if (domain == "sensor") {
        auto [struct_chg, val_chg] = parser::upsert_sensor(
            known_sensors_, temp_sensors_, humidity_sensors_,
            update, attrs.get(), ha_friendly, friendly, area
        );
        if (struct_chg) {
            structure_dirty_ = true;
            devices_list_dirty_ = true;
        }
        if (val_chg) values_dirty_ = true;
    }

    if (weather_mgr_.on_entity_update(update, attrs.get(), std::string(domain), client_, conn_state_, now_ms_)) {
        weather_dirty_ = true;
        values_dirty_ = true;
    }

    if (energy_mgr_.on_entity_metadata(update.entity_id, friendly, attrs.get())) {
        energy_dirty_ = true;
        values_dirty_ = true;
    }
}

void AppState::set_energy_entities(
    const std::vector<std::string>& elec_ids,
    const std::vector<std::string>& water_ids
) {
    energy_mgr_.set_configured_entities(
        elec_ids, water_ids, known_sensors_,
        [this](const std::string& id, const std::string& name) { return resolve_display_name(id, name); }
    );
    energy_mgr_.request_day(energy_mgr_.state().day_offset, client_, conn_state_);
    energy_dirty_ = true;
    values_dirty_ = true;
}

void AppState::on_energy_prefs(const std::vector<ha::HaEnergyMeterDef>& meters) {
    energy_mgr_.on_energy_prefs(
        meters, known_sensors_,
        [this](const std::string& id, const std::string& name) { return resolve_display_name(id, name); }
    );
    energy_mgr_.request_day(energy_mgr_.state().day_offset, client_, conn_state_);
    energy_dirty_ = true;
    values_dirty_ = true;
}

void AppState::shift_energy_day(int delta) {
    energy_mgr_.shift_day(delta, client_, conn_state_);
    energy_dirty_ = true;
    values_dirty_ = true;
}

void AppState::set_energy_period(EnergyPeriod period) {
    energy_mgr_.set_period(period, client_, conn_state_);
    energy_dirty_ = true;
    values_dirty_ = true;
}

void AppState::reset_energy_today() {
    energy_mgr_.reset_today(client_, conn_state_);
    energy_dirty_ = true;
    values_dirty_ = true;
}

void AppState::on_energy_stats(EnergyPeriod period, int day_offset, const std::vector<ha::HaEnergyDayStat>& stats) {
    if (energy_mgr_.on_stats(period, day_offset, stats, known_sensors_)) {
        energy_dirty_ = true;
        values_dirty_ = true;
    }
}

void AppState::request_sensor_history(const std::string& entity_id) {
    history_ = SensorHistory{};
    history_.entity_id = entity_id;
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    auto it = history_cache_.find(entity_id);
    const bool fresh = it != history_cache_.end() && it->second.fetched_at > 0 &&
                       (now - it->second.fetched_at) < 600 && history_inflight_.count(entity_id) == 0;
    if (fresh) {
        history_ = it->second;
        history_.loading = false;
        history_dirty_ = true;
        values_dirty_ = true;
        return;
    }
    history_ = it != history_cache_.end() ? it->second : SensorHistory{};
    history_.entity_id = entity_id;
    history_.loading = (conn_state_ == ha::HaConnState::Connected);
    history_dirty_ = true;
    values_dirty_ = true;
    if (history_.loading && history_inflight_.count(entity_id) == 0) {
        history_inflight_.insert(entity_id);
        client_.fetch_entity_history(entity_id);
    }
}

void AppState::request_sensor_histories(const std::vector<std::string>& entity_ids) {
    if (conn_state_ != ha::HaConnState::Connected) return;
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    int sent = 0;
    for (const auto& entity_id : entity_ids) {
        if (entity_id.empty() || sent >= 4) break;
        if (history_inflight_.count(entity_id) > 0) continue;
        auto it = history_cache_.find(entity_id);
        if (it != history_cache_.end() && it->second.fetched_at > 0 &&
            (now - it->second.fetched_at) < 600) {
            continue;
        }
        history_inflight_.insert(entity_id);
        if (client_.fetch_entity_history(entity_id)) ++sent;
        else history_inflight_.erase(entity_id);
    }
}

void AppState::on_entity_history(const std::string& entity_id, const std::vector<ha::HaHistoryPoint>& points) {
    history_inflight_.erase(entity_id);
    SensorHistory h;
    h.entity_id = entity_id;
    h.loading = false;
    h.fetched_at = static_cast<int64_t>(std::time(nullptr));
    h.points.reserve(points.size());
    if (!points.empty()) {
        float mn = points[0].value;
        float mx = points[0].value;
        double sum = 0.0;
        for (const auto& p : points) {
            h.points.push_back(HistoryPoint{p.timestamp, p.value});
            mn = std::min(mn, p.value);
            mx = std::max(mx, p.value);
            sum += p.value;
        }
        std::sort(h.points.begin(), h.points.end(),
            [](const HistoryPoint& a, const HistoryPoint& b) { return a.timestamp < b.timestamp; });
        if (h.points.size() > 96) {
            std::vector<HistoryPoint> sampled;
            sampled.reserve(96);
            for (std::size_t i = 0; i < 96; ++i) {
                sampled.push_back(h.points[(i * (h.points.size() - 1)) / 95]);
            }
            h.points = std::move(sampled);
        }
        h.min_val = mn;
        h.max_val = mx;
        h.avg_val = static_cast<float>(sum / static_cast<double>(points.size()));
    }
    if (history_cache_.find(entity_id) == history_cache_.end() &&
        history_cache_.size() >= kMaxHistoryCacheEntries) {
        auto oldest = history_cache_.begin();
        for (auto it = std::next(oldest); it != history_cache_.end(); ++it) {
            if (it->second.fetched_at < oldest->second.fetched_at) oldest = it;
        }
        history_cache_.erase(oldest);
    }
    history_cache_[entity_id] = h;
    if (history_.entity_id == entity_id) history_ = h;
    history_dirty_ = true;
    values_dirty_ = true;
}

const SensorHistory* AppState::history_for(const std::string& entity_id) const {
    auto it = history_cache_.find(entity_id);
    return it == history_cache_.end() ? nullptr : &it->second;
}

void AppState::on_service_result(const std::string& entity_id, bool ok, const std::string& detail) {
    CommandFeedback fb;
    fb.entity_id = entity_id;
    fb.name = entity_display_name(entity_id);
    fb.ok = ok;
    fb.detail = detail;
    fb.seq = ++feedback_seq_;
    if (feedback_.size() >= 8) feedback_.erase(feedback_.begin());
    feedback_.push_back(std::move(fb));
    values_dirty_ = true;
}

std::vector<AppState::CommandFeedback> AppState::take_feedback() {
    auto out = std::move(feedback_);
    feedback_.clear();
    return out;
}

void AppState::set_weather_entity_id(const std::string& entity_id) {
    weather_mgr_.set_entity_id(entity_id);
    weather_dirty_ = true;
    values_dirty_ = true;
}

void AppState::on_weather_forecast(
    const std::string& entity_id,
    bool is_hourly,
    const std::vector<ha::HaForecastEntry>& entries
) {
    if (weather_mgr_.on_forecast(entity_id, is_hourly, entries)) {
        weather_dirty_ = true;
        values_dirty_ = true;
    }
}

void AppState::set_preview_weather(WeatherCondition cond) {
    weather_mgr_.set_preview_weather(cond);
    weather_dirty_ = true;
    values_dirty_ = true;
}

void AppState::toggle_light(const std::string& entity_id) {
    commands_.clear_change();
    commands_.toggle_light(lights_, entity_id);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::set_light_brightness(const std::string& entity_id, int percent) {
    commands_.clear_change();
    commands_.set_light_brightness(lights_, entity_id, percent);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::set_light_color_temp(const std::string& entity_id, int kelvin) {
    commands_.clear_change();
    commands_.set_light_color_temp(lights_, entity_id, kelvin);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::set_light_rgb(const std::string& entity_id, uint8_t r, uint8_t g, uint8_t b) {
    commands_.clear_change();
    commands_.set_light_rgb(lights_, entity_id, r, g, b);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::send_lock_command(const std::string& entity_id, bool lock) {
    commands_.clear_change();
    commands_.send_lock_command(locks_, entity_id, lock);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::turn_off_all_lights() {
    commands_.clear_change();
    commands_.turn_off_all_lights(lights_, [this](const std::string& id) { return is_entity_hidden(id); });
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::send_cover_command(const std::string& entity_id, CoverCommand cmd, int position) {
    commands_.clear_change();
    commands_.send_cover_command(covers_, entity_id, cmd, position);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::adjust_climate_temp(const std::string& entity_id, float delta) {
    commands_.clear_change();
    commands_.adjust_climate_temp(climates_, entity_id, delta);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::set_climate_temp(const std::string& entity_id, float target_temp) {
    commands_.clear_change();
    commands_.set_climate_temp(climates_, entity_id, target_temp);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::toggle_climate_mode(const std::string& entity_id) {
    commands_.clear_change();
    commands_.toggle_climate_mode(climates_, entity_id);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::set_climate_hvac_mode(const std::string& entity_id, const std::string& mode) {
    commands_.clear_change();
    commands_.set_climate_hvac_mode(climates_, entity_id, mode);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::set_climate_preset_mode(const std::string& entity_id, const std::string& preset) {
    commands_.clear_change();
    commands_.set_climate_preset_mode(climates_, entity_id, preset);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::send_alarm_command(const std::string& entity_id, const std::string& service, const std::string& code) {
    commands_.clear_change();
    commands_.send_alarm_command(alarms_, entity_id, service, code);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::send_vacuum_command(const std::string& entity_id, const std::string& service) {
    commands_.clear_change();
    commands_.send_vacuum_command(vacuums_, entity_id, service);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::clean_vacuum_rooms(const std::string& entity_id, const std::vector<std::string>& room_ids) {
    commands_.clear_change();
    commands_.clean_vacuum_rooms(vacuums_, entity_id, room_ids);
    if (commands_.consumed_change()) values_dirty_ = true;
    commands_.clear_change();
}

void AppState::run_scene(const std::string& entity_id) {
    const bool ok = dispatch_service("scene", "turn_on", entity_id, {});
    if (!ok) on_service_result(entity_id, false, "offline");
}

void AppState::run_script(const std::string& entity_id) {
    const bool ok = dispatch_service("script", "turn_on", entity_id, {});
    if (!ok) on_service_result(entity_id, false, "offline");
}

bool AppState::is_ha_hidden(const std::string& entity_id) const {
    return ha_hidden_entities_.count(entity_id) > 0;
}

bool AppState::is_entity_hidden(const std::string& entity_id) const {
    return ha_hidden_entities_.count(entity_id) > 0 || settings_.hidden_entities.count(entity_id) > 0;
}

void AppState::set_entity_hidden(const std::string& entity_id, bool hidden) {
    if (hidden) settings_.hidden_entities.insert(entity_id);
    else        settings_.hidden_entities.erase(entity_id);
    persist_settings();
    structure_dirty_ = true;
    devices_list_dirty_ = true;
    energy_dirty_ = true;
    values_dirty_ = true;
}

std::string AppState::custom_name(const std::string& entity_id) const {
    auto it = settings_.custom_names.find(entity_id);
    return (it != settings_.custom_names.end()) ? it->second : std::string{};
}

void AppState::set_custom_name(const std::string& entity_id, const std::string& name) {
    if (name.empty()) settings_.custom_names.erase(entity_id);
    else              settings_.custom_names[entity_id] = name;
    persist_settings();

    auto it = ha_names_.find(entity_id);
    const std::string ha_fallback = (it != ha_names_.end()) ? it->second : entity_id;
    const std::string new_name = resolve_display_name(entity_id, ha_fallback);

    find_by_id(lights_, entity_id, [&](LightEntity& l) { l.name = new_name; });
    find_by_id(covers_, entity_id, [&](CoverEntity& c) { c.name = new_name; });
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) { c.name = new_name; });
    find_by_id(alarms_, entity_id, [&](AlarmEntity& a) { a.name = new_name; });
    find_by_id(vacuums_, entity_id, [&](VacuumEntity& v) { v.name = new_name; });
    find_by_id(actions_, entity_id, [&](ActionEntity& a) { a.name = new_name; });
    find_by_id(locks_, entity_id, [&](LockEntity& l) { l.name = new_name; });
    find_by_id(binary_sensors_, entity_id, [&](BinarySensorEntity& b) { b.name = new_name; });
    find_by_id(temp_sensors_, entity_id, [&](TempSensorEntity& s) { s.name = new_name; });
    find_by_id(humidity_sensors_, entity_id, [&](TempSensorEntity& h) { h.name = new_name; });
    energy_mgr_.rename_entity(entity_id, new_name);

    structure_dirty_ = true;
    devices_list_dirty_ = true;
    energy_dirty_ = true;
    values_dirty_ = true;
}

void AppState::set_ambiance_mode(int mode) {
    settings_.ambiance_mode = std::clamp(mode, 0, 2);
    persist_settings();
    values_dirty_ = true;
}

void AppState::set_brightness(int percent) {
    settings_.brightness = std::clamp(percent, 10, 100);
    persist_settings();
}

void AppState::set_night_mode(bool enabled, int night_brightness_pct) {
    settings_.night_mode_enabled = enabled;
    settings_.night_brightness = std::clamp(night_brightness_pct, 10, 80);
    persist_settings();
    values_dirty_ = true;
}

bool AppState::is_night(int local_hour) const {
    if (sun_known_) return sun_below_horizon_;
    return local_hour >= 20 || local_hour < 7;
}

uint8_t AppState::effective_target_brightness(int local_hour) const {
    if (settings_.night_mode_enabled && is_night(local_hour)) {
        return static_cast<uint8_t>(std::min(settings_.brightness, settings_.night_brightness));
    }
    return static_cast<uint8_t>(settings_.brightness);
}

void AppState::set_sleep_timeout_sec(int seconds) {
    settings_.sleep_timeout_sec = std::max(0, seconds);
    persist_settings();
}

bool AppState::verify_settings_pin(const std::string& pin) const {
    if (!settings_.pin_hash.empty()) {
        return digest_equal(pin_digest(pin, settings_.pin_salt), settings_.pin_hash);
    }
    if (!settings_.settings_pin.empty()) {
        return digest_equal(pin, settings_.settings_pin);
    }
    return false;
}

void AppState::set_settings_pin(const std::string& pin, const std::string& current_pin) {
    if (!is_valid_pin(pin)) return;
    if (has_settings_pin() && !verify_settings_pin(current_pin)) return;
    if (pin.empty()) {
        settings_.settings_pin.clear();
        settings_.pin_salt.clear();
        settings_.pin_hash.clear();
    } else {
        static uint32_t salt_counter = 0;
        ++salt_counter;
        char salt[48];
        std::snprintf(salt, sizeof(salt), "%08x%08x", static_cast<unsigned>(std::time(nullptr)), static_cast<unsigned>(salt_counter));
        settings_.pin_salt = salt;
        settings_.pin_hash = pin_digest(pin, settings_.pin_salt);
        settings_.settings_pin.clear();
    }
    persist_settings();
    values_dirty_ = true;
}

void AppState::set_light_theme(bool light) {
    settings_.ui_theme = light ? 1 : 0;
    persist_settings();
    structure_dirty_ = true;
    values_dirty_ = true;
}

void AppState::set_bottom_nav_hidden_mask(uint32_t mask) {
    mask &= 0x1Eu; // Only Control Panel, Temperatures, Weather and Energy can be hidden.
    mask &= ~1u;   // Home is always visible.
    settings_.bottom_nav_hidden_mask = mask;
    persist_settings();
    structure_dirty_ = true;
    values_dirty_ = true;
}

void AppState::set_bottom_nav_page_hidden(uint32_t bit, bool hidden) {
    if (bit == 0 || bit > 4) return;
    uint32_t mask = settings_.bottom_nav_hidden_mask;
    if (hidden) mask |= (1u << bit);
    else mask &= ~(1u << bit);
    set_bottom_nav_hidden_mask(mask);
}

void AppState::set_home_layout(const HomeLayout& layout) {
    settings_.home_layout_json = serialize_home_layout(layout);
    cached_home_layout_ = parse_home_layout(settings_.home_layout_json);
    cached_home_layout_json_ = settings_.home_layout_json;
    home_layout_cached_ = true;
    persist_settings();
    structure_dirty_ = true;
    values_dirty_ = true;
}

void AppState::set_ota_manifest_url(const std::string& url) {
    settings_.ota_manifest_url = url;
    persist_settings();
}

bool AppState::ota_check() {
    const char* url = settings_.ota_manifest_url.empty()
        ? kDefaultOtaManifestUrl
        : settings_.ota_manifest_url.c_str();
    const bool ok = ota_.begin_check(url, firmware_version_);
    ota_auto_check_armed_ = true;
    if (ota_.state() == OtaState::Checking) ota_next_check_ms_ = now_ms_ + kOtaCheckIntervalMs;
    else if (ota_.state() == OtaState::Failed) ota_next_check_ms_ = now_ms_ + kOtaRetryIntervalMs;
    values_dirty_ = true;
    return ok;
}

bool AppState::ota_install() {
    const bool ok = ota_.install();
    values_dirty_ = true;
    return ok;
}

bool AppState::reboot_device() {
    if (!ota_.has_platform()) return false;
    ota_.reboot();
    return true;
}

void AppState::set_ha_config(const std::string& url, const std::string& token, const std::string& weather_entity) {
    const std::string previous_url = settings_.ha_url;
    const std::string previous_token = settings_.ha_token;
    settings_.ha_url = url;
    settings_.ha_token = token;
    settings_.ha_weather_entity = weather_entity;
    persist_settings();
    set_weather_entity_id(weather_entity);
    if (previous_url != url) {
        clear_ha_entities();
    }
    if (!url.empty() && !token.empty()) {
        client_.connect(url, token);
    } else if (previous_url != url || previous_token != token) {
        client_.disconnect();
    }
}

void AppState::apply_baked_ha_defaults(
    const std::string& url,
    const std::string& token,
    const std::string& weather_entity
) {
    bool changed = false;
    if (settings_.ha_url.empty() && settings_.ha_token.empty() &&
        !url.empty() && !token.empty()) {
        settings_.ha_url = url;
        settings_.ha_token = token;
        changed = true;
    }
    if (settings_.ha_weather_entity.empty() && !weather_entity.empty()) {
        settings_.ha_weather_entity = weather_entity;
        changed = true;
    }
    if (changed) {
        persist_settings();
    }
    if (!ha_config_locked_) {
        weather_mgr_.set_entity_id(settings_.ha_weather_entity);
    }
    weather_dirty_ = true;
    values_dirty_ = true;
}

void AppState::set_wifi_credentials(const std::string& ssid, const std::string& password) {
    settings_.wifi_ssid = ssid;
    settings_.wifi_password = password;
    add_or_update_wifi_profile(ssid, password); // persists once
    values_dirty_ = true;
}

void AppState::add_or_update_wifi_profile(const std::string& ssid, const std::string& password) {
    if (ssid.empty()) return;
    for (auto& p : settings_.wifi_profiles) {
        if (p.ssid == ssid) {
            p.password = password;
            persist_settings();
            return;
        }
    }
    settings_.wifi_profiles.push_back(WifiProfile{ssid, password});
    persist_settings();
}

void AppState::remove_wifi_profile(const std::string& ssid) {
    settings_.wifi_profiles.erase(
        std::remove_if(settings_.wifi_profiles.begin(), settings_.wifi_profiles.end(),
            [&](const WifiProfile& p) { return p.ssid == ssid; }),
        settings_.wifi_profiles.end());
    if (settings_.wifi_ssid == ssid) {
        settings_.wifi_ssid.clear();
        settings_.wifi_password.clear();
    }
    persist_settings();
}

void AppState::forget_active_wifi_profile() {
    if (!settings_.wifi_ssid.empty()) remove_wifi_profile(settings_.wifi_ssid);
}

bool AppState::wifi_password_for(const std::string& ssid, std::string& out) const {
    for (const auto& p : settings_.wifi_profiles) {
        if (p.ssid == ssid) {
            out = p.password;
            return true;
        }
    }
    return false;
}

std::string AppState::export_settings_json() const {
    return serialize_settings_json(settings_, false);
}

AppState::BackupResult AppState::export_settings_backup() const {
    return write_settings_backup(settings_backup_path_, settings_)
        ? BackupResult::Ok
        : BackupResult::IoError;
}

AppState::BackupResult AppState::import_settings_backup() {
    PersistedSettings loaded;
    switch (read_settings_backup(settings_backup_path_, loaded)) {
        case SettingsBackupRead::Ok: break;
        case SettingsBackupRead::IoError: return BackupResult::IoError;
        case SettingsBackupRead::InvalidFormat: return BackupResult::InvalidFormat;
    }
    // Backups never contain secrets: keep current HA token, settings PIN and Wi-Fi passwords.
    loaded.ha_token = settings_.ha_token;
    loaded.pin_salt = settings_.pin_salt;
    loaded.pin_hash = settings_.pin_hash;
    loaded.settings_pin = settings_.settings_pin;
    auto current_wifi_password = [this](const std::string& ssid) -> std::string {
        for (const auto& p : settings_.wifi_profiles) {
            if (p.ssid == ssid) return p.password;
        }
        if (!ssid.empty() && ssid == settings_.wifi_ssid) return settings_.wifi_password;
        return {};
    };
    if (loaded.wifi_password.empty() && !loaded.wifi_ssid.empty()) {
        loaded.wifi_password = current_wifi_password(loaded.wifi_ssid);
    }
    for (auto& p : loaded.wifi_profiles) {
        if (p.password.empty()) p.password = current_wifi_password(p.ssid);
    }
    apply_settings(loaded);
    persist_settings();
    return BackupResult::Ok;
}

void AppState::set_indoor_temp_entity(const std::string& entity_id) {
    settings_.indoor_temp_entity = entity_id;
    persist_settings();
    devices_list_dirty_ = true;
    values_dirty_ = true;
}

int AppState::active_light_count() const {
    int count = 0;
    for (const auto& l : lights_) {
        if (l.is_on && !is_entity_hidden(l.entity_id)) ++count;
    }
    return count;
}

int AppState::open_binary_sensor_count() const {
    int count = 0;
    for (const auto& s : binary_sensors_) {
        if (is_entity_hidden(s.entity_id) || !s.is_on) continue;
        if (s.device_class == "door" || s.device_class == "window" ||
            s.device_class == "garage_door" || s.device_class == "opening") {
            ++count;
        }
    }
    return count;
}

AlertSummary AppState::alerts_summary() const {
    AlertSummary out;
    auto is_unavailable = [&](const auto& vec) {
        int n = 0;
        for (const auto& e : vec) {
            if (!is_entity_hidden(e.entity_id) && unavailable_entities_.count(e.entity_id) > 0) ++n;
        }
        return n;
    };
    out.unavailable = is_unavailable(lights_) + is_unavailable(covers_) + is_unavailable(climates_) +
                      is_unavailable(alarms_) + is_unavailable(vacuums_) + is_unavailable(actions_) +
                      is_unavailable(locks_) + is_unavailable(binary_sensors_) +
                      is_unavailable(temp_sensors_) + is_unavailable(humidity_sensors_);
    for (const auto& s : binary_sensors_) {
        if (is_entity_hidden(s.entity_id) || !s.is_on) continue;
        if (s.device_class == "door" || s.device_class == "window" ||
            s.device_class == "garage_door" || s.device_class == "opening") ++out.openings;
        if (s.device_class == "smoke" || s.device_class == "moisture" || s.device_class == "gas") ++out.hazards;
    }
    for (const auto& a : alarms_) {
        if (!is_entity_hidden(a.entity_id) && a.state == "triggered") ++out.triggered_alarms;
    }
    for (const auto& l : locks_) {
        if (!is_entity_hidden(l.entity_id) && l.state == "jammed") ++out.jammed_locks;
    }
    for (const auto& v : vacuums_) {
        if (!is_entity_hidden(v.entity_id) && v.battery_level >= 0 && v.battery_level <= 20) ++out.low_batteries;
    }
    return out;
}

bool AppState::using_cached_data() const {
    if (conn_state_ == ha::HaConnState::Connected) return false;
    return !lights_.empty() || !covers_.empty() || !climates_.empty() ||
           !alarms_.empty() || !vacuums_.empty() || !actions_.empty() ||
           !locks_.empty() || !binary_sensors_.empty() ||
           !temp_sensors_.empty() || !humidity_sensors_.empty() ||
           weather_mgr_.state().available;
}

int AppState::alert_binary_sensor_count() const {
    int count = 0;
    for (const auto& s : binary_sensors_) {
        if (is_entity_hidden(s.entity_id) || !s.is_on) continue;
        if (s.device_class == "smoke" || s.device_class == "moisture" || s.device_class == "gas") {
            ++count;
        }
    }
    return count;
}

std::string AppState::area_name(const std::string& area_id) const {
    for (const auto& a : areas_) {
        if (a.area_id == area_id) return a.name;
    }
    return {};
}

std::optional<float> AppState::resolve_outdoor_temp() const {
    if (weather_mgr_.state().available) {
        return weather_mgr_.state().temp_current;
    }
    for (const auto& s : temp_sensors_) {
        if (!is_entity_hidden(s.entity_id) && is_outdoor_sensor(s)) return s.value;
    }
    return std::nullopt;
}

std::optional<float> AppState::resolve_indoor_temp() const {
    if (!settings_.indoor_temp_entity.empty()) {
        for (const auto& s : temp_sensors_) {
            if (s.entity_id == settings_.indoor_temp_entity) return s.value;
        }
        for (const auto& cl : climates_) {
            if (cl.entity_id == settings_.indoor_temp_entity && cl.current_temp > 0.1f) {
                return cl.current_temp;
            }
        }
    }

    float sum = 0.0f;
    int count = 0;
    for (const auto& s : temp_sensors_) {
        if (!is_entity_hidden(s.entity_id) && !is_outdoor_sensor(s)) {
            sum += s.value;
            ++count;
        }
    }
    if (count > 0) return sum / static_cast<float>(count);
    for (const auto& cl : climates_) {
        if (!is_entity_hidden(cl.entity_id) && cl.current_temp > 0.1f) return cl.current_temp;
    }
    return std::nullopt;
}

const LightEntity* AppState::find_light(const std::string& entity_id) const {
    return find_const_by_id(lights_, entity_id);
}
const CoverEntity* AppState::find_cover(const std::string& entity_id) const {
    return find_const_by_id(covers_, entity_id);
}
const ClimateEntity* AppState::find_climate(const std::string& entity_id) const {
    return find_const_by_id(climates_, entity_id);
}
const AlarmEntity* AppState::find_alarm(const std::string& entity_id) const {
    return find_const_by_id(alarms_, entity_id);
}
const VacuumEntity* AppState::find_vacuum(const std::string& entity_id) const {
    return find_const_by_id(vacuums_, entity_id);
}
const ActionEntity* AppState::find_action(const std::string& entity_id) const {
    return find_const_by_id(actions_, entity_id);
}

std::string AppState::entity_display_name(const std::string& entity_id) const {
    if (const auto* p = find_light(entity_id)) return p->name;
    if (const auto* p = find_cover(entity_id)) return p->name;
    if (const auto* p = find_climate(entity_id)) return p->name;
    if (const auto* p = find_alarm(entity_id)) return p->name;
    if (const auto* p = find_vacuum(entity_id)) return p->name;
    if (const auto* p = find_lock(entity_id)) return p->name;
    if (const auto* p = find_binary_sensor(entity_id)) return p->name;
    if (const auto* p = find_temp_or_humidity_sensor(entity_id)) return p->name;
    if (const auto* p = find_action(entity_id)) return p->name;
    return entity_id;
}
const LockEntity* AppState::find_lock(const std::string& entity_id) const {
    return find_const_by_id(locks_, entity_id);
}
const BinarySensorEntity* AppState::find_binary_sensor(const std::string& entity_id) const {
    return find_const_by_id(binary_sensors_, entity_id);
}
const TempSensorEntity* AppState::find_temp_or_humidity_sensor(const std::string& entity_id) const {
    if (const auto* t = find_const_by_id(temp_sensors_, entity_id)) return t;
    return find_const_by_id(humidity_sensors_, entity_id);
}

AppState::DirtyFlags AppState::consume_dirty() {
    DirtyFlags f;
    f.structure = structure_dirty_;
    f.devices_list = devices_list_dirty_;
    f.weather = weather_dirty_;
    f.energy = energy_dirty_;
    f.history = history_dirty_;
    f.values = values_dirty_;
    clear_dirty();
    return f;
}

std::string AppState::resolve_area(const std::string& entity_id) const {
    auto it = entity_to_area_.find(entity_id);
    return (it != entity_to_area_.end() && !it->second.empty()) ? it->second : kUnassignedAreaId;
}

std::string AppState::resolve_display_name(const std::string& entity_id, const std::string& ha_name) const {
    auto it = settings_.custom_names.find(entity_id);
    return (it != settings_.custom_names.end() && !it->second.empty()) ? it->second : ha_name;
}

void AppState::persist_settings() {
    if (settings_store_ && !settings_store_->save(settings_)) {
        std::fprintf(stderr, "Warning: failed to persist user settings\n");
    }
}

bool AppState::dispatch_service(
    const std::string& domain,
    const std::string& service,
    const std::string& entity_id,
    const std::string& data_json
) {
    if (conn_state_ != ha::HaConnState::Connected) {
        on_service_result(entity_id, false, i18n::kOfflineTitle);
        return false;
    }
    const bool ok = client_.call_service(domain, service, entity_id, data_json);
    if (!ok) on_service_result(entity_id, false, i18n::kActionFailed);
    return ok;
}

} // namespace app
