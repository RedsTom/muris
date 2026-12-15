#include "ha_ws_protocol.hpp"

#include "i18n.hpp"
#include "json_helpers.hpp"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string_view>

namespace ha {
namespace {

using app::util::JsonPtr;
using app::util::json_str;

bool is_supported_domain(const std::string& entity_id) {
    const std::size_t dot = entity_id.find('.');
    const std::string_view d(entity_id.data(), dot == std::string::npos ? entity_id.size() : dot);
    return d == "light" || d == "switch" || d == "cover" || d == "lock" ||
           d == "binary_sensor" || d == "climate" || d == "alarm_control_panel" ||
           d == "vacuum" || d == "sensor" || d == "weather" || d == "sun";
}

// Attribute keys actually consumed by ha_entity_parser / energy_manager.
// Everything else (media, forecasts of non-weather entities, etc.) is dropped before
// serialization to avoid large per-entity allocations. Weather keeps all attributes.
constexpr const char* kKeptAttrs[] = {
    "friendly_name", "brightness", "supported_color_modes", "color_temp_kelvin", "color_temp",
    "min_color_temp_kelvin", "max_color_temp_kelvin", "min_mireds", "max_mireds", "rgb_color",
    "current_position", "current_temperature", "temperature", "min_temp", "max_temp",
    "preset_mode", "hvac_modes", "preset_modes", "battery_level", "device_class",
    "unit_of_measurement",
};

HaEntityUpdate parse_entity_obj(const cJSON* obj) {
    HaEntityUpdate upd;
    upd.entity_id = json_str(obj, "entity_id");
    upd.state = json_str(obj, "state");
    if (const cJSON* att = cJSON_GetObjectItemCaseSensitive(obj, "attributes")) {
        if (upd.entity_id.compare(0, 8, "weather.") == 0) {
            upd.attributes_json = app::util::json_dump(att);
        } else {
            cJSON* slim = cJSON_CreateObject();
            for (const char* key : kKeptAttrs) {
                if (cJSON* v = cJSON_GetObjectItemCaseSensitive(att, key)) {
                    cJSON_AddItemReferenceToObject(slim, key, v);
                }
            }
            upd.attributes_json = app::util::json_dump(slim);
            cJSON_Delete(slim); // references only: children stay owned by the original tree
        }
    }
    return upd;
}

std::string to_utc_iso(std::time_t ts) {
    std::tm u{};
#ifdef _WIN32
    gmtime_s(&u, &ts);
#else
    gmtime_r(&ts, &u);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &u);
    return std::string(buf);
}

/**
 * @brief Parse an ISO-8601 start timestamp into the local hour [0..23].
 *
 * Converts UTC ('Z') timestamps to local time so hourly buckets align with
 * numeric epoch timestamps returned by newer Home Assistant versions.
 */
int parse_iso_local_hour(const std::string& iso) {
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) < 4) {
        return -1;
    }
    if (!iso.empty() && iso.back() == 'Z') {
        std::tm utc{};
        utc.tm_year = y - 1900;
        utc.tm_mon = mo - 1;
        utc.tm_mday = d;
        utc.tm_hour = h;
        utc.tm_min = mi;
        utc.tm_sec = s;
#ifdef _WIN32
        const std::time_t t = _mkgmtime(&utc);
#else
        const std::time_t t = timegm(&utc);
#endif
        if (t != static_cast<std::time_t>(-1)) {
            return app::util::to_local_tm(t).tm_hour;
        }
    }
    return (h >= 0 && h < 24) ? h : -1;
}

} // namespace

HaWsProtocol::HaWsProtocol(SendFn send_fn) : send_fn_(std::move(send_fn)) {}

void HaWsProtocol::set_callbacks(
    IHaClient::StateCallback on_state,
    IHaClient::ConnCallback on_conn,
    IHaClient::RegistryCallback on_registry,
    IHaClient::ForecastCallback on_forecast,
    IHaClient::EnergyPrefsCallback on_energy_prefs,
    IHaClient::EnergyDayStatsCallback on_energy_stats,
    IHaClient::CalendarEventsCallback on_calendar_events,
    IHaClient::HistoryCallback on_history
) {
    on_state_ = std::move(on_state);
    on_conn_ = std::move(on_conn);
    on_registry_ = std::move(on_registry);
    on_forecast_ = std::move(on_forecast);
    on_energy_prefs_ = std::move(on_energy_prefs);
    on_energy_stats_ = std::move(on_energy_stats);
    on_calendar_events_ = std::move(on_calendar_events);
    on_history_ = std::move(on_history);
}

void HaWsProtocol::reset(const std::string& token) {
    token_ = token;
    get_states_req_id_ = -1;
    areas_req_id_ = devices_req_id_ = entities_req_id_ = -1;
    daily_forecast_req_id_ = hourly_forecast_req_id_ = -1;
    energy_prefs_req_id_ = energy_hourly_req_id_ = energy_daily_req_id_ = -1;
    calendar_req_id_ = history_req_id_ = -1;
    energy_hourly_done_ = energy_daily_done_ = false;
    areas_done_ = devices_done_ = entities_done_ = false;
    pending_states_.clear();
    pending_states_idx_ = 0;
    states_received_ = false;
}

bool HaWsProtocol::send_json_obj(cJSON* obj) {
    if (!send_fn_ || !obj) return false;
    return send_fn_(app::util::json_dump(obj));
}

int HaWsProtocol::send_simple_cmd(const char* type, const char* extra_key, const char* extra_val) {
    const int id = next_id_.fetch_add(1);
    JsonPtr msg(cJSON_CreateObject());
    cJSON_AddNumberToObject(msg.get(), "id", id);
    cJSON_AddStringToObject(msg.get(), "type", type);
    if (extra_key && extra_val) {
        cJSON_AddStringToObject(msg.get(), extra_key, extra_val);
    }
    return send_json_obj(msg.get()) ? id : -1;
}

bool HaWsProtocol::send_get_states() {
    if (state_.load() != HaConnState::Connected) return false;
    get_states_req_id_ = send_simple_cmd("get_states");
    return get_states_req_id_ > 0;
}

bool HaWsProtocol::send_fetch_registries() {
    if (state_.load() != HaConnState::Connected) return false;
    areas_done_ = devices_done_ = entities_done_ = false;
    areas_req_id_ = devices_req_id_ = entities_req_id_ = -1;
    areas_cache_.clear();
    device_to_area_.clear();
    entity_direct_area_.clear();
    entity_to_device_.clear();
    entity_ha_hidden_.clear();

    // Chain registries sequentially (areas -> devices -> entities) to avoid
    // saturating embedded TCP/SDIO buffers with 3 large concurrent responses.
    areas_req_id_ = send_simple_cmd("config/area_registry/list");
    return areas_req_id_ > 0;
}

bool HaWsProtocol::send_fetch_weather_forecast(const std::string& entity_id) {
    if (state_.load() != HaConnState::Connected || entity_id.empty()) return false;
    forecast_entity_id_ = entity_id;

    auto send_req = [&](const char* kind) -> int {
        const int id = next_id_.fetch_add(1);
        JsonPtr msg(cJSON_CreateObject());
        cJSON_AddNumberToObject(msg.get(), "id", id);
        cJSON_AddStringToObject(msg.get(), "type", "call_service");
        cJSON_AddStringToObject(msg.get(), "domain", "weather");
        cJSON_AddStringToObject(msg.get(), "service", "get_forecasts");
        cJSON_AddBoolToObject(msg.get(), "return_response", 1);

        cJSON* target = cJSON_CreateObject();
        cJSON_AddStringToObject(target, "entity_id", entity_id.c_str());
        cJSON_AddItemToObject(msg.get(), "target", target);

        cJSON* sdata = cJSON_CreateObject();
        cJSON_AddStringToObject(sdata, "type", kind);
        cJSON_AddItemToObject(msg.get(), "service_data", sdata);

        return send_json_obj(msg.get()) ? id : -1;
    };

    daily_forecast_req_id_ = send_req("daily");
    hourly_forecast_req_id_ = send_req("hourly");
    return daily_forecast_req_id_ > 0 && hourly_forecast_req_id_ > 0;
}

bool HaWsProtocol::send_fetch_energy_prefs() {
    if (state_.load() != HaConnState::Connected) return false;
    energy_prefs_req_id_ = send_simple_cmd("energy/get_prefs");
    return energy_prefs_req_id_ > 0;
}

bool HaWsProtocol::send_fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) {
    if (state_.load() != HaConnState::Connected || stat_ids.empty()) return false;

    energy_day_offset_ = day_offset;
    energy_stat_ids_ = stat_ids;
    energy_pending_.clear();
    for (const auto& id : stat_ids) {
        energy_pending_[id] = HaEnergyDayStat{id, {}, false, 0.0f, false};
    }
    energy_hourly_done_ = false;
    energy_daily_done_ = false;

    std::tm tm_loc = app::util::local_time_now();
    tm_loc.tm_hour = 0;
    tm_loc.tm_min = 0;
    tm_loc.tm_sec = 0;
    tm_loc.tm_mday += day_offset;
    const std::time_t t_start = std::mktime(&tm_loc);
    const std::time_t t_end = t_start + 24 * 3600 - 1;

    const std::string iso_start = to_utc_iso(t_start);
    const std::string iso_end = to_utc_iso(t_end);

    auto send_stats_req = [&](const char* period) -> int {
        const int sid = next_id_.fetch_add(1);
        JsonPtr sreq(cJSON_CreateObject());
        cJSON_AddNumberToObject(sreq.get(), "id", sid);
        cJSON_AddStringToObject(sreq.get(), "type", "recorder/statistics_during_period");
        cJSON_AddStringToObject(sreq.get(), "start_time", iso_start.c_str());
        cJSON_AddStringToObject(sreq.get(), "end_time", iso_end.c_str());
        cJSON_AddStringToObject(sreq.get(), "period", period);

        cJSON* sids = cJSON_CreateArray();
        for (const auto& id : stat_ids) cJSON_AddItemToArray(sids, cJSON_CreateString(id.c_str()));
        cJSON_AddItemToObject(sreq.get(), "statistic_ids", sids);

        cJSON* types = cJSON_CreateArray();
        cJSON_AddItemToArray(types, cJSON_CreateString("change"));
        cJSON_AddItemToArray(types, cJSON_CreateString("state"));
        cJSON_AddItemToArray(types, cJSON_CreateString("sum"));
        cJSON_AddItemToObject(sreq.get(), "types", types);

        cJSON* units = cJSON_CreateObject();
        cJSON_AddStringToObject(units, "energy", "kWh");
        cJSON_AddStringToObject(units, "volume", "m\xC2\xB3");
        cJSON_AddItemToObject(sreq.get(), "units", units);

        return send_json_obj(sreq.get()) ? sid : -1;
    };

    energy_hourly_req_id_ = send_stats_req("hour");
    energy_daily_req_id_ = send_stats_req("day");
    return energy_hourly_req_id_ > 0 && energy_daily_req_id_ > 0;
}

bool HaWsProtocol::send_fetch_calendar_events(const std::vector<std::string>& calendar_ids) {
    if (state_.load() != HaConnState::Connected || calendar_ids.empty()) return false;

    std::tm tm_loc = app::util::local_time_now();
    tm_loc.tm_hour = 0;
    tm_loc.tm_min = 0;
    tm_loc.tm_sec = 0;
    const std::time_t t_start = std::mktime(&tm_loc);
    const std::time_t t_end = t_start + 14 * 24 * 3600;

    const int id = next_id_.fetch_add(1);
    JsonPtr msg(cJSON_CreateObject());
    cJSON_AddNumberToObject(msg.get(), "id", id);
    cJSON_AddStringToObject(msg.get(), "type", "call_service");
    cJSON_AddStringToObject(msg.get(), "domain", "calendar");
    cJSON_AddStringToObject(msg.get(), "service", "get_events");
    cJSON_AddBoolToObject(msg.get(), "return_response", 1);

    cJSON* target = cJSON_CreateObject();
    cJSON* eids = cJSON_CreateArray();
    for (const auto& cid : calendar_ids) cJSON_AddItemToArray(eids, cJSON_CreateString(cid.c_str()));
    cJSON_AddItemToObject(target, "entity_id", eids);
    cJSON_AddItemToObject(msg.get(), "target", target);

    cJSON* sdata = cJSON_CreateObject();
    cJSON_AddStringToObject(sdata, "start_date_time", to_utc_iso(t_start).c_str());
    cJSON_AddStringToObject(sdata, "end_date_time", to_utc_iso(t_end).c_str());
    cJSON_AddItemToObject(msg.get(), "service_data", sdata);

    if (send_json_obj(msg.get())) {
        calendar_req_id_ = id;
        return true;
    }
    return false;
}

bool HaWsProtocol::send_fetch_entity_history(const std::string& entity_id) {
    if (state_.load() != HaConnState::Connected || entity_id.empty()) return false;
    history_entity_id_ = entity_id;

    const std::time_t now = std::time(nullptr);
    const std::time_t start = now - 24 * 3600;

    const int id = next_id_.fetch_add(1);
    JsonPtr msg(cJSON_CreateObject());
    cJSON_AddNumberToObject(msg.get(), "id", id);
    cJSON_AddStringToObject(msg.get(), "type", "history/history_during_period");
    cJSON_AddStringToObject(msg.get(), "start_time", to_utc_iso(start).c_str());
    cJSON_AddStringToObject(msg.get(), "end_time", to_utc_iso(now).c_str());
    cJSON_AddBoolToObject(msg.get(), "minimal_response", 1);
    cJSON_AddBoolToObject(msg.get(), "no_attributes", 1);
    cJSON_AddBoolToObject(msg.get(), "significant_changes_only", 1);

    cJSON* eids = cJSON_CreateArray();
    cJSON_AddItemToArray(eids, cJSON_CreateString(entity_id.c_str()));
    cJSON_AddItemToObject(msg.get(), "entity_ids", eids);

    if (send_json_obj(msg.get())) {
        history_req_id_ = id;
        return true;
    }
    return false;
}

bool HaWsProtocol::send_subscribe_state_changed() {
    if (state_.load() != HaConnState::Connected) return false;
    return send_simple_cmd("subscribe_events", "event_type", "state_changed") > 0;
}

bool HaWsProtocol::send_call_service(
    const std::string& domain,
    const std::string& service,
    const std::string& entity_id,
    const std::string& service_data_json
) {
    if (state_.load() != HaConnState::Connected) return false;

    JsonPtr msg(cJSON_CreateObject());
    cJSON_AddNumberToObject(msg.get(), "id", next_id_.fetch_add(1));
    cJSON_AddStringToObject(msg.get(), "type", "call_service");
    cJSON_AddStringToObject(msg.get(), "domain", domain.c_str());
    cJSON_AddStringToObject(msg.get(), "service", service.c_str());

    if (!entity_id.empty()) {
        cJSON* target = cJSON_CreateObject();
        cJSON_AddStringToObject(target, "entity_id", entity_id.c_str());
        cJSON_AddItemToObject(msg.get(), "target", target);
    }
    if (!service_data_json.empty()) {
        cJSON* sdata = cJSON_Parse(service_data_json.c_str());
        if (!sdata) return false;
        cJSON_AddItemToObject(msg.get(), "service_data", sdata);
    }
    return send_json_obj(msg.get());
}

void HaWsProtocol::handle_message(std::string&& json_str_in) {
    JsonPtr root(cJSON_Parse(json_str_in.c_str()));
    std::string().swap(json_str_in); // release raw payload before processing the tree
    if (!root) return;
    dispatch_root(root.get());
}

void HaWsProtocol::handle_message(const std::string& json_str_in) {
    JsonPtr root(cJSON_Parse(json_str_in.c_str()));
    if (!root) return;
    dispatch_root(root.get());
}

void HaWsProtocol::dispatch_root(::cJSON* raw_root) {
    const struct { ::cJSON* p; ::cJSON* get() const { return p; } } root{raw_root};

    const std::string t = json_str(root.get(), "type");
    if (t == "auth_required") {
        state_.store(HaConnState::Authenticating);
        if (on_conn_) on_conn_(HaConnState::Authenticating, i18n::kConnAuthenticating);
        JsonPtr auth(cJSON_CreateObject());
        cJSON_AddStringToObject(auth.get(), "type", "auth");
        cJSON_AddStringToObject(auth.get(), "access_token", token_.c_str());
        send_json_obj(auth.get());
    } else if (t == "auth_ok") {
        state_.store(HaConnState::Connected);
        if (on_conn_) on_conn_(HaConnState::Connected, i18n::kConnConnected);
    } else if (t == "auth_invalid") {
        state_.store(HaConnState::Error);
        if (on_conn_) on_conn_(HaConnState::Error, i18n::kConnInvalidToken);
    } else if (t == "result") {
        handle_result(root.get());
    } else if (t == "event" && on_state_) {
        cJSON* ev = cJSON_GetObjectItemCaseSensitive(root.get(), "event");
        cJSON* data = ev ? cJSON_GetObjectItemCaseSensitive(ev, "data") : nullptr;
        cJSON* ns = data ? cJSON_GetObjectItemCaseSensitive(data, "new_state") : nullptr;
        if (ns) {
            auto upd = parse_entity_obj(ns);
            if (!upd.entity_id.empty()) on_state_(upd);
        }
    }
}

void HaWsProtocol::handle_result(cJSON* root) {
    const cJSON* success_item = cJSON_GetObjectItemCaseSensitive(root, "success");
    if (cJSON_IsFalse(success_item)) return;

    const cJSON* id_item = cJSON_GetObjectItemCaseSensitive(root, "id");
    const int msg_id = cJSON_IsNumber(id_item) ? id_item->valueint : -1;
    cJSON* res = cJSON_GetObjectItemCaseSensitive(root, "result");

    if (msg_id == daily_forecast_req_id_ || msg_id == hourly_forecast_req_id_) {
        handle_forecast_result(res, msg_id == hourly_forecast_req_id_);
        return;
    }
    if (msg_id == energy_prefs_req_id_) {
        handle_energy_prefs_result(res);
        return;
    }
    if (msg_id == energy_hourly_req_id_ || msg_id == energy_daily_req_id_) {
        handle_energy_stats_result(res, msg_id == energy_hourly_req_id_);
        return;
    }
    if (msg_id == calendar_req_id_) {
        handle_calendar_result(res);
        return;
    }
    if (msg_id == history_req_id_) {
        handle_history_result(res);
        return;
    }
    if (!cJSON_IsArray(res)) return;

    if (msg_id == areas_req_id_ || msg_id == devices_req_id_ || msg_id == entities_req_id_) {
        handle_registry_result(msg_id, res);
    } else if (msg_id == get_states_req_id_ && on_state_) {
        states_received_ = true;
        pending_states_.clear();
        pending_states_idx_ = 0;
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, res) {
            const std::string eid = json_str(item, "entity_id");
            if (eid.empty() || !is_supported_domain(eid)) {
                continue;
            }
            auto upd = parse_entity_obj(item);
            if (!upd.entity_id.empty()) {
                pending_states_.push_back(std::move(upd));
            }
        }
        pump_pending_states(40);
    }
}

bool HaWsProtocol::pump_pending_states(int max_items) {
    if (pending_states_.empty() || !on_state_) {
        return false;
    }
    int count = 0;
    while (pending_states_idx_ < pending_states_.size() && count < max_items) {
        on_state_(pending_states_[pending_states_idx_++]);
        ++count;
    }
    if (pending_states_idx_ >= pending_states_.size()) {
        pending_states_.clear();
        pending_states_.shrink_to_fit();
        pending_states_idx_ = 0;
    }
    return count > 0;
}

IHaClient::HaLoadProgress HaWsProtocol::load_progress() const {
    const int reg_done = (areas_done_ ? 1 : 0) + (devices_done_ ? 1 : 0) + (entities_done_ ? 1 : 0);
    if (!pending_states_.empty()) {
        return IHaClient::HaLoadProgress{
            static_cast<int>(pending_states_idx_),
            static_cast<int>(pending_states_.size()),
            reg_done,
            true,
            true
        };
    }
    return IHaClient::HaLoadProgress{0, 0, reg_done, states_received_, false};
}

void HaWsProtocol::handle_forecast_result(cJSON* res, bool is_hourly) {
    if (!cJSON_IsObject(res) || !on_forecast_) return;
    cJSON* resp = cJSON_GetObjectItemCaseSensitive(res, "response");
    cJSON* wobj = resp ? cJSON_GetObjectItemCaseSensitive(resp, forecast_entity_id_.c_str()) : nullptr;
    cJSON* arr  = wobj ? cJSON_GetObjectItemCaseSensitive(wobj, "forecast") : nullptr;
    if (!cJSON_IsArray(arr)) return;

    std::vector<HaForecastEntry> entries;
    cJSON* item = nullptr;
    cJSON_ArrayForEach(item, arr) {
        HaForecastEntry e;
        e.datetime = json_str(item, "datetime");
        e.condition = json_str(item, "condition");
        if (auto v = app::util::json_opt_float(item, "temperature")) { e.has_temp = true; e.temp = *v; }
        if (auto v = app::util::json_opt_float(item, "templow")) { e.has_temp_low = true; e.temp_low = *v; }
        if (auto v = app::util::json_opt_float(item, "precipitation")) { e.has_precipitation = true; e.precipitation = *v; }
        if (auto v = app::util::json_opt_float(item, "precipitation_probability")) { e.has_precip_prob = true; e.precip_prob = static_cast<int>(*v); }
        if (auto v = app::util::json_opt_float(item, "wind_speed")) { e.has_wind_speed = true; e.wind_speed = *v; }
        if (auto v = app::util::json_opt_float(item, "wind_bearing")) { e.has_wind_bearing = true; e.wind_bearing = *v; }
        if (auto v = app::util::json_opt_float(item, "humidity")) { e.has_humidity = true; e.humidity = *v; }
        entries.push_back(std::move(e));
    }
    on_forecast_(forecast_entity_id_, is_hourly, entries);
}

void HaWsProtocol::handle_energy_prefs_result(cJSON* res) {
    if (!cJSON_IsObject(res) || !on_energy_prefs_) return;
    std::vector<HaEnergyMeterDef> meters;

    auto add_meter = [&](cJSON* obj, const char* id_key, bool is_water) {
        if (!obj) return;
        const std::string sid = json_str(obj, id_key);
        if (sid.empty()) return;
        for (const auto& m : meters) {
            if (m.stat_id == sid) return;
        }
        HaEnergyMeterDef m;
        m.stat_id = sid;
        m.cost_stat_id = json_str(obj, "stat_cost");
        m.price_entity = json_str(obj, "entity_energy_price");
        if (cJSON* np = cJSON_GetObjectItemCaseSensitive(obj, "number_energy_price"); cJSON_IsNumber(np)) {
            m.fixed_price = np->valuedouble;
        }
        m.is_water = is_water;
        meters.push_back(std::move(m));
    };

    if (cJSON* sources = cJSON_GetObjectItemCaseSensitive(res, "energy_sources"); cJSON_IsArray(sources)) {
        cJSON* src = nullptr;
        cJSON_ArrayForEach(src, sources) {
            const std::string stype = json_str(src, "type");
            if (stype == "grid") {
                if (cJSON* ff = cJSON_GetObjectItemCaseSensitive(src, "flow_from"); cJSON_IsArray(ff)) {
                    cJSON* f = nullptr;
                    cJSON_ArrayForEach(f, ff) add_meter(f, "stat_energy_from", false);
                }
                if (cJSON* ft = cJSON_GetObjectItemCaseSensitive(src, "flow_to"); cJSON_IsArray(ft)) {
                    cJSON* f = nullptr;
                    cJSON_ArrayForEach(f, ft) add_meter(f, "stat_energy_to", false);
                }
                add_meter(src, "stat_energy_from", false);
            } else if (stype == "solar") {
                add_meter(src, "stat_energy_from", false);
            } else if (stype == "water") {
                add_meter(src, "stat_energy_from", true);
            }
        }
    }
    if (cJSON* devs = cJSON_GetObjectItemCaseSensitive(res, "device_consumption"); cJSON_IsArray(devs)) {
        cJSON* d = nullptr;
        cJSON_ArrayForEach(d, devs) add_meter(d, "stat_consumption", false);
    }
    on_energy_prefs_(meters);
}

void HaWsProtocol::handle_energy_stats_result(cJSON* res, bool is_hourly) {
    if (!cJSON_IsObject(res)) return;

    cJSON* entry_arr = nullptr;
    cJSON_ArrayForEach(entry_arr, res) {
        if (!entry_arr->string || !cJSON_IsArray(entry_arr)) continue;
        auto it = energy_pending_.find(entry_arr->string);
        if (it == energy_pending_.end()) continue;
        HaEnergyDayStat& st = it->second;

        if (is_hourly) {
            int bucket_count = 0;
            float sum_h = 0.0f;
            cJSON* pt = nullptr;
            cJSON_ArrayForEach(pt, entry_arr) {
                cJSON* ch = cJSON_GetObjectItemCaseSensitive(pt, "change");
                if (!cJSON_IsNumber(ch)) continue;
                int hour = -1;
                cJSON* s_item = cJSON_GetObjectItemCaseSensitive(pt, "start");
                if (cJSON_IsNumber(s_item)) {
                    const auto ts = static_cast<std::time_t>(s_item->valuedouble / 1000.0);
                    hour = app::util::to_local_tm(ts).tm_hour;
                } else if (cJSON_IsString(s_item) && s_item->valuestring) {
                    hour = parse_iso_local_hour(s_item->valuestring);
                }
                if (hour >= 0 && hour < 24) {
                    const float val = static_cast<float>(ch->valuedouble);
                    const float pos = (val > 0.0f) ? val : 0.0f;
                    st.hourly[static_cast<std::size_t>(hour)] += pos;
                    sum_h += pos;
                    ++bucket_count;
                }
            }
            if (bucket_count >= 2) {
                st.has_hourly = true;
                st.has_data = true;
                st.daily_total = sum_h;
            }
        } else {
            float total = 0.0f;
            bool got = false;
            cJSON* pt = nullptr;
            cJSON_ArrayForEach(pt, entry_arr) {
                cJSON* v = cJSON_GetObjectItemCaseSensitive(pt, "change");
                if (!cJSON_IsNumber(v)) v = cJSON_GetObjectItemCaseSensitive(pt, "state");
                if (!cJSON_IsNumber(v)) v = cJSON_GetObjectItemCaseSensitive(pt, "sum");
                if (cJSON_IsNumber(v)) {
                    total += static_cast<float>(v->valuedouble);
                    got = true;
                }
            }
            if (got) {
                st.has_data = true;
                if (!st.has_hourly) st.daily_total = total;
            }
        }
    }

    if (is_hourly) energy_hourly_done_ = true;
    else energy_daily_done_ = true;

    if (energy_hourly_done_ && energy_daily_done_ && on_energy_stats_) {
        std::vector<HaEnergyDayStat> out;
        out.reserve(energy_stat_ids_.size());
        for (const auto& id : energy_stat_ids_) {
            auto it = energy_pending_.find(id);
            if (it != energy_pending_.end()) out.push_back(it->second);
        }
        on_energy_stats_(energy_day_offset_, out);
    }
}

void HaWsProtocol::handle_calendar_result(cJSON* res) {
    if (!cJSON_IsObject(res) || !on_calendar_events_) return;
    cJSON* resp = cJSON_GetObjectItemCaseSensitive(res, "response");
    if (!cJSON_IsObject(resp)) return;

    std::vector<HaCalendarEvent> events;
    cJSON* cal_obj = nullptr;
    cJSON_ArrayForEach(cal_obj, resp) {
        if (!cal_obj->string || !cJSON_IsObject(cal_obj)) continue;
        const std::string cal_id = cal_obj->string;
        cJSON* arr = cJSON_GetObjectItemCaseSensitive(cal_obj, "events");
        if (!cJSON_IsArray(arr)) continue;
        cJSON* ev = nullptr;
        cJSON_ArrayForEach(ev, arr) {
            HaCalendarEvent e;
            e.calendar_id = cal_id;
            e.summary = json_str(ev, "summary");
            e.start = json_str(ev, "start");
            e.end = json_str(ev, "end");
            e.location = json_str(ev, "location");
            e.all_day = (!e.start.empty() && e.start.find('T') == std::string::npos);
            if (!e.summary.empty()) events.push_back(std::move(e));
        }
    }
    on_calendar_events_(events);
}

void HaWsProtocol::handle_history_result(cJSON* res) {
    if (!on_history_) return;
    std::vector<HaHistoryPoint> pts;
    if (cJSON_IsObject(res)) {
        cJSON* arr = cJSON_GetObjectItemCaseSensitive(res, history_entity_id_.c_str());
        if (cJSON_IsArray(arr)) {
            cJSON* item = nullptr;
            cJSON_ArrayForEach(item, arr) {
                // minimal_response uses short keys "s" (state) and "lu" (last_updated epoch float).
                const std::string st = json_str(item, "s");
                float val = 0.0f;
                if (!app::util::parse_float_strict(st, val)) continue;
                const double lu = app::util::json_num(item, "lu", 0.0);
                pts.push_back(HaHistoryPoint{static_cast<int64_t>(lu), val});
            }
        }
    }
    on_history_(history_entity_id_, pts);
}

void HaWsProtocol::handle_registry_result(int msg_id, cJSON* res) {
    if (msg_id == areas_req_id_) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, res) {
            const auto aid = json_str(item, "area_id");
            const auto name = json_str(item, "name");
            if (!aid.empty()) areas_cache_.push_back(HaAreaInfo{aid, name.empty() ? aid : name});
        }
        areas_done_ = true;
        devices_req_id_ = send_simple_cmd("config/device_registry/list");
    } else if (msg_id == devices_req_id_) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, res) {
            const auto did = json_str(item, "id");
            const auto aid = json_str(item, "area_id");
            if (!did.empty() && !aid.empty()) device_to_area_[did] = aid;
        }
        devices_done_ = true;
        entities_req_id_ = send_simple_cmd("config/entity_registry/list");
    } else if (msg_id == entities_req_id_) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, res) {
            const auto eid = json_str(item, "entity_id");
            if (eid.empty() || !is_supported_domain(eid)) continue;
            const auto aid = json_str(item, "area_id");
            const auto did = json_str(item, "device_id");
            const auto hidden_by = json_str(item, "hidden_by");
            const auto disabled_by = json_str(item, "disabled_by");
            if (!aid.empty()) entity_direct_area_[eid] = aid;
            if (!did.empty()) entity_to_device_[eid] = did;
            // Entities hidden or disabled in HA (e.g. original switch behind Switch-as-X light/cover)
            // still appear in get_states and would otherwise create duplicate devices.
            if (!hidden_by.empty() || !disabled_by.empty()) {
                entity_ha_hidden_.insert(eid);
            }
        }
        entities_done_ = true;
    }
    try_emit_registry();
}

void HaWsProtocol::try_emit_registry() {
    if (!(areas_done_ && devices_done_ && entities_done_) || !on_registry_) return;

    std::unordered_map<std::string, std::string> resolved;
    for (const auto& [eid, aid] : entity_direct_area_) {
        if (!aid.empty()) resolved[eid] = aid;
    }
    for (const auto& [eid, did] : entity_to_device_) {
        if (resolved.find(eid) != resolved.end()) continue;
        auto it = device_to_area_.find(did);
        if (it != device_to_area_.end() && !it->second.empty()) {
            resolved[eid] = it->second;
        }
    }
    on_registry_(areas_cache_, resolved, entity_ha_hidden_);
}

} // namespace ha
