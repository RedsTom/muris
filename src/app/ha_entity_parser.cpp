#include "ha_entity_parser.hpp"

#include "i18n.hpp"
#include "json_helpers.hpp"

#include <algorithm>
#include <array>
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

bool is_supported_domain(std::string_view entity_id) {
    const std::string_view domain = util::entity_domain(entity_id);
    return domain == "light" || domain == "switch" || domain == "cover" || domain == "lock" ||
           domain == "binary_sensor" || domain == "climate" || domain == "alarm_control_panel" ||
           domain == "vacuum" || domain == "sensor" || domain == "weather" || domain == "sun" ||
           domain == "scene" || domain == "script";
}

bool is_kept_attribute_key(std::string_view key) {
    static constexpr std::array<std::string_view, 22> kSortedKeys = {
        "battery_level",
        "brightness",
        "color_temp",
        "color_temp_kelvin",
        "current_position",
        "current_temperature",
        "device_class",
        "friendly_name",
        "hvac_modes",
        "last_triggered",
        "max_color_temp_kelvin",
        "max_mireds",
        "max_temp",
        "min_color_temp_kelvin",
        "min_mireds",
        "min_temp",
        "preset_mode",
        "preset_modes",
        "rgb_color",
        "supported_color_modes",
        "temperature",
        "unit_of_measurement",
    };
    return std::binary_search(kSortedKeys.begin(), kSortedKeys.end(), key);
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
    std::string_view domain,
    const std::string& friendly,
    const std::string& area,
    bool* out_changed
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

    bool changed = false;
    if (update_if_exists(lights, update.entity_id, [&](LightEntity& l) {
            auto set_val = [&](auto& field, const auto& val) {
                if (field != val) { field = val; changed = true; }
            };
            set_val(l.name, friendly);
            set_val(l.area_id, area);
            if (l.domain != domain) { l.domain.assign(domain); changed = true; }
            set_val(l.is_on, is_on);
            if (has_bri) {
                set_val(l.supports_brightness, true);
                if (is_on) set_val(l.brightness_pct, bri_pct);
            }
            if (has_ct) {
                set_val(l.supports_color_temp, true);
                set_val(l.min_kelvin, min_k);
                set_val(l.max_kelvin, max_k);
                if (is_on) set_val(l.color_temp_kelvin, ct_kelvin);
            }
            if (has_rgb) {
                set_val(l.supports_rgb, true);
                if (is_on) {
                    set_val(l.rgb_r, r);
                    set_val(l.rgb_g, g);
                    set_val(l.rgb_b, b);
                }
            }
        })) {
        if (out_changed) *out_changed = changed;
        return false;
    }

    lights.push_back(LightEntity{
        update.entity_id, friendly, area, std::string(domain), is_on, has_bri, bri_pct,
        has_ct, ct_kelvin, min_k, max_k, has_rgb, r, g, b
    });
    if (out_changed) *out_changed = true;
    return true;
}

bool upsert_cover(
    std::vector<CoverEntity>& covers,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area,
    bool* out_changed
) {
    const int fallback_pos = (update.state == "closed") ? 0 : 100;
    const int pos = static_cast<int>(util::json_num(attrs, "current_position", fallback_pos));
    bool changed = false;
    if (update_if_exists(covers, update.entity_id, [&](CoverEntity& c) {
            if (c.name != friendly) { c.name = friendly; changed = true; }
            if (c.area_id != area) { c.area_id = area; changed = true; }
            if (c.position != pos) { c.position = pos; changed = true; }
            if (c.state != update.state) { c.state = update.state; changed = true; }
        })) {
        if (out_changed) *out_changed = changed;
        return false;
    }
    covers.push_back(CoverEntity{update.entity_id, friendly, area, pos, update.state});
    if (out_changed) *out_changed = true;
    return true;
}

bool upsert_climate(
    std::vector<ClimateEntity>& climates,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area,
    bool* out_changed
) {
    const float cur = static_cast<float>(util::json_num(attrs, "current_temperature", 0.0));
    const float tgt = static_cast<float>(util::json_num(attrs, "temperature", 20.0));
    const float min_t = static_cast<float>(util::json_num(attrs, "min_temp", 15.0));
    const float max_t = static_cast<float>(util::json_num(attrs, "max_temp", 26.0));
    const std::string preset = util::json_str(attrs, "preset_mode");
    auto h_modes = parse_string_array(attrs, "hvac_modes");
    auto p_modes = parse_string_array(attrs, "preset_modes");

    bool changed = false;
    if (update_if_exists(climates, update.entity_id, [&](ClimateEntity& c) {
            auto set_val = [&](auto& field, const auto& val) {
                if (field != val) { field = val; changed = true; }
            };
            set_val(c.name, friendly);
            set_val(c.area_id, area);
            set_val(c.current_temp, cur);
            set_val(c.target_temp, tgt);
            set_val(c.min_temp, min_t);
            set_val(c.max_temp, max_t);
            set_val(c.hvac_mode, update.state);
            set_val(c.preset_mode, preset);
            if (!h_modes.empty() && c.hvac_modes != h_modes) {
                c.hvac_modes = std::move(h_modes);
                changed = true;
            }
            if (!p_modes.empty() && c.preset_modes != p_modes) {
                c.preset_modes = std::move(p_modes);
                changed = true;
            }
        })) {
        if (out_changed) *out_changed = changed;
        return false;
    }

    climates.push_back(ClimateEntity{
        update.entity_id, friendly, area, cur, tgt, min_t, max_t, update.state, preset,
        std::move(h_modes), std::move(p_modes)
    });
    if (out_changed) *out_changed = true;
    return true;
}

bool upsert_alarm(
    std::vector<AlarmEntity>& alarms,
    const ha::HaEntityUpdate& update,
    const std::string& friendly,
    const std::string& area,
    bool* out_changed
) {
    bool changed = false;
    if (update_if_exists(alarms, update.entity_id, [&](AlarmEntity& a) {
            if (a.name != friendly) { a.name = friendly; changed = true; }
            if (a.area_id != area) { a.area_id = area; changed = true; }
            if (a.state != update.state) { a.state = update.state; changed = true; }
        })) {
        if (out_changed) *out_changed = changed;
        return false;
    }
    alarms.push_back(AlarmEntity{update.entity_id, friendly, area, update.state});
    if (out_changed) *out_changed = true;
    return true;
}

bool upsert_vacuum(
    std::vector<VacuumEntity>& vacuums,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area,
    bool* out_changed
) {
    const int bat = static_cast<int>(util::json_num(attrs, "battery_level", -1.0));
    bool changed = false;
    if (update_if_exists(vacuums, update.entity_id, [&](VacuumEntity& v) {
            if (v.name != friendly) { v.name = friendly; changed = true; }
            if (v.area_id != area) { v.area_id = area; changed = true; }
            if (v.state != update.state) { v.state = update.state; changed = true; }
            if (v.battery_level != bat) { v.battery_level = bat; changed = true; }
        })) {
        if (out_changed) *out_changed = changed;
        return false;
    }
    vacuums.push_back(VacuumEntity{update.entity_id, friendly, area, update.state, bat});
    if (out_changed) *out_changed = true;
    return true;
}

bool upsert_lock(
    std::vector<LockEntity>& locks,
    const ha::HaEntityUpdate& update,
    const std::string& friendly,
    const std::string& area,
    bool* out_changed
) {
    bool changed = false;
    if (update_if_exists(locks, update.entity_id, [&](LockEntity& l) {
            if (l.name != friendly) { l.name = friendly; changed = true; }
            if (l.area_id != area) { l.area_id = area; changed = true; }
            if (l.state != update.state) { l.state = update.state; changed = true; }
        })) {
        if (out_changed) *out_changed = changed;
        return false;
    }
    locks.push_back(LockEntity{update.entity_id, friendly, area, update.state});
    if (out_changed) *out_changed = true;
    return true;
}

bool upsert_action(
    std::vector<ActionEntity>& actions,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    std::string_view domain,
    const std::string& friendly,
    const std::string& area,
    bool* out_changed
) {
    const bool is_script = (domain == "script");
    const bool available = (update.state != "unavailable" && update.state != "unknown");
    const bool running = is_script && update.state == "on";
    const std::string triggered = util::json_str(attrs, "last_triggered");
    bool changed = false;
    if (update_if_exists(actions, update.entity_id, [&](ActionEntity& a) {
            auto set_val = [&](auto& field, const auto& val) {
                if (field != val) { field = val; changed = true; }
            };
            set_val(a.name, friendly);
            set_val(a.area_id, area);
            set_val(a.is_script, is_script);
            set_val(a.available, available);
            set_val(a.running, running);
            if (!triggered.empty()) {
                set_val(a.last_triggered, triggered);
            } else if (!is_script && available) {
                set_val(a.last_triggered, update.state);
            }
        })) {
        if (out_changed) *out_changed = changed;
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
    if (out_changed) *out_changed = true;
    return true;
}

std::pair<bool, bool> upsert_binary_sensor(
    std::vector<BinarySensorEntity>& sensors,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area,
    bool* out_changed
) {
    const std::string dc = util::json_str(attrs, "device_class");
    const bool relevant = (dc == "door" || dc == "window" || dc == "garage_door" || dc == "opening" ||
                           dc == "motion" || dc == "occupancy" || dc == "smoke" || dc == "moisture" ||
                           dc == "gas" || dc == "vibration");
    if (!relevant) {
        if (out_changed) *out_changed = false;
        return {false, false};
    }

    const bool is_on = (update.state == "on");
    bool changed = false;
    if (update_if_exists(sensors, update.entity_id, [&](BinarySensorEntity& s) {
            if (s.name != friendly) { s.name = friendly; changed = true; }
            if (s.area_id != area) { s.area_id = area; changed = true; }
            if (s.device_class != dc) { s.device_class = dc; changed = true; }
            if (s.is_on != is_on) { s.is_on = is_on; changed = true; }
        })) {
        if (out_changed) *out_changed = changed;
        return {false, true};
    }
    sensors.push_back(BinarySensorEntity{update.entity_id, friendly, area, dc, is_on});
    if (out_changed) *out_changed = true;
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
                if (s.name != friendly) { s.name = friendly; values_changed = true; }
                if (s.area_id != area) { s.area_id = area; values_changed = true; }
                if (s.value != raw_val) { s.value = raw_val; values_changed = true; }
                if (!unit.empty() && s.unit != unit) { s.unit = unit; values_changed = true; }
            })) {
            temp_sensors.push_back(TempSensorEntity{
                update.entity_id, friendly, area, raw_val, unit.empty() ? "°C" : unit, SensorKind::Temperature
            });
            structure_changed = true;
            values_changed = true;
        }
    }

    // Fallback heuristic for humidity sensors missing device_class: "%" unit + "humid" in id/name.
    const bool is_hum = (dev_class == "humidity") ||
                        (dev_class.empty() && unit == "%" &&
                         (to_lower_ascii(update.entity_id).find("humid") != std::string::npos ||
                          to_lower_ascii(ha_friendly).find("humid") != std::string::npos));
    if (valid_num && is_hum) {
        if (!update_if_exists(humidity_sensors, update.entity_id, [&](TempSensorEntity& h) {
                if (h.name != friendly) { h.name = friendly; values_changed = true; }
                if (h.area_id != area) { h.area_id = area; values_changed = true; }
                if (h.value != raw_val) { h.value = raw_val; values_changed = true; }
                if (!unit.empty() && h.unit != unit) { h.unit = unit; values_changed = true; }
            })) {
            humidity_sensors.push_back(TempSensorEntity{
                update.entity_id, friendly, area, raw_val, unit.empty() ? "%" : unit, SensorKind::Humidity
            });
            structure_changed = true;
            values_changed = true;
        }
    }

    return {structure_changed, values_changed};
}

} // namespace app::parser
