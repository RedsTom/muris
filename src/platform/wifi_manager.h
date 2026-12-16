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
    /**
     * @brief Scan outcome callback.
     *
     * @param failed   true when the scan could not run (radio error, adapter missing).
     * @param networks discovered access points (empty when empty or failed).
     * @param message  informational detail for UI/logs.
     */
    using ScanCallback   = std::function<void(bool failed, const std::vector<WifiNetwork>& networks, const std::string& message)>;
    using StatusCallback = std::function<void(bool connected, const std::string& message)>;
    using IpCallback     = std::function<void(const std::string& ip)>;
    /** @brief Associated-link quality from the radio: -1 if not associated, otherwise 0..100. */
    using LinkCallback   = std::function<void(int signal_percent)>;

    virtual ~IWifiManager() = default;

    virtual void set_callbacks(ScanCallback on_scan, StatusCallback on_status) = 0;

    /** @brief Optional: local IPv4 address when connected. */
    virtual void set_ip_callback(IpCallback /*cb*/) {}

    /** @brief Optional: RSSI of the associated AP, sampled by the Wi-Fi radio. */
    virtual void set_link_callback(LinkCallback /*cb*/) {}

    /** @brief Start an asynchronous scan for nearby Wi-Fi networks. */
    virtual bool start_scan() = 0;

    /** @brief Connect to the specified Wi-Fi network. */
    virtual bool connect(const std::string& ssid, const std::string& password) = 0;

    /** @brief Drain pending async results on the calling thread. */
    virtual void poll() = 0;

    /** @brief Return true if the station is currently associated to an access point. */
    [[nodiscard]] virtual bool is_connected() const { return false; }
};

} // namespace platform
