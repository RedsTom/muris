#include "device_commands.hpp"

#include "json_helpers.hpp"

#include <algorithm>

namespace app {
namespace {

template <typename T, typename Fn>
void with_entity(std::vector<T>& vec, const std::string& id, Fn&& fn) {
    for (auto& item : vec) {
        if (item.entity_id == id) {
            fn(item);
            return;
        }
    }
}

} // namespace

void DeviceCommandService::toggle_light(std::vector<LightEntity>& lights, const std::string& entity_id) {
    with_entity(lights, entity_id, [&](LightEntity& l) {
        const bool previous = l.is_on;
        l.is_on = !l.is_on;
        changed_ = true;
        if (!dispatch_(l.domain, l.is_on ? "turn_on" : "turn_off", l.entity_id, {})) {
            l.is_on = previous;
        }
    });
}

void DeviceCommandService::set_light_brightness(std::vector<LightEntity>& lights, const std::string& entity_id, int percent) {
    with_entity(lights, entity_id, [&](LightEntity& l) {
        const LightEntity previous = l;
        l.brightness_pct = std::clamp(percent, 0, 100);
        l.is_on = (l.brightness_pct > 0);
        changed_ = true;
        const bool ok = l.is_on
            ? dispatch_(l.domain, "turn_on", l.entity_id, util::json_kv_int("brightness_pct", l.brightness_pct))
            : dispatch_(l.domain, "turn_off", l.entity_id, {});
        if (!ok) l = previous;
    });
}

void DeviceCommandService::set_light_color_temp(std::vector<LightEntity>& lights, const std::string& entity_id, int kelvin) {
    with_entity(lights, entity_id, [&](LightEntity& l) {
        const LightEntity previous = l;
        l.color_temp_kelvin = std::clamp(kelvin, l.min_kelvin, l.max_kelvin);
        l.is_on = true;
        changed_ = true;
        if (!dispatch_(l.domain, "turn_on", l.entity_id, util::json_kv_int("kelvin", l.color_temp_kelvin))) {
            l = previous;
        }
    });
}

void DeviceCommandService::set_light_rgb(std::vector<LightEntity>& lights, const std::string& entity_id, uint8_t r, uint8_t g, uint8_t b) {
    with_entity(lights, entity_id, [&](LightEntity& l) {
        const LightEntity previous = l;
        l.rgb_r = r; l.rgb_g = g; l.rgb_b = b;
        l.is_on = true;
        changed_ = true;
        util::JsonPtr obj(cJSON_CreateObject());
        cJSON* arr = cJSON_CreateArray();
        cJSON_AddItemToArray(arr, cJSON_CreateNumber(r));
        cJSON_AddItemToArray(arr, cJSON_CreateNumber(g));
        cJSON_AddItemToArray(arr, cJSON_CreateNumber(b));
        cJSON_AddItemToObject(obj.get(), "rgb_color", arr);
        if (!dispatch_(l.domain, "turn_on", l.entity_id, util::json_dump(obj.get()))) {
            l = previous;
        }
    });
}

void DeviceCommandService::turn_off_all_lights(
    std::vector<LightEntity>& lights,
    const std::function<bool(const std::string&)>& is_hidden
) {
    for (auto& l : lights) {
        if (!l.is_on) continue;
        if (is_hidden && is_hidden(l.entity_id)) continue;
        const bool previous = l.is_on;
        l.is_on = false;
        changed_ = true;
        if (!dispatch_(l.domain, "turn_off", l.entity_id, {})) {
            l.is_on = previous;
        }
    }
}

void DeviceCommandService::send_cover_command(std::vector<CoverEntity>& covers, const std::string& entity_id, CoverCommand cmd, int position) {
    with_entity(covers, entity_id, [&](CoverEntity& c) {
        const CoverEntity previous = c;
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
                data_json = util::json_kv_int("position", c.position);
                break;
        }
        changed_ = true;
        if (!dispatch_("cover", service, c.entity_id, data_json)) {
            c = previous;
        }
    });
}

void DeviceCommandService::adjust_climate_temp(std::vector<ClimateEntity>& climates, const std::string& entity_id, float delta) {
    with_entity(climates, entity_id, [&](ClimateEntity& c) {
        const ClimateEntity previous = c;
        c.target_temp = std::clamp(c.target_temp + delta, c.min_temp, c.max_temp);
        changed_ = true;
        if (!dispatch_("climate", "set_temperature", c.entity_id, util::json_kv_float("temperature", c.target_temp))) {
            c = previous;
        }
    });
}

void DeviceCommandService::set_climate_temp(std::vector<ClimateEntity>& climates, const std::string& entity_id, float target_temp) {
    with_entity(climates, entity_id, [&](ClimateEntity& c) {
        const ClimateEntity previous = c;
        c.target_temp = std::clamp(target_temp, c.min_temp, c.max_temp);
        changed_ = true;
        if (!dispatch_("climate", "set_temperature", c.entity_id, util::json_kv_float("temperature", c.target_temp))) {
            c = previous;
        }
    });
}

void DeviceCommandService::toggle_climate_mode(std::vector<ClimateEntity>& climates, const std::string& entity_id) {
    with_entity(climates, entity_id, [&](ClimateEntity& c) {
        const ClimateEntity previous = c;
        std::string next = (c.hvac_mode == "off") ? "heat" : "off";
        if (c.hvac_mode == "off" && !c.hvac_modes.empty()) {
            for (const auto& m : c.hvac_modes) {
                if (m != "off") { next = m; break; }
            }
        }
        c.hvac_mode = next;
        changed_ = true;
        if (!dispatch_("climate", "set_hvac_mode", c.entity_id, util::json_kv_str("hvac_mode", c.hvac_mode))) {
            c = previous;
        }
    });
}

void DeviceCommandService::set_climate_hvac_mode(std::vector<ClimateEntity>& climates, const std::string& entity_id, const std::string& mode) {
    with_entity(climates, entity_id, [&](ClimateEntity& c) {
        const std::string previous = c.hvac_mode;
        c.hvac_mode = mode;
        changed_ = true;
        if (!dispatch_("climate", "set_hvac_mode", c.entity_id, util::json_kv_str("hvac_mode", mode))) {
            c.hvac_mode = previous;
        }
    });
}

void DeviceCommandService::set_climate_preset_mode(std::vector<ClimateEntity>& climates, const std::string& entity_id, const std::string& preset) {
    with_entity(climates, entity_id, [&](ClimateEntity& c) {
        const std::string previous = c.preset_mode;
        c.preset_mode = preset;
        changed_ = true;
        if (!dispatch_("climate", "set_preset_mode", c.entity_id, util::json_kv_str("preset_mode", preset))) {
            c.preset_mode = previous;
        }
    });
}

void DeviceCommandService::send_alarm_command(std::vector<AlarmEntity>& alarms, const std::string& entity_id, const std::string& service, const std::string& code) {
    with_entity(alarms, entity_id, [&](AlarmEntity& a) {
        const std::string previous = a.state;
        if (service == "alarm_disarm") a.state = "disarmed";
        else if (service == "alarm_arm_night") a.state = "armed_night";
        else if (service == "alarm_arm_away") a.state = "armed_away";
        changed_ = true;
        const std::string data_json = code.empty() ? std::string{} : util::json_kv_str("code", code);
        if (!dispatch_("alarm_control_panel", service, a.entity_id, data_json)) {
            a.state = previous;
        }
    });
}

void DeviceCommandService::send_vacuum_command(std::vector<VacuumEntity>& vacuums, const std::string& entity_id, const std::string& service) {
    with_entity(vacuums, entity_id, [&](VacuumEntity& v) {
        const std::string previous = v.state;
        if (service == "start") v.state = "cleaning";
        else if (service == "pause") v.state = "paused";
        else if (service == "return_to_base") v.state = "returning";
        changed_ = true;
        if (!dispatch_("vacuum", service, v.entity_id, {})) {
            v.state = previous;
        }
    });
}

void DeviceCommandService::clean_vacuum_rooms(std::vector<VacuumEntity>& vacuums, const std::string& entity_id, const std::vector<std::string>& room_ids) {
    if (room_ids.empty()) return;
    with_entity(vacuums, entity_id, [&](VacuumEntity& v) {
        const std::string previous = v.state;
        v.state = "cleaning";
        changed_ = true;
        // Standard Roborock / Xiaomi Miio room-cleaning command payload.
        util::JsonPtr obj(cJSON_CreateObject());
        cJSON_AddStringToObject(obj.get(), "command", "app_segment_clean");
        cJSON* params = cJSON_CreateArray();
        for (const auto& id : room_ids) {
            cJSON_AddItemToArray(params, cJSON_CreateString(id.c_str()));
        }
        cJSON_AddItemToObject(obj.get(), "params", params);
        if (!dispatch_("vacuum", "send_command", v.entity_id, util::json_dump(obj.get()))) {
            v.state = previous;
        }
    });
}

void DeviceCommandService::send_lock_command(std::vector<LockEntity>& locks, const std::string& entity_id, bool lock) {
    with_entity(locks, entity_id, [&](LockEntity& l) {
        const std::string previous = l.state;
        l.state = lock ? "locked" : "unlocked";
        changed_ = true;
        if (!dispatch_("lock", lock ? "lock" : "unlock", l.entity_id, {})) {
            l.state = previous;
        }
    });
}

} // namespace app
