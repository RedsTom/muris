#pragma once

#include "../../src/platform/ha_client.h"
#include "esp_websocket_client.h"

#include <atomic>
#include <string>

namespace fw {

/**
 * @brief ESP-IDF Home Assistant WebSocket client stub based on esp_websocket_client.
 */
class EspHaClient final : public ha::IHaClient {
public:
    EspHaClient() = default;
    ~EspHaClient() override;

    EspHaClient(const EspHaClient&) = delete;
    EspHaClient& operator=(const EspHaClient&) = delete;

    void set_callbacks(
        StateCallback on_state,
        ConnCallback on_conn,
        RegistryCallback on_registry = nullptr,
        ForecastCallback on_forecast = nullptr,
        EnergyPrefsCallback on_energy_prefs = nullptr,
        EnergyDayStatsCallback on_energy_stats = nullptr
    ) override;
    bool connect(const std::string& ws_url, const std::string& token) override;
    bool reconnect() override;
    void disconnect() override;
    void poll() override;
    bool get_states() override;
    bool fetch_registries() override;
    bool fetch_weather_forecast(const std::string& entity_id) override;
    bool fetch_energy_prefs() override;
    bool fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) override;
    bool subscribe_state_changed() override;
    bool call_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& service_data_json = {}
    ) override;
    [[nodiscard]] ha::HaConnState conn_state() const override { return state_.load(); }

private:
    static void ws_event_handler(void* arg, esp_event_base_t base, int32_t event_id, void* event_data);

    esp_websocket_client_handle_t ws_ = nullptr;
    std::string url_;
    std::string token_;
    std::atomic<ha::HaConnState> state_{ha::HaConnState::Disconnected};
    int next_id_ = 1;

    StateCallback on_state_;
    ConnCallback on_conn_;
    RegistryCallback on_registry_;
    ForecastCallback on_forecast_;
    EnergyPrefsCallback on_energy_prefs_;
    EnergyDayStatsCallback on_energy_stats_;
};

} // namespace fw
