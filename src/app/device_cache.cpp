#include "device_cache.hpp"

#include "json_helpers.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace app {
namespace {

uint8_t clamp_u8(double v, uint8_t fallback = 255) {
    if (!std::isfinite(v)) return fallback;
    return static_cast<uint8_t>(std::clamp(v, 0.0, 255.0));
}

} // namespace

FileDeviceCacheStore::FileDeviceCacheStore(std::string path) : path_(std::move(path)) {}

std::string FileDeviceCacheStore::load_raw() const {
    std::FILE* f = std::fopen(path_.c_str(), "rb");
    if (!f) return {};
    std::string out;
    char buf[1024];
    std::size_t n = 0;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        out.append(buf, n);
    }
    std::fclose(f);
    return out;
}

bool FileDeviceCacheStore::save_raw(const std::string& json) const {
    return util::write_file_atomic(path_, json);
}

std::string serialize_device_cache(const DeviceCacheSnapshot& snap) {
    util::JsonPtr root(cJSON_CreateObject());
    cJSON_AddNumberToObject(root.get(), "v", 1);

    auto* areas_arr = cJSON_AddArrayToObject(root.get(), "areas");
    for (const auto& a : snap.areas) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", a.area_id.c_str());
        cJSON_AddStringToObject(o, "n", a.name.c_str());
        cJSON_AddItemToArray(areas_arr, o);
    }

    auto* hidden_arr = cJSON_AddArrayToObject(root.get(), "hid");
    for (const auto& h : snap.ha_hidden_entities) {
        cJSON_AddItemToArray(hidden_arr, cJSON_CreateString(h.c_str()));
    }

    auto* lights_arr = cJSON_AddArrayToObject(root.get(), "l");
    for (const auto& l : snap.lights) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", l.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", l.name.c_str());
        if (!l.area_id.empty()) cJSON_AddStringToObject(o, "a", l.area_id.c_str());
        if (l.domain != "light") cJSON_AddStringToObject(o, "d", l.domain.c_str());
        cJSON_AddBoolToObject(o, "on", l.is_on);
        if (l.supports_brightness) {
            cJSON_AddBoolToObject(o, "sb", true);
            cJSON_AddNumberToObject(o, "b", l.brightness_pct);
        }
        if (l.supports_color_temp) {
            cJSON_AddBoolToObject(o, "sc", true);
            cJSON_AddNumberToObject(o, "ct", l.color_temp_kelvin);
            cJSON_AddNumberToObject(o, "mink", l.min_kelvin);
            cJSON_AddNumberToObject(o, "maxk", l.max_kelvin);
        }
        if (l.supports_rgb) {
            cJSON_AddBoolToObject(o, "sr", true);
            cJSON_AddNumberToObject(o, "rgb_r", l.rgb_r);
            cJSON_AddNumberToObject(o, "rgb_g", l.rgb_g);
            cJSON_AddNumberToObject(o, "rgb_b", l.rgb_b);
        }
        cJSON_AddItemToArray(lights_arr, o);
    }

    auto* covers_arr = cJSON_AddArrayToObject(root.get(), "c");
    for (const auto& c : snap.covers) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", c.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", c.name.c_str());
        if (!c.area_id.empty()) cJSON_AddStringToObject(o, "a", c.area_id.c_str());
        cJSON_AddNumberToObject(o, "p", c.position);
        cJSON_AddStringToObject(o, "s", c.state.c_str());
        cJSON_AddItemToArray(covers_arr, o);
    }

    auto* locks_arr = cJSON_AddArrayToObject(root.get(), "k");
    for (const auto& k : snap.locks) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", k.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", k.name.c_str());
        if (!k.area_id.empty()) cJSON_AddStringToObject(o, "a", k.area_id.c_str());
        cJSON_AddStringToObject(o, "s", k.state.c_str());
        cJSON_AddItemToArray(locks_arr, o);
    }

    auto* bs_arr = cJSON_AddArrayToObject(root.get(), "bs");
    for (const auto& b : snap.binary_sensors) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", b.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", b.name.c_str());
        if (!b.area_id.empty()) cJSON_AddStringToObject(o, "a", b.area_id.c_str());
        if (!b.device_class.empty()) cJSON_AddStringToObject(o, "dc", b.device_class.c_str());
        cJSON_AddBoolToObject(o, "on", b.is_on);
        cJSON_AddItemToArray(bs_arr, o);
    }

    auto* cl_arr = cJSON_AddArrayToObject(root.get(), "cl");
    for (const auto& c : snap.climates) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", c.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", c.name.c_str());
        if (!c.area_id.empty()) cJSON_AddStringToObject(o, "a", c.area_id.c_str());
        cJSON_AddNumberToObject(o, "ct", c.current_temp);
        cJSON_AddNumberToObject(o, "tt", c.target_temp);
        cJSON_AddNumberToObject(o, "mint", c.min_temp);
        cJSON_AddNumberToObject(o, "maxt", c.max_temp);
        if (!c.hvac_mode.empty()) cJSON_AddStringToObject(o, "m", c.hvac_mode.c_str());
        if (!c.preset_mode.empty()) cJSON_AddStringToObject(o, "pm", c.preset_mode.c_str());
        if (!c.hvac_modes.empty()) {
            auto* hm = cJSON_AddArrayToObject(o, "hms");
            for (const auto& m : c.hvac_modes) cJSON_AddItemToArray(hm, cJSON_CreateString(m.c_str()));
        }
        if (!c.preset_modes.empty()) {
            auto* pm = cJSON_AddArrayToObject(o, "pms");
            for (const auto& p : c.preset_modes) cJSON_AddItemToArray(pm, cJSON_CreateString(p.c_str()));
        }
        cJSON_AddItemToArray(cl_arr, o);
    }

    auto* al_arr = cJSON_AddArrayToObject(root.get(), "al");
    for (const auto& a : snap.alarms) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", a.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", a.name.c_str());
        if (!a.area_id.empty()) cJSON_AddStringToObject(o, "a", a.area_id.c_str());
        cJSON_AddStringToObject(o, "s", a.state.c_str());
        cJSON_AddItemToArray(al_arr, o);
    }

    auto* vac_arr = cJSON_AddArrayToObject(root.get(), "v");
    for (const auto& v : snap.vacuums) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", v.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", v.name.c_str());
        if (!v.area_id.empty()) cJSON_AddStringToObject(o, "a", v.area_id.c_str());
        cJSON_AddStringToObject(o, "s", v.state.c_str());
        cJSON_AddNumberToObject(o, "bat", v.battery_level);
        cJSON_AddItemToArray(vac_arr, o);
    }

    auto* act_arr = cJSON_AddArrayToObject(root.get(), "act");
    for (const auto& a : snap.actions) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", a.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", a.name.c_str());
        if (!a.area_id.empty()) cJSON_AddStringToObject(o, "a", a.area_id.c_str());
        if (a.is_script) cJSON_AddBoolToObject(o, "sc", true);
        cJSON_AddBoolToObject(o, "av", a.available);
        if (a.running) cJSON_AddBoolToObject(o, "rn", true);
        if (!a.last_triggered.empty()) cJSON_AddStringToObject(o, "lt", a.last_triggered.c_str());
        cJSON_AddItemToArray(act_arr, o);
    }

    auto* t_arr = cJSON_AddArrayToObject(root.get(), "t");
    for (const auto& t : snap.temp_sensors) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", t.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", t.name.c_str());
        if (!t.area_id.empty()) cJSON_AddStringToObject(o, "a", t.area_id.c_str());
        cJSON_AddNumberToObject(o, "val", t.value);
        cJSON_AddStringToObject(o, "u", t.unit.c_str());
        cJSON_AddItemToArray(t_arr, o);
    }

    auto* h_arr = cJSON_AddArrayToObject(root.get(), "h");
    for (const auto& h : snap.humidity_sensors) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", h.entity_id.c_str());
        cJSON_AddStringToObject(o, "n", h.name.c_str());
        if (!h.area_id.empty()) cJSON_AddStringToObject(o, "a", h.area_id.c_str());
        cJSON_AddNumberToObject(o, "val", h.value);
        cJSON_AddItemToArray(h_arr, o);
    }

    return util::json_dump(root.get());
}

bool deserialize_device_cache(const std::string& json_text, DeviceCacheSnapshot& out) {
    out = DeviceCacheSnapshot{};
    if (json_text.empty()) return false;

    util::JsonPtr root(cJSON_Parse(json_text.c_str()));
    if (!root || !cJSON_IsObject(root.get())) return false;
    const cJSON* version = cJSON_GetObjectItemCaseSensitive(root.get(), "v");
    if (!cJSON_IsNumber(version) || version->valueint != 1) return false;

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "areas"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            AreaInfo a;
            a.area_id = util::json_str(item, "id");
            a.name = util::json_str(item, "n", a.area_id.c_str());
            if (!a.area_id.empty()) out.areas.push_back(std::move(a));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "hid"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            if (cJSON_IsString(item) && item->valuestring) {
                out.ha_hidden_entities.insert(item->valuestring);
            }
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "l"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            LightEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.domain = util::json_str(item, "d", "light");
            e.is_on = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "on"));
            e.supports_brightness = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "sb"));
            e.brightness_pct = static_cast<int>(util::json_num(item, "b", e.is_on ? 100.0 : 0.0));
            e.supports_color_temp = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "sc"));
            e.color_temp_kelvin = static_cast<int>(util::json_num(item, "ct", 3500.0));
            e.min_kelvin = static_cast<int>(util::json_num(item, "mink", 2200.0));
            e.max_kelvin = static_cast<int>(util::json_num(item, "maxk", 6500.0));
            e.supports_rgb = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "sr"));
            e.rgb_r = clamp_u8(util::json_num(item, "rgb_r", 255.0));
            e.rgb_g = clamp_u8(util::json_num(item, "rgb_g", 255.0));
            e.rgb_b = clamp_u8(util::json_num(item, "rgb_b", 255.0));
            out.lights.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "c"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            CoverEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.position = static_cast<int>(util::json_num(item, "p", 0.0));
            e.state = util::json_str(item, "s", "closed");
            out.covers.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "k"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            LockEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.state = util::json_str(item, "s", "locked");
            out.locks.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "bs"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            BinarySensorEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.device_class = util::json_str(item, "dc");
            e.is_on = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "on"));
            out.binary_sensors.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "cl"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            ClimateEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.current_temp = static_cast<float>(util::json_num(item, "ct", 20.0));
            e.target_temp = static_cast<float>(util::json_num(item, "tt", 20.0));
            e.min_temp = static_cast<float>(util::json_num(item, "mint", 15.0));
            e.max_temp = static_cast<float>(util::json_num(item, "maxt", 26.0));
            e.hvac_mode = util::json_str(item, "m", "off");
            e.preset_mode = util::json_str(item, "pm");
            auto read_list = [&](const char* key, std::vector<std::string>& out_vec) {
                if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(item, key); cJSON_IsArray(arr)) {
                    const cJSON* it = nullptr;
                    cJSON_ArrayForEach(it, arr) {
                        if (cJSON_IsString(it) && it->valuestring) out_vec.emplace_back(it->valuestring);
                    }
                }
            };
            read_list("hms", e.hvac_modes);
            read_list("pms", e.preset_modes);
            out.climates.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "al"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            AlarmEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.state = util::json_str(item, "s", "disarmed");
            out.alarms.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "v"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            VacuumEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.state = util::json_str(item, "s", "docked");
            e.battery_level = static_cast<int>(util::json_num(item, "bat", -1.0));
            out.vacuums.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "act"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            ActionEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.is_script = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "sc"));
            e.available = !cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(item, "av"));
            e.running = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "rn"));
            e.last_triggered = util::json_str(item, "lt");
            out.actions.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "t"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            TempSensorEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.value = static_cast<float>(util::json_num(item, "val", 0.0));
            e.unit = util::json_str(item, "u", "°C");
            e.kind = SensorKind::Temperature;
            out.temp_sensors.push_back(std::move(e));
        }
    }

    if (const cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "h"); cJSON_IsArray(arr)) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, arr) {
            TempSensorEntity e;
            e.entity_id = util::json_str(item, "id");
            if (e.entity_id.empty()) continue;
            e.name = util::json_str(item, "n", e.entity_id.c_str());
            e.area_id = util::json_str(item, "a", kUnassignedAreaId);
            e.value = static_cast<float>(util::json_num(item, "val", 0.0));
            e.unit = "%";
            e.kind = SensorKind::Humidity;
            out.humidity_sensors.push_back(std::move(e));
        }
    }

    return !out.empty();
}

} // namespace app
