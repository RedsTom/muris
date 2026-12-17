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
#include <cstdint>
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

    /** @brief Install the callback set used for incoming data and errors. */
    void set_callbacks(IHaClient::Callbacks callbacks);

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
    bool send_fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids, EnergyPeriod period = EnergyPeriod::Day);
    bool send_fetch_entity_history(const std::string& entity_id);
    bool send_subscribe_state_changed();
    bool send_call_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& service_data_json = {}
    );

private:
    enum class ReqKind {
        GetStates = 0,
        Areas,
        Devices,
        Entities,
        ForecastDaily,
        ForecastHourly,
        EnergyPrefs,
        EnergyHourly,
        EnergyDaily,
        History,
        Subscribe,
        ServiceCall
    };

    struct PendingRequest {
        ReqKind kind = ReqKind::GetStates;
        std::string context;
        uint32_t gen = 0;
    };

    bool send_json_obj(::cJSON* obj);
    int send_simple_cmd(
        const char* type,
        ReqKind kind,
        const char* extra_key = nullptr,
        const char* extra_val = nullptr
    );
    void track(int msg_id, ReqKind kind, const std::string& context = {}, uint32_t gen = 0);

    void dispatch_root(::cJSON* root);
    void handle_result(::cJSON* root);
    void handle_failed_result(int msg_id, const std::string& detail);
    void handle_failed_request(int msg_id, const PendingRequest& req, const std::string& detail);
    void handle_forecast_result(::cJSON* res, bool is_hourly, const std::string& entity_id);
    void handle_energy_prefs_result(::cJSON* res);
    void handle_energy_stats_result(::cJSON* res, bool is_hourly);
    void handle_history_result(::cJSON* res, const std::string& entity_id);
    void handle_registry_result(ReqKind kind, ::cJSON* res);
    void try_emit_registry();
    void emit_energy_stats_if_done();

    SendFn send_fn_;
    std::string token_;
    std::atomic<HaConnState> state_{HaConnState::Disconnected};
    std::atomic<int> next_id_{1};

    std::vector<HaEntityUpdate> pending_states_;
    std::size_t pending_states_idx_ = 0;
    bool states_received_ = false;

    std::unordered_map<int, PendingRequest> pending_;

    EnergyPeriod energy_period_ = EnergyPeriod::Day;
    int energy_day_offset_ = 0;
    int energy_expected_buckets_ = 24;
    uint32_t energy_req_gen_ = 0;
    std::vector<std::string> energy_stat_ids_;
    std::unordered_map<std::string, HaEnergyDayStat> energy_pending_;
    bool energy_hourly_done_ = false;
    bool energy_daily_done_ = false;

    bool areas_done_ = false;
    bool devices_done_ = false;
    bool entities_done_ = false;
    std::vector<HaAreaInfo> areas_cache_;
    std::unordered_map<std::string, std::string> device_to_area_;
    std::unordered_map<std::string, std::string> entity_direct_area_;
    std::unordered_map<std::string, std::string> entity_to_device_;
    std::unordered_set<std::string> entity_ha_hidden_;

    IHaClient::Callbacks callbacks_;
};

} // namespace ha
