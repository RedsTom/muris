#pragma once

#include "../platform/ha_client.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace app {

/** @brief Sentinel area_id assigned to entities not linked to any Home Assistant area. */
inline constexpr const char* kUnassignedAreaId = "__unassigned__";

/**
 * @brief Supported commands for cover/shutter entities.
 */
enum class CoverCommand {
    Open = 0,
    Stop,
    Close,
    SetPosition
};

/** @brief Area (room) metadata resolved from Home Assistant registries. */
struct AreaInfo {
    std::string area_id;
    std::string name;
};

/** @brief Light or switch entity state. */
struct LightEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    std::string domain = "light"; ///< "light" or "switch"
    bool is_on = false;
    bool supports_brightness = false;
    int brightness_pct = 100; ///< 0..100
    bool supports_color_temp = false;
    int color_temp_kelvin = 3500;
    int min_kelvin = 2200;
    int max_kelvin = 6500;
    bool supports_rgb = false;
    uint8_t rgb_r = 255;
    uint8_t rgb_g = 255;
    uint8_t rgb_b = 255;
};

/** @brief Cover / shutter entity state. */
struct CoverEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    int position = 100; ///< 0 (closed) .. 100 (open)
    std::string state = "open";
};

/** @brief Climate / thermostat entity state. */
struct ClimateEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    float current_temp = 0.0f;
    float target_temp = 20.0f;
    float min_temp = 15.0f;
    float max_temp = 26.0f;
    std::string hvac_mode = "off";
    std::string preset_mode;
    std::vector<std::string> hvac_modes;
    std::vector<std::string> preset_modes;
};

/** @brief Alarm control panel entity state. */
struct AlarmEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    std::string state = "disarmed";
};

/** @brief Robot vacuum entity state. */
struct VacuumEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    std::string state = "docked";
    int battery_level = -1; ///< 0..100 or -1 if unknown
};

/** @brief Smart lock entity state (lock.*). */
/** @brief Scene or script quick action (scene.* / script.*). */
struct ActionEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    bool is_script = false;
    bool available = true;
    bool running = false;     ///< script state == "on"
    std::string last_triggered; ///< scene activation timestamp
};

/** @brief Compact alert counts shown in the status bar and home widgets. */
struct AlertSummary {
    int openings = 0;
    int hazards = 0;
    int triggered_alarms = 0;
    int jammed_locks = 0;
    int low_batteries = 0;
    int unavailable = 0;
    [[nodiscard]] int total() const {
        return openings + hazards + triggered_alarms + jammed_locks + low_batteries + unavailable;
    }
};

struct LockEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    std::string state = "locked"; ///< "locked", "unlocked", "locking", "unlocking", "jammed"
};

/** @brief Door, window, motion, or safety binary sensor state (binary_sensor.*). */
struct BinarySensorEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    std::string device_class; ///< "door", "window", "garage_door", "opening", "motion", "occupancy", "smoke", "moisture", "gas"
    bool is_on = false;
};

/** @brief Single numeric data point in a 24h sensor history series. */
struct HistoryPoint {
    int64_t timestamp = 0; ///< Unix epoch seconds
    float value = 0.0f;
};

/** @brief 24-hour sensor history state for the History detail modal. */
struct SensorHistory {
    std::string entity_id;
    bool loading = false;
    std::vector<HistoryPoint> points;
    float min_val = 0.0f;
    float max_val = 0.0f;
    float avg_val = 0.0f;
    int64_t fetched_at = 0; ///< Unix time of the last successful fetch
};

/** @brief Classification for environmental sensor cards. */
enum class SensorKind {
    Temperature = 0,
    Humidity
};

/** @brief Temperature or humidity sensor entity state. */
struct TempSensorEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    float value = 0.0f;
    std::string unit = "°C";
    SensorKind kind = SensorKind::Temperature;
};

/** @brief Cached metadata for any Home Assistant sensor (used for energy tariffs & meter names). */
struct KnownSensor {
    std::string name;
    std::string unit;
    float value = 0.0f;
    bool valid = false;
};

/** @brief Normalized weather condition buckets mapped to UI icons and ambiances. */
enum class WeatherCondition {
    Sunny = 0,
    PartlyCloudy,
    Rainy,
    RainThunder,
    Snowy
};

/** @brief Single daily or hourly weather forecast entry. */
struct WeatherForecastItem {
    std::string datetime;
    WeatherCondition condition = WeatherCondition::Sunny;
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

/** @brief Current weather state and extended forecast data. */
struct WeatherEntity {
    bool available = false;
    std::string entity_id;
    std::string friendly_name;
    WeatherCondition condition = WeatherCondition::Sunny;
    float temp_current = 21.0f;
    float temp_low = 19.0f;
    float temp_high = 24.0f;

    bool has_apparent_temp = false;
    float apparent_temp = 0.0f;
    bool has_humidity = false;
    float humidity = 0.0f;
    bool has_pressure = false;
    float pressure = 0.0f;
    std::string pressure_unit = "hPa";
    bool has_wind_speed = false;
    float wind_speed = 0.0f;
    std::string wind_speed_unit = "km/h";
    bool has_wind_bearing = false;
    float wind_bearing = 0.0f;
    bool has_uv_index = false;
    float uv_index = 0.0f;
    bool has_visibility = false;
    float visibility = 0.0f;
    std::string visibility_unit = "km";
    bool has_dew_point = false;
    float dew_point = 0.0f;
    bool has_cloud_coverage = false;
    float cloud_coverage = 0.0f;

    std::vector<WeatherForecastItem> daily_forecast;
    std::vector<WeatherForecastItem> hourly_forecast;

    [[nodiscard]] bool has_extended_data() const {
        return available && (
            !daily_forecast.empty() || !hourly_forecast.empty() ||
            has_humidity || has_pressure || has_wind_speed ||
            has_apparent_temp || has_uv_index || has_visibility ||
            has_dew_point || has_cloud_coverage
        );
    }
};

/** @brief Utility meter category for the Energy dashboard. */
enum class EnergyKind {
    Electricity = 0,
    Water
};

using EnergyPeriod = ha::EnergyPeriod;

/** @brief Energy or water meter with optional bucketed breakdown (24h / 7d / 28-31d) and period cost. */
struct EnergySensorEntity {
    std::string entity_id;
    std::string cost_stat_id;
    std::string price_entity;
    double fixed_price = -1.0; ///< Negative sentinel means no fixed tariff configured.
    std::string name;
    EnergyKind kind = EnergyKind::Electricity;
    std::string unit = "kWh";
    float value = 0.0f;
    float daily_cost = 0.0f;
    bool has_cost = false;
    bool available = false;
    bool has_buckets = false;
    int bucket_count = 0;
    std::array<float, 31> buckets{};
};

/** @brief Aggregate state for the Energy page. */
struct EnergyState {
    bool available = false;
    bool loading = false;
    EnergyPeriod period = EnergyPeriod::Day;
    int day_offset = 0; ///< 0 = current day/week/month, -1 = previous, always <= 0
    std::vector<EnergySensorEntity> electricity;
    std::vector<EnergySensorEntity> water;
};

} // namespace app
