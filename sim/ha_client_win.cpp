#include "ha_client_win.hpp"

#include <ixwebsocket/IXNetSystem.h>
#if __has_include(<cjson/cJSON.h>)
#include <cjson/cJSON.h>
#else
#include "cJSON.h"
#endif

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <memory>

namespace sim {
namespace {

struct CJsonDeleter {
    void operator()(cJSON* ptr) const { cJSON_Delete(ptr); }
};
using JsonPtr = std::unique_ptr<cJSON, CJsonDeleter>;

std::string cjson_str(cJSON* obj, const char* key) {
    cJSON* item = cJSON_GetObjectItemCaseSensitive(obj, key);
    return (cJSON_IsString(item) && item->valuestring) ? std::string(item->valuestring) : std::string{};
}

ha::HaEntityUpdate parse_entity_obj(cJSON* obj) {
    ha::HaEntityUpdate upd;
    upd.entity_id = cjson_str(obj, "entity_id");
    upd.state = cjson_str(obj, "state");
    if (cJSON* att = cJSON_GetObjectItemCaseSensitive(obj, "attributes")) {
        if (char* raw = cJSON_PrintUnformatted(att)) {
            upd.attributes_json = raw;
            cJSON_free(raw);
        }
    }
    return upd;
}

} // namespace

WinHaClient::WinHaClient() { ix::initNetSystem(); }

WinHaClient::~WinHaClient() {
    disconnect();
    ix::uninitNetSystem();
}

void WinHaClient::set_callbacks(
    StateCallback on_state,
    ConnCallback on_conn,
    RegistryCallback on_registry,
    ForecastCallback on_forecast,
    EnergyPrefsCallback on_energy_prefs,
    EnergyDayStatsCallback on_energy_stats
) {
    on_state_ = std::move(on_state);
    on_conn_ = std::move(on_conn);
    on_registry_ = std::move(on_registry);
    on_forecast_ = std::move(on_forecast);
    on_energy_prefs_ = std::move(on_energy_prefs);
    on_energy_stats_ = std::move(on_energy_stats);
}

bool WinHaClient::connect(const std::string& ws_url, const std::string& token) {
    if (ws_url.empty() || token.empty()) return false;
    url_ = ws_url;
    token_ = token;

    ws_.stop();
    ws_.setUrl(url_);
    if (url_.rfind("wss://", 0) == 0) {
        ix::SocketTLSOptions tls_opts;
        const char* insecure = std::getenv("HA_TLS_INSECURE");
        tls_opts.caFile = (insecure && std::string(insecure) == "1") ? "NONE" : "SYSTEM";
        ws_.setTLSOptions(tls_opts);
    }
    ws_.setHandshakeTimeout(15);
    ws_.setPingInterval(30);
    ws_.enableAutomaticReconnection();
    ws_.setMinWaitBetweenReconnectionRetries(1000);
    ws_.setMaxWaitBetweenReconnectionRetries(10000);
    ws_.setOnMessageCallback([this](const ix::WebSocketMessagePtr& msg) {
        switch (msg->type) {
            case ix::WebSocketMessageType::Open:
                enqueue_conn(ha::HaConnState::Connecting, "WebSocket ouvert");
                break;
            case ix::WebSocketMessageType::Close:
                enqueue_conn(ha::HaConnState::Disconnected, "Deconnecte");
                break;
            case ix::WebSocketMessageType::Error:
                enqueue_conn(ha::HaConnState::Error, msg->errorInfo.reason);
                break;
            case ix::WebSocketMessageType::Message:
                enqueue_msg(msg->str);
                break;
            default:
                break;
        }
    });

    enqueue_conn(ha::HaConnState::Connecting, "Connexion...");
    ws_.start();
    return true;
}

void WinHaClient::disconnect() {
    ws_.stop();
    state_.store(ha::HaConnState::Disconnected);
}

bool WinHaClient::reconnect() {
    if (url_.empty() || token_.empty()) return false;
    return connect(url_, token_);
}

void WinHaClient::poll() {
    std::queue<QueuedEvent> local;
    {
        std::lock_guard<std::mutex> lk(queue_mtx_);
        std::swap(local, queue_);
    }

    while (!local.empty()) {
        const QueuedEvent& ev = local.front();
        if (ev.kind == QueuedEvent::Kind::Conn) {
            if (on_conn_) on_conn_(ev.conn_state, ev.detail);
        } else {
            handle_json(ev.payload);
        }
        local.pop();
    }
}

int WinHaClient::send_simple_cmd(const char* type, const char* extra_key, const char* extra_val) {
    const int id = next_id_.fetch_add(1);
    JsonPtr msg(cJSON_CreateObject());
    cJSON_AddNumberToObject(msg.get(), "id", id);
    cJSON_AddStringToObject(msg.get(), "type", type);
    if (extra_key && extra_val) {
        cJSON_AddStringToObject(msg.get(), extra_key, extra_val);
    }
    send_json_obj(msg.get());
    return id;
}

bool WinHaClient::get_states() {
    if (state_.load() != ha::HaConnState::Connected) return false;
    send_simple_cmd("get_states");
    return true;
}

bool WinHaClient::fetch_registries() {
    if (state_.load() != ha::HaConnState::Connected) return false;
    areas_done_ = devices_done_ = entities_done_ = false;
    areas_cache_.clear();
    device_to_area_.clear();
    entity_direct_area_.clear();
    entity_to_device_.clear();

    areas_req_id_    = send_simple_cmd("config/area_registry/list");
    devices_req_id_  = send_simple_cmd("config/device_registry/list");
    entities_req_id_ = send_simple_cmd("config/entity_registry/list");
    return true;
}

bool WinHaClient::fetch_weather_forecast(const std::string& entity_id) {
    if (state_.load() != ha::HaConnState::Connected || entity_id.empty()) return false;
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

        send_json_obj(msg.get());
        return id;
    };

    daily_forecast_req_id_ = send_req("daily");
    hourly_forecast_req_id_ = send_req("hourly");
    return true;
}

bool WinHaClient::fetch_energy_prefs() {
    if (state_.load() != ha::HaConnState::Connected) return false;
    energy_prefs_req_id_ = send_simple_cmd("energy/get_prefs");
    return true;
}

bool WinHaClient::fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) {
    if (state_.load() != ha::HaConnState::Connected || stat_ids.empty()) return false;

    energy_day_offset_ = day_offset;
    energy_stat_ids_ = stat_ids;
    energy_pending_.clear();
    for (const auto& id : stat_ids) {
        energy_pending_[id] = ha::HaEnergyDayStat{id, {}, false, 0.0f, false};
    }
    energy_hourly_done_ = false;
    energy_daily_done_ = false;

    std::time_t now = std::time(nullptr);
    std::tm tm_loc{};
#ifdef _WIN32
    localtime_s(&tm_loc, &now);
#else
    localtime_r(&now, &tm_loc);
#endif
    tm_loc.tm_hour = 0;
    tm_loc.tm_min = 0;
    tm_loc.tm_sec = 0;
    tm_loc.tm_mday += day_offset;
    std::time_t t_start = std::mktime(&tm_loc);
    std::time_t t_end = t_start + 24 * 3600 - 1;

    auto to_utc_iso = [](std::time_t ts) {
        std::tm u{};
#ifdef _WIN32
        gmtime_s(&u, &ts);
#else
        gmtime_r(&ts, &u);
#endif
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &u);
        return std::string(buf);
    };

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

        send_json_obj(sreq.get());
        return sid;
    };

    energy_hourly_req_id_ = send_stats_req("hour");
    energy_daily_req_id_ = send_stats_req("day");
    return true;
}

bool WinHaClient::subscribe_state_changed() {
    if (state_.load() != ha::HaConnState::Connected) return false;
    send_simple_cmd("subscribe_events", "event_type", "state_changed");
    return true;
}

bool WinHaClient::call_service(
    const std::string& domain,
    const std::string& service,
    const std::string& entity_id,
    const std::string& service_data_json
) {
    if (state_.load() != ha::HaConnState::Connected) return false;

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
        if (cJSON* sdata = cJSON_Parse(service_data_json.c_str())) {
            cJSON_AddItemToObject(msg.get(), "service_data", sdata);
        }
    }

    send_json_obj(msg.get());
    return true;
}

void WinHaClient::enqueue_conn(ha::HaConnState st, const std::string& detail) {
    state_.store(st);
    std::lock_guard<std::mutex> lk(queue_mtx_);
    queue_.push(QueuedEvent{QueuedEvent::Kind::Conn, st, detail, {}});
}

void WinHaClient::enqueue_msg(const std::string& payload) {
    std::lock_guard<std::mutex> lk(queue_mtx_);
    queue_.push(QueuedEvent{QueuedEvent::Kind::Message, ha::HaConnState::Connected, {}, payload});
}

void WinHaClient::send_json_obj(cJSON* obj) {
    if (char* out = cJSON_PrintUnformatted(obj)) {
        ws_.send(out);
        cJSON_free(out);
    }
}

void WinHaClient::try_emit_registry() {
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
    on_registry_(areas_cache_, resolved);
}

void WinHaClient::handle_json(const std::string& json_str) {
    JsonPtr root(cJSON_Parse(json_str.c_str()));
    if (!root) return;

    const std::string t = cjson_str(root.get(), "type");
    if (t == "auth_required") {
        state_.store(ha::HaConnState::Authenticating);
        if (on_conn_) on_conn_(ha::HaConnState::Authenticating, "Authentification...");
        JsonPtr auth(cJSON_CreateObject());
        cJSON_AddStringToObject(auth.get(), "type", "auth");
        cJSON_AddStringToObject(auth.get(), "access_token", token_.c_str());
        send_json_obj(auth.get());
    } else if (t == "auth_ok") {
        state_.store(ha::HaConnState::Connected);
        if (on_conn_) on_conn_(ha::HaConnState::Connected, "Connecte");
    } else if (t == "auth_invalid") {
        state_.store(ha::HaConnState::Error);
        if (on_conn_) on_conn_(ha::HaConnState::Error, "Token invalide");
    } else if (t == "result") {
        cJSON* id_item = cJSON_GetObjectItemCaseSensitive(root.get(), "id");
        const int msg_id = cJSON_IsNumber(id_item) ? id_item->valueint : -1;
        cJSON* res = cJSON_GetObjectItemCaseSensitive(root.get(), "result");
        const bool is_daily = (msg_id == daily_forecast_req_id_);
        const bool is_hourly = (msg_id == hourly_forecast_req_id_);
        if ((is_daily || is_hourly) && cJSON_IsObject(res) && on_forecast_) {
            cJSON* resp = cJSON_GetObjectItemCaseSensitive(res, "response");
            cJSON* wobj = resp ? cJSON_GetObjectItemCaseSensitive(resp, forecast_entity_id_.c_str()) : nullptr;
            cJSON* arr  = wobj ? cJSON_GetObjectItemCaseSensitive(wobj, "forecast") : nullptr;
            if (cJSON_IsArray(arr)) {
                std::vector<ha::HaForecastEntry> entries;
                cJSON* item = nullptr;
                cJSON_ArrayForEach(item, arr) {
                    ha::HaForecastEntry e;
                    e.datetime = cjson_str(item, "datetime");
                    e.condition = cjson_str(item, "condition");
                    if (cJSON* t = cJSON_GetObjectItemCaseSensitive(item, "temperature"); cJSON_IsNumber(t)) {
                        e.has_temp = true;
                        e.temp = static_cast<float>(t->valuedouble);
                    }
                    if (cJSON* tl = cJSON_GetObjectItemCaseSensitive(item, "templow"); cJSON_IsNumber(tl)) {
                        e.has_temp_low = true;
                        e.temp_low = static_cast<float>(tl->valuedouble);
                    }
                    if (cJSON* pr = cJSON_GetObjectItemCaseSensitive(item, "precipitation"); cJSON_IsNumber(pr)) {
                        e.has_precipitation = true;
                        e.precipitation = static_cast<float>(pr->valuedouble);
                    }
                    if (cJSON* pp = cJSON_GetObjectItemCaseSensitive(item, "precipitation_probability"); cJSON_IsNumber(pp)) {
                        e.has_precip_prob = true;
                        e.precip_prob = static_cast<int>(pp->valuedouble);
                    }
                    if (cJSON* ws = cJSON_GetObjectItemCaseSensitive(item, "wind_speed"); cJSON_IsNumber(ws)) {
                        e.has_wind_speed = true;
                        e.wind_speed = static_cast<float>(ws->valuedouble);
                    }
                    if (cJSON* wb = cJSON_GetObjectItemCaseSensitive(item, "wind_bearing"); cJSON_IsNumber(wb)) {
                        e.has_wind_bearing = true;
                        e.wind_bearing = static_cast<float>(wb->valuedouble);
                    }
                    if (cJSON* hm = cJSON_GetObjectItemCaseSensitive(item, "humidity"); cJSON_IsNumber(hm)) {
                        e.has_humidity = true;
                        e.humidity = static_cast<float>(hm->valuedouble);
                    }
                    entries.push_back(std::move(e));
                }
                on_forecast_(forecast_entity_id_, is_hourly, entries);
            }
            return;
        }
        if (msg_id == energy_prefs_req_id_ && cJSON_IsObject(res) && on_energy_prefs_) {
            std::vector<ha::HaEnergyMeterDef> meters;
            auto add_meter = [&](cJSON* obj, const char* id_key, bool is_water) {
                if (!obj) return;
                const std::string sid = cjson_str(obj, id_key);
                if (sid.empty()) return;
                for (const auto& m : meters) {
                    if (m.stat_id == sid) return;
                }
                ha::HaEnergyMeterDef m;
                m.stat_id = sid;
                m.cost_stat_id = cjson_str(obj, "stat_cost");
                m.price_entity = cjson_str(obj, "entity_energy_price");
                if (cJSON* np = cJSON_GetObjectItemCaseSensitive(obj, "number_energy_price"); cJSON_IsNumber(np)) {
                    m.fixed_price = np->valuedouble;
                }
                m.is_water = is_water;
                meters.push_back(std::move(m));
            };

            if (cJSON* sources = cJSON_GetObjectItemCaseSensitive(res, "energy_sources"); cJSON_IsArray(sources)) {
                cJSON* src = nullptr;
                cJSON_ArrayForEach(src, sources) {
                    const std::string stype = cjson_str(src, "type");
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
            return;
        }
        if ((msg_id == energy_hourly_req_id_ || msg_id == energy_daily_req_id_) && cJSON_IsObject(res)) {
            const bool is_hourly = (msg_id == energy_hourly_req_id_);
            cJSON* entry_arr = nullptr;
            cJSON_ArrayForEach(entry_arr, res) {
                if (!entry_arr->string || !cJSON_IsArray(entry_arr)) continue;
                auto it = energy_pending_.find(entry_arr->string);
                if (it == energy_pending_.end()) continue;
                ha::HaEnergyDayStat& st = it->second;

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
                            std::time_t ts = static_cast<std::time_t>(s_item->valuedouble / 1000.0);
                            std::tm tloc{};
#ifdef _WIN32
                            localtime_s(&tloc, &ts);
#else
                            localtime_r(&ts, &tloc);
#endif
                            hour = tloc.tm_hour;
                        } else if (cJSON_IsString(s_item) && s_item->valuestring) {
                            const std::string iso = s_item->valuestring;
                            const auto tp = iso.find('T');
                            if (tp != std::string::npos && iso.size() >= tp + 3) {
                                hour = std::atoi(iso.substr(tp + 1, 2).c_str());
                            }
                        }
                        if (hour >= 0 && hour < 24) {
                            const float val = static_cast<float>(ch->valuedouble);
                            st.hourly[static_cast<size_t>(hour)] += (val > 0.0f ? val : 0.0f);
                            sum_h += (val > 0.0f ? val : 0.0f);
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
                std::vector<ha::HaEnergyDayStat> out;
                out.reserve(energy_stat_ids_.size());
                for (const auto& id : energy_stat_ids_) {
                    auto it = energy_pending_.find(id);
                    if (it != energy_pending_.end()) out.push_back(it->second);
                }
                on_energy_stats_(energy_day_offset_, out);
            }
            return;
        }
        if (!cJSON_IsArray(res)) return;

        if (msg_id == areas_req_id_) {
            cJSON* item = nullptr;
            cJSON_ArrayForEach(item, res) {
                const auto aid = cjson_str(item, "area_id");
                const auto name = cjson_str(item, "name");
                if (!aid.empty()) areas_cache_.push_back(ha::HaAreaInfo{aid, name.empty() ? aid : name});
            }
            areas_done_ = true;
            try_emit_registry();
        } else if (msg_id == devices_req_id_) {
            cJSON* item = nullptr;
            cJSON_ArrayForEach(item, res) {
                const auto did = cjson_str(item, "id");
                const auto aid = cjson_str(item, "area_id");
                if (!did.empty() && !aid.empty()) device_to_area_[did] = aid;
            }
            devices_done_ = true;
            try_emit_registry();
        } else if (msg_id == entities_req_id_) {
            cJSON* item = nullptr;
            cJSON_ArrayForEach(item, res) {
                const auto eid = cjson_str(item, "entity_id");
                const auto aid = cjson_str(item, "area_id");
                const auto did = cjson_str(item, "device_id");
                if (!eid.empty()) {
                    if (!aid.empty()) entity_direct_area_[eid] = aid;
                    if (!did.empty()) entity_to_device_[eid] = did;
                }
            }
            entities_done_ = true;
            try_emit_registry();
        } else if (on_state_) {
            cJSON* item = nullptr;
            cJSON_ArrayForEach(item, res) {
                auto upd = parse_entity_obj(item);
                if (!upd.entity_id.empty()) on_state_(upd);
            }
        }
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

} // namespace sim
