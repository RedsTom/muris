#pragma once

#include <functional>
#include <string>
#include <vector>

namespace platform {

/**
 * @brief Discovered Wi-Fi access point metadata.
 */
struct WifiNetwork {
    std::string ssid;
    int signal_percent = 0; ///< 0..100
    bool secured = true;
};

/**
 * @brief Abstract interface for Wi-Fi scanning and connection.
 *
 * Implementations (Windows netsh/WLAN API, ESP-IDF esp_wifi + esp_hosted)
 * must dispatch callbacks from poll() on the caller's UI thread.
 */
class IWifiManager {
public:
    using ScanCallback   = std::function<void(const std::vector<WifiNetwork>& networks, const std::string& status)>;
    using StatusCallback = std::function<void(bool connected, const std::string& message)>;

    virtual ~IWifiManager() = default;

    virtual void set_callbacks(ScanCallback on_scan, StatusCallback on_status) = 0;

    /** @brief Start an asynchronous scan for nearby Wi-Fi networks. */
    virtual bool start_scan() = 0;

    /** @brief Connect to the specified Wi-Fi network. */
    virtual bool connect(const std::string& ssid, const std::string& password) = 0;

    /** @brief Drain pending async results on the calling thread. */
    virtual void poll() = 0;
};

} // namespace platform
