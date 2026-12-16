#include "app_state.hpp"

#include "ha_entity_parser.hpp"
#include "json_helpers.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <vector>

namespace app {
namespace {

constexpr uint32_t kStateResyncMs = 5U * 60U * 1000U;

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

bool contains_word_ci(const std::string& haystack, const char* needle) {
    auto is_sep = [](char ch) { return !std::isalnum(static_cast<unsigned char>(ch)); };
    for (std::size_t pos = 0; (pos = haystack.find(needle, pos)) != std::string::npos; pos += 1) {
        const std::size_t end = pos + std::char_traits<char>::length(needle);
        const bool left_ok = (pos == 0) || is_sep(haystack[pos - 1]);
        const bool right_ok = (end >= haystack.size()) || is_sep(haystack[end]);
        if (left_ok && right_ok) return true;
    }
    return false;
}

bool is_outdoor_sensor(const TempSensorEntity& s) {
    std::string id_low = s.entity_id;
    std::string name_low = s.name;
    for (char& ch : id_low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (char& ch : name_low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    static constexpr const char* kWords[] = {
        "ext", "out", "outdoor", "outside", "exterior", "dehors"
    };
    for (const char* word : kWords) {
        if (contains_word_ci(id_low, word) || contains_word_ci(name_low, word)) return true;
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
    cb.on_energy_stats = [this](int day_offset, const std::vector<ha::HaEnergyDayStat>& stats) {
        on_energy_stats(day_offset, stats);
    };
    cb.on_history = [this](const std::string& entity_id, const std::vector<ha::HaHistoryPoint>& points) {
        on_entity_history(entity_id, points);
    };
    cb.on_error = [this](int request_id, const std::string& detail) {
        on_request_error(request_id, detail);
    };
    client_.set_callbacks(std::move(cb));
}

void AppState::apply_settings(const PersistedSettings& loaded) {
    const std::string previous_url = settings_.ha_url;
    const std::string previous_token = settings_.ha_token;

    settings_ = loaded;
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
    if (new_state == ha::HaConnState::Connecting || new_state == ha::HaConnState::Authenticating) {
        initial_states_requested_ = false;
        initial_states_received_ = false;
        initial_load_done_ = false;
        last_state_resync_ms_ = 0;
        weather_mgr_.invalidate_forecast();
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
    if (conn_state_ != ha::HaConnState::Connected) return;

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

    const std::string domain = util::entity_domain(update.entity_id);
    util::JsonPtr attrs(update.attributes_json.empty() ? nullptr : cJSON_Parse(update.attributes_json.c_str()));
    const std::string ha_friendly = util::json_str(attrs.get(), "friendly_name", update.entity_id.c_str());
    ha_names_[update.entity_id] = ha_friendly;
    const std::string friendly = resolve_display_name(update.entity_id, ha_friendly);
    const std::string area = resolve_area(update.entity_id);

    auto mark_inserted = [&](bool inserted) {
        if (inserted) {
            structure_dirty_ = true;
            devices_list_dirty_ = true;
        }
        values_dirty_ = true;
    };

    if (domain == "light" || domain == "switch") {
        mark_inserted(parser::upsert_light(lights_, update, attrs.get(), domain, friendly, area));
        return;
    }
    if (domain == "cover") {
        mark_inserted(parser::upsert_cover(covers_, update, attrs.get(), friendly, area));
        return;
    }
    if (domain == "climate") {
        mark_inserted(parser::upsert_climate(climates_, update, attrs.get(), friendly, area));
        return;
    }
    if (domain == "alarm_control_panel") {
        mark_inserted(parser::upsert_alarm(alarms_, update, friendly, area));
        return;
    }
    if (domain == "vacuum") {
        mark_inserted(parser::upsert_vacuum(vacuums_, update, attrs.get(), friendly, area));
        return;
    }
    if (domain == "lock") {
        mark_inserted(parser::upsert_lock(locks_, update, friendly, area));
        return;
    }
    if (domain == "binary_sensor") {
        auto [inserted, matched] = parser::upsert_binary_sensor(binary_sensors_, update, attrs.get(), friendly, area);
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

    if (weather_mgr_.on_entity_update(update, attrs.get(), domain, client_, conn_state_, now_ms_)) {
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

void AppState::on_energy_stats(int day_offset, const std::vector<ha::HaEnergyDayStat>& stats) {
    if (energy_mgr_.on_stats(day_offset, stats, known_sensors_)) {
        energy_dirty_ = true;
        values_dirty_ = true;
    }
}

void AppState::request_sensor_history(const std::string& entity_id) {
    history_ = SensorHistory{};
    history_.entity_id = entity_id;
    history_.loading = (conn_state_ == ha::HaConnState::Connected);
    history_dirty_ = true;
    if (history_.loading) {
        client_.fetch_entity_history(entity_id);
    }
}

void AppState::on_entity_history(const std::string& entity_id, const std::vector<ha::HaHistoryPoint>& points) {
    if (entity_id != history_.entity_id) return;
    history_.loading = false;
    history_.points.clear();
    history_.points.reserve(points.size());
    if (!points.empty()) {
        float mn = points[0].value;
        float mx = points[0].value;
        double sum = 0.0;
        for (const auto& p : points) {
            history_.points.push_back(HistoryPoint{p.timestamp, p.value});
            mn = std::min(mn, p.value);
            mx = std::max(mx, p.value);
            sum += p.value;
        }
        // HA sends history newest-first; keep points oldest -> newest so charts show
        // the most recent value on the right.
        std::sort(history_.points.begin(), history_.points.end(),
            [](const HistoryPoint& a, const HistoryPoint& b) { return a.timestamp < b.timestamp; });
        history_.min_val = mn;
        history_.max_val = mx;
        history_.avg_val = static_cast<float>(sum / static_cast<double>(points.size()));
    }
    history_dirty_ = true;
    values_dirty_ = true;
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
    commands_.turn_off_all_lights(lights_);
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

void AppState::set_settings_pin(const std::string& pin) {
    if (!is_valid_pin(pin)) return;
    settings_.settings_pin = pin;
    persist_settings();
    values_dirty_ = true;
}

void AppState::set_ha_config(const std::string& url, const std::string& token, const std::string& weather_entity) {
    settings_.ha_url = url;
    settings_.ha_token = token;
    settings_.ha_weather_entity = weather_entity;
    persist_settings();
    set_weather_entity_id(weather_entity);
    if (!url.empty() && !token.empty()) {
        client_.connect(url, token);
    }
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
    return serialize_settings_json(settings_);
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
    return static_cast<int>(std::count_if(lights_.begin(), lights_.end(),
        [](const LightEntity& l) { return l.is_on; }));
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
        if (is_outdoor_sensor(s)) return s.value;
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
        if (!is_outdoor_sensor(s)) {
            sum += s.value;
            ++count;
        }
    }
    if (count > 0) return sum / static_cast<float>(count);
    if (!climates_.empty() && climates_[0].current_temp > 0.1f) return climates_[0].current_temp;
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
    if (conn_state_ != ha::HaConnState::Connected) return false;
    return client_.call_service(domain, service, entity_id, data_json);
}

} // namespace app
