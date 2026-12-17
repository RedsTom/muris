#include "test_framework.hpp"
#include "mock_ha_client.hpp"

#include "app/energy_manager.hpp"
#include "app/ha_entity_parser.hpp"
#include "app/json_helpers.hpp"
#include "app/weather_manager.hpp"
#include "app/i18n.hpp"

#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

using namespace app;

TEST_CASE(parser_map_weather) {
    CHECK(parser::map_ha_weather("rainy") == WeatherCondition::Rainy);
    CHECK(parser::map_ha_weather("pouring") == WeatherCondition::Rainy);
    CHECK(parser::map_ha_weather("lightning") == WeatherCondition::RainThunder);
    CHECK(parser::map_ha_weather("snowy") == WeatherCondition::Snowy);
    CHECK(parser::map_ha_weather("cloudy") == WeatherCondition::PartlyCloudy);
    CHECK(parser::map_ha_weather("clear-night") == WeatherCondition::Sunny);
    CHECK(parser::map_ha_weather("sunny") == WeatherCondition::Sunny);
    CHECK_EQ(std::string(weather_condition_label(WeatherCondition::RainThunder)), std::string(i18n::kWeatherStorm));
    CHECK(parser::is_supported_domain("light.kitchen"));
    CHECK(!parser::is_supported_domain("calendar.home"));
}

TEST_CASE(parser_upsert_light_and_binary_sensor) {
    std::vector<LightEntity> lights;
    ha::HaEntityUpdate u;
    u.entity_id = "light.kitchen";
    u.state = "on";
    util::JsonPtr attrs(cJSON_Parse(
        "{\"friendly_name\":\"Kitchen\",\"brightness\":128,"
        "\"supported_color_modes\":[\"color_temp\",\"rgb\"],"
        "\"min_color_temp_kelvin\":2200,\"max_color_temp_kelvin\":6500}"));

    CHECK(parser::upsert_light(lights, u, attrs.get(), "light", "Kitchen", "kitchen"));
    CHECK_EQ(lights.size(), static_cast<std::size_t>(1));
    CHECK(lights[0].is_on);
    CHECK(lights[0].supports_brightness);
    CHECK_EQ(lights[0].brightness_pct, 50);
    CHECK(lights[0].supports_rgb);
    CHECK(lights[0].supports_color_temp);
    CHECK_EQ(lights[0].area_id, std::string("kitchen"));

    u.state = "off";
    CHECK(!parser::upsert_light(lights, u, attrs.get(), "light", "Kitchen", "kitchen"));
    CHECK_EQ(lights.size(), static_cast<std::size_t>(1));
    CHECK(!lights[0].is_on);

    std::vector<BinarySensorEntity> sensors;
    ha::HaEntityUpdate b;
    b.entity_id = "binary_sensor.door";
    b.state = "on";
    util::JsonPtr door_attrs(cJSON_Parse("{\"device_class\":\"door\"}"));
    auto [inserted, matched] = parser::upsert_binary_sensor(sensors, b, door_attrs.get(), "Door", "kitchen");
    CHECK(inserted);
    CHECK(matched);
    CHECK_EQ(sensors.size(), static_cast<std::size_t>(1));
    CHECK(sensors[0].is_on);

    b.entity_id = "binary_sensor.battery";
    util::JsonPtr batt_attrs(cJSON_Parse("{\"device_class\":\"battery\"}"));
    auto [ins2, match2] = parser::upsert_binary_sensor(sensors, b, batt_attrs.get(), "Battery", "kitchen");
    CHECK(!ins2);
    CHECK(!match2);
    CHECK_EQ(sensors.size(), static_cast<std::size_t>(1));
}

TEST_CASE(parser_upsert_sensor) {
    std::unordered_map<std::string, KnownSensor> known;
    std::vector<TempSensorEntity> temps;
    std::vector<TempSensorEntity> hums;

    ha::HaEntityUpdate u;
    u.entity_id = "sensor.living_temp";
    u.state = "21.5";
    util::JsonPtr attrs(cJSON_Parse(
        "{\"friendly_name\":\"Living temp\",\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\"}"));

    auto [struct_chg, val_chg] = parser::upsert_sensor(
        known, temps, hums, u, attrs.get(), "Living temp", "Living temp", "living");
    CHECK(struct_chg);
    CHECK(val_chg);
    CHECK_EQ(temps.size(), static_cast<std::size_t>(1));
    CHECK_EQ(hums.size(), static_cast<std::size_t>(0));
    CHECK_EQ(temps[0].value, 21.5f);
    CHECK_EQ(temps[0].unit, std::string("°C"));
    CHECK(known.count("sensor.living_temp") == 1);
    CHECK(known["sensor.living_temp"].valid);

    u.state = "22.0";
    auto [s2, v2] = parser::upsert_sensor(
        known, temps, hums, u, attrs.get(), "Living temp", "Living temp", "living");
    CHECK(!s2);
    CHECK(v2);
    CHECK_EQ(temps[0].value, 22.0f);

    ha::HaEntityUpdate h;
    h.entity_id = "sensor.bath_humidity";
    h.state = "55";
    util::JsonPtr hattrs(cJSON_Parse("{\"friendly_name\":\"Bath humidity\",\"unit_of_measurement\":\"%\"}"));
    auto [hs, hv] = parser::upsert_sensor(
        known, temps, hums, h, hattrs.get(), "Bath humidity", "Bath humidity", "bath");
    CHECK(hs);
    CHECK(hv);
    CHECK_EQ(hums.size(), static_cast<std::size_t>(1));
    CHECK_EQ(hums[0].value, 55.0f);
}

TEST_CASE(weather_manager_ingest_and_format) {
    WeatherManager wm;
    wm.set_entity_id("weather.home");
    test::MockHaClient client;

    ha::HaEntityUpdate u;
    u.entity_id = "weather.home";
    u.state = "rainy";
    util::JsonPtr attrs(cJSON_Parse(
        "{\"friendly_name\":\"Home\",\"temperature\":12.5,\"humidity\":70,"
        "\"wind_bearing\":90,\"forecast\":[{\"datetime\":\"2026-05-04T12:00:00\","
        "\"condition\":\"rainy\",\"temperature\":15,\"templow\":8}]}"));

    CHECK(wm.on_entity_update(u, attrs.get(), "weather", client, ha::HaConnState::Connected));
    CHECK(wm.state().available);
    CHECK(wm.state().condition == WeatherCondition::Rainy);
    CHECK_EQ(wm.state().temp_current, 12.5f);
    CHECK(wm.state().has_humidity);
    CHECK_EQ(wm.state().humidity, 70.0f);
    CHECK_EQ(wm.state().daily_forecast.size(), static_cast<std::size_t>(1));
    CHECK(wm.state().daily_forecast[0].has_temp_low);
    CHECK_EQ(wm.state().temp_high, 15.0f);
    CHECK_EQ(wm.state().temp_low, 8.0f);

    ha::HaEntityUpdate other = u;
    other.entity_id = "weather.other";
    CHECK(!wm.on_entity_update(other, attrs.get(), "weather", client, ha::HaConnState::Connected));

    CHECK_EQ(std::string(WeatherManager::wind_dir_label(0)), std::string(i18n::kWindDirs[0]));
    CHECK_EQ(std::string(WeatherManager::wind_dir_label(90)), std::string(i18n::kWindDirs[2]));
    CHECK_EQ(WeatherManager::format_hour_label("2026-05-04T14:30:00"),
             std::string("14") + i18n::kHourSuffix);
    CHECK(WeatherManager::format_day_label("2026-05-04T12:00:00").find(i18n::kMonthsShort[4]) != std::string::npos);

    // First weather update without embedded forecast requests forecast via the client.
    WeatherManager wm2;
    wm2.set_entity_id("weather.home");
    ha::HaEntityUpdate bare;
    bare.entity_id = "weather.home";
    bare.state = "sunny";
    util::JsonPtr bare_attrs(cJSON_Parse("{\"friendly_name\":\"Home\",\"temperature\":20}"));
    CHECK(wm2.on_entity_update(bare, bare_attrs.get(), "weather", client, ha::HaConnState::Connected));
    CHECK_EQ(client.weather_requests.size(), static_cast<std::size_t>(1));
    CHECK_EQ(client.weather_requests[0], std::string("weather.home"));

    std::vector<ha::HaForecastEntry> hourly;
    ha::HaForecastEntry e;
    e.datetime = "2026-05-04T15:00:00";
    e.condition = "rainy";
    e.temp = 14.0f;
    e.has_temp = true;
    hourly.push_back(e);
    CHECK(wm2.on_forecast("weather.home", true, hourly));
    CHECK_EQ(wm2.state().hourly_forecast.size(), static_cast<std::size_t>(1));
    CHECK_EQ(wm2.state().hourly_forecast[0].temp, 14.0f);
}

TEST_CASE(energy_manager_meters_cost_and_day_nav) {
    EnergyManager em;
    std::unordered_map<std::string, KnownSensor> known;
    known["sensor.energy"] = KnownSensor{"Energy", "kWh", 10.0f, true};
    known["sensor.energy_cost"] = KnownSensor{"Cost", "EUR", 1.5f, true};
    auto resolve = [](const std::string&, const std::string& name) { return name; };

    ha::HaEnergyMeterDef cost_meter;
    cost_meter.stat_id = "sensor.energy";
    cost_meter.cost_stat_id = "sensor.energy_cost";
    ha::HaEnergyMeterDef water_meter;
    water_meter.stat_id = "sensor.water";
    water_meter.fixed_price = 0.5;
    water_meter.is_water = true;

    em.on_energy_prefs({cost_meter, water_meter}, known, resolve);
    CHECK(em.state().available);
    CHECK_EQ(em.state().electricity.size(), static_cast<std::size_t>(1));
    CHECK_EQ(em.state().water.size(), static_cast<std::size_t>(1));
    CHECK_EQ(em.state().water[0].unit, std::string("m3"));

    std::vector<ha::HaEnergyDayStat> stats(2);
    stats[0].stat_id = "sensor.energy";
    stats[0].has_data = true;
    stats[0].daily_total = 10.0f;
    stats[1].stat_id = "sensor.energy_cost";
    stats[1].has_data = true;
    stats[1].daily_total = 1.5f;
    CHECK(em.on_stats(EnergyPeriod::Day, 0, stats, known));
    CHECK(em.state().electricity[0].has_cost);
    CHECK_EQ(em.state().electricity[0].daily_cost, 1.5f);
    CHECK_EQ(em.state().electricity[0].value, 10.0f);

    // Wrong day offset or wrong period is ignored.
    CHECK(!em.on_stats(EnergyPeriod::Day, -1, stats, known));
    CHECK(!em.on_stats(EnergyPeriod::Week, 0, stats, known));

    // Fixed price fallback for water meter.
    ha::HaEnergyDayStat water_stat;
    water_stat.stat_id = "sensor.water";
    water_stat.has_data = true;
    water_stat.daily_total = 4.0f;
    CHECK(em.on_stats(EnergyPeriod::Day, 0, {water_stat}, known));
    CHECK(em.state().water[0].has_cost);
    CHECK_EQ(em.state().water[0].daily_cost, 2.0f);

    test::MockHaClient client;
    em.request_day(-1, client, ha::HaConnState::Connected);
    CHECK_EQ(em.state().day_offset, -1);
    CHECK(em.state().loading);
    CHECK(!client.last_stat_ids.empty());

    em.shift_day(1, client, ha::HaConnState::Connected);
    CHECK_EQ(em.state().day_offset, 0);
    em.shift_day(-1, client, ha::HaConnState::Connected);
    CHECK_EQ(em.state().day_offset, -1);
    em.reset_today(client, ha::HaConnState::Connected);
    CHECK_EQ(em.state().day_offset, 0);
    em.request_day(5, client, ha::HaConnState::Connected);
    CHECK_EQ(em.state().day_offset, 0);

    // Switching period resets offset to 0 and forwards period to client.
    em.shift_day(-2, client, ha::HaConnState::Connected);
    CHECK_EQ(em.state().day_offset, -2);
    em.set_period(EnergyPeriod::Week, client, ha::HaConnState::Connected);
    CHECK(em.state().period == EnergyPeriod::Week);
    CHECK_EQ(em.state().day_offset, 0);
    CHECK(client.last_energy_period == EnergyPeriod::Week);

    em.set_period(EnergyPeriod::Month, client, ha::HaConnState::Connected);
    CHECK(em.state().period == EnergyPeriod::Month);
    CHECK_EQ(em.state().day_offset, 0);
    CHECK(client.last_energy_period == EnergyPeriod::Month);

    CHECK(!EnergyManager::format_period_title(EnergyPeriod::Day, 0).empty());
    CHECK(!EnergyManager::format_period_title(EnergyPeriod::Week, 0).empty());
    CHECK(!EnergyManager::format_period_title(EnergyPeriod::Month, 0).empty());

    // Metadata update and rename.
    util::JsonPtr attrs(cJSON_Parse("{\"unit_of_measurement\":\"kWh\"}"));
    CHECK(em.on_entity_metadata("sensor.energy", "Maison", attrs.get()));
    CHECK_EQ(em.state().electricity[0].name, std::string("Maison"));
    CHECK(em.rename_entity("sensor.energy", "Compteur"));
    CHECK_EQ(em.state().electricity[0].name, std::string("Compteur"));
}
