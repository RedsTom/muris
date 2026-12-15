#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "app/ha_ws_protocol.hpp"
#include "esp_event.h"
#include "esp_websocket_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "platform/ha_client.h"

namespace fw {

class EspHaClient final : public ha::IHaClient {
public:
    EspHaClient();
    ~EspHaClient() override;

    // Pre-configure default credentials so reconnect() works even before first connect().
    void set_default_credentials(const std::string& ws_url, const std::string& token);

    void set_callbacks(
        StateCallback on_state,
        ConnCallback on_conn,
        RegistryCallback on_registry = nullptr,
        ForecastCallback on_forecast = nullptr,
        EnergyPrefsCallback on_energy_prefs = nullptr,
        EnergyDayStatsCallback on_energy_stats = nullptr,
        CalendarEventsCallback on_calendar_events = nullptr,
        HistoryCallback on_history = nullptr) override;

    bool connect(const std::string& ws_url, const std::string& token) override;
    bool reconnect() override;
    void disconnect() override;
    void poll() override;

    bool get_states() override;
    bool fetch_registries() override;
    bool fetch_weather_forecast(const std::string& entity_id) override;
    bool fetch_energy_prefs() override;
    bool fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) override;
    bool fetch_calendar_events(const std::vector<std::string>& calendar_ids) override;
    bool fetch_entity_history(const std::string& entity_id) override;
    bool subscribe_state_changed() override;
    bool call_service(const std::string& domain, const std::string& service,
                      const std::string& entity_id,
                      const std::string& service_data_json = {}) override;

    [[nodiscard]] ha::HaConnState conn_state() const override;
    [[nodiscard]] ha::IHaClient::HaLoadProgress load_progress() const override;

private:
    struct WsHandlerCtx {
        EspHaClient* self = nullptr;
        uint32_t gen = 0;
    };

    static void lifecycle_task_entry(void* arg);
    void lifecycle_loop();
    void destroy_client_locked();

    static void ws_event_handler(void* handler_args, esp_event_base_t base,
                                 int32_t event_id, void* event_data);
    void handle_ws_event(uint32_t gen, int32_t event_id, const esp_websocket_event_data_t* data);
    bool send_text(const std::string& text);

    ha::HaWsProtocol protocol_;
    ConnCallback on_conn_;

    // Protected by client_mutex_ (acquired by lifecycle task & send_text)
    std::mutex client_mutex_;
    esp_websocket_client_handle_t client_ = nullptr;
    WsHandlerCtx handler_ctx_{};

    // Lifecycle command state (protected by cmd_mutex_)
    std::mutex cmd_mutex_;
    std::string ws_url_;
    std::string token_;
    bool want_connected_ = false;
    std::atomic<uint32_t> conn_gen_{0};
    TaskHandle_t lifecycle_task_ = nullptr;

    // Incoming event queues (protected by rx_mutex_)
    std::mutex rx_mutex_;
    std::string rx_fragment_;
    bool rx_oversized_ = false;
    std::vector<std::string> pending_messages_;
    std::atomic<int> rx_cur_bytes_{0};
    std::atomic<int> rx_total_bytes_{0};

    struct ConnEvent {
        ha::HaConnState state = ha::HaConnState::Disconnected;
        std::string detail;
    };
    std::vector<ConnEvent> pending_conn_events_;
};

} // namespace fw
