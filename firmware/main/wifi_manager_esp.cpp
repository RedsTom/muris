#include "wifi_manager_esp.hpp"
#include "esp_log.h"

namespace fw {
namespace {
constexpr const char* kTag = "wifi_manager_esp";
} // namespace

void EspWifiManager::set_callbacks(ScanCallback on_scan, StatusCallback on_status) {
    on_scan_ = std::move(on_scan);
    on_status_ = std::move(on_status);
}

bool EspWifiManager::start_scan() {
    ESP_LOGI(kTag, "Starting Wi-Fi scan via esp_hosted (ESP32-C6)");
    /* TODO:
     * wifi_scan_config_t cfg = { .show_hidden = false };
     * return esp_wifi_scan_start(&cfg, false) == ESP_OK;
     */
    return true;
}

bool EspWifiManager::connect(const std::string& ssid, const std::string& password) {
    (void)password;
    ESP_LOGI(kTag, "Connecting to SSID: %s", ssid.c_str());
    /* TODO:
     * wifi_config_t cfg = {};
     * strlcpy((char*)cfg.sta.ssid, ssid.c_str(), sizeof(cfg.sta.ssid));
     * strlcpy((char*)cfg.sta.password, password.c_str(), sizeof(cfg.sta.password));
     * esp_wifi_set_config(WIFI_IF_STA, &cfg);
     * return esp_wifi_connect() == ESP_OK;
     */
    return true;
}

void EspWifiManager::poll() {
    /* TODO: On WIFI_EVENT_SCAN_DONE, call esp_wifi_scan_get_ap_records()
     * and invoke on_scan_ on the LVGL task. */
}

} // namespace fw
