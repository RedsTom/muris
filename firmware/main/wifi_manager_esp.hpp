#pragma once

#include "../../src/platform/wifi_manager.h"

namespace fw {

/**
 * @brief ESP-IDF Wi-Fi manager stub for ESP32-P4 + ESP32-C6 (esp_hosted).
 *
 * Uses esp_wifi_scan_start / esp_wifi_scan_get_ap_records and esp_wifi_connect.
 */
class EspWifiManager final : public platform::IWifiManager {
public:
    void set_callbacks(ScanCallback on_scan, StatusCallback on_status) override;
    bool start_scan() override;
    bool connect(const std::string& ssid, const std::string& password) override;
    void poll() override;

private:
    ScanCallback on_scan_;
    StatusCallback on_status_;
};

} // namespace fw
