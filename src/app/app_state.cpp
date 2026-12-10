#include "app_state.hpp"
#include "i18n.hpp"
#if __has_include(<cjson/cJSON.h>)
#include <cjson/cJSON.h>
#else
#include "cJSON.h"
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace app {
namespace {

struct CJsonDeleter {
    void operator()(cJSON* ptr) const { cJSON_Delete(ptr); }
};
using JsonPtr = std::unique_ptr<cJSON, CJsonDeleter>;

std::string json_str(cJSON* obj, const char* key, const std::string& fallback = {}) {
    if (!obj) return fallback;
    cJSON* item = cJSON_GetObjectItemCaseSensitive(obj, key);
    return (cJSON_IsString(item) && item->valuestring) ? std::string(item->valuestring) : fallback;
}

double json_num(cJSON* obj, const char* key, double fallback) {
    if (!obj) return fallback;
    cJSON* item = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsNumber(item) ? item->valuedouble : fallback;
}

std::string entity_domain(const std::string& entity_id) {
    const auto dot = entity_id.find('.');
    return (dot == std::string::npos) ? std::string{} : entity_id.substr(0, dot);
}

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

std::string fmt_json_float(const char* k, float v) {
    char b[64];
    std::snprintf(b, sizeof(b), "{\"%s\":%.1f}", k, v);
    return b;
}

std::string fmt_json_int(const char* k, int v) {
    char b[64];
    std::snprintf(b, sizeof(b), "{\"%s\":%d}", k, v);
    return b;
}

std::string fmt_json_str(const char* k, const std::string& v) {
    char b[96];
    std::snprintf(b, sizeof(b), "{\"%s\":\"%s\"}", k, v.c_str());
    return b;
}

std::pair<WeatherCondition, std::string> map_ha_weather(const std::string& state) {
    if (state == "lightning" || state == "lightning-rainy") {
        return {WeatherCondition::RainThunder, i18n::kWeatherStorm};
    }
    if (state == "rainy" || state == "pouring") {
        return {WeatherCondition::Rainy, i18n::kWeatherRainy};
    }
    if (state == "snowy" || state == "snowy-rainy" || state == "hail") {
        return {WeatherCondition::Snowy, i18n::kWeatherSnowy};
    }
    if (state == "partlycloudy" || state == "cloudy" || state == "fog" || state == "windy") {
        return {WeatherCondition::PartlyCloudy, i18n::kWeatherCloudy};
    }
    if (state == "clear-night") {
        return {WeatherCondition::Sunny, i18n::kWeatherClearNight};
    }
    return {WeatherCondition::Sunny, i18n::kWeatherSunny};
}

} // namespace

AppState::AppState(ha::IHaClient& client)
    : client_(client),
      settings_(settings_store_.load()) {}

void AppState::on_ha_conn(ha::HaConnState new_state, const std::string& detail) {
    conn_state_ = new_state;
    conn_detail_ = detail;
    if (new_state == ha::HaConnState::Connecting || new_state == ha::HaConnState::Authenticating) {
        initial_states_received_ = false;
        structure_dirty_ = true;
        devices_list_dirty_ = true;
    }
    values_dirty_ = true;

    if (new_state == ha::HaConnState::Connected) {
        client_.fetch_registries();
        client_.fetch_energy_prefs();
        client_.get_states();
        client_.subscribe_state_changed();
    }
}

bool AppState::is_loading_devices() const {
    return conn_state_ == ha::HaConnState::Connecting ||
           conn_state_ == ha::HaConnState::Authenticating ||
           (conn_state_ == ha::HaConnState::Connected && !initial_states_received_);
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
    const std::unordered_map<std::string, std::string>& entity_to_area
) {
    areas_.clear();
    for (const auto& a : areas) {
        areas_.push_back(AreaInfo{a.area_id, a.name});
    }
    entity_to_area_ = entity_to_area;

    for (auto& l : lights_)       l.area_id = resolve_area(l.entity_id);
    for (auto& c : covers_)       c.area_id = resolve_area(c.entity_id);
    for (auto& c : climates_)     c.area_id = resolve_area(c.entity_id);
    for (auto& a : alarms_)       a.area_id = resolve_area(a.entity_id);
    for (auto& v : vacuums_)      v.area_id = resolve_area(v.entity_id);
    for (auto& s : temp_sensors_) s.area_id = resolve_area(s.entity_id);
    for (auto& h : humidity_sensors_) h.area_id = resolve_area(h.entity_id);

    structure_dirty_ = true;
    devices_list_dirty_ = true;
    values_dirty_ = true;
}

void AppState::on_ha_entity(const ha::HaEntityUpdate& update) {
    if (update.entity_id.empty()) return;
    if (!initial_states_received_) {
        initial_states_received_ = true;
        structure_dirty_ = true;
        devices_list_dirty_ = true;
    }
    const std::string domain = entity_domain(update.entity_id);
    JsonPtr attrs(update.attributes_json.empty() ? nullptr : cJSON_Parse(update.attributes_json.c_str()));
    const std::string ha_friendly = json_str(attrs.get(), "friendly_name", update.entity_id);
    ha_names_[update.entity_id] = ha_friendly;
    const std::string friendly = resolve_display_name(update.entity_id, ha_friendly);
    const std::string area = resolve_area(update.entity_id);

    if (domain == "light" || domain == "switch") {
        const bool is_on = (update.state == "on");
        bool has_bri = false;
        int bri_pct = is_on ? 100 : 0;
        if (domain == "light" && attrs) {
            cJSON* bri = cJSON_GetObjectItemCaseSensitive(attrs.get(), "brightness");
            if (cJSON_IsNumber(bri)) {
                has_bri = true;
                bri_pct = std::clamp((bri->valueint * 100 + 127) / 255, 0, 100);
            }
            cJSON* modes = cJSON_GetObjectItemCaseSensitive(attrs.get(), "supported_color_modes");
            if (cJSON_IsArray(modes)) {
                cJSON* m = nullptr;
                cJSON_ArrayForEach(m, modes) {
                    if (cJSON_IsString(m) && m->valuestring && std::string(m->valuestring) != "onoff") {
                        has_bri = true;
                    }
                }
            }
        }
        if (!find_by_id(lights_, update.entity_id, [&](LightEntity& l) {
                l.name = friendly;
                l.is_on = is_on;
                if (has_bri) l.supports_brightness = true;
                if (is_on && has_bri) l.brightness_pct = bri_pct;
            })) {
            lights_.push_back(LightEntity{update.entity_id, friendly, area, domain, is_on, has_bri, bri_pct});
            structure_dirty_ = true;
            devices_list_dirty_ = true;
        }
        values_dirty_ = true;
        return;
    }

    if (domain == "cover") {
        const int fallback_pos = (update.state == "closed") ? 0 : 100;
        const int pos = static_cast<int>(json_num(attrs.get(), "current_position", fallback_pos));
        if (!find_by_id(covers_, update.entity_id, [&](CoverEntity& c) {
                c.name = friendly;
                c.position = pos;
                c.state = update.state;
            })) {
            covers_.push_back(CoverEntity{update.entity_id, friendly, area, pos, update.state});
            structure_dirty_ = true;
            devices_list_dirty_ = true;
        }
        values_dirty_ = true;
        return;
    }

    if (domain == "climate") {
        const float cur = static_cast<float>(json_num(attrs.get(), "current_temperature", 0.0));
        const float tgt = static_cast<float>(json_num(attrs.get(), "temperature", 20.0));
        const float min_t = static_cast<float>(json_num(attrs.get(), "min_temp", 15.0));
        const float max_t = static_cast<float>(json_num(attrs.get(), "max_temp", 26.0));
        const std::string preset = json_str(attrs.get(), "preset_mode");
        auto parse_str_arr = [&](const char* key) {
            std::vector<std::string> out;
            if (cJSON* arr = cJSON_GetObjectItemCaseSensitive(attrs.get(), key); cJSON_IsArray(arr)) {
                cJSON* it = nullptr;
                cJSON_ArrayForEach(it, arr) {
                    if (cJSON_IsString(it) && it->valuestring) out.emplace_back(it->valuestring);
                }
            }
            return out;
        };
        auto h_modes = parse_str_arr("hvac_modes");
        auto p_modes = parse_str_arr("preset_modes");

        if (!find_by_id(climates_, update.entity_id, [&](ClimateEntity& c) {
                c.name = friendly;
                c.current_temp = cur;
                c.target_temp = tgt;
                c.min_temp = min_t;
                c.max_temp = max_t;
                c.hvac_mode = update.state;
                c.preset_mode = preset;
                if (!h_modes.empty()) c.hvac_modes = h_modes;
                if (!p_modes.empty()) c.preset_modes = p_modes;
            })) {
            climates_.push_back(ClimateEntity{
                update.entity_id, friendly, area, cur, tgt, min_t, max_t, update.state, preset,
                std::move(h_modes), std::move(p_modes)});
            structure_dirty_ = true;
            devices_list_dirty_ = true;
        }
        values_dirty_ = true;
        return;
    }

    if (domain == "alarm_control_panel") {
        if (!find_by_id(alarms_, update.entity_id, [&](AlarmEntity& a) {
                a.name = friendly;
                a.state = update.state;
            })) {
            alarms_.push_back(AlarmEntity{update.entity_id, friendly, area, update.state});
            structure_dirty_ = true;
            devices_list_dirty_ = true;
        }
        values_dirty_ = true;
        return;
    }

    if (domain == "vacuum") {
        const int bat = static_cast<int>(json_num(attrs.get(), "battery_level", -1.0));
        if (!find_by_id(vacuums_, update.entity_id, [&](VacuumEntity& v) {
                v.name = friendly;
                v.state = update.state;
                v.battery_level = bat;
            })) {
            vacuums_.push_back(VacuumEntity{update.entity_id, friendly, area, update.state, bat});
            structure_dirty_ = true;
            devices_list_dirty_ = true;
        }
        values_dirty_ = true;
        return;
    }

    if (domain == "sensor") {
        const std::string dev_class = json_str(attrs.get(), "device_class");
        const std::string unit = json_str(attrs.get(), "unit_of_measurement");
        char* end_ptr = nullptr;
        const float raw_val = std::strtof(update.state.c_str(), &end_ptr);
        const bool valid_num = (end_ptr != update.state.c_str());
        known_sensors_[update.entity_id] = KnownSensor{friendly, unit, raw_val, valid_num};

        const bool is_temp_unit = (unit == "°C" || unit == "C" || unit == "°F" || unit == "F");
        if (valid_num && (dev_class == "temperature" || (dev_class.empty() && is_temp_unit))) {
            if (!find_by_id(temp_sensors_, update.entity_id, [&](TempSensorEntity& s) {
                    s.name = friendly;
                    s.value = raw_val;
                    if (!unit.empty()) s.unit = unit;
                })) {
                temp_sensors_.push_back(TempSensorEntity{
                    update.entity_id, friendly, area, raw_val, unit.empty() ? "°C" : unit, SensorKind::Temperature});
                structure_dirty_ = true;
                devices_list_dirty_ = true;
            }
            values_dirty_ = true;
        }
        auto lower_str = [](std::string s) {
            for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            return s;
        };
        const bool is_hum = (dev_class == "humidity") ||
                            (dev_class.empty() && unit == "%" &&
                             (lower_str(update.entity_id).find("humid") != std::string::npos ||
                              lower_str(ha_friendly).find("humid") != std::string::npos));
        if (valid_num && is_hum) {
            if (!find_by_id(humidity_sensors_, update.entity_id, [&](TempSensorEntity& h) {
                    h.name = friendly;
                    h.value = raw_val;
                    if (!unit.empty()) h.unit = unit;
                })) {
                humidity_sensors_.push_back(TempSensorEntity{
                    update.entity_id, friendly, area, raw_val, unit.empty() ? "%" : unit, SensorKind::Humidity});
                structure_dirty_ = true;
                devices_list_dirty_ = true;
            }
            values_dirty_ = true;
        }
    }

    if (!configured_weather_entity_.empty() && update.entity_id == configured_weather_entity_) {
        if (domain == "weather") {
            const bool first_seen = !weather_.available;
            auto [cond, label] = map_ha_weather(update.state);
            weather_.available = true;
            weather_.entity_id = update.entity_id;
            weather_.friendly_name = json_str(attrs.get(), "friendly_name", update.entity_id);
            weather_.condition = cond;
            weather_.label = label;
            weather_.temp_current = static_cast<float>(json_num(attrs.get(), "temperature", weather_.temp_current));

            auto opt_num = [&](const char* key, bool& has_flag, float& out_val) {
                if (cJSON* it = cJSON_GetObjectItemCaseSensitive(attrs.get(), key); cJSON_IsNumber(it)) {
                    has_flag = true;
                    out_val = static_cast<float>(it->valuedouble);
                }
            };
            opt_num("apparent_temperature", weather_.has_apparent_temp, weather_.apparent_temp);
            opt_num("humidity",             weather_.has_humidity,      weather_.humidity);
            opt_num("pressure",             weather_.has_pressure,      weather_.pressure);
            opt_num("wind_speed",           weather_.has_wind_speed,    weather_.wind_speed);
            opt_num("wind_bearing",         weather_.has_wind_bearing,  weather_.wind_bearing);
            opt_num("uv_index",             weather_.has_uv_index,      weather_.uv_index);
            opt_num("visibility",           weather_.has_visibility,    weather_.visibility);
            opt_num("dew_point",            weather_.has_dew_point,     weather_.dew_point);
            opt_num("cloud_coverage",       weather_.has_cloud_coverage, weather_.cloud_coverage);

            weather_.pressure_unit   = json_str(attrs.get(), "pressure_unit",   weather_.pressure_unit);
            weather_.wind_speed_unit = json_str(attrs.get(), "wind_speed_unit", weather_.wind_speed_unit);
            weather_.visibility_unit = json_str(attrs.get(), "visibility_unit", weather_.visibility_unit);

            cJSON* forecast = cJSON_GetObjectItemCaseSensitive(attrs.get(), "forecast");
            if (cJSON_IsArray(forecast) && cJSON_GetArraySize(forecast) > 0) {
                weather_.daily_forecast.clear();
                cJSON* item = nullptr;
                cJSON_ArrayForEach(item, forecast) {
                    WeatherForecastItem fi;
                    fi.datetime = json_str(item, "datetime");
                    auto [fc, fl] = map_ha_weather(json_str(item, "condition"));
                    fi.condition = fc;
                    fi.label = fl;
                    if (cJSON* t = cJSON_GetObjectItemCaseSensitive(item, "temperature"); cJSON_IsNumber(t)) {
                        fi.has_temp = true; fi.temp = static_cast<float>(t->valuedouble);
                    }
                    if (cJSON* tl = cJSON_GetObjectItemCaseSensitive(item, "templow"); cJSON_IsNumber(tl)) {
                        fi.has_temp_low = true; fi.temp_low = static_cast<float>(tl->valuedouble);
                    }
                    if (cJSON* pr = cJSON_GetObjectItemCaseSensitive(item, "precipitation"); cJSON_IsNumber(pr)) {
                        fi.has_precipitation = true; fi.precipitation = static_cast<float>(pr->valuedouble);
                    }
                    if (cJSON* pp = cJSON_GetObjectItemCaseSensitive(item, "precipitation_probability"); cJSON_IsNumber(pp)) {
                        fi.has_precip_prob = true; fi.precip_prob = static_cast<int>(pp->valuedouble);
                    }
                    if (cJSON* ws = cJSON_GetObjectItemCaseSensitive(item, "wind_speed"); cJSON_IsNumber(ws)) {
                        fi.has_wind_speed = true; fi.wind_speed = static_cast<float>(ws->valuedouble);
                    }
                    weather_.daily_forecast.push_back(std::move(fi));
                }
                if (weather_.daily_forecast[0].has_temp_low)  weather_.temp_low  = weather_.daily_forecast[0].temp_low;
                if (weather_.daily_forecast[0].has_temp)      weather_.temp_high = weather_.daily_forecast[0].temp;
            } else if (first_seen && conn_state_ == ha::HaConnState::Connected) {
                client_.fetch_weather_forecast(update.entity_id);
            }
            weather_dirty_ = true;
            values_dirty_ = true;
        } else {
            char* end = nullptr;
            const float val = std::strtof(update.state.c_str(), &end);
            if (end != update.state.c_str()) {
                weather_ = WeatherEntity{};
                weather_.available = true;
                weather_.entity_id = update.entity_id;
                weather_.friendly_name = json_str(attrs.get(), "friendly_name", update.entity_id);
                weather_.temp_current = val;
                weather_.temp_low = val;
                weather_.temp_high = val;
                weather_dirty_ = true;
                values_dirty_ = true;
            }
        }
    }

    auto sanitize_unit = [](std::string u) {
        const auto pos = u.find("\xC2\xB3");
        if (pos != std::string::npos) u.replace(pos, 2, "3");
        return u;
    };

    auto update_energy_list = [&](std::vector<EnergySensorEntity>& list) {
        find_by_id(list, update.entity_id, [&](EnergySensorEntity& e) {
            e.name = friendly;
            const std::string u = sanitize_unit(json_str(attrs.get(), "unit_of_measurement", e.unit));
            if (!u.empty()) e.unit = u;
            energy_dirty_ = true;
            values_dirty_ = true;
        });
    };

    update_energy_list(energy_.electricity);
    update_energy_list(energy_.water);
}

void AppState::set_energy_entities(
    const std::vector<std::string>& elec_ids,
    const std::vector<std::string>& water_ids
) {
    configured_elec_entities_ = elec_ids;
    configured_water_entities_ = water_ids;
    rebuild_energy_meters();
    request_energy_day(energy_.day_offset);
}

void AppState::on_energy_prefs(const std::vector<ha::HaEnergyMeterDef>& meters) {
    ha_energy_meters_ = meters;
    rebuild_energy_meters();
    request_energy_day(energy_.day_offset);
}

void AppState::rebuild_energy_meters() {
    auto sanitize_unit = [](std::string u) {
        const auto pos = u.find("\xC2\xB3");
        if (pos != std::string::npos) u.replace(pos, 2, "3");
        return u;
    };
    auto clean_stat_name = [&](const std::string& id, bool is_water) -> std::string {
        auto it = known_sensors_.find(id);
        if (it != known_sensors_.end() && !it->second.name.empty()) {
            return resolve_display_name(id, it->second.name);
        }
        std::string fallback = is_water ? i18n::kEnergyMeterWater : i18n::kEnergyMeterElec;
        if (id.find(':') != std::string::npos) {
            std::string prefix = id.substr(0, id.find(':'));
            for (char& ch : prefix) if (ch == '_') ch = ' ';
            if (!prefix.empty()) prefix[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(prefix[0])));
            fallback = prefix;
        }
        return resolve_display_name(id, fallback);
    };

    const int prev_offset = energy_.day_offset;
    energy_ = EnergyState{};
    energy_.day_offset = prev_offset;

    auto add_def = [&](const ha::HaEnergyMeterDef& def) {
        auto& dest = def.is_water ? energy_.water : energy_.electricity;
        for (const auto& existing : dest) {
            if (existing.entity_id == def.stat_id) return;
        }
        EnergySensorEntity e;
        e.entity_id = def.stat_id;
        e.cost_stat_id = def.cost_stat_id;
        e.price_entity = def.price_entity;
        e.fixed_price = def.fixed_price;
        e.name = clean_stat_name(def.stat_id, def.is_water);
        e.kind = def.is_water ? EnergyKind::Water : EnergyKind::Electricity;
        e.unit = def.is_water ? "m3" : "kWh";
        auto it = known_sensors_.find(def.stat_id);
        if (it != known_sensors_.end() && !it->second.unit.empty()) {
            e.unit = sanitize_unit(it->second.unit);
        }
        dest.push_back(std::move(e));
    };

    for (const auto& m : ha_energy_meters_) add_def(m);
    for (const auto& id : configured_elec_entities_) add_def(ha::HaEnergyMeterDef{id, {}, {}, -1.0, false});
    for (const auto& id : configured_water_entities_) add_def(ha::HaEnergyMeterDef{id, {}, {}, -1.0, true});

    energy_.available = (!energy_.electricity.empty() || !energy_.water.empty());
    energy_dirty_ = true;
    values_dirty_ = true;
}

void AppState::request_energy_day(int day_offset) {
    energy_.day_offset = std::min(0, day_offset);
    if (!energy_.available || conn_state_ != ha::HaConnState::Connected) return;

    std::vector<std::string> ids;
    auto collect = [&](const std::vector<EnergySensorEntity>& list) {
        for (const auto& m : list) {
            ids.push_back(m.entity_id);
            if (!m.cost_stat_id.empty()) ids.push_back(m.cost_stat_id);
        }
    };
    collect(energy_.electricity);
    collect(energy_.water);
    if (!ids.empty()) {
        energy_.loading = true;
        client_.fetch_energy_day_stats(energy_.day_offset, ids);
        energy_dirty_ = true;
        values_dirty_ = true;
    }
}

void AppState::shift_energy_day(int delta) {
    const int next = std::min(0, energy_.day_offset + delta);
    if (next == energy_.day_offset && !energy_.loading) return;
    request_energy_day(next);
}

void AppState::on_energy_stats(int day_offset, const std::vector<ha::HaEnergyDayStat>& stats) {
    if (day_offset != energy_.day_offset) return;

    std::unordered_map<std::string, const ha::HaEnergyDayStat*> by_id;
    for (const auto& s : stats) by_id[s.stat_id] = &s;

    auto apply = [&](std::vector<EnergySensorEntity>& list) {
        for (auto& m : list) {
            m.available = false;
            m.has_hourly = false;
            m.has_cost = false;
            m.value = 0.0f;
            m.daily_cost = 0.0f;
            m.hourly.fill(0.0f);

            auto it = by_id.find(m.entity_id);
            if (it != by_id.end() && it->second->has_data) {
                m.available = true;
                m.value = it->second->daily_total;
                m.has_hourly = it->second->has_hourly;
                m.hourly = it->second->hourly;
            }
            if (!m.cost_stat_id.empty()) {
                auto cit = by_id.find(m.cost_stat_id);
                if (cit != by_id.end() && cit->second->has_data) {
                    m.has_cost = true;
                    m.daily_cost = cit->second->daily_total;
                }
            }
            if (!m.has_cost && m.available) {
                if (m.fixed_price >= 0.0) {
                    m.has_cost = true;
                    m.daily_cost = m.value * static_cast<float>(m.fixed_price);
                } else if (!m.price_entity.empty()) {
                    auto pit = known_sensors_.find(m.price_entity);
                    if (pit != known_sensors_.end() && pit->second.valid) {
                        m.has_cost = true;
                        m.daily_cost = m.value * pit->second.value;
                    }
                }
            }
        }
    };

    apply(energy_.electricity);
    apply(energy_.water);
    energy_.loading = false;
    energy_dirty_ = true;
    values_dirty_ = true;
}

void AppState::set_weather_entity_id(const std::string& entity_id) {
    configured_weather_entity_ = entity_id;
    if (entity_id.empty()) {
        weather_ = WeatherEntity{};
        weather_dirty_ = true;
        values_dirty_ = true;
    }
}

void AppState::on_weather_forecast(
    const std::string& entity_id,
    bool is_hourly,
    const std::vector<ha::HaForecastEntry>& entries
) {
    if (configured_weather_entity_.empty() || entity_id != configured_weather_entity_) return;

    std::vector<WeatherForecastItem> converted;
    converted.reserve(entries.size());
    for (const auto& e : entries) {
        WeatherForecastItem fi;
        fi.datetime = e.datetime;
        auto [fc, fl] = map_ha_weather(e.condition);
        fi.condition = fc;
        fi.label = fl;
        fi.temp = e.temp;                     fi.has_temp = e.has_temp;
        fi.temp_low = e.temp_low;             fi.has_temp_low = e.has_temp_low;
        fi.precipitation = e.precipitation;   fi.has_precipitation = e.has_precipitation;
        fi.precip_prob = e.precip_prob;       fi.has_precip_prob = e.has_precip_prob;
        fi.wind_speed = e.wind_speed;         fi.has_wind_speed = e.has_wind_speed;
        fi.wind_bearing = e.wind_bearing;     fi.has_wind_bearing = e.has_wind_bearing;
        fi.humidity = e.humidity;             fi.has_humidity = e.has_humidity;
        converted.push_back(std::move(fi));
    }

    if (is_hourly) {
        weather_.hourly_forecast = std::move(converted);
    } else {
        weather_.daily_forecast = std::move(converted);
        if (!weather_.daily_forecast.empty()) {
            if (weather_.daily_forecast[0].has_temp_low) weather_.temp_low  = weather_.daily_forecast[0].temp_low;
            if (weather_.daily_forecast[0].has_temp)     weather_.temp_high = weather_.daily_forecast[0].temp;
        }
    }
    weather_dirty_ = true;
    values_dirty_ = true;
}

void AppState::set_preview_weather(WeatherCondition cond) {
    weather_.available = true;
    weather_.condition = cond;
    switch (cond) {
        case WeatherCondition::Sunny:        weather_.label = i18n::kWeatherSunny;  weather_.temp_low = 19; weather_.temp_high = 24; break;
        case WeatherCondition::PartlyCloudy: weather_.label = i18n::kWeatherCloudy; weather_.temp_low = 15; weather_.temp_high = 20; break;
        case WeatherCondition::Rainy:        weather_.label = i18n::kWeatherRainy;  weather_.temp_low = 11; weather_.temp_high = 16; break;
        case WeatherCondition::RainThunder:  weather_.label = i18n::kWeatherStorm;  weather_.temp_low = 8;  weather_.temp_high = 18; break;
        case WeatherCondition::Snowy:        weather_.label = i18n::kWeatherSnowy;  weather_.temp_low = -3; weather_.temp_high = 2;  break;
    }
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
            dispatch_service(l.domain, "turn_on", l.entity_id, fmt_json_int("brightness_pct", l.brightness_pct));
        } else {
            dispatch_service(l.domain, "turn_off", l.entity_id);
        }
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
                data_json = fmt_json_int("position", c.position);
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
        dispatch_service("climate", "set_temperature", c.entity_id, fmt_json_float("temperature", c.target_temp));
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
        dispatch_service("climate", "set_hvac_mode", c.entity_id, fmt_json_str("hvac_mode", c.hvac_mode));
    });
}

void AppState::set_climate_hvac_mode(const std::string& entity_id, const std::string& mode) {
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) {
        c.hvac_mode = mode;
        values_dirty_ = true;
        dispatch_service("climate", "set_hvac_mode", c.entity_id, fmt_json_str("hvac_mode", mode));
    });
}

void AppState::set_climate_preset_mode(const std::string& entity_id, const std::string& preset) {
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) {
        c.preset_mode = preset;
        values_dirty_ = true;
        dispatch_service("climate", "set_preset_mode", c.entity_id, fmt_json_str("preset_mode", preset));
    });
}

void AppState::send_alarm_command(const std::string& entity_id, const std::string& service, const std::string& code) {
    find_by_id(alarms_, entity_id, [&](AlarmEntity& a) {
        if (service == "alarm_disarm") a.state = "disarmed";
        else if (service == "alarm_arm_night") a.state = "armed_night";
        else if (service == "alarm_arm_away") a.state = "armed_away";
        values_dirty_ = true;
        std::string data_json = code.empty() ? std::string{} : fmt_json_str("code", code);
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
        std::string json = "{\"command\":\"app_segment_clean\",\"params\":[";
        for (size_t i = 0; i < rooms.size(); ++i) {
            if (i > 0) json += ",";
            json += "\"" + rooms[i] + "\"";
        }
        json += "]}";
        dispatch_service("vacuum", "send_command", v.entity_id, json);
    });
}

bool AppState::is_entity_hidden(const std::string& entity_id) const {
    return settings_.hidden_entities.count(entity_id) > 0;
}

void AppState::set_entity_hidden(const std::string& entity_id, bool hidden) {
    if (hidden) settings_.hidden_entities.insert(entity_id);
    else        settings_.hidden_entities.erase(entity_id);
    settings_store_.save(settings_);
    structure_dirty_ = true;
    devices_list_dirty_ = true;
    values_dirty_ = true;
}

std::string AppState::custom_name(const std::string& entity_id) const {
    auto it = settings_.custom_names.find(entity_id);
    return (it != settings_.custom_names.end()) ? it->second : std::string{};
}

void AppState::set_custom_name(const std::string& entity_id, const std::string& name) {
    if (name.empty()) {
        settings_.custom_names.erase(entity_id);
    } else {
        settings_.custom_names[entity_id] = name;
    }
    settings_store_.save(settings_);

    auto it = ha_names_.find(entity_id);
    const std::string ha_fallback = (it != ha_names_.end()) ? it->second : entity_id;
    const std::string new_name = resolve_display_name(entity_id, ha_fallback);

    find_by_id(lights_, entity_id, [&](LightEntity& l) { l.name = new_name; });
    find_by_id(covers_, entity_id, [&](CoverEntity& c) { c.name = new_name; });
    find_by_id(climates_, entity_id, [&](ClimateEntity& c) { c.name = new_name; });
    find_by_id(alarms_, entity_id, [&](AlarmEntity& a) { a.name = new_name; });
    find_by_id(vacuums_, entity_id, [&](VacuumEntity& v) { v.name = new_name; });
    find_by_id(temp_sensors_, entity_id, [&](TempSensorEntity& s) { s.name = new_name; });
    find_by_id(humidity_sensors_, entity_id, [&](TempSensorEntity& h) { h.name = new_name; });
    find_by_id(energy_.electricity, entity_id, [&](EnergySensorEntity& e) { e.name = new_name; });
    find_by_id(energy_.water, entity_id, [&](EnergySensorEntity& e) { e.name = new_name; });

    structure_dirty_ = true;
    devices_list_dirty_ = true;
    energy_dirty_ = true;
    values_dirty_ = true;
}

std::string AppState::resolve_display_name(const std::string& entity_id, const std::string& ha_name) const {
    auto it = settings_.custom_names.find(entity_id);
    return (it != settings_.custom_names.end() && !it->second.empty()) ? it->second : ha_name;
}

void AppState::set_ambiance_mode(int mode) {
    settings_.ambiance_mode = mode;
    settings_store_.save(settings_);
    values_dirty_ = true;
}

void AppState::set_brightness(int percent) {
    settings_.brightness = std::clamp(percent, 10, 100);
    settings_store_.save(settings_);
}

void AppState::set_sleep_timeout_sec(int seconds) {
    settings_.sleep_timeout_sec = std::max(0, seconds);
    settings_store_.save(settings_);
}

void AppState::set_wifi_credentials(const std::string& ssid, const std::string& password) {
    settings_.wifi_ssid = ssid;
    settings_.wifi_password = password;
    settings_store_.save(settings_);
    values_dirty_ = true;
}

void AppState::set_indoor_temp_entity(const std::string& entity_id) {
    settings_.indoor_temp_entity = entity_id;
    settings_store_.save(settings_);
    devices_list_dirty_ = true;
    values_dirty_ = true;
}

int AppState::active_light_count() const {
    return static_cast<int>(std::count_if(lights_.begin(), lights_.end(),
        [](const LightEntity& l) { return l.is_on; }));
}

std::string AppState::area_name(const std::string& area_id) const {
    for (const auto& a : areas_) {
        if (a.area_id == area_id) return a.name;
    }
    return {};
}

std::string AppState::resolve_area(const std::string& entity_id) const {
    auto it = entity_to_area_.find(entity_id);
    return (it != entity_to_area_.end() && !it->second.empty()) ? it->second : kUnassignedAreaId;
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
