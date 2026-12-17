#pragma once

#include "app/ota_manager.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>

namespace fw {

/** @brief ESP-IDF OTA platform: manifest download over HTTP(S), streaming flash + SHA-256 check. */
class EspOtaPlatform final : public app::IOtaPlatform {
public:
    EspOtaPlatform() = default;
    ~EspOtaPlatform() override = default;

    bool fetch_manifest(const std::string& url, std::string& body, std::string& error) override;
    bool start_install(const std::string& url, const std::string& sha256, std::string& error) override;
    int install_progress() const override { return progress_.load(); }
    bool install_done() const override { return done_.load(); }
    bool install_ok() const override { return ok_.load(); }
    std::string install_error() const override;
    void reboot() override;
    void set_reboot_handler(std::function<void()> handler) { reboot_handler_ = std::move(handler); }

    // Non-blocking manifest check (runs on a FreeRTOS task, polled by OtaManager::tick).
    bool supports_async_manifest_fetch() const override { return true; }
    bool start_manifest_fetch(const std::string& url, std::string& error) override;
    bool manifest_fetch_done() const override { return check_done_.load(); }
    bool manifest_fetch_ok() const override { return check_ok_.load(); }
    std::string manifest_fetch_body() const override;
    std::string manifest_fetch_error() const override;

    /** @brief Initialize the default firmware version string from the running app descriptor. */
    static std::string running_version();

private:
    static void install_task(void* arg);
    static void manifest_task(void* arg);

    std::atomic<bool> check_running_{false};
    std::atomic<bool> check_done_{false};
    std::atomic<bool> check_ok_{false};
    mutable std::mutex check_mutex_;
    std::string check_body_;
    std::string check_error_;

    std::atomic<int> progress_{0};
    std::atomic<bool> done_{false};
    std::atomic<bool> ok_{false};
    std::atomic<bool> running_{false};
    mutable std::mutex error_mutex_;
    std::string error_;
    std::function<void()> reboot_handler_;
};

} // namespace fw
