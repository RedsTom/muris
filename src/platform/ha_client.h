#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ha {

/**
 * @brief Connection lifecycle states for the Home Assistant WebSocket client.
 */
enum class HaConnState {
    Disconnected = 0,
    Connecting,
    Authenticating,
    Connected,
    Error
};

/**
 * @brief Immutable snapshot of a Home Assistant entity state update.
 */
struct HaEntityUpdate {
    std::string entity_id;
    std::string state;
    std::string attributes_json; ///< Optional JSON object string, may be empty.
};

/**
 * @brief Area (room) metadata discovered from Home Assistant's area registry.
 */
struct HaAreaInfo {
    std::string area_id;
    std::string name;
};

/**
 * @brief Energy meter definition discovered from Home Assistant's energy/get_prefs.
 */
struct HaEnergyMeterDef {
    std::string stat_id;
    std::string cost_stat_id;
    std::string price_entity;
    double fixed_price = -1.0; ///< Negative sentinel means no fixed tariff configured.
    bool is_water = false;
};

/**
 * @brief Aggregated hourly and daily recorder statistics for a single energy meter.
 */
struct HaEnergyDayStat {
    std::string stat_id;
    std::array<float, 24> hourly{};
    bool has_hourly = false;
    float daily_total = 0.0f;
    bool has_data = false;
};

/**
 * @brief Single forecast entry returned by Home Assistant's weather.get_forecasts.
 */
struct HaForecastEntry {
    std::string datetime;
    std::string condition;
    float temp = 0.0f;
    bool has_temp = false;
    float temp_low = 0.0f;
    bool has_temp_low = false;
    float precipitation = 0.0f;
    bool has_precipitation = false;
    int precip_prob = 0;
    bool has_precip_prob = false;
    float wind_speed = 0.0f;
    bool has_wind_speed = false;
    float wind_bearing = 0.0f;
    bool has_wind_bearing = false;
    float humidity = 0.0f;
    bool has_humidity = false;
};

/**
 * @brief Single calendar event returned by Home Assistant's calendar.get_events.
 */
struct HaCalendarEvent {
    std::string calendar_id;
    std::string summary;
    std::string start;
    std::string end;
    std::string location;
    bool all_day = false;
};

/**
 * @brief Single numeric history sample returned by history/history_during_period.
 */
struct HaHistoryPoint {
    int64_t timestamp = 0;
    float value = 0.0f;
};

/**
 * @brief Abstract interface for Home Assistant WebSocket communication.
 *
 * Implementations (Windows IXWebSocket, ESP-IDF esp_websocket_client, or mocks)
 * must dispatch callbacks from poll() on the caller's main/UI thread.
 */
class IHaClient {
public:
    using StateCallback    = std::function<void(const HaEntityUpdate&)>;
    using ConnCallback     = std::function<void(HaConnState, const std::string& detail)>;
    using RegistryCallback = std::function<void(
        const std::vector<HaAreaInfo>& areas,
        const std::unordered_map<std::string, std::string>& entity_to_area,
        const std::unordered_set<std::string>& ha_hidden_entities
    )>;
    using ForecastCallback = std::function<void(
        const std::string& entity_id,
        bool is_hourly,
        const std::vector<HaForecastEntry>& entries
    )>;
    using EnergyPrefsCallback = std::function<void(const std::vector<HaEnergyMeterDef>& meters)>;
    using EnergyDayStatsCallback = std::function<void(int day_offset, const std::vector<HaEnergyDayStat>& stats)>;
    using CalendarEventsCallback = std::function<void(const std::vector<HaCalendarEvent>& events)>;
    using HistoryCallback = std::function<void(const std::string& entity_id, const std::vector<HaHistoryPoint>& points)>;

    virtual ~IHaClient() = default;

    /**
     * @brief Register callbacks for entity updates, connection state, registries,
     * weather forecasts, energy preferences, energy stats, calendar events, and history.
     */
    virtual void set_callbacks(
        StateCallback on_state,
        ConnCallback on_conn,
        RegistryCallback on_registry = nullptr,
        ForecastCallback on_forecast = nullptr,
        EnergyPrefsCallback on_energy_prefs = nullptr,
        EnergyDayStatsCallback on_energy_stats = nullptr,
        CalendarEventsCallback on_calendar_events = nullptr,
        HistoryCallback on_history = nullptr
    ) = 0;

    /** @brief Initiate an asynchronous WebSocket connection and authenticate with token. */
    virtual bool connect(const std::string& ws_url, const std::string& token) = 0;

    /** @brief Retry connecting using the last configured URL and token. */
    virtual bool reconnect() = 0;

    /** @brief Close the active WebSocket connection. */
    virtual void disconnect() = 0;

    /** @brief Drain pending events and invoke registered callbacks on the calling thread. */
    virtual void poll() = 0;

    /** @brief Request a full snapshot of all entity states ("get_states"). */
    virtual bool get_states() = 0;

    /** @brief Request area, device, and entity registries to group entities by room. */
    virtual bool fetch_registries() = 0;

    /** @brief Request both daily and hourly forecasts for a weather.* entity via weather.get_forecasts. */
    virtual bool fetch_weather_forecast(const std::string& entity_id) = 0;

    /** @brief Request Home Assistant Energy dashboard preferences (energy/get_prefs). */
    virtual bool fetch_energy_prefs() = 0;

    /** @brief Request hourly + daily recorder statistics for a given day offset (0 = today, -1 = yesterday). */
    virtual bool fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) = 0;

    /** @brief Request upcoming calendar events (next 14 days) via calendar.get_events. */
    virtual bool fetch_calendar_events(const std::vector<std::string>& calendar_ids) = 0;

    /** @brief Request last 24h numeric history for an entity via history/history_during_period. */
    virtual bool fetch_entity_history(const std::string& entity_id) = 0;

    /** @brief Subscribe to real-time "state_changed" events. */
    virtual bool subscribe_state_changed() = 0;

    /**
     * @brief Invoke a Home Assistant service ("call_service").
     */
    virtual bool call_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& service_data_json = {}
    ) = 0;

    /** @brief Progress of the initial Home Assistant entity snapshot load. */
    struct HaLoadProgress {
        int loaded = 0;
        int total = 0;
        int registries_done = 0; // 0..3 (areas, devices, entities)
        bool states_received = false;
        bool active = false;
        int rx_bytes = 0;        // Current in-flight WebSocket frame bytes received
        int rx_total_bytes = 0;  // Current in-flight WebSocket frame total bytes
    };

    /** @brief Return the current connection state. */
    [[nodiscard]] virtual HaConnState conn_state() const = 0;

    /** @brief Return initial device-loading progress (loaded / total), if active. */
    [[nodiscard]] virtual HaLoadProgress load_progress() const { return {}; }
};

} // namespace ha
