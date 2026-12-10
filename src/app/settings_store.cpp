#include "settings_store.hpp"

#if __has_include(<cjson/cJSON.h>)
#include <cjson/cJSON.h>
#else
#include "cJSON.h"
#endif

#include <fstream>
#include <memory>
#include <sstream>

namespace app {
namespace {

struct CJsonDeleter {
    void operator()(cJSON* ptr) const { cJSON_Delete(ptr); }
};
using JsonPtr = std::unique_ptr<cJSON, CJsonDeleter>;

} // namespace

SettingsStore::SettingsStore(std::string file_path)
    : file_path_(std::move(file_path)) {}

PersistedSettings SettingsStore::load() const {
    PersistedSettings out;
    std::ifstream in(file_path_);
    if (!in.is_open()) return out;

    std::ostringstream ss;
    ss << in.rdbuf();
    JsonPtr root(cJSON_Parse(ss.str().c_str()));
    if (!root) return out;

    if (cJSON* amb = cJSON_GetObjectItemCaseSensitive(root.get(), "ambiance_mode"); cJSON_IsNumber(amb)) {
        out.ambiance_mode = amb->valueint;
    }
    if (cJSON* bri = cJSON_GetObjectItemCaseSensitive(root.get(), "brightness"); cJSON_IsNumber(bri)) {
        out.brightness = bri->valueint;
    }
    if (cJSON* slp = cJSON_GetObjectItemCaseSensitive(root.get(), "sleep_timeout_sec"); cJSON_IsNumber(slp)) {
        out.sleep_timeout_sec = slp->valueint;
    }
    if (cJSON* ssid = cJSON_GetObjectItemCaseSensitive(root.get(), "wifi_ssid"); cJSON_IsString(ssid) && ssid->valuestring) {
        out.wifi_ssid = ssid->valuestring;
    }
    if (cJSON* pass = cJSON_GetObjectItemCaseSensitive(root.get(), "wifi_password"); cJSON_IsString(pass) && pass->valuestring) {
        out.wifi_password = pass->valuestring;
    }
    if (cJSON* ind = cJSON_GetObjectItemCaseSensitive(root.get(), "indoor_temp_entity"); cJSON_IsString(ind) && ind->valuestring) {
        out.indoor_temp_entity = ind->valuestring;
    }
    if (cJSON* hidden = cJSON_GetObjectItemCaseSensitive(root.get(), "hidden_entities"); cJSON_IsArray(hidden)) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, hidden) {
            if (cJSON_IsString(item) && item->valuestring) {
                out.hidden_entities.insert(item->valuestring);
            }
        }
    }
    if (cJSON* cnames = cJSON_GetObjectItemCaseSensitive(root.get(), "custom_names"); cJSON_IsObject(cnames)) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, cnames) {
            if (item->string && cJSON_IsString(item) && item->valuestring && item->valuestring[0] != '\0') {
                out.custom_names[item->string] = item->valuestring;
            }
        }
    }
    return out;
}

bool SettingsStore::save(const PersistedSettings& settings) const {
    JsonPtr root(cJSON_CreateObject());
    cJSON_AddNumberToObject(root.get(), "ambiance_mode", settings.ambiance_mode);
    cJSON_AddNumberToObject(root.get(), "brightness", settings.brightness);
    cJSON_AddNumberToObject(root.get(), "sleep_timeout_sec", settings.sleep_timeout_sec);
    cJSON_AddStringToObject(root.get(), "wifi_ssid", settings.wifi_ssid.c_str());
    cJSON_AddStringToObject(root.get(), "wifi_password", settings.wifi_password.c_str());
    cJSON_AddStringToObject(root.get(), "indoor_temp_entity", settings.indoor_temp_entity.c_str());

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

    char* text = cJSON_Print(root.get());
    if (!text) return false;

    std::ofstream out(file_path_, std::ios::trunc);
    const bool ok = out.is_open();
    if (ok) out << text;
    cJSON_free(text);
    return ok;
}

} // namespace app
