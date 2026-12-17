#include "settings_store.hpp"

#include "json_helpers.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>

namespace app {
namespace {

PersistedSettings deserialize_settings_tree(const cJSON* root) {
    PersistedSettings out;
    if (!root) return out;

    if (cJSON* amb = cJSON_GetObjectItemCaseSensitive(root, "ambiance_mode"); cJSON_IsNumber(amb)) {
        out.ambiance_mode = std::clamp(amb->valueint, 0, 2);
    }
    if (cJSON* bri = cJSON_GetObjectItemCaseSensitive(root, "brightness"); cJSON_IsNumber(bri)) {
        out.brightness = std::clamp(bri->valueint, 10, 100);
    }
    if (cJSON* nm = cJSON_GetObjectItemCaseSensitive(root, "night_mode_enabled"); cJSON_IsBool(nm)) {
        out.night_mode_enabled = cJSON_IsTrue(nm);
    }
    if (cJSON* nb = cJSON_GetObjectItemCaseSensitive(root, "night_brightness"); cJSON_IsNumber(nb)) {
        out.night_brightness = std::clamp(nb->valueint, 10, 80);
    }
    if (cJSON* slp = cJSON_GetObjectItemCaseSensitive(root, "sleep_timeout_sec"); cJSON_IsNumber(slp)) {
        out.sleep_timeout_sec = std::max(0, slp->valueint);
    }
    out.settings_pin = util::json_str(root, "settings_pin");
    out.pin_salt = util::json_str(root, "pin_salt");
    out.pin_hash = util::json_str(root, "pin_hash");
    out.ha_url = util::json_str(root, "ha_url");
    out.ha_token = util::json_str(root, "ha_token");
    out.ha_weather_entity = util::json_str(root, "ha_weather_entity");
    out.wifi_ssid = util::json_str(root, "wifi_ssid");
    out.wifi_password = util::json_str(root, "wifi_password");
    out.indoor_temp_entity = util::json_str(root, "indoor_temp_entity");
    out.ui_theme = static_cast<int>(util::json_num(root, "ui_theme", 0.0)) != 0 ? 1 : 0;
    const double raw_mask = util::json_num(root, "bottom_nav_hidden_mask", 0.0);
    out.bottom_nav_hidden_mask = (std::isfinite(raw_mask) && raw_mask >= 0.0)
        ? static_cast<uint32_t>(std::min(raw_mask, static_cast<double>(std::numeric_limits<uint32_t>::max())))
        : 0u;
    out.home_layout_json = util::json_str(root, "home_layout_json");
    out.ota_manifest_url = util::json_str(root, "ota_manifest_url");

    if (cJSON* wps = cJSON_GetObjectItemCaseSensitive(root, "wifi_profiles"); cJSON_IsArray(wps)) {
        cJSON* it = nullptr;
        cJSON_ArrayForEach(it, wps) {
            if (!cJSON_IsObject(it)) continue;
            WifiProfile p;
            p.ssid = util::json_str(it, "ssid");
            p.password = util::json_str(it, "password");
            if (!p.ssid.empty()) out.wifi_profiles.push_back(std::move(p));
        }
    } // keep legacy single credential in wifi_ssid/wifi_password for backward compat

    if (cJSON* hidden = cJSON_GetObjectItemCaseSensitive(root, "hidden_entities"); cJSON_IsArray(hidden)) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, hidden) {
            if (cJSON_IsString(item) && item->valuestring) {
                out.hidden_entities.insert(item->valuestring);
            }
        }
    }
    if (cJSON* cnames = cJSON_GetObjectItemCaseSensitive(root, "custom_names"); cJSON_IsObject(cnames)) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, cnames) {
            if (item->string && cJSON_IsString(item) && item->valuestring && item->valuestring[0] != '\0') {
                out.custom_names[item->string] = item->valuestring;
            }
        }
    }
    return out;
}

} // namespace

PersistedSettings deserialize_settings_json(const std::string& json_text) {
    if (json_text.empty()) return {};
    util::JsonPtr root(cJSON_Parse(json_text.c_str()));
    return deserialize_settings_tree(root.get());
}

bool deserialize_settings_json_strict(const std::string& json_text, PersistedSettings& out) {
    if (json_text.empty()) return false;
    util::JsonPtr root(cJSON_Parse(json_text.c_str()));
    if (!root || !cJSON_IsObject(root.get())) return false;

    static constexpr const char* kKnownKeys[] = {
        "ambiance_mode", "brightness", "night_mode_enabled", "night_brightness",
        "sleep_timeout_sec", "settings_pin", "pin_salt", "pin_hash", "ha_url", "ha_token", "ha_weather_entity",
        "wifi_ssid", "wifi_password", "wifi_profiles", "indoor_temp_entity",
        "hidden_entities", "custom_names", "ui_theme", "bottom_nav_hidden_mask", "home_layout_json", "ota_manifest_url",
    };
    bool has_known_key = false;
    for (const char* key : kKnownKeys) {
        if (cJSON_GetObjectItemCaseSensitive(root.get(), key)) {
            has_known_key = true;
            break;
        }
    }
    if (!has_known_key) return false;
    out = deserialize_settings_tree(root.get());
    return true;
}

std::string serialize_settings_json(const PersistedSettings& settings, bool include_secrets) {
    util::JsonPtr root(cJSON_CreateObject());
    cJSON_AddNumberToObject(root.get(), "ambiance_mode", std::clamp(settings.ambiance_mode, 0, 2));
    cJSON_AddNumberToObject(root.get(), "brightness", std::clamp(settings.brightness, 10, 100));
    cJSON_AddBoolToObject(root.get(), "night_mode_enabled", settings.night_mode_enabled);
    cJSON_AddNumberToObject(root.get(), "night_brightness", std::clamp(settings.night_brightness, 10, 80));
    cJSON_AddNumberToObject(root.get(), "sleep_timeout_sec", std::max(0, settings.sleep_timeout_sec));
    cJSON_AddStringToObject(root.get(), "settings_pin", include_secrets ? settings.settings_pin.c_str() : "");
    cJSON_AddStringToObject(root.get(), "pin_salt", include_secrets ? settings.pin_salt.c_str() : "");
    cJSON_AddStringToObject(root.get(), "pin_hash", include_secrets ? settings.pin_hash.c_str() : "");
    cJSON_AddStringToObject(root.get(), "ha_url", settings.ha_url.c_str());
    cJSON_AddStringToObject(root.get(), "ha_token", include_secrets ? settings.ha_token.c_str() : "");
    cJSON_AddStringToObject(root.get(), "ha_weather_entity", settings.ha_weather_entity.c_str());
    cJSON_AddStringToObject(root.get(), "wifi_ssid", settings.wifi_ssid.c_str());
    cJSON_AddStringToObject(root.get(), "wifi_password", include_secrets ? settings.wifi_password.c_str() : "");
    cJSON_AddStringToObject(root.get(), "indoor_temp_entity", settings.indoor_temp_entity.c_str());
    cJSON_AddNumberToObject(root.get(), "ui_theme", settings.ui_theme ? 1 : 0);
    cJSON_AddNumberToObject(root.get(), "bottom_nav_hidden_mask", static_cast<double>(settings.bottom_nav_hidden_mask));
    cJSON_AddStringToObject(root.get(), "home_layout_json", settings.home_layout_json.c_str());
    cJSON_AddStringToObject(root.get(), "ota_manifest_url", settings.ota_manifest_url.c_str());
    cJSON* wps = cJSON_CreateArray();
    for (const auto& p : settings.wifi_profiles) {
        if (p.ssid.empty()) continue;
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "ssid", p.ssid.c_str());
        cJSON_AddStringToObject(o, "password", include_secrets ? p.password.c_str() : "");
        cJSON_AddItemToArray(wps, o);
    }
    cJSON_AddItemToObject(root.get(), "wifi_profiles", wps);

    cJSON* hidden = cJSON_CreateArray();
    for (const auto& eid : settings.hidden_entities) {
        cJSON_AddItemToArray(hidden, cJSON_CreateString(eid.c_str()));
    }
    cJSON_AddItemToObject(root.get(), "hidden_entities", hidden);

    cJSON* cnames = cJSON_CreateObject();
    for (const auto& [eid, cname] : settings.custom_names) {
        if (!cname.empty()) {
            cJSON_AddStringToObject(cnames, eid.c_str(), cname.c_str());
        }
    }
    cJSON_AddItemToObject(root.get(), "custom_names", cnames);

    char* text = cJSON_PrintUnformatted(root.get());
    if (!text) return {};
    std::string out(text);
    cJSON_free(text);
    return out;
}

SettingsStore::SettingsStore(std::string file_path)
    : file_path_(std::move(file_path)) {}

PersistedSettings SettingsStore::load() const {
    std::ifstream in(file_path_);
    if (!in.is_open()) return {};

    std::ostringstream ss;
    ss << in.rdbuf();
    return deserialize_settings_json(ss.str());
}

bool SettingsStore::save(const PersistedSettings& settings) const {
    const std::string text = serialize_settings_json(settings);
    if (text.empty()) return false;
    return util::write_file_atomic(file_path_, text);
}

bool write_settings_backup(const std::string& path, const PersistedSettings& settings) {
    const std::string json = serialize_settings_json(settings, false);
    if (json.empty()) return false;
    return util::write_file_atomic(path, json);
}

SettingsBackupRead read_settings_backup(const std::string& path, PersistedSettings& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return SettingsBackupRead::IoError;
    std::ostringstream ss;
    ss << in.rdbuf();
    if (!in.good() && !in.eof()) return SettingsBackupRead::IoError;
    if (!deserialize_settings_json_strict(ss.str(), out)) return SettingsBackupRead::InvalidFormat;
    return SettingsBackupRead::Ok;
}

} // namespace app
