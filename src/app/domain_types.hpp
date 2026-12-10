#pragma once

#include <array>
#include <string>
#include <vector>

namespace app {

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

struct AreaInfo {
    std::string area_id;
    std::string name;
};

struct LightEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    std::string domain = "light"; ///< "light" or "switch"
    bool is_on = false;
    bool supports_brightness = false;
    int brightness_pct = 100; ///< 0..100
};

struct CoverEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    int position = 100;
    std::string state = "open";
};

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

struct AlarmEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    std::string state = "disarmed";
};

struct VacuumEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    std::string state = "docked";
    int battery_level = -1; ///< 0..100 or -1 if unknown
};

enum class SensorKind {
    Temperature = 0,
    Humidity
};

struct TempSensorEntity {
    std::string entity_id;
    std::string name;
    std::string area_id = kUnassignedAreaId;
    float value = 0.0f;
    std::string unit = "°C";
    SensorKind kind = SensorKind::Temperature;
};

enum class WeatherCondition {
    Sunny = 0,
    PartlyCloudy,
    Rainy,
    RainThunder,
    Snowy
};

struct WeatherForecastItem {
    std::string datetime;
    WeatherCondition condition = WeatherCondition::Sunny;
    std::string label = "Ensoleillé";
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

struct WeatherEntity {
    bool available = false;
    std::string entity_id;
    std::string friendly_name;
    WeatherCondition condition = WeatherCondition::Sunny;
    std::string label = "Ensoleillé";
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

enum class EnergyKind {
    Electricity = 0,
    Water
};

struct EnergySensorEntity {
    std::string entity_id;
    std::string cost_stat_id;
    std::string price_entity;
    double fixed_price = -1.0;
    std::string name;
    EnergyKind kind = EnergyKind::Electricity;
    std::string unit = "kWh";
    float value = 0.0f;
    float daily_cost = 0.0f;
    bool has_cost = false;
    bool available = false;
    bool has_hourly = false;
    std::array<float, 24> hourly{};
};

struct EnergyState {
    bool available = false;
    bool loading = false;
    int day_offset = 0;
    std::vector<EnergySensorEntity> electricity;
    std::vector<EnergySensorEntity> water;
};

} // namespace app
