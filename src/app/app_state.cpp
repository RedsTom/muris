#include "app_state.hpp"

#include "ha_entity_parser.hpp"
#include "json_helpers.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace app {
namespace {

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

std::string json_kv_int(const char* key, int val) {
    util::JsonPtr obj(cJSON_CreateObject());
    cJSON_AddNumberToObject(obj.get(), key, val);
    return util::json_dump(obj.get());
}

std::string json_kv_float(const char* key, float val) {
    util::JsonPtr obj(cJSON_CreateObject());
    cJSON_AddNumberToObject(obj.get(), key, std::round(val * 10.0) / 10.0);
    return util::json_dump(obj.get());
}

std::string json_kv_str(const char* key, const std::string& val) {
    util::JsonPtr obj(cJSON_CreateObject());
    cJSON_AddStringToObject(obj.get(), key, val.c_str());
    return util::json_dump(obj.get());
}

bool is_outdoor_sensor(const TempSensorEntity& s) {
    auto contains_ci = [](const std::string& haystack, const char* needle) {
        std::string low = haystack;
        for (char& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return low.find(needle) != std::string::npos;
    };
    return contains_ci(s.entity_id, "ext") || contains_ci(s.name, "ext") ||
           contains_ci(s.entity_id, "out") || contains_ci(s.name, "out") ||
           contains_ci(s.name, "dehors");
}

} // namespace

AppState::AppState(ha::IHaClient& client, ISettingsStore* store, IDeviceCacheStore* cache_store)
    : client_(client),
      settings_store_(store ? store : &default_store_),
      cache_store_(cache_store ? cache_store : &default_cache_store_),
      settings_(settings_store_->load()) {
    if (settings_.wifi_profiles.empty() && !settings_.wifi_ssid.empty()) {
        settings_.wifi_profiles.push_back(WifiProfile{settings_.wifi_ssid, settings_.wifi_password});
    }
    load_device_cache();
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

    for (auto& l : lights_)           { ha_names_[l.entity_id] = l.name; l.name = resolve_display_name(l.entity_id, l.name); }
    for (auto& c : covers_)           { ha_names_[c.entity_id] = c.name; c.name = resolve_display_name(c.entity_id, c.name); }
    for (auto& k : locks_)            { ha_names_[k.entity_id] = k.name; k.name = resolve_display_name(k.entity_id, k.name); }
    for (auto& b : binary_sensors_)   { ha_names_[b.entity_id] = b.name; b.name = resolve_display_name(b.entity_id, b.name); }
    for (auto& c : climates_)         { ha_names_[c.entity_id] = c.name; c.name = resolve_display_name(c.entity_id, c.name); }
    for (auto& a : alarms_)           { ha_names_[a.entity_id] = a.name; a.name = resolve_display_name(a.entity_id, a.name); }
    for (auto& v : vacuums_)          { ha_names_[v.entity_id] = v.name; v.name = resolve_display_name(v.entity_id, v.name); }
    for (auto& s : temp_sensors_)     { ha_names_[s.entity_id] = s.name; s.name = resolve_display_name(s.entity_id, s.name); }
    for (auto& h : humidity_sensors_) { ha_names_[h.entity_id] = h.name; h.name = resolve_display_name(h.entity_id, h.name); }

    structure_dirty_ = true;
    devices_list_dirty_ = true;
    values_dirty_ = true;
}

void AppState::save_cache_if_ready() {
    if (!cache_store_ || cache_saved_this_session_ || !initial_states_received_ || client_.load_progress().active) {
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
    if (snap.empty()) return;

    cache_saved_this_session_ = cache_store_->save_raw(serialize_device_cache(snap));
}

void AppState::on_ha_conn(ha::HaConnState new_state, const std::string& detail) {
    conn_state_ = new_state;
    conn_detail_ = detail;
    if (new_state == ha::HaConnState::Connecting || new_state == ha::HaConnState::Authenticating) {
        initial_states_requested_ = false;
        initial_states_received_ = false;
        structure_dirty_ = true;
        devices_list_dirty_ = true;
    } else if (new_state == ha::HaConnState::Disconnected || new_state == ha::HaConnState::Error) {
        energy_mgr_.on_disconnected();
        energy_dirty_ = true;
    }
    values_dirty_ = true;

    if (new_state == ha::HaConnState::Connected) {
        // Fetch registries sequentially first; get_states(), energy prefs, and
        // state_changed subscription are triggered in on_ha_registry() once registries finish.
        initial_states_requested_ = false;
        initial_states_received_ = false;
        cache_saved_this_session_ = false;
        client_.fetch_registries();
    }
}

bool AppState::is_loading_devices() const {
    return conn_state_ == ha::HaConnState::Connecting ||
           conn_state_ == ha::HaConnState::Authenticating ||
           (conn_state_ == ha::HaConnState::Connected &&
            (!initial_states_received_ || client_.load_progress().active));
}

AppState::LoadingStatus AppState::loading_status() const {
    char buf[96];
    if (conn_state_ == ha::HaConnState::Connecting) {
        return {10, i18n::kLoadingStageConnect};
    }
    if (conn_state_ == ha::HaConnState::Authenticating) {
        return {25, i18n::kLoadingStageAuth};
    }
    const auto prog = client_.load_progress();
    const bool has_rx = (prog.rx_total_bytes > 4096 && prog.rx_bytes > 0);
    const int rx_kb = prog.rx_bytes / 1024;
    const int tot_kb = std::max(1, prog.rx_total_bytes / 1024);

    if (prog.active && prog.total > 0) {
        const int pct = 72 + (28 * prog.loaded) / prog.total;
        std::snprintf(buf, sizeof(buf), i18n::kLoadingDevicesProgressFmt, prog.loaded, prog.total);
        return {std::min(pct, 99), buf};
    }
    if (prog.registries_done < 3) {
        int pct = 35 + prog.registries_done * 8;
        if (has_rx) {
            pct += (8 * std::min(prog.rx_bytes, prog.rx_total_bytes)) / prog.rx_total_bytes;
            std::snprintf(buf, sizeof(buf), i18n::kLoadingStageRegsKbFmt, prog.registries_done, rx_kb, tot_kb);
        } else {
            std::snprintf(buf, sizeof(buf), i18n::kLoadingStageRegsFmt, prog.registries_done);
        }
        return {std::min(pct, 59), buf};
    }
    if (!initial_states_received_) {
        int pct = 59;
        if (has_rx) {
            pct += (13 * std::min(prog.rx_bytes, prog.rx_total_bytes)) / prog.rx_total_bytes;
            std::snprintf(buf, sizeof(buf), i18n::kLoadingStageStatesKbFmt, rx_kb, tot_kb);
        } else {
            std::snprintf(buf, sizeof(buf), "%s", i18n::kLoadingStageStates);
        }
        return {std::min(pct, 72), buf};
    }
    return {100, i18n::kConnectedHome};
}

void AppState::reconnect_ha() {
    if (!client_.reconnect()) {
        conn_state_ = ha::HaConnState::Error;
        conn_detail_ = i18n::kHaConfigMissing;
        values_dirty_ = true;
    }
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
    if (!initial_states_received_ && client_.load_progress().states_received) {
        initial_states_received_ = true;
        structure_dirty_ = true;
        devices_list_dirty_ = true;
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

    if (weather_mgr_.on_entity_update(update, attrs.get(), domain, client_, conn_state_)) {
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

void AppState::request_calendar_events() {
    if (calendars_.empty() || conn_state_ != ha::HaConnState::Connected) return;
    std::vector<std::string> ids;
    ids.reserve(calendars_.size());
    for (const auto& c : calendars_) {
        if (!is_entity_hidden(c.entity_id)) ids.push_back(c.entity_id);
    }
    if (!ids.empty()) client_.fetch_calendar_events(ids);
}

void AppState::on_calendar_events(const std::vector<ha::HaCalendarEvent>& events) {
    calendar_events_.clear();
    calendar_events_.reserve(events.size());
    for (const auto& e : events) {
        std::string cname = e.calendar_id;
        for (const auto& c : calendars_) {
            if (c.entity_id == e.calendar_id) { cname = c.name; break; }
        }
        calendar_events_.push_back(CalendarEvent{
            e.calendar_id, cname, e.summary, e.start, e.end, e.location, e.all_day
        });
    }
    std::sort(calendar_events_.begin(), calendar_events_.end(),
        [](const CalendarEvent& a, const CalendarEvent& b) { return a.start < b.start; });
    calendar_dirty_ = true;
    values_dirty_ = true;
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
    if (entity_id.empty()) {
        weather_dirty_ = true;
        values_dirty_ = true;
    }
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
    find_by_id(lights_, entity_id, [&](LightEntity& l) {
        l.is_on = !l.is_on;
        values_dirty_ = true;
        dispatch_service(l.domain, l.is_on ? "turn_on" : "turn_off", l.entity_id);
    });
}

void AppState::set_light_brightness(const std::string& entity_id, int percent) {
    find_by_id(lights_, entity_id, [&](LightEntity& l) {
        l.brightness_pct = std::clamp(percent, 0, 100);
        l.is_on = (l.brightness_pct > 0);
        values_dirty_ = true;
        if (l.is_on) {
            dispatch_service(l.domain, "turn_on", l.entity_id, json_kv_int("brightness_pct", l.brightness_pct));
        } else {
            dispatch_service(l.domain, "turn_off", l.entity_id);
        }
    });
}

void AppState::set_light_color_temp(const std::string& entity_id, int kelvin) {
    find_by_id(lights_, entity_id, [&](LightEntity& l) {
        l.color_temp_kelvin = std::clamp(kelvin, l.min_kelvin, l.max_kelvin);
        l.is_on = true;
        values_dirty_ = true;
        dispatch_service(l.domain, "turn_on", l.entity_id, json_kv_int("kelvin", l.color_temp_kelvin));
    });
}

void AppState::set_light_rgb(const std::string& entity_id, uint8_t r, uint8_t g, uint8_t b) {
    find_by_id(lights_, entity_id, [&](LightEntity& l) {
        l.rgb_r = r; l.rgb_g = g; l.rgb_b = b;
        l.is_on = true;
        values_dirty_ = true;
        util::JsonPtr obj(cJSON_CreateObject());
        cJSON* arr = cJSON_CreateArray();
        cJSON_AddItemToArray(arr, cJSON_CreateNumber(r));
        cJSON_AddItemToArray(arr, cJSON_CreateNumber(g));
        cJSON_AddItemToArray(arr, cJSON_CreateNumber(b));
        cJSON_AddItemToObject(obj.get(), "rgb_color", arr);
        dispatch_service(l.domain, "turn_on", l.entity_id, util::json_dump(obj.get()));
    });
}

void AppState::send_lock_command(const std::string& entity_id, bool lock) {
    find_by_id(locks_, entity_id, [&](LockEntity& l) {
        l.state = lock ? "locked" : "unlocked";
        values_dirty_ = true;
        dispatch_service("lock", lock ? "lock" : "unlock", l.entity_id);
    });
}

void AppState::turn_off_all_lights() {
    for (auto& l : lights_) {
        if (l.is_on) {
            l.is_on = false;
            dispatch_service(l.domain, "turn_off", l.entity_id);
        }
    }
    values_dirty_ = true;
}

void AppState::send_cover_command(const std::string& entity_id, CoverCommand cmd, int position) {
    find_by_id(covers_, entity_id, [&](CoverEntity& c) {
        std::string service = "stop_cover";
        std::string data_json;
        switch (cmd) {
            case CoverCommand::Open:
                service = "open_cover";
                c.position = 100;
                c.state = "open";
                break;
            case CoverCommand::Close:
                service = "close_cover";
                c.position = 0;
                c.state = "closed";
                break;
            case CoverCommand::Stop:
                service = "stop_cover";
                break;
            case CoverCommand::SetPosition:
                service = "set_cover_position";
                c.position = std::clamp(position, 0, 100);
                c.state = (c.position > 0) ? "open" : "closed";
                data_json = json_kv_int("position", c.position);
                break;
        }
        values_dirty_ = true;
        dispatch_service("cover", service, c.entity_id, data_json);
    });
}

void AppState::adjust_climate_temp(const std::string& entity_id, float delta) {
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) {
        c.target_temp = std::clamp(c.target_temp + delta, c.min_temp, c.max_temp);
        values_dirty_ = true;
        dispatch_service("climate", "set_temperature", c.entity_id, json_kv_float("temperature", c.target_temp));
    });
}

void AppState::set_climate_temp(const std::string& entity_id, float target_temp) {
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) {
        c.target_temp = std::clamp(target_temp, c.min_temp, c.max_temp);
        values_dirty_ = true;
        dispatch_service("climate", "set_temperature", c.entity_id, json_kv_float("temperature", c.target_temp));
    });
}

void AppState::toggle_climate_mode(const std::string& entity_id) {
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) {
        std::string next = (c.hvac_mode == "off") ? "heat" : "off";
        if (c.hvac_mode == "off" && !c.hvac_modes.empty()) {
            for (const auto& m : c.hvac_modes) {
                if (m != "off") { next = m; break; }
            }
        }
        c.hvac_mode = next;
        values_dirty_ = true;
        dispatch_service("climate", "set_hvac_mode", c.entity_id, json_kv_str("hvac_mode", c.hvac_mode));
    });
}

void AppState::set_climate_hvac_mode(const std::string& entity_id, const std::string& mode) {
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) {
        c.hvac_mode = mode;
        values_dirty_ = true;
        dispatch_service("climate", "set_hvac_mode", c.entity_id, json_kv_str("hvac_mode", mode));
    });
}

void AppState::set_climate_preset_mode(const std::string& entity_id, const std::string& preset) {
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) {
        c.preset_mode = preset;
        values_dirty_ = true;
        dispatch_service("climate", "set_preset_mode", c.entity_id, json_kv_str("preset_mode", preset));
    });
}

void AppState::send_alarm_command(const std::string& entity_id, const std::string& service, const std::string& code) {
    find_by_id(alarms_, entity_id, [&](AlarmEntity& a) {
        if (service == "alarm_disarm") a.state = "disarmed";
        else if (service == "alarm_arm_night") a.state = "armed_night";
        else if (service == "alarm_arm_away") a.state = "armed_away";
        values_dirty_ = true;
        const std::string data_json = code.empty() ? std::string{} : json_kv_str("code", code);
        dispatch_service("alarm_control_panel", service, a.entity_id, data_json);
    });
}

void AppState::send_vacuum_command(const std::string& entity_id, const std::string& service) {
    find_by_id(vacuums_, entity_id, [&](VacuumEntity& v) {
        if (service == "start") v.state = "cleaning";
        else if (service == "pause") v.state = "paused";
        else if (service == "return_to_base") v.state = "returning";
        values_dirty_ = true;
        dispatch_service("vacuum", service, v.entity_id);
    });
}

void AppState::clean_vacuum_rooms(const std::string& entity_id, const std::vector<std::string>& rooms) {
    if (rooms.empty()) return;
    find_by_id(vacuums_, entity_id, [&](VacuumEntity& v) {
        v.state = "cleaning";
        values_dirty_ = true;
        // Standard Roborock / Xiaomi Miio room-cleaning command payload.
        util::JsonPtr obj(cJSON_CreateObject());
        cJSON_AddStringToObject(obj.get(), "command", "app_segment_clean");
        cJSON* params = cJSON_CreateArray();
        for (const auto& r : rooms) {
            cJSON_AddItemToArray(params, cJSON_CreateString(r.c_str()));
        }
        cJSON_AddItemToObject(obj.get(), "params", params);
        dispatch_service("vacuum", "send_command", v.entity_id, util::json_dump(obj.get()));
    });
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
    add_or_update_wifi_profile(ssid, password);
    persist_settings();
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

std::string AppState::export_settings_json() const {
    return serialize_settings_json(settings_);
}

AppState::BackupResult AppState::export_settings_backup() const {
    const std::string json = export_settings_json();
    if (json.empty()) return BackupResult::IoError;
    std::FILE* f = std::fopen(settings_backup_path_.c_str(), "wb");
    if (!f) return BackupResult::IoError;
    const std::size_t written = std::fwrite(json.data(), 1, json.size(), f);
    const int rc = std::fclose(f);
    if (written != json.size() || rc != 0) return BackupResult::IoError;
    return BackupResult::Ok;
}

AppState::BackupResult AppState::import_settings_backup() {
    std::ifstream in(settings_backup_path_, std::ios::binary);
    if (!in.is_open()) return BackupResult::IoError;
    std::ostringstream ss;
    ss << in.rdbuf();
    if (!in.good() && !in.eof()) return BackupResult::IoError;

    PersistedSettings loaded;
    if (!deserialize_settings_json_strict(ss.str(), loaded)) {
        return BackupResult::InvalidFormat;
    }

    settings_ = std::move(loaded);
    if (!ha_config_locked_) set_weather_entity_id(settings_.ha_weather_entity);
    persist_settings();
    structure_dirty_ = true;
    devices_list_dirty_ = true;
    weather_dirty_ = true;
    energy_dirty_ = true;
    calendar_dirty_ = true;
    history_dirty_ = true;
    values_dirty_ = true;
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

void AppState::dispatch_service(
    const std::string& domain,
    const std::string& service,
    const std::string& entity_id,
    const std::string& data_json
) {
    if (conn_state_ == ha::HaConnState::Connected) {
        client_.call_service(domain, service, entity_id, data_json);
    }
}

} // namespace app
