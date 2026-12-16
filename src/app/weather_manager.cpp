#include "weather_manager.hpp"

#include "ha_entity_parser.hpp"
#include "i18n.hpp"
#include "json_helpers.hpp"

#include <cmath>
#include <cstdio>
#include <ctime>

namespace app {
namespace {
constexpr uint32_t kForecastRefreshMs = 5U * 60U * 1000U;
constexpr uint32_t kForecastRetryMs = 30U * 1000U;
constexpr const char* kWeatherPrefix = "weather.";
} // namespace

const char* weather_condition_label(WeatherCondition cond) {
    switch (cond) {
        case WeatherCondition::Sunny: return i18n::kWeatherSunny;
        case WeatherCondition::PartlyCloudy: return i18n::kWeatherCloudy;
        case WeatherCondition::Rainy: return i18n::kWeatherRainy;
        case WeatherCondition::RainThunder: return i18n::kWeatherStorm;
        case WeatherCondition::Snowy: return i18n::kWeatherSnowy;
    }
    return i18n::kWeatherSunny;
}

void WeatherManager::set_entity_id(const std::string& entity_id) {
    if (entity_id == configured_entity_) return;
    configured_entity_ = entity_id;
    forecast_requested_for_.clear();
    forecast_requested_ = false;
    forecast_received_ = false;
    last_forecast_ms_ = 0;
    weather_ = WeatherEntity{};
}

void WeatherManager::invalidate_forecast() {
    forecast_requested_for_.clear();
    forecast_requested_ = false;
    forecast_received_ = false;
    last_forecast_ms_ = 0;
}

void WeatherManager::tick(uint32_t now_ms, ha::IHaClient& client, ha::HaConnState conn_state) {
    if (configured_entity_.empty() || conn_state != ha::HaConnState::Connected) return;
    if (configured_entity_.compare(0, 8, kWeatherPrefix) != 0) return;
    if (!weather_.available) return;

    if (!forecast_requested_ || forecast_requested_for_ != configured_entity_) {
        forecast_requested_ = true;
        forecast_requested_for_ = configured_entity_;
        last_forecast_ms_ = now_ms;
        client.fetch_weather_forecast(configured_entity_);
        return;
    }

    const uint32_t interval = forecast_received_ ? kForecastRefreshMs : kForecastRetryMs;
    if (now_ms - last_forecast_ms_ < interval) return;
    last_forecast_ms_ = now_ms;
    client.fetch_weather_forecast(configured_entity_);
}

bool WeatherManager::on_entity_update(
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& domain,
    ha::IHaClient& client,
    ha::HaConnState conn_state,
    uint32_t now_ms
) {
    if (configured_entity_.empty() || update.entity_id != configured_entity_) return false;

    if (domain == "weather") {
        const bool first_seen = !weather_.available;
        weather_.available = true;
        weather_.entity_id = update.entity_id;
        weather_.friendly_name = util::json_str(attrs, "friendly_name", update.entity_id.c_str());
        weather_.condition = parser::map_ha_weather(update.state);
        weather_.temp_current = static_cast<float>(util::json_num(attrs, "temperature", weather_.temp_current));

        auto opt_num = [&](const char* key, bool& has_flag, float& out_val) {
            if (auto v = util::json_opt_float(attrs, key)) {
                has_flag = true;
                out_val = *v;
            }
        };
        opt_num("apparent_temperature", weather_.has_apparent_temp, weather_.apparent_temp);
        opt_num("humidity",             weather_.has_humidity,      weather_.humidity);
        opt_num("pressure",             weather_.has_pressure,      weather_.pressure);
        opt_num("wind_speed",           weather_.has_wind_speed,    weather_.wind_speed);
        opt_num("wind_bearing",         weather_.has_wind_bearing,  weather_.wind_bearing);
        opt_num("uv_index",             weather_.has_uv_index,      weather_.uv_index);
        opt_num("visibility",           weather_.has_visibility,    weather_.visibility);
        opt_num("dew_point",            weather_.has_dew_point,     weather_.dew_point);
        opt_num("cloud_coverage",       weather_.has_cloud_coverage, weather_.cloud_coverage);

        weather_.pressure_unit   = util::json_str(attrs, "pressure_unit",   weather_.pressure_unit.c_str());
        weather_.wind_speed_unit = util::json_str(attrs, "wind_speed_unit", weather_.wind_speed_unit.c_str());
        weather_.visibility_unit = util::json_str(attrs, "visibility_unit", weather_.visibility_unit.c_str());

        const cJSON* forecast = attrs ? cJSON_GetObjectItemCaseSensitive(attrs, "forecast") : nullptr;
        if (cJSON_IsArray(forecast) && cJSON_GetArraySize(forecast) > 0) {
            weather_.daily_forecast.clear();
            const cJSON* item = nullptr;
            cJSON_ArrayForEach(item, forecast) {
                WeatherForecastItem fi;
                fi.datetime = util::json_str(item, "datetime");
                fi.condition = parser::map_ha_weather(util::json_str(item, "condition"));
                if (auto v = util::json_opt_float(item, "temperature")) { fi.has_temp = true; fi.temp = *v; }
                if (auto v = util::json_opt_float(item, "templow")) { fi.has_temp_low = true; fi.temp_low = *v; }
                if (auto v = util::json_opt_float(item, "precipitation")) { fi.has_precipitation = true; fi.precipitation = *v; }
                if (auto v = util::json_opt_float(item, "precipitation_probability")) { fi.has_precip_prob = true; fi.precip_prob = static_cast<int>(*v); }
                if (auto v = util::json_opt_float(item, "wind_speed")) { fi.has_wind_speed = true; fi.wind_speed = *v; }
                if (auto v = util::json_opt_float(item, "wind_bearing")) { fi.has_wind_bearing = true; fi.wind_bearing = *v; }
                if (auto v = util::json_opt_float(item, "humidity")) { fi.has_humidity = true; fi.humidity = *v; }
                weather_.daily_forecast.push_back(std::move(fi));
            }
            if (weather_.daily_forecast[0].has_temp_low) weather_.temp_low  = weather_.daily_forecast[0].temp_low;
            if (weather_.daily_forecast[0].has_temp)     weather_.temp_high = weather_.daily_forecast[0].temp;
        } else if ((first_seen || !forecast_requested_ || forecast_requested_for_ != update.entity_id) &&
                   conn_state == ha::HaConnState::Connected) {
            forecast_requested_for_ = update.entity_id;
            forecast_requested_ = true;
            last_forecast_ms_ = now_ms;
            client.fetch_weather_forecast(update.entity_id);
        }
        return true;
    }

    // Fallback: configured weather entity is a plain numeric temperature sensor.
    float val = 0.0f;
    if (util::parse_float_strict(update.state, val)) {
        weather_ = WeatherEntity{};
        weather_.available = true;
        weather_.entity_id = update.entity_id;
        weather_.friendly_name = util::json_str(attrs, "friendly_name", update.entity_id.c_str());
        weather_.temp_current = val;
        weather_.temp_low = val;
        weather_.temp_high = val;
        return true;
    }
    return false;
}

bool WeatherManager::on_forecast(
    const std::string& entity_id,
    bool is_hourly,
    const std::vector<ha::HaForecastEntry>& entries
) {
    if (configured_entity_.empty() || entity_id != configured_entity_) return false;
    forecast_received_ = true;

    std::vector<WeatherForecastItem> converted;
    converted.reserve(entries.size());
    for (const auto& e : entries) {
        WeatherForecastItem fi;
        fi.datetime = e.datetime;
        fi.condition = parser::map_ha_weather(e.condition);
        fi.temp = e.temp;                     fi.has_temp = e.has_temp;
        fi.temp_low = e.temp_low;             fi.has_temp_low = e.has_temp_low;
        fi.precipitation = e.precipitation;   fi.has_precipitation = e.has_precipitation;
        fi.precip_prob = e.precip_prob;       fi.has_precip_prob = e.has_precip_prob;
        fi.wind_speed = e.wind_speed;         fi.has_wind_speed = e.has_wind_speed;
        fi.wind_bearing = e.wind_bearing;     fi.has_wind_bearing = e.has_wind_bearing;
        fi.humidity = e.humidity;             fi.has_humidity = e.has_humidity;
        converted.push_back(std::move(fi));
    }

    if (is_hourly) {
        weather_.hourly_forecast = std::move(converted);
    } else {
        weather_.daily_forecast = std::move(converted);
        if (!weather_.daily_forecast.empty()) {
            if (weather_.daily_forecast[0].has_temp_low) weather_.temp_low  = weather_.daily_forecast[0].temp_low;
            if (weather_.daily_forecast[0].has_temp)     weather_.temp_high = weather_.daily_forecast[0].temp;
        }
    }
    return true;
}

void WeatherManager::set_preview_weather(WeatherCondition cond) {
    weather_.available = true;
    weather_.condition = cond;
    switch (cond) {
        case WeatherCondition::Sunny:        weather_.temp_low = 19; weather_.temp_high = 24; break;
        case WeatherCondition::PartlyCloudy: weather_.temp_low = 15; weather_.temp_high = 20; break;
        case WeatherCondition::Rainy:        weather_.temp_low = 11; weather_.temp_high = 16; break;
        case WeatherCondition::RainThunder:  weather_.temp_low = 8;  weather_.temp_high = 18; break;
        case WeatherCondition::Snowy:        weather_.temp_low = -3; weather_.temp_high = 2;  break;
    }
}

const char* WeatherManager::wind_dir_label(float bearing_deg) {
    const int idx = static_cast<int>(std::fmod(bearing_deg + 22.5f, 360.0f) / 45.0f) & 7;
    return i18n::kWindDirs[idx];
}

std::string WeatherManager::format_hour_label(const std::string& iso) {
    const auto t_pos = iso.find('T');
    if (t_pos != std::string::npos && iso.size() >= t_pos + 3) {
        return iso.substr(t_pos + 1, 2) + i18n::kHourSuffix;
    }
    return iso.substr(0, 5);
}

std::string WeatherManager::format_day_label(const std::string& iso) {
    int y = 0, m = 0, d = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d) != 3) return iso.substr(0, 10);
    std::tm tm_val{};
    tm_val.tm_year = y - 1900;
    tm_val.tm_mon = m - 1;
    tm_val.tm_mday = d;
    tm_val.tm_hour = 12;
    std::mktime(&tm_val);
    char buf[32];
    const char* wd = (tm_val.tm_wday >= 0 && tm_val.tm_wday < 7) ? i18n::kDaysShort[tm_val.tm_wday] : "";
    const char* mo = (m >= 1 && m <= 12) ? i18n::kMonthsShort[m - 1] : "";
    std::snprintf(buf, sizeof(buf), "%s %d %s", wd, d, mo);
    return buf;
}

} // namespace app
