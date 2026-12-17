#include "ha_ws_protocol.hpp"

#include "ha_entity_parser.hpp"
#include "i18n.hpp"
#include "json_helpers.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string_view>

namespace ha {
namespace {

using app::util::JsonPtr;
using app::util::json_str;

HaEntityUpdate parse_entity_obj(const cJSON* obj) {
    HaEntityUpdate upd;
    upd.entity_id = json_str(obj, "entity_id");
    upd.state = json_str(obj, "state");
    if (const cJSON* att = cJSON_GetObjectItemCaseSensitive(obj, "attributes")) {
        if (upd.entity_id.compare(0, 8, "weather.") == 0) {
            upd.attributes_json = app::util::json_dump(att);
        } else {
            cJSON* slim = cJSON_CreateObject();
            for (cJSON* child = att->child; child != nullptr; child = child->next) {
                if (child->string && app::parser::is_kept_attribute_key(child->string)) {
                    cJSON_AddItemReferenceToObject(slim, child->string, child);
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

std::time_t utc_to_epoch(const std::tm& utc) {
#ifdef _WIN32
    return _mkgmtime(const_cast<std::tm*>(&utc));
#else
    return timegm(const_cast<std::tm*>(&utc));
#endif
}

/**
 * @brief Parse an ISO-8601 timestamp into a local `std::tm`.
 *
 * Handles 'Z', explicit numeric offsets (+HH:MM / -HH:MM), and naive
 * timestamps (assumed local time).
 */
bool parse_iso_local_tm(const std::string& iso, std::tm& out) {
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) < 4) {
        return false;
    }
    if (h < 0 || h > 23) return false;

    int offset_min = 0;
    bool has_zone = false;
    if (!iso.empty() && iso.back() == 'Z') {
        has_zone = true;
    } else {
        const std::size_t t_pos = iso.find('T');
        const std::size_t tz_pos = (t_pos == std::string::npos) ? std::string::npos
                                                                 : iso.find_first_of("+-", t_pos);
        if (tz_pos != std::string::npos && tz_pos + 1 < iso.size()) {
            int oh = 0, om = 0;
            const char sign = iso[tz_pos];
            const int parsed = std::sscanf(iso.c_str() + tz_pos + 1, "%d:%d", &oh, &om);
            if (parsed >= 1 && oh >= 0 && oh <= 14 && om >= 0 && om < 60) {
                offset_min = (oh * 60 + om) * (sign == '-' ? -1 : 1);
                has_zone = true;
            }
        }
    }

    if (has_zone) {
        std::tm utc{};
        utc.tm_year = y - 1900;
        utc.tm_mon = mo - 1;
        utc.tm_mday = d;
        utc.tm_hour = h;
        utc.tm_min = mi;
        utc.tm_sec = s;
        const std::time_t t = utc_to_epoch(utc);
        if (t != static_cast<std::time_t>(-1)) {
            const std::time_t shifted = t - static_cast<std::time_t>(offset_min) * 60;
            out = app::util::to_local_tm(shifted);
            return true;
        }
    }

    std::tm local{};
    local.tm_year = y - 1900;
    local.tm_mon = mo - 1;
    local.tm_mday = d;
    local.tm_hour = h;
    local.tm_min = mi;
    local.tm_sec = s;
    local.tm_isdst = -1;
    std::mktime(&local);
    out = local;
    return true;
}

} // namespace

HaWsProtocol::HaWsProtocol(SendFn send_fn) : send_fn_(std::move(send_fn)) {}

void HaWsProtocol::set_callbacks(IHaClient::Callbacks callbacks) {
    callbacks_ = std::move(callbacks);
}

void HaWsProtocol::reset(const std::string& token) {
    token_ = token;
    pending_.clear();
    energy_day_offset_ = 0;
    energy_req_gen_ = 0;
    energy_stat_ids_.clear();
    energy_pending_.clear();
    energy_hourly_done_ = energy_daily_done_ = false;
    areas_done_ = devices_done_ = entities_done_ = false;
    areas_cache_.clear();
    device_to_area_.clear();
    entity_direct_area_.clear();
    entity_to_device_.clear();
    entity_ha_hidden_.clear();
    pending_states_.clear();
    pending_states_idx_ = 0;
    states_received_ = false;
}

bool HaWsProtocol::send_json_obj(cJSON* obj) {
    if (!send_fn_ || !obj) return false;
    return send_fn_(app::util::json_dump(obj));
}

void HaWsProtocol::track(int msg_id, ReqKind kind, const std::string& context, uint32_t gen) {
    if (msg_id > 0) {
        pending_[msg_id] = PendingRequest{kind, context, gen};
    }
}

int HaWsProtocol::send_simple_cmd(const char* type, ReqKind kind, const char* extra_key, const char* extra_val) {
    const int id = next_id_.fetch_add(1);
    JsonPtr msg(cJSON_CreateObject());
    cJSON_AddNumberToObject(msg.get(), "id", id);
    cJSON_AddStringToObject(msg.get(), "type", type);
    if (extra_key && extra_val) {
        cJSON_AddStringToObject(msg.get(), extra_key, extra_val);
    }
    if (!send_json_obj(msg.get())) return -1;
    track(id, kind);
    return id;
}

bool HaWsProtocol::send_get_states() {
    if (state_.load() != HaConnState::Connected) return false;
    return send_simple_cmd("get_states", ReqKind::GetStates) > 0;
}

bool HaWsProtocol::send_fetch_registries() {
    if (state_.load() != HaConnState::Connected) return false;
    areas_done_ = devices_done_ = entities_done_ = false;
    areas_cache_.clear();
    device_to_area_.clear();
    entity_direct_area_.clear();
    entity_to_device_.clear();
    entity_ha_hidden_.clear();

    // Chain registries sequentially (areas -> devices -> entities) to avoid
    // saturating embedded TCP/SDIO buffers with 3 large concurrent responses.
    return send_simple_cmd("config/area_registry/list", ReqKind::Areas) > 0;
}

bool HaWsProtocol::send_fetch_weather_forecast(const std::string& entity_id) {
    if (state_.load() != HaConnState::Connected || entity_id.empty()) return false;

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

        if (!send_json_obj(msg.get())) return -1;
        track(id, std::string(kind) == "hourly" ? ReqKind::ForecastHourly : ReqKind::ForecastDaily, entity_id);
        return id;
    };

    const int daily_id = send_req("daily");
    const int hourly_id = send_req("hourly");
    return daily_id > 0 && hourly_id > 0;
}

bool HaWsProtocol::send_fetch_energy_prefs() {
    if (state_.load() != HaConnState::Connected) return false;
    return send_simple_cmd("energy/get_prefs", ReqKind::EnergyPrefs) > 0;
}

bool HaWsProtocol::send_fetch_energy_day_stats(
    int day_offset,
    const std::vector<std::string>& stat_ids,
    EnergyPeriod period
) {
    if (state_.load() != HaConnState::Connected || stat_ids.empty()) return false;

    energy_period_ = period;
    energy_day_offset_ = day_offset;
    const uint32_t gen = ++energy_req_gen_;
    energy_stat_ids_ = stat_ids;
    energy_pending_.clear();
    for (const auto& id : stat_ids) {
        energy_pending_[id] = HaEnergyDayStat{id, {}, 0, false, 0.0f, false};
    }
    energy_hourly_done_ = false;
    energy_daily_done_ = false;

    std::tm tm_start = app::util::local_time_now();
    tm_start.tm_hour = 0;
    tm_start.tm_min = 0;
    tm_start.tm_sec = 0;
    tm_start.tm_isdst = -1;

    std::tm tm_next{};
    if (period == EnergyPeriod::Day) {
        tm_start.tm_mday += day_offset;
        std::mktime(&tm_start);
        tm_next = tm_start;
        tm_next.tm_mday += 1;
        tm_next.tm_isdst = -1;
        energy_expected_buckets_ = 24;
    } else if (period == EnergyPeriod::Week) {
        const int days_since_mon = (tm_start.tm_wday + 6) % 7;
        tm_start.tm_mday -= days_since_mon;
        tm_start.tm_mday += day_offset * 7;
        std::mktime(&tm_start);
        tm_next = tm_start;
        tm_next.tm_mday += 7;
        tm_next.tm_isdst = -1;
        energy_expected_buckets_ = 7;
    } else {
        tm_start.tm_mday = 1;
        tm_start.tm_mon += day_offset;
        std::mktime(&tm_start);
        tm_next = tm_start;
        tm_next.tm_mon += 1;
        tm_next.tm_isdst = -1;
        const std::time_t s_ep = std::mktime(&tm_start);
        const std::time_t e_ep = std::mktime(&tm_next);
        const int days_in_month = static_cast<int>((e_ep - s_ep + 43200) / 86400);
        energy_expected_buckets_ = std::clamp(days_in_month, 28, 31);
    }

    const std::time_t t_start = std::mktime(&tm_start);
    const std::time_t t_end = std::mktime(&tm_next) - 1;

    const std::string iso_start = to_utc_iso(t_start);
    const std::string iso_end = to_utc_iso(t_end);

    auto send_stats_req = [&](const char* period_str, ReqKind kind) -> int {
        const int sid = next_id_.fetch_add(1);
        JsonPtr sreq(cJSON_CreateObject());
        cJSON_AddNumberToObject(sreq.get(), "id", sid);
        cJSON_AddStringToObject(sreq.get(), "type", "recorder/statistics_during_period");
        cJSON_AddStringToObject(sreq.get(), "start_time", iso_start.c_str());
        cJSON_AddStringToObject(sreq.get(), "end_time", iso_end.c_str());
        cJSON_AddStringToObject(sreq.get(), "period", period_str);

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

        if (!send_json_obj(sreq.get())) return -1;
        track(sid, kind, {}, gen);
        return sid;
    };

    if (period == EnergyPeriod::Day) {
        const int hourly_id = send_stats_req("hour", ReqKind::EnergyHourly);
        const int daily_id = send_stats_req("day", ReqKind::EnergyDaily);
        return hourly_id > 0 && daily_id > 0;
    }

    energy_daily_done_ = true;
    const int bucket_id = send_stats_req("day", ReqKind::EnergyHourly);
    return bucket_id > 0;
}

bool HaWsProtocol::send_fetch_entity_history(const std::string& entity_id) {
    if (state_.load() != HaConnState::Connected || entity_id.empty()) return false;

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

    if (!send_json_obj(msg.get())) return false;
    track(id, ReqKind::History, entity_id);
    return true;
}

bool HaWsProtocol::send_subscribe_state_changed() {
    if (state_.load() != HaConnState::Connected) return false;
    return send_simple_cmd("subscribe_events", ReqKind::Subscribe, "event_type", "state_changed") > 0;
}

bool HaWsProtocol::send_call_service(
    const std::string& domain,
    const std::string& service,
    const std::string& entity_id,
    const std::string& service_data_json
) {
    if (state_.load() != HaConnState::Connected) return false;

    const int id = next_id_.fetch_add(1);
    JsonPtr msg(cJSON_CreateObject());
    cJSON_AddNumberToObject(msg.get(), "id", id);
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
    if (!send_json_obj(msg.get())) return false;
    track(id, ReqKind::ServiceCall, entity_id);
    return true;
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
        if (callbacks_.on_conn) callbacks_.on_conn(HaConnState::Authenticating, i18n::kConnAuthenticating);
        JsonPtr auth(cJSON_CreateObject());
        cJSON_AddStringToObject(auth.get(), "type", "auth");
        cJSON_AddStringToObject(auth.get(), "access_token", token_.c_str());
        send_json_obj(auth.get());
    } else if (t == "auth_ok") {
        state_.store(HaConnState::Connected);
        if (callbacks_.on_conn) callbacks_.on_conn(HaConnState::Connected, i18n::kConnConnected);
    } else if (t == "auth_invalid") {
        state_.store(HaConnState::Error);
        if (callbacks_.on_conn) callbacks_.on_conn(HaConnState::Error, i18n::kConnInvalidToken);
    } else if (t == "result") {
        handle_result(root.get());
    } else if (t == "event" && callbacks_.on_state) {
        cJSON* ev = cJSON_GetObjectItemCaseSensitive(root.get(), "event");
        cJSON* data = ev ? cJSON_GetObjectItemCaseSensitive(ev, "data") : nullptr;
        cJSON* ns = data ? cJSON_GetObjectItemCaseSensitive(data, "new_state") : nullptr;
        if (ns) {
            auto upd = parse_entity_obj(ns);
            if (!upd.entity_id.empty() && app::parser::is_supported_domain(upd.entity_id)) {
                callbacks_.on_state(upd);
            }
        }
    }
}

void HaWsProtocol::handle_result(cJSON* root) {
    const cJSON* id_item = cJSON_GetObjectItemCaseSensitive(root, "id");
    const int msg_id = cJSON_IsNumber(id_item) ? id_item->valueint : -1;
    const cJSON* success_item = cJSON_GetObjectItemCaseSensitive(root, "success");
    if (cJSON_IsFalse(success_item)) {
        std::string detail;
        if (const cJSON* err = cJSON_GetObjectItemCaseSensitive(root, "error")) {
            if (cJSON_IsString(err) && err->valuestring) {
                detail = err->valuestring;
            } else if (cJSON_IsObject(err)) {
                const std::string msg = json_str(err, "message");
                const std::string code = json_str(err, "code");
                if (!code.empty() && !msg.empty()) detail = code + ": " + msg;
                else if (!msg.empty()) detail = msg;
                else detail = code;
            }
        }
        handle_failed_result(msg_id, detail.empty() ? std::string("request failed") : detail);
        return;
    }

    auto it = pending_.find(msg_id);
    if (it == pending_.end()) return;
    const PendingRequest req = it->second;
    pending_.erase(it);
    cJSON* res = cJSON_GetObjectItemCaseSensitive(root, "result");

    switch (req.kind) {
        case ReqKind::ForecastDaily:
        case ReqKind::ForecastHourly:
            handle_forecast_result(res, req.kind == ReqKind::ForecastHourly, req.context);
            return;
        case ReqKind::EnergyPrefs:
            handle_energy_prefs_result(res);
            return;
        case ReqKind::EnergyHourly:
        case ReqKind::EnergyDaily:
            if (req.gen != energy_req_gen_) return;
            handle_energy_stats_result(res, req.kind == ReqKind::EnergyHourly);
            return;
        case ReqKind::History:
            handle_history_result(res, req.context);
            return;
        case ReqKind::Subscribe:
            return;
        case ReqKind::ServiceCall:
            if (callbacks_.on_service_result) callbacks_.on_service_result(msg_id, req.context, true, {});
            return;
        case ReqKind::Areas:
        case ReqKind::Devices:
        case ReqKind::Entities:
            if (cJSON_IsArray(res)) handle_registry_result(req.kind, res);
            else handle_failed_request(msg_id, req, "registry result is not an array");
            return;
        case ReqKind::GetStates:
            if (!cJSON_IsArray(res) || !callbacks_.on_state) {
                states_received_ = true;
                return;
            }
            states_received_ = true;
            {
                const int arr_size = cJSON_GetArraySize(res);
                pending_states_.clear();
                if (arr_size > 0) pending_states_.reserve(static_cast<std::size_t>(arr_size));
                pending_states_idx_ = 0;
                cJSON* item = nullptr;
                cJSON_ArrayForEach(item, res) {
                    const std::string eid = json_str(item, "entity_id");
                    if (eid.empty() || !app::parser::is_supported_domain(eid)) {
                        continue;
                    }
                    auto upd = parse_entity_obj(item);
                    if (!upd.entity_id.empty()) {
                        pending_states_.push_back(std::move(upd));
                    }
                }
            }
            pump_pending_states(40);
            return;
    }
}

void HaWsProtocol::handle_failed_result(int msg_id, const std::string& detail) {
    auto it = pending_.find(msg_id);
    if (it == pending_.end()) {
        if (callbacks_.on_error) callbacks_.on_error(msg_id, detail);
        return;
    }
    const PendingRequest req = it->second;
    pending_.erase(it);
    handle_failed_request(msg_id, req, detail);
}

void HaWsProtocol::handle_failed_request(int msg_id, const PendingRequest& req, const std::string& detail) {
    if (callbacks_.on_error) callbacks_.on_error(msg_id, detail);

    switch (req.kind) {
        case ReqKind::GetStates:
            states_received_ = true;
            break;
        case ReqKind::Areas:
            areas_done_ = true;
            {
                const int id = send_simple_cmd("config/device_registry/list", ReqKind::Devices);
                if (id <= 0) {
                    devices_done_ = entities_done_ = true;
                    try_emit_registry();
                }
            }
            break;
        case ReqKind::Devices:
            devices_done_ = true;
            {
                const int id = send_simple_cmd("config/entity_registry/list", ReqKind::Entities);
                if (id <= 0) {
                    entities_done_ = true;
                    try_emit_registry();
                }
            }
            break;
        case ReqKind::Entities:
            entities_done_ = true;
            try_emit_registry();
            break;
        case ReqKind::EnergyHourly:
            if (req.gen != energy_req_gen_) break;
            energy_hourly_done_ = true;
            emit_energy_stats_if_done();
            break;
        case ReqKind::EnergyDaily:
            if (req.gen != energy_req_gen_) break;
            energy_daily_done_ = true;
            emit_energy_stats_if_done();
            break;
        case ReqKind::History:
            if (callbacks_.on_history) callbacks_.on_history(req.context, {});
            break;
        case ReqKind::ServiceCall:
            if (callbacks_.on_service_result) callbacks_.on_service_result(msg_id, req.context, false, detail);
            break;
        case ReqKind::ForecastDaily:
        case ReqKind::ForecastHourly:
        case ReqKind::EnergyPrefs:
        case ReqKind::Subscribe:
            break;
    }
}

bool HaWsProtocol::pump_pending_states(int max_items) {
    if (pending_states_.empty() || !callbacks_.on_state) {
        return false;
    }
    // Time budget: never monopolize the UI thread while replaying the initial snapshot.
    const auto start = std::chrono::steady_clock::now();
    int count = 0;
    while (pending_states_idx_ < pending_states_.size() && count < max_items) {
        HaEntityUpdate upd = std::move(pending_states_[pending_states_idx_++]);
        callbacks_.on_state(upd);
        ++count;
        if ((count & 3) == 0 &&
            std::chrono::steady_clock::now() - start > std::chrono::milliseconds(6)) {
            break;
        }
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

void HaWsProtocol::handle_forecast_result(cJSON* res, bool is_hourly, const std::string& entity_id) {
    if (!cJSON_IsObject(res) || !callbacks_.on_forecast) return;
    cJSON* resp = cJSON_GetObjectItemCaseSensitive(res, "response");
    cJSON* wobj = resp ? cJSON_GetObjectItemCaseSensitive(resp, entity_id.c_str()) : nullptr;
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
    callbacks_.on_forecast(entity_id, is_hourly, entries);
}

void HaWsProtocol::handle_energy_prefs_result(cJSON* res) {
    if (!cJSON_IsObject(res) || !callbacks_.on_energy_prefs) return;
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
    callbacks_.on_energy_prefs(meters);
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
                std::tm pt_tm{};
                bool has_tm = false;
                cJSON* s_item = cJSON_GetObjectItemCaseSensitive(pt, "start");
                if (cJSON_IsNumber(s_item)) {
                    const auto ts = static_cast<std::time_t>(s_item->valuedouble / 1000.0);
                    pt_tm = app::util::to_local_tm(ts);
                    has_tm = true;
                } else if (cJSON_IsString(s_item) && s_item->valuestring) {
                    has_tm = parse_iso_local_tm(s_item->valuestring, pt_tm);
                }
                int idx = -1;
                if (has_tm) {
                    if (energy_period_ == EnergyPeriod::Day) idx = pt_tm.tm_hour;
                    else if (energy_period_ == EnergyPeriod::Week) idx = (pt_tm.tm_wday + 6) % 7;
                    else idx = pt_tm.tm_mday - 1;
                }
                if (idx >= 0 && idx < energy_expected_buckets_) {
                    const float val = static_cast<float>(ch->valuedouble);
                    const float pos = (val > 0.0f) ? val : 0.0f;
                    st.buckets[static_cast<std::size_t>(idx)] += pos;
                    sum_h += pos;
                    ++bucket_count;
                }
            }
            if (bucket_count >= 1) {
                st.bucket_count = energy_expected_buckets_;
                st.has_buckets = true;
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
                if (!st.has_buckets) st.daily_total = total;
            }
        }
    }

    if (is_hourly) energy_hourly_done_ = true;
    else energy_daily_done_ = true;
    emit_energy_stats_if_done();
}

void HaWsProtocol::emit_energy_stats_if_done() {
    if (!(energy_hourly_done_ && energy_daily_done_)) return;
    if (callbacks_.on_energy_stats) {
        std::vector<HaEnergyDayStat> out;
        out.reserve(energy_stat_ids_.size());
        for (const auto& id : energy_stat_ids_) {
            auto it = energy_pending_.find(id);
            if (it != energy_pending_.end()) out.push_back(it->second);
        }
        callbacks_.on_energy_stats(energy_period_, energy_day_offset_, out);
    }
    energy_pending_.clear();
    energy_stat_ids_.clear();
    energy_stat_ids_.shrink_to_fit();
}

void HaWsProtocol::handle_history_result(cJSON* res, const std::string& entity_id) {
    if (!callbacks_.on_history) return;
    std::vector<HaHistoryPoint> pts;
    if (cJSON_IsObject(res)) {
        cJSON* arr = cJSON_GetObjectItemCaseSensitive(res, entity_id.c_str());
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
    callbacks_.on_history(entity_id, pts);
}

void HaWsProtocol::handle_registry_result(ReqKind kind, cJSON* res) {
    if (kind == ReqKind::Areas) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, res) {
            const auto aid = json_str(item, "area_id");
            const auto name = json_str(item, "name");
            if (!aid.empty()) areas_cache_.push_back(HaAreaInfo{aid, name.empty() ? aid : name});
        }
        areas_done_ = true;
        const int id = send_simple_cmd("config/device_registry/list", ReqKind::Devices);
        if (id <= 0) {
            devices_done_ = entities_done_ = true;
        }
    } else if (kind == ReqKind::Devices) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, res) {
            const auto did = json_str(item, "id");
            const auto aid = json_str(item, "area_id");
            if (!did.empty() && !aid.empty()) device_to_area_[did] = aid;
        }
        devices_done_ = true;
        const int id = send_simple_cmd("config/entity_registry/list", ReqKind::Entities);
        if (id <= 0) {
            entities_done_ = true;
        }
    } else if (kind == ReqKind::Entities) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, res) {
            const auto eid = json_str(item, "entity_id");
            if (eid.empty() || !app::parser::is_supported_domain(eid)) continue;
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
    if (!(areas_done_ && devices_done_ && entities_done_) || !callbacks_.on_registry) return;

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
    callbacks_.on_registry(areas_cache_, resolved, entity_ha_hidden_);
    areas_cache_.clear();
    areas_cache_.shrink_to_fit();
    std::unordered_map<std::string, std::string>().swap(device_to_area_);
    std::unordered_map<std::string, std::string>().swap(entity_direct_area_);
    std::unordered_map<std::string, std::string>().swap(entity_to_device_);
    std::unordered_set<std::string>().swap(entity_ha_hidden_);
}

} // namespace ha
