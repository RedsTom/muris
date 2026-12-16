#pragma once

#include "../src/platform/wifi_manager.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace sim {

/**
 * @brief Windows Wi-Fi scanner using `netsh wlan show networks` in a worker thread.
 *
 * Uses a shared state object so in-flight scan/connect worker threads remain
 * memory-safe even if WinWifiManager is destroyed before they exit. Blocking
 * system commands (`netsh`, `ipconfig`) never run on the UI thread.
 */
class WinWifiManager final : public platform::IWifiManager {
public:
    WinWifiManager();
    ~WinWifiManager() override = default;

    void set_callbacks(ScanCallback on_scan, StatusCallback on_status) override;
    void set_ip_callback(IpCallback cb) override;
    void set_link_callback(LinkCallback cb) override;
    bool start_scan() override;
    bool connect(const std::string& ssid, const std::string& password) override;
    void poll() override;
    [[nodiscard]] bool is_connected() const override { return state_->connected.load(); }

private:
    struct SharedState {
        std::atomic<bool> scanning{false};
        std::atomic<bool> connecting{false};
        std::atomic<bool> connected{false};
        std::mutex mtx;
        bool has_scan_result = false;
        bool pending_scan_failed = false;
        std::vector<platform::WifiNetwork> pending_networks;
        std::string pending_scan_status;

        bool has_conn_result = false;
        bool pending_connected = false;
        std::string pending_conn_msg;

        bool has_ip_result = false;
        std::string pending_ip;
    };

    ScanCallback on_scan_;
    StatusCallback on_status_;
    IpCallback on_ip_;
    LinkCallback on_link_;
    int last_link_ = -2;
    std::shared_ptr<SharedState> state_;
};

} // namespace sim
