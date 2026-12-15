#pragma once

/**
 * @file ha_ws_protocol.hpp
 * @brief Portable Home Assistant WebSocket protocol codec and session handler.
 *
 * Shared between Windows (WinHaClient) and ESP32-P4 (EspHaClient) transports.
 * Uses only C++17 STL and cJSON; has no OS, network, or LVGL dependencies.
 */

#include "../platform/ha_client.h"

#include <atomic>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct cJSON;

namespace ha {

/**
 * @brief Stateful Home Assistant WebSocket protocol session.
 *
 * Serializes outgoing commands, performs the auth handshake, correlates
 * request/response IDs, aggregates multi-part responses (registries and
 * energy statistics), and dispatches typed callbacks.
 */
class HaWsProtocol {
public:
    using SendFn = std::function<bool(const std::string& json_text)>;

    explicit HaWsProtocol(SendFn send_fn);

    void set_callbacks(
        IHaClient::StateCallback on_state,
        IHaClient::ConnCallback on_conn,
        IHaClient::RegistryCallback on_registry = nullptr,
        IHaClient::ForecastCallback on_forecast = nullptr,
        IHaClient::EnergyPrefsCallback on_energy_prefs = nullptr,
        IHaClient::EnergyDayStatsCallback on_energy_stats = nullptr,
        IHaClient::CalendarEventsCallback on_calendar_events = nullptr,
        IHaClient::HistoryCallback on_history = nullptr
    );

    /** @brief Reset session state and configure the access token for the next connection. */
    void reset(const std::string& token);

    /** @brief Update connection state (e.g. from transport Open/Close/Error events). */
    void set_conn_state(HaConnState st) { state_.store(st); }

    [[nodiscard]] HaConnState conn_state() const { return state_.load(); }

    /** @brief Process an incoming JSON frame on the caller's thread. */
    void handle_message(const std::string& json_str);

    /** @brief Same, but frees the raw payload right after parsing to lower peak memory. */
    void handle_message(std::string&& json_str);

    /** @brief Dispatch up to max_items queued initial states; returns true if any were processed. */
    bool pump_pending_states(int max_items = 40);

    /** @brief Return current initial snapshot load progress (loaded / total). */
    [[nodiscard]] IHaClient::HaLoadProgress load_progress() const;

    bool send_get_states();
    bool send_fetch_registries();
    bool send_fetch_weather_forecast(const std::string& entity_id);
    bool send_fetch_energy_prefs();
    bool send_fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids);
    bool send_fetch_calendar_events(const std::vector<std::string>& calendar_ids);
    bool send_fetch_entity_history(const std::string& entity_id);
    bool send_subscribe_state_changed();
    bool send_call_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& service_data_json = {}
    );

private:
    bool send_json_obj(::cJSON* obj);
    int send_simple_cmd(const char* type, const char* extra_key = nullptr, const char* extra_val = nullptr);

    void dispatch_root(::cJSON* root);
    void handle_result(::cJSON* root);
    void handle_forecast_result(::cJSON* res, bool is_hourly);
    void handle_energy_prefs_result(::cJSON* res);
    void handle_energy_stats_result(::cJSON* res, bool is_hourly);
    void handle_calendar_result(::cJSON* res);
    void handle_history_result(::cJSON* res);
    void handle_registry_result(int msg_id, ::cJSON* res);
    void try_emit_registry();

    SendFn send_fn_;
    std::string token_;
    std::atomic<HaConnState> state_{HaConnState::Disconnected};
    std::atomic<int> next_id_{1};

    std::vector<HaEntityUpdate> pending_states_;
    std::size_t pending_states_idx_ = 0;
    bool states_received_ = false;

    int get_states_req_id_ = -1;
    int areas_req_id_ = -1;
    int devices_req_id_ = -1;
    int entities_req_id_ = -1;
    int daily_forecast_req_id_ = -1;
    int hourly_forecast_req_id_ = -1;
    int energy_prefs_req_id_ = -1;
    int energy_hourly_req_id_ = -1;
    int energy_daily_req_id_ = -1;
    int calendar_req_id_ = -1;
    int history_req_id_ = -1;
    std::string history_entity_id_;

    int energy_day_offset_ = 0;
    std::vector<std::string> energy_stat_ids_;
    std::unordered_map<std::string, HaEnergyDayStat> energy_pending_;
    bool energy_hourly_done_ = false;
    bool energy_daily_done_ = false;

    std::string forecast_entity_id_;
    bool areas_done_ = false;
    bool devices_done_ = false;
    bool entities_done_ = false;
    std::vector<HaAreaInfo> areas_cache_;
    std::unordered_map<std::string, std::string> device_to_area_;
    std::unordered_map<std::string, std::string> entity_direct_area_;
    std::unordered_map<std::string, std::string> entity_to_device_;
    std::unordered_set<std::string> entity_ha_hidden_;

    IHaClient::StateCallback on_state_;
    IHaClient::ConnCallback on_conn_;
    IHaClient::RegistryCallback on_registry_;
    IHaClient::ForecastCallback on_forecast_;
    IHaClient::EnergyPrefsCallback on_energy_prefs_;
    IHaClient::EnergyDayStatsCallback on_energy_stats_;
    IHaClient::CalendarEventsCallback on_calendar_events_;
    IHaClient::HistoryCallback on_history_;
};

} // namespace ha
