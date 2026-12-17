#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "esp_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "platform/wifi_manager.h"

namespace fw {

class EspWifiManager final : public platform::IWifiManager {
public:
    using IpReadyCallback = std::function<void(const std::string& ip_addr)>;

    EspWifiManager() = default;
    ~EspWifiManager() override = default;

    // Initializes netif, event loop, and ESP-Hosted Wi-Fi stack (run on background task).
    bool init_stack();

    void set_ip_ready_callback(IpReadyCallback cb) { on_ip_ready_ = std::move(cb); }

    void set_callbacks(ScanCallback on_scan, StatusCallback on_status) override;
    void set_ip_callback(IpCallback cb) override;
    void set_link_callback(LinkCallback cb) override;
    bool start_scan() override;
    bool connect(const std::string& ssid, const std::string& password) override;
    void poll() override;
    [[nodiscard]] bool is_connected() const override { return connected_.load(); }

private:
    static void wifi_event_handler(void* arg, esp_event_base_t base, int32_t id, void* data);
    static void ip_event_handler(void* arg, esp_event_base_t base, int32_t id, void* data);
    static void control_task_entry(void* arg);

    void handle_wifi_event(int32_t id, void* data);
    void handle_ip_event(int32_t id, void* data);
    void start_sntp_once();
    void control_task();
    void run_connect(const std::string& ssid, const std::string& password);
    void run_scan();

    void push_status(bool connected, std::string message);
    void push_scan(bool failed, std::vector<platform::WifiNetwork> networks, std::string message);
    void queue_signal(int signal_percent);
    void sample_link_quality();

    std::atomic<bool> initialized_{false};
    std::atomic<bool> connected_{false};
    std::atomic<bool> sntp_started_{false};
    std::atomic<bool> scan_in_progress_{false};
    std::atomic<bool> pending_scan_{false};
    std::atomic<bool> auto_reconnect_{false};
    std::atomic<bool> disconnect_seen_{false};
    std::atomic<bool> reconnect_requested_{false};
    std::atomic<TaskHandle_t> control_task_{nullptr};

    ScanCallback on_scan_;
    StatusCallback on_status_;
    IpCallback on_ip_;
    LinkCallback on_link_;
    IpReadyCallback on_ip_ready_;

    std::mutex mutex_;
    struct StatusEvent {
        bool connected = false;
        std::string message;
    };
    struct ScanEvent {
        bool failed = false;
        std::vector<platform::WifiNetwork> networks;
        std::string message;
    };
    std::vector<StatusEvent> pending_status_;
    std::vector<ScanEvent> pending_scans_;
    std::string pending_ip_;
    std::string pending_local_ip_;
    int pending_signal_ = -1;
    int last_queued_signal_ = -2;
    bool has_pending_signal_ = false;

    std::string pending_connect_ssid_;
    std::string pending_connect_pass_;
    bool has_pending_connect_ = false;
};

} // namespace fw
