#include "ha_entity_parser.hpp"

#include "i18n.hpp"
#include "json_helpers.hpp"

#include <algorithm>
#include <cctype>

namespace app::parser {
namespace {

template <typename T, typename Fn>
bool update_if_exists(std::vector<T>& vec, const std::string& id, Fn&& fn) {
    for (auto& item : vec) {
        if (item.entity_id == id) {
            fn(item);
            return true;
        }
    }
    return false;
}

std::string to_lower_ascii(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

std::vector<std::string> parse_string_array(const cJSON* attrs, const char* key) {
    std::vector<std::string> out;
    if (!attrs) return out;
    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(attrs, key); cJSON_IsArray(arr)) {
        const cJSON* it = nullptr;
        cJSON_ArrayForEach(it, arr) {
            if (cJSON_IsString(it) && it->valuestring) out.emplace_back(it->valuestring);
        }
    }
    return out;
}

} // namespace

bool is_supported_domain(const std::string& entity_id) {
    const std::size_t dot = entity_id.find('.');
    const std::string domain = entity_id.substr(0, dot == std::string::npos ? entity_id.size() : dot);
    return domain == "light" || domain == "switch" || domain == "cover" || domain == "lock" ||
           domain == "binary_sensor" || domain == "climate" || domain == "alarm_control_panel" ||
           domain == "vacuum" || domain == "sensor" || domain == "weather" || domain == "sun" ||
           domain == "scene" || domain == "script";
}

const std::vector<const char*>& kept_attribute_keys() {
    static const std::vector<const char*> keys = {
        "friendly_name", "brightness", "supported_color_modes", "color_temp_kelvin", "color_temp",
        "min_color_temp_kelvin", "max_color_temp_kelvin", "min_mireds", "max_mireds", "rgb_color",
        "current_position", "current_temperature", "temperature", "min_temp", "max_temp",
        "preset_mode", "hvac_modes", "preset_modes", "battery_level", "device_class",
        "unit_of_measurement", "last_triggered",
    };
    return keys;
}

WeatherCondition map_ha_weather(const std::string& state) {
    if (state == "lightning" || state == "lightning-rainy") {
        return WeatherCondition::RainThunder;
    }
    if (state == "rainy" || state == "pouring") {
        return WeatherCondition::Rainy;
    }
    if (state == "snowy" || state == "snowy-rainy" || state == "hail") {
        return WeatherCondition::Snowy;
    }
    if (state == "partlycloudy" || state == "cloudy" || state == "fog" || state == "windy") {
        return WeatherCondition::PartlyCloudy;
    }
    return WeatherCondition::Sunny;
}

bool upsert_light(
    std::vector<LightEntity>& lights,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& domain,
    const std::string& friendly,
    const std::string& area
) {
    const bool is_on = (update.state == "on");
    bool has_bri = false;
    int bri_pct = is_on ? 100 : 0;
    bool has_ct = false;
    int ct_kelvin = 3500;
    int min_k = 2200;
    int max_k = 6500;
    bool has_rgb = false;
    uint8_t r = 255, g = 255, b = 255;

    if (domain == "light" && attrs) {
        const cJSON* bri = cJSON_GetObjectItemCaseSensitive(attrs, "brightness");
        if (cJSON_IsNumber(bri)) {
            has_bri = true;
            // Home Assistant reports brightness in 0..255; add 127 for nearest-integer rounding to 0..100%.
            bri_pct = std::clamp((bri->valueint * 100 + 127) / 255, 0, 100);
        }
        const cJSON* modes = cJSON_GetObjectItemCaseSensitive(attrs, "supported_color_modes");
        if (cJSON_IsArray(modes)) {
            const cJSON* m = nullptr;
            cJSON_ArrayForEach(m, modes) {
                if (!cJSON_IsString(m) || !m->valuestring) continue;
                const std::string mode = m->valuestring;
                if (mode != "onoff") has_bri = true;
                if (mode == "color_temp") has_ct = true;
                if (mode == "rgb" || mode == "rgbw" || mode == "rgbww" || mode == "hs" || mode == "xy") {
                    has_rgb = true;
                }
            }
        }
        if (const cJSON* ctk = cJSON_GetObjectItemCaseSensitive(attrs, "color_temp_kelvin"); cJSON_IsNumber(ctk) && ctk->valueint > 0) {
            has_ct = true;
            ct_kelvin = ctk->valueint;
        } else if (const cJSON* ctm = cJSON_GetObjectItemCaseSensitive(attrs, "color_temp"); cJSON_IsNumber(ctm) && ctm->valueint > 0) {
            has_ct = true;
            ct_kelvin = 1000000 / ctm->valueint;
        }
        if (const cJSON* mk = cJSON_GetObjectItemCaseSensitive(attrs, "min_color_temp_kelvin"); cJSON_IsNumber(mk) && mk->valueint > 0) {
            min_k = mk->valueint;
        } else if (const cJSON* mm = cJSON_GetObjectItemCaseSensitive(attrs, "max_mireds"); cJSON_IsNumber(mm) && mm->valueint > 0) {
            min_k = 1000000 / mm->valueint;
        }
        if (const cJSON* xk = cJSON_GetObjectItemCaseSensitive(attrs, "max_color_temp_kelvin"); cJSON_IsNumber(xk) && xk->valueint > 0) {
            max_k = xk->valueint;
        } else if (const cJSON* xm = cJSON_GetObjectItemCaseSensitive(attrs, "min_mireds"); cJSON_IsNumber(xm) && xm->valueint > 0) {
            max_k = 1000000 / xm->valueint;
        }
        if (max_k <= min_k) { min_k = 2200; max_k = 6500; }
        ct_kelvin = std::clamp(ct_kelvin, min_k, max_k);

        if (const cJSON* rgb = cJSON_GetObjectItemCaseSensitive(attrs, "rgb_color");
            cJSON_IsArray(rgb) && cJSON_GetArraySize(rgb) >= 3) {
            const cJSON* c0 = cJSON_GetArrayItem(rgb, 0);
            const cJSON* c1 = cJSON_GetArrayItem(rgb, 1);
            const cJSON* c2 = cJSON_GetArrayItem(rgb, 2);
            if (cJSON_IsNumber(c0) && cJSON_IsNumber(c1) && cJSON_IsNumber(c2)) {
                has_rgb = true;
                r = static_cast<uint8_t>(std::clamp(c0->valueint, 0, 255));
                g = static_cast<uint8_t>(std::clamp(c1->valueint, 0, 255));
                b = static_cast<uint8_t>(std::clamp(c2->valueint, 0, 255));
            }
        }
    }

    if (update_if_exists(lights, update.entity_id, [&](LightEntity& l) {
            l.name = friendly;
            l.is_on = is_on;
            if (has_bri) l.supports_brightness = true;
            if (is_on && has_bri) l.brightness_pct = bri_pct;
            if (has_ct) {
                l.supports_color_temp = true;
                l.min_kelvin = min_k;
                l.max_kelvin = max_k;
                if (is_on) l.color_temp_kelvin = ct_kelvin;
            }
            if (has_rgb) {
                l.supports_rgb = true;
                if (is_on) { l.rgb_r = r; l.rgb_g = g; l.rgb_b = b; }
            }
        })) {
        return false;
    }

    lights.push_back(LightEntity{
        update.entity_id, friendly, area, domain, is_on, has_bri, bri_pct,
        has_ct, ct_kelvin, min_k, max_k, has_rgb, r, g, b
    });
    return true;
}

bool upsert_cover(
    std::vector<CoverEntity>& covers,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area
) {
    const int fallback_pos = (update.state == "closed") ? 0 : 100;
    const int pos = static_cast<int>(util::json_num(attrs, "current_position", fallback_pos));
    if (update_if_exists(covers, update.entity_id, [&](CoverEntity& c) {
            c.name = friendly;
            c.position = pos;
            c.state = update.state;
        })) {
        return false;
    }
    covers.push_back(CoverEntity{update.entity_id, friendly, area, pos, update.state});
    return true;
}

bool upsert_climate(
    std::vector<ClimateEntity>& climates,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area
) {
    const float cur = static_cast<float>(util::json_num(attrs, "current_temperature", 0.0));
    const float tgt = static_cast<float>(util::json_num(attrs, "temperature", 20.0));
    const float min_t = static_cast<float>(util::json_num(attrs, "min_temp", 15.0));
    const float max_t = static_cast<float>(util::json_num(attrs, "max_temp", 26.0));
    const std::string preset = util::json_str(attrs, "preset_mode");
    auto h_modes = parse_string_array(attrs, "hvac_modes");
    auto p_modes = parse_string_array(attrs, "preset_modes");

    if (update_if_exists(climates, update.entity_id, [&](ClimateEntity& c) {
            c.name = friendly;
            c.current_temp = cur;
            c.target_temp = tgt;
            c.min_temp = min_t;
            c.max_temp = max_t;
            c.hvac_mode = update.state;
            c.preset_mode = preset;
            if (!h_modes.empty()) c.hvac_modes = std::move(h_modes);
            if (!p_modes.empty()) c.preset_modes = std::move(p_modes);
        })) {
        return false;
    }

    climates.push_back(ClimateEntity{
        update.entity_id, friendly, area, cur, tgt, min_t, max_t, update.state, preset,
        std::move(h_modes), std::move(p_modes)
    });
    return true;
}

bool upsert_alarm(
    std::vector<AlarmEntity>& alarms,
    const ha::HaEntityUpdate& update,
    const std::string& friendly,
    const std::string& area
) {
    if (update_if_exists(alarms, update.entity_id, [&](AlarmEntity& a) {
            a.name = friendly;
            a.state = update.state;
        })) {
        return false;
    }
    alarms.push_back(AlarmEntity{update.entity_id, friendly, area, update.state});
    return true;
}

bool upsert_vacuum(
    std::vector<VacuumEntity>& vacuums,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area
) {
    const int bat = static_cast<int>(util::json_num(attrs, "battery_level", -1.0));
    if (update_if_exists(vacuums, update.entity_id, [&](VacuumEntity& v) {
            v.name = friendly;
            v.state = update.state;
            v.battery_level = bat;
        })) {
        return false;
    }
    vacuums.push_back(VacuumEntity{update.entity_id, friendly, area, update.state, bat});
    return true;
}

bool upsert_lock(
    std::vector<LockEntity>& locks,
    const ha::HaEntityUpdate& update,
    const std::string& friendly,
    const std::string& area
) {
    if (update_if_exists(locks, update.entity_id, [&](LockEntity& l) {
            l.name = friendly;
            l.state = update.state;
        })) {
        return false;
    }
    locks.push_back(LockEntity{update.entity_id, friendly, area, update.state});
    return true;
}

bool upsert_action(
    std::vector<ActionEntity>& actions,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& domain,
    const std::string& friendly,
    const std::string& area
) {
    const bool is_script = (domain == "script");
    const bool available = (update.state != "unavailable" && update.state != "unknown");
    const bool running = is_script && update.state == "on";
    const std::string triggered = util::json_str(attrs, "last_triggered");
    if (update_if_exists(actions, update.entity_id, [&](ActionEntity& a) {
            a.name = friendly;
            a.area_id = area;
            a.is_script = is_script;
            a.available = available;
            a.running = running;
            if (!triggered.empty()) a.last_triggered = triggered;
            else if (!is_script && available) a.last_triggered = update.state;
        })) {
        return false;
    }
    ActionEntity a;
    a.entity_id = update.entity_id;
    a.name = friendly;
    a.area_id = area;
    a.is_script = is_script;
    a.available = available;
    a.running = running;
    a.last_triggered = triggered.empty() && !is_script && available ? update.state : triggered;
    actions.push_back(std::move(a));
    return true;
}

std::pair<bool, bool> upsert_binary_sensor(
    std::vector<BinarySensorEntity>& sensors,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area
) {
    const std::string dc = util::json_str(attrs, "device_class");
    const bool relevant = (dc == "door" || dc == "window" || dc == "garage_door" || dc == "opening" ||
                           dc == "motion" || dc == "occupancy" || dc == "smoke" || dc == "moisture" ||
                           dc == "gas" || dc == "vibration");
    if (!relevant) return {false, false};

    const bool is_on = (update.state == "on");
    if (update_if_exists(sensors, update.entity_id, [&](BinarySensorEntity& s) {
            s.name = friendly;
            s.device_class = dc;
            s.is_on = is_on;
        })) {
        return {false, true};
    }
    sensors.push_back(BinarySensorEntity{update.entity_id, friendly, area, dc, is_on});
    return {true, true};
}

std::pair<bool, bool> upsert_sensor(
    std::unordered_map<std::string, KnownSensor>& known_sensors,
    std::vector<TempSensorEntity>& temp_sensors,
    std::vector<TempSensorEntity>& humidity_sensors,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& ha_friendly,
    const std::string& friendly,
    const std::string& area
) {
    const std::string dev_class = util::json_str(attrs, "device_class");
    const std::string unit = util::json_str(attrs, "unit_of_measurement");
    float raw_val = 0.0f;
    const bool valid_num = util::parse_float_strict(update.state, raw_val);
    known_sensors[update.entity_id] = KnownSensor{friendly, unit, raw_val, valid_num};

    bool structure_changed = false;
    bool values_changed = false;

    // Accept temperature sensors either explicitly typed via device_class or inferred from °C/°F unit.
    const bool is_temp_unit = (unit == "°C" || unit == "C" || unit == "°F" || unit == "F");
    if (valid_num && (dev_class == "temperature" || (dev_class.empty() && is_temp_unit))) {
        if (!update_if_exists(temp_sensors, update.entity_id, [&](TempSensorEntity& s) {
                s.name = friendly;
                s.value = raw_val;
                if (!unit.empty()) s.unit = unit;
            })) {
            temp_sensors.push_back(TempSensorEntity{
                update.entity_id, friendly, area, raw_val, unit.empty() ? "°C" : unit, SensorKind::Temperature
            });
            structure_changed = true;
        }
        values_changed = true;
    }

    // Fallback heuristic for humidity sensors missing device_class: "%" unit + "humid" in id/name.
    const bool is_hum = (dev_class == "humidity") ||
                        (dev_class.empty() && unit == "%" &&
                         (to_lower_ascii(update.entity_id).find("humid") != std::string::npos ||
                          to_lower_ascii(ha_friendly).find("humid") != std::string::npos));
    if (valid_num && is_hum) {
        if (!update_if_exists(humidity_sensors, update.entity_id, [&](TempSensorEntity& h) {
                h.name = friendly;
                h.value = raw_val;
                if (!unit.empty()) h.unit = unit;
            })) {
            humidity_sensors.push_back(TempSensorEntity{
                update.entity_id, friendly, area, raw_val, unit.empty() ? "%" : unit, SensorKind::Humidity
            });
            structure_changed = true;
        }
        values_changed = true;
    }

    return {structure_changed, values_changed};
}

} // namespace app::parser
