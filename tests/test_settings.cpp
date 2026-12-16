#include "test_framework.hpp"

#include "app/device_cache.hpp"
#include "app/settings_store.hpp"

#include <string>

using namespace app;

TEST_CASE(settings_json_roundtrip) {
    PersistedSettings s;
    s.ambiance_mode = 2;
    s.brightness = 65;
    s.night_mode_enabled = true;
    s.night_brightness = 25;
    s.sleep_timeout_sec = 300;
    s.settings_pin = "1234";
    s.ha_url = "ws://ha.local:8123/api/websocket";
    s.ha_token = "secret-token";
    s.ha_weather_entity = "weather.home";
    s.wifi_ssid = "Home";
    s.wifi_password = "pass123";
    s.wifi_profiles.push_back(WifiProfile{"Home", "pass123"});
    s.wifi_profiles.push_back(WifiProfile{"Guest", ""});
    s.indoor_temp_entity = "sensor.living_room_temperature";
    s.hidden_entities.insert("sensor.noise");
    s.custom_names["light.kitchen"] = "Cuisine";

    const std::string json = serialize_settings_json(s);
    CHECK(!json.empty());

    PersistedSettings out = deserialize_settings_json(json);
    CHECK_EQ(out.ambiance_mode, 2);
    CHECK_EQ(out.brightness, 65);
    CHECK(out.night_mode_enabled);
    CHECK_EQ(out.night_brightness, 25);
    CHECK_EQ(out.sleep_timeout_sec, 300);
    CHECK_EQ(out.settings_pin, std::string("1234"));
    CHECK_EQ(out.ha_url, s.ha_url);
    CHECK_EQ(out.ha_token, s.ha_token);
    CHECK_EQ(out.ha_weather_entity, s.ha_weather_entity);
    CHECK_EQ(out.wifi_ssid, std::string("Home"));
    CHECK_EQ(out.wifi_password, std::string("pass123"));
    CHECK_EQ(out.wifi_profiles.size(), static_cast<std::size_t>(2));
    CHECK_EQ(out.wifi_profiles[1].ssid, std::string("Guest"));
    CHECK_EQ(out.indoor_temp_entity, s.indoor_temp_entity);
    CHECK(out.hidden_entities.count("sensor.noise") == 1);
    CHECK_EQ(out.custom_names["light.kitchen"], std::string("Cuisine"));
}

TEST_CASE(settings_json_clamps_values) {
    const std::string json =
        "{\"ambiance_mode\":9,\"brightness\":500,\"night_brightness\":1,"
        "\"sleep_timeout_sec\":-20,\"wifi_profiles\":[{\"ssid\":\"\",\"password\":\"x\"}]}";
    PersistedSettings out = deserialize_settings_json(json);
    CHECK_EQ(out.ambiance_mode, 2);
    CHECK_EQ(out.brightness, 100);
    CHECK_EQ(out.night_brightness, 10);
    CHECK_EQ(out.sleep_timeout_sec, 0);
    CHECK(out.wifi_profiles.empty());
}

TEST_CASE(settings_strict_parse_rejects_bad_backups) {
    PersistedSettings out;
    CHECK(!deserialize_settings_json_strict("", out));
    CHECK(!deserialize_settings_json_strict("not json", out));
    CHECK(!deserialize_settings_json_strict("[]", out));
    CHECK(!deserialize_settings_json_strict("{}", out));
    CHECK(!deserialize_settings_json_strict("{\"unknown\":1}", out));

    PersistedSettings input;
    input.brightness = 42;
    input.wifi_ssid = "Home";
    const std::string json = serialize_settings_json(input);
    PersistedSettings parsed;
    CHECK(deserialize_settings_json_strict(json, parsed));
    CHECK_EQ(parsed.brightness, 42);
    CHECK_EQ(parsed.wifi_ssid, std::string("Home"));
}

TEST_CASE(device_cache_roundtrip) {
    DeviceCacheSnapshot snap;
    snap.areas.push_back(AreaInfo{"kitchen", "Kitchen"});
    snap.ha_hidden_entities.insert("sensor.hidden");
    snap.lights.push_back(LightEntity{
        "light.kitchen", "Kitchen light", "kitchen", "light", true,
        true, 60, true, 3200, 2200, 6500, true, 10, 20, 30
    });
    snap.covers.push_back(CoverEntity{"cover.blind", "Blind", "kitchen", 40, "open"});
    snap.climates.push_back(ClimateEntity{
        "climate.thermostat", "Thermostat", "kitchen", 21.5f, 20.0f, 10.0f, 30.0f, "heat", "comfort",
        {"off", "heat"}, {"comfort", "eco"}
    });
    snap.temp_sensors.push_back(TempSensorEntity{"sensor.temp", "Temp", "kitchen", 21.5f, "°C", SensorKind::Temperature});
    snap.humidity_sensors.push_back(TempSensorEntity{"sensor.hum", "Hum", "kitchen", 48.0f, "%", SensorKind::Humidity});
    snap.binary_sensors.push_back(BinarySensorEntity{"binary_sensor.door", "Door", "kitchen", "door", true});

    const std::string json = serialize_device_cache(snap);
    CHECK(!json.empty());

    DeviceCacheSnapshot out;
    CHECK(deserialize_device_cache(json, out));
    CHECK_EQ(out.areas.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out.areas[0].name, std::string("Kitchen"));
    CHECK(out.ha_hidden_entities.count("sensor.hidden") == 1);
    CHECK_EQ(out.lights.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out.lights[0].entity_id, std::string("light.kitchen"));
    CHECK_EQ(out.lights[0].brightness_pct, 60);
    CHECK(out.lights[0].supports_rgb);
    CHECK_EQ(out.covers.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out.covers[0].position, 40);
    CHECK_EQ(out.climates.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out.climates[0].target_temp, 20.0f);
    CHECK_EQ(out.climates[0].min_temp, 10.0f);
    CHECK_EQ(out.climates[0].max_temp, 30.0f);
    CHECK_EQ(out.climates[0].hvac_modes.size(), static_cast<std::size_t>(2));
    CHECK_EQ(out.climates[0].preset_modes.size(), static_cast<std::size_t>(2));
    CHECK_EQ(out.lights[0].min_kelvin, 2200);
    CHECK_EQ(out.lights[0].max_kelvin, 6500);
    CHECK_EQ(out.lights[0].rgb_r, static_cast<uint8_t>(10));
    CHECK_EQ(out.temp_sensors.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out.humidity_sensors.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out.binary_sensors.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out.binary_sensors[0].device_class, std::string("door"));

    DeviceCacheSnapshot bad;
    CHECK(!deserialize_device_cache("not json", bad));
    CHECK(!deserialize_device_cache("{}", bad));
    CHECK(!deserialize_device_cache("{\"v\":99,\"areas\":[]}", bad));
}
