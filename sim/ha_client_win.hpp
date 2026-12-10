#pragma once

#include "../src/platform/ha_client.h"

#include <ixwebsocket/IXWebSocket.h>

#include <atomic>
#include <mutex>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>

struct cJSON;

namespace sim {

/**
 * @brief Windows Home Assistant WebSocket client powered by IXWebSocket.
 *
 * Thread-safe: incoming WebSocket events are queued on the IXWebSocket worker
 * thread and dispatched on the UI thread inside poll().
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
    struct QueuedEvent {
        enum class Kind { Conn, Message } kind;
        ha::HaConnState conn_state = ha::HaConnState::Disconnected;
        std::string detail;
        std::string payload;
    };

    void enqueue_conn(ha::HaConnState st, const std::string& detail);
    void enqueue_msg(const std::string& payload);
    void handle_json(const std::string& json_str);
    void send_json_obj(::cJSON* obj);
    int send_simple_cmd(const char* type, const char* extra_key = nullptr, const char* extra_val = nullptr);
    void try_emit_registry();

    ix::WebSocket ws_;
    std::string url_;
    std::string token_;
    std::atomic<ha::HaConnState> state_{ha::HaConnState::Disconnected};
    std::atomic<int> next_id_{1};

    int areas_req_id_ = -1;
    int devices_req_id_ = -1;
    int entities_req_id_ = -1;
    int daily_forecast_req_id_ = -1;
    int hourly_forecast_req_id_ = -1;
    int energy_prefs_req_id_ = -1;
    int energy_hourly_req_id_ = -1;
    int energy_daily_req_id_ = -1;
    int energy_day_offset_ = 0;
    std::vector<std::string> energy_stat_ids_;
    std::unordered_map<std::string, ha::HaEnergyDayStat> energy_pending_;
    bool energy_hourly_done_ = false;
    bool energy_daily_done_ = false;
    std::string forecast_entity_id_;
    bool areas_done_ = false;
    bool devices_done_ = false;
    bool entities_done_ = false;
    std::vector<ha::HaAreaInfo> areas_cache_;
    std::unordered_map<std::string, std::string> device_to_area_;
    std::unordered_map<std::string, std::string> entity_direct_area_;
    std::unordered_map<std::string, std::string> entity_to_device_;

    StateCallback on_state_;
    ConnCallback on_conn_;
    RegistryCallback on_registry_;
    ForecastCallback on_forecast_;
    EnergyPrefsCallback on_energy_prefs_;
    EnergyDayStatsCallback on_energy_stats_;

    std::mutex queue_mtx_;
    std::queue<QueuedEvent> queue_;
};

} // namespace sim
