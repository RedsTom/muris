#pragma once

#include "../src/app/ha_ws_protocol.hpp"
#include "../src/platform/ha_client.h"

#include <ixwebsocket/IXWebSocket.h>

#include <mutex>
#include <queue>
#include <string>

namespace sim {

/**
 * @brief Windows Home Assistant WebSocket transport powered by IXWebSocket.
 *
 * Delegates all JSON protocol logic to ha::HaWsProtocol. Incoming WebSocket
 * events are queued on the IXWebSocket worker thread and dispatched on the UI
 * thread inside poll().
 */
class WinHaClient final : public ha::IHaClient {
public:
    WinHaClient();
    ~WinHaClient() override;

    WinHaClient(const WinHaClient&) = delete;
    WinHaClient& operator=(const WinHaClient&) = delete;

    void set_callbacks(
        StateCallback on_state,
        ConnCallback on_conn,
        RegistryCallback on_registry = nullptr,
        ForecastCallback on_forecast = nullptr,
        EnergyPrefsCallback on_energy_prefs = nullptr,
        EnergyDayStatsCallback on_energy_stats = nullptr,
        CalendarEventsCallback on_calendar_events = nullptr,
        HistoryCallback on_history = nullptr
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
    bool fetch_calendar_events(const std::vector<std::string>& calendar_ids) override;
    bool fetch_entity_history(const std::string& entity_id) override;
    bool subscribe_state_changed() override;
    bool call_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& service_data_json = {}
    ) override;
    [[nodiscard]] ha::HaConnState conn_state() const override { return proto_.conn_state(); }
    [[nodiscard]] ha::IHaClient::HaLoadProgress load_progress() const override { return proto_.load_progress(); }

private:
    struct QueuedEvent {
        enum class Kind { Conn, Message } kind;
        ha::HaConnState conn_state = ha::HaConnState::Disconnected;
        std::string detail;
        std::string payload;
    };

    void enqueue_conn(ha::HaConnState st, const std::string& detail);
    void enqueue_msg(const std::string& payload);
    void clear_queue();

    ix::WebSocket ws_;
    ha::HaWsProtocol proto_;
    std::string url_;
    std::string token_;

    ConnCallback on_conn_;
    std::mutex queue_mtx_;
    std::queue<QueuedEvent> queue_;
};

} // namespace sim
