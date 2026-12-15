#include "settings_store_nvs.hpp"

#include <string>
#include "esp_log.h"
#include "nvs.h"

namespace fw {

namespace {
constexpr const char* kTag = "settings_nvs";
constexpr const char* kNamespace = "muris";
constexpr const char* kKey = "settings_json";
}

app::PersistedSettings NvsSettingsStore::load() const {
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNamespace, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        if (err != ESP_ERR_NVS_NOT_FOUND) {
            ESP_LOGW(kTag, "nvs_open(RO) failed: %s", esp_err_to_name(err));
        }
        return {};
    }

    size_t required_size = 0;
    err = nvs_get_blob(handle, kKey, nullptr, &required_size);
    if (err != ESP_OK || required_size == 0) {
        nvs_close(handle);
        return {};
    }

    std::string json(required_size, '\0');
    err = nvs_get_blob(handle, kKey, json.data(), &required_size);
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "nvs_get_blob failed: %s", esp_err_to_name(err));
        return {};
    }

    return app::deserialize_settings_json(json);
}

bool NvsSettingsStore::save(const app::PersistedSettings& settings) const {
    const std::string json = app::serialize_settings_json(settings);

    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "nvs_open(RW) failed: %s", esp_err_to_name(err));
        return false;
    }

    err = nvs_set_blob(handle, kKey, json.data(), json.size());
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err != ESP_OK) {
        ESP_LOGE(kTag, "NVS save failed: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

} // namespace fw
