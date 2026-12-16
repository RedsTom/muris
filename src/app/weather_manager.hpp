#pragma once

/**
 * @file weather_manager.hpp
 * @brief Self-contained business logic for Weather state, forecasts, and formatting helpers.
 */

#include "../platform/ha_client.h"
#include "domain_types.hpp"

#include <cstdint>
#include <string>
#include <vector>

struct cJSON;

namespace app {

/** @brief Localized display label for a normalized weather condition. */
[[nodiscard]] const char* weather_condition_label(WeatherCondition cond);

/**
 * @brief Manages the tracked weather entity, daily/hourly forecasts, preview modes,
 * and portable weather formatting utilities (wind direction, ISO-8601 date/hour labels).
 */
class WeatherManager {
public:
    void set_entity_id(const std::string& entity_id);

    /**
     * @brief Ingest an entity update if it matches the configured weather entity.
     * @return true if weather state changed.
     */
    bool on_entity_update(
        const ha::HaEntityUpdate& update,
        const cJSON* attrs,
        const std::string& domain,
        ha::IHaClient& client,
        ha::HaConnState conn_state,
        uint32_t now_ms = 0
    );

    /** @brief Ingest daily or hourly forecasts from weather.get_forecasts. */
    bool on_forecast(
        const std::string& entity_id,
        bool is_hourly,
        const std::vector<ha::HaForecastEntry>& entries
    );

    /** @brief Periodically re-request forecasts while connected (every 5 min, or 30 s until first reply). */
    void tick(uint32_t now_ms, ha::IHaClient& client, ha::HaConnState conn_state);

    /** @brief Forget one-shot forecast tracking so the next connection re-requests forecasts. */
    void invalidate_forecast();

    /** @brief Override weather condition for previewing Lock Screen ambiances. */
    void set_preview_weather(WeatherCondition cond);

    [[nodiscard]] const WeatherEntity& state() const { return weather_; }

    /** @brief Convert a compass bearing in degrees [0..360) to a localized cardinal label. */
    [[nodiscard]] static const char* wind_dir_label(float bearing_deg);

    /** @brief Extract a localized hour string (e.g. "14h" or "14:00") from an ISO-8601 timestamp. */
    [[nodiscard]] static std::string format_hour_label(const std::string& iso);

    /** @brief Format a localized short weekday/date (e.g. "Lun. 12 mai") from an ISO-8601 timestamp. */
    [[nodiscard]] static std::string format_day_label(const std::string& iso);

private:
    std::string configured_entity_;
    std::string forecast_requested_for_;
    bool forecast_requested_ = false;
    bool forecast_received_ = false;
    uint32_t last_forecast_ms_ = 0;
    int last_local_hour_ = -1;
    WeatherEntity weather_;
};

} // namespace app
