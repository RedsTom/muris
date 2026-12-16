#include "wifi_manager_esp.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "app/i18n.hpp"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_wifi.h"
#include "sdkconfig.h"

namespace fw {

namespace {
constexpr const char* kTag = "wifi_esp";

int rssi_to_percent(int8_t rssi) {
    if (rssi <= -100) return 0;
    if (rssi >= -50) return 100;
    return 2 * (rssi + 100);
}
} // namespace

bool EspWifiManager::init_stack() {
    if (initialized_.load()) {
        return true;
    }

    ESP_LOGI(kTag, "Initializing ESP-Hosted Wi-Fi stack (ESP32-C6 over SDIO)...");

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(kTag, "esp_netif_init failed: %s", esp_err_to_name(err));
        return false;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(kTag, "esp_event_loop_create_default failed: %s", esp_err_to_name(err));
        return false;
    }

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_wifi_init failed: %s", esp_err_to_name(err));
        push_status(false, i18n::kWifiInitError);
        return false;
    }

    ESP_ERROR_CHECK(esp_event_handler_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &EspWifiManager::wifi_event_handler, this));
    ESP_ERROR_CHECK(esp_event_handler_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &EspWifiManager::ip_event_handler, this));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    // Wall-powered panel: disable Wi-Fi modem sleep to prevent 100-450ms latency spikes & TCP stalls
    if (esp_err_t ps_err = esp_wifi_set_ps(WIFI_PS_NONE); ps_err != ESP_OK) {
        ESP_LOGW(kTag, "esp_wifi_set_ps(WIFI_PS_NONE) failed: %s", esp_err_to_name(ps_err));
    }

    initialized_.store(true);
    ESP_LOGI(kTag, "Wi-Fi stack started");

    // All scan/connect control happens on this worker task so the C6 co-processor
    // never receives overlapping scan and connect commands from different tasks.
    xTaskCreatePinnedToCore(
        &EspWifiManager::control_task_entry,
        "muris_wifi_ctrl",
        6144,
        this,
        3,
        &control_task_,
        0);

    // Apply any connect request queued before stack was ready
    std::string ssid;
    std::string pass;
    bool should_connect = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (has_pending_connect_) {
            ssid = pending_connect_ssid_;
            pass = pending_connect_pass_;
            has_pending_connect_ = false;
            should_connect = true;
        }
    }
    if (should_connect) {
        connect(ssid, pass);
    }

    return true;
}

void EspWifiManager::set_callbacks(ScanCallback on_scan, StatusCallback on_status) {
    on_scan_ = std::move(on_scan);
    on_status_ = std::move(on_status);
}

void EspWifiManager::set_ip_callback(IpCallback cb) {
    on_ip_ = std::move(cb);
}

void EspWifiManager::set_link_callback(LinkCallback cb) {
    std::lock_guard<std::mutex> lock(mutex_);
    on_link_ = std::move(cb);
    last_queued_signal_ = -2;
    rssi_poll_div_ = 67;
}

bool EspWifiManager::start_scan() {
    if (!initialized_.load()) {
        push_scan(true, {}, i18n::kWifiInitializing);
        return false;
    }
    if (scan_in_progress_.load() || pending_scan_.exchange(true)) return false;
    if (control_task_) {
        xTaskNotifyGive(control_task_);
    }
    return true;
}

bool EspWifiManager::connect(const std::string& ssid, const std::string& password) {
    if (ssid.empty()) {
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_connect_ssid_ = ssid;
        pending_connect_pass_ = password;
        has_pending_connect_ = true;
    }

    if (initialized_.load() && control_task_) {
        xTaskNotifyGive(control_task_);
    }
    return true;
}

void EspWifiManager::control_task_entry(void* arg) {
    static_cast<EspWifiManager*>(arg)->control_task();
}

void EspWifiManager::control_task() {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            std::string ssid;
            std::string pass;
            bool do_connect = false;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (has_pending_connect_) {
                    ssid = pending_connect_ssid_;
                    pass = pending_connect_pass_;
                    has_pending_connect_ = false;
                    do_connect = true;
                }
            }
            if (do_connect) {
                if (!ssid.empty()) run_connect(ssid, pass);
                continue;
            }
            if (pending_scan_.exchange(false)) {
                run_scan();
                continue;
            }
            break;
        }
    }
}

void EspWifiManager::run_scan() {
    wifi_scan_config_t scan_cfg = {};
    scan_cfg.show_hidden = false;
    scan_cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    scan_in_progress_.store(true);
    // Blocks the control task until WIFI_EVENT_SCAN_DONE: radio operations stay serialized.
    const esp_err_t err = esp_wifi_scan_start(&scan_cfg, true);
    if (err != ESP_OK) {
        scan_in_progress_.store(false);
        ESP_LOGW(kTag, "esp_wifi_scan_start failed: %s", esp_err_to_name(err));
        push_scan(true, {}, i18n::kWifiScanFailed);
    }
}

void EspWifiManager::run_connect(const std::string& ssid, const std::string& password) {
    wifi_config_t wifi_cfg = {};
    std::strncpy(reinterpret_cast<char*>(wifi_cfg.sta.ssid),
                 ssid.c_str(), sizeof(wifi_cfg.sta.ssid) - 1);
    std::strncpy(reinterpret_cast<char*>(wifi_cfg.sta.password),
                 password.c_str(), sizeof(wifi_cfg.sta.password) - 1);
    wifi_cfg.sta.threshold.authmode = password.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

    // Disable auto-retry while switching networks so the old DISCONNECTED event
    // does not launch a concurrent esp_wifi_connect() with the previous config.
    auto_reconnect_.store(false);
    wifi_ap_record_t cur_ap = {};
    if (esp_wifi_sta_get_ap_info(&cur_ap) == ESP_OK) {
        disconnect_seen_.store(false);
        esp_wifi_disconnect();
        for (int i = 0; i < 30 && !disconnect_seen_.load(); ++i) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }

    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_wifi_set_config failed: %s", esp_err_to_name(err));
        push_status(false, i18n::kWifiConfigError);
        return;
    }

    err = esp_wifi_connect();
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_wifi_connect failed: %s", esp_err_to_name(err));
        push_status(false, i18n::kWifiConnectError);
        return;
    }

    auto_reconnect_.store(true);
    ESP_LOGI(kTag, "Connecting to SSID '%s'...", ssid.c_str());
}

void EspWifiManager::poll() {
    sample_link_quality();

    std::vector<StatusEvent> statuses;
    std::vector<ScanEvent> scans;
    std::string ip_ready;
    std::string local_ip;
    int signal = -1;
    bool has_signal = false;
    LinkCallback on_link;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        statuses.swap(pending_status_);
        scans.swap(pending_scans_);
        ip_ready.swap(pending_ip_);
        local_ip.swap(pending_local_ip_);
        has_signal = has_pending_signal_;
        signal = pending_signal_;
        has_pending_signal_ = false;
        on_link = on_link_;
    }

    for (const auto& s : statuses) {
        if (on_status_) on_status_(s.connected, s.message);
    }
    for (const auto& sc : scans) {
        if (on_scan_) on_scan_(sc.failed, sc.networks, sc.message);
    }
    if (!ip_ready.empty() && on_ip_ready_) on_ip_ready_(ip_ready);
    if (!local_ip.empty() && on_ip_) on_ip_(local_ip);
    if (has_signal && on_link) on_link(signal);
}

void EspWifiManager::wifi_event_handler(void* arg, esp_event_base_t, int32_t id, void* data) {
    static_cast<EspWifiManager*>(arg)->handle_wifi_event(id, data);
}

void EspWifiManager::ip_event_handler(void* arg, esp_event_base_t, int32_t id, void* data) {
    static_cast<EspWifiManager*>(arg)->handle_ip_event(id, data);
}

void EspWifiManager::handle_wifi_event(int32_t id, void*) {
    if (id == WIFI_EVENT_STA_DISCONNECTED) {
        connected_.store(false);
        disconnect_seen_.store(true);
        if (auto_reconnect_.load()) {
            ESP_LOGW(kTag, "Wi-Fi disconnected, retrying...");
            push_status(false, i18n::kWifiDisconnected);
            queue_signal(-1);
            esp_wifi_connect();
        }
    } else if (id == WIFI_EVENT_STA_CONNECTED) {
        wifi_ap_record_t ap = {};
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            queue_signal(rssi_to_percent(ap.rssi));
        }
    } else if (id == WIFI_EVENT_SCAN_DONE) {
        uint16_t count = 0;
        esp_wifi_scan_get_ap_num(&count);
        if (count > 24) {
            count = 24;
        }

        std::vector<wifi_ap_record_t> records(count);
        if (count > 0 && esp_wifi_scan_get_ap_records(&count, records.data()) == ESP_OK) {
            std::vector<platform::WifiNetwork> nets;
            nets.reserve(count);
            for (uint16_t i = 0; i < count; ++i) {
                const char* ssid_ptr = reinterpret_cast<const char*>(records[i].ssid);
                if (ssid_ptr[0] == '\0') {
                    continue;
                }
                platform::WifiNetwork net;
                net.ssid = ssid_ptr;
                net.signal_percent = rssi_to_percent(records[i].rssi);
                net.secured = (records[i].authmode != WIFI_AUTH_OPEN);

                // Multiple BSSIDs can advertise the same SSID: keep the strongest one.
                auto existing = std::find_if(nets.begin(), nets.end(), [&](const auto& n) {
                    return n.ssid == net.ssid;
                });
                if (existing == nets.end()) {
                    nets.push_back(std::move(net));
                } else if (net.signal_percent > existing->signal_percent) {
                    existing->signal_percent = net.signal_percent;
                    existing->secured = net.secured;
                }
            }
            std::sort(nets.begin(), nets.end(), [](const auto& a, const auto& b) {
                return a.signal_percent > b.signal_percent;
            });
            char msg[96];
            std::snprintf(msg, sizeof(msg),
                          nets.size() > 1 ? i18n::kWifiScanManyFmt : i18n::kWifiScanOneFmt,
                          nets.size());
            push_scan(false, std::move(nets), msg);
        } else {
            push_scan(false, {}, i18n::kWifiScanEmpty);
        }
        scan_in_progress_.store(false);
        if (control_task_) xTaskNotifyGive(control_task_);
    }
}

void EspWifiManager::handle_ip_event(int32_t id, void* data) {
    if (id != IP_EVENT_STA_GOT_IP || !data) {
        return;
    }

    const auto* event = static_cast<const ip_event_got_ip_t*>(data);
    char ip_buf[32] = {};
    std::snprintf(ip_buf, sizeof(ip_buf), IPSTR, IP2STR(&event->ip_info.ip));
    ESP_LOGI(kTag, "Got IP: %s", ip_buf);
    connected_.store(true);

    start_sntp_once();

    int signal = -1;
    wifi_ap_record_t ap = {};
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        signal = rssi_to_percent(ap.rssi);
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_status_.push_back({true, std::string("IP ") + ip_buf});
        pending_ip_ = ip_buf;
        pending_local_ip_ = ip_buf;
        if (signal != last_queued_signal_) {
            last_queued_signal_ = signal;
            pending_signal_ = signal;
            has_pending_signal_ = true;
        }
    }
}

void EspWifiManager::start_sntp_once() {
    if (sntp_started_.exchange(true)) {
        return;
    }

    setenv("TZ", CONFIG_MURIS_TIMEZONE, 1);
    tzset();

    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_setservername(1, "time.google.com");
    esp_sntp_init();
}

void EspWifiManager::push_status(bool connected, std::string message) {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_status_.push_back({connected, std::move(message)});
}

void EspWifiManager::push_scan(bool failed, std::vector<platform::WifiNetwork> networks, std::string message) {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_scans_.push_back({failed, std::move(networks), std::move(message)});
}

void EspWifiManager::queue_signal(int signal_percent) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (signal_percent == last_queued_signal_) return;
    last_queued_signal_ = signal_percent;
    pending_signal_ = signal_percent;
    has_pending_signal_ = true;
}

void EspWifiManager::sample_link_quality() {
    if (!initialized_.load()) return;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!on_link_) return;
        if (rssi_poll_div_ < 67) {
            ++rssi_poll_div_;
            return;
        }
        rssi_poll_div_ = 0;
    }

    int signal = -1;
    wifi_ap_record_t ap = {};
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        signal = rssi_to_percent(ap.rssi);
    }
    queue_signal(signal);
}

} // namespace fw
