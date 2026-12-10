#pragma once

#include "../src/platform/wifi_manager.h"

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace sim {

/**
 * @brief Windows Wi-Fi scanner using `netsh wlan show networks` in a worker thread.
 */
class WinWifiManager final : public platform::IWifiManager {
public:
    WinWifiManager() = default;
    ~WinWifiManager() override = default;

    void set_callbacks(ScanCallback on_scan, StatusCallback on_status) override;
    bool start_scan() override;
    bool connect(const std::string& ssid, const std::string& password) override;
    void poll() override;

private:
    ScanCallback on_scan_;
    StatusCallback on_status_;

    std::atomic<bool> scanning_{false};
    std::mutex mtx_;
    bool has_scan_result_ = false;
    std::vector<platform::WifiNetwork> pending_networks_;
    std::string pending_scan_status_;

    bool has_conn_result_ = false;
    bool pending_connected_ = false;
    std::string pending_conn_msg_;
};

} // namespace sim
