#include "test_framework.hpp"
#include "mock_ha_client.hpp"

#include "app/app_state.hpp"
#include "app/home_layout.hpp"
#include "app/ota_manager.hpp"

#include <string>

using namespace app;

namespace {

class MemorySettingsStore final : public ISettingsStore {
public:
    mutable PersistedSettings stored;
    PersistedSettings load() const override { return stored; }
    bool save(const PersistedSettings& settings) const override {
        stored = settings;
        return true;
    }
};

class MemoryCacheStore final : public IDeviceCacheStore {
public:
    mutable std::string raw;
    std::string load_raw() const override { return raw; }
    bool save_raw(const std::string& json) const override {
        raw = json;
        return true;
    }
};

class MockOtaPlatform final : public IOtaPlatform {
public:
    bool ok_fetch = true;
    std::string manifest_body;
    bool fail_start = false;
    int progress = 0;
    bool done = false;
    bool ok = true;
    std::string error;
    int reboots = 0;
    std::string installed_url;
    std::string installed_sha;

    bool fetch_manifest(const std::string&, std::string& body, std::string& err) override {
        if (!ok_fetch) { err = "network"; return false; }
        body = manifest_body;
        return true;
    }
    bool start_install(const std::string& url, const std::string& sha, std::string& err) override {
        if (fail_start) { err = "busy"; return false; }
        installed_url = url;
        installed_sha = sha;
        return true;
    }
    int install_progress() const override { return progress; }
    bool install_done() const override { return done; }
    bool install_ok() const override { return ok; }
    std::string install_error() const override { return error; }
    void reboot() override { ++reboots; }
};

} // namespace

TEST_CASE(home_layout_defaults_parse_serialize) {
    const HomeLayout def = default_home_layout();
    CHECK_EQ(def.widgets.size(), static_cast<std::size_t>(7));
    CHECK_EQ(def.widgets[0].type, std::string("clock"));
    CHECK_EQ(def.widgets[1].type, std::string("weather"));
    CHECK(def.widgets[0].enabled);
    CHECK(def.widgets[1].enabled);
    CHECK(!def.widgets[6].enabled);

    const std::string json = serialize_home_layout(def);
    const HomeLayout parsed = parse_home_layout(json);
    CHECK_EQ(parsed.widgets.size(), static_cast<std::size_t>(7));
    CHECK(parsed.widgets[0].enabled);
    CHECK(!parsed.widgets[2].enabled);

    // Unknown widgets ignored; entity lists capped at 6; duplicates dropped.
    const std::string raw =
        "{\"v\":1,\"widgets\":[{\"type\":\"sensors\",\"enabled\":true,"
        "\"entities\":[\"a\",\"b\",\"c\",\"d\",\"e\",\"f\",\"g\"]},{\"type\":\"bogus\",\"enabled\":true},"
        "{\"type\":\"sensors\",\"enabled\":false}]}";
    const HomeLayout custom = parse_home_layout(raw);
    CHECK_EQ(custom.widgets.size(), static_cast<std::size_t>(1));
    CHECK_EQ(custom.widgets[0].entities.size(), static_cast<std::size_t>(6));

    std::string many = "{\"v\":1,\"widgets\":[";
    for (int i = 0; i < 20; ++i) {
        if (i) many += ",";
        many += "{\"type\":\"clock\",\"enabled\":true}";
    }
    many += "]}";
    CHECK_EQ(parse_home_layout(many).widgets.size(), static_cast<std::size_t>(1));
}

TEST_CASE(app_state_theme_nav_and_home_layout) {
    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    AppState state(client, &store, &cache);

    CHECK(!state.light_theme());
    state.set_light_theme(true);
    CHECK(state.light_theme());
    CHECK_EQ(store.stored.ui_theme, 1);

    const uint32_t def_mask = state.bottom_nav_hidden_mask();
    CHECK_EQ(def_mask, 0u);
    state.set_bottom_nav_page_hidden(2, true);
    CHECK((state.bottom_nav_hidden_mask() & (1u << 2)) != 0);
    state.set_bottom_nav_page_hidden(0, true); // Home is always visible
    CHECK((state.bottom_nav_hidden_mask() & 1u) == 0);
    state.set_bottom_nav_page_hidden(5, true); // Settings is always visible
    CHECK((state.bottom_nav_hidden_mask() & (1u << 5)) == 0);
    state.set_bottom_nav_hidden_mask(0x3Fu);
    CHECK_EQ(state.bottom_nav_hidden_mask(), 0x1Eu);
    state.set_bottom_nav_hidden_mask(0);
    CHECK_EQ(state.bottom_nav_hidden_mask(), 0u);

    HomeLayout layout = state.home_layout();
    CHECK_EQ(layout.widgets.size(), static_cast<std::size_t>(7));
    CHECK_EQ(selected_home_widget(layout), std::string("weather"));
    set_home_widget_type(layout, "alerts");
    CHECK_EQ(selected_home_widget(layout), std::string("alerts"));
    state.set_home_layout(layout);
    CHECK_EQ(selected_home_widget(state.home_layout()), std::string("alerts"));
    HomeLayout none = state.home_layout();
    set_home_widget_type(none, "");
    state.set_home_layout(none);
    CHECK(selected_home_widget(state.home_layout()).empty());
}

TEST_CASE(app_state_scenes_alerts_and_history_cache) {
    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    AppState state(client, &store, &cache);
    state.on_ha_conn(ha::HaConnState::Connected, "ok");

    ha::HaEntityUpdate scene;
    scene.entity_id = "scene.movie";
    scene.state = "2026-12-16T20:00:00+00:00";
    scene.attributes_json = "{\"friendly_name\":\"Movie\"}";
    state.on_ha_entity(scene);

    ha::HaEntityUpdate script;
    script.entity_id = "script.bedtime";
    script.state = "on";
    script.attributes_json = "{\"friendly_name\":\"Bedtime\"}";
    state.on_ha_entity(script);

    CHECK_EQ(state.actions().size(), static_cast<std::size_t>(2));
    CHECK(state.find_action("script.bedtime")->running);
    state.run_scene("scene.movie");
    CHECK_EQ(client.last_domain, std::string("scene"));
    CHECK_EQ(client.last_service, std::string("turn_on"));
    state.run_script("script.bedtime");
    CHECK_EQ(client.last_domain, std::string("script"));

    ha::HaEntityUpdate door;
    door.entity_id = "binary_sensor.front_door";
    door.state = "on";
    door.attributes_json = "{\"friendly_name\":\"Door\",\"device_class\":\"door\"}";
    state.on_ha_entity(door);
    ha::HaEntityUpdate smoke;
    smoke.entity_id = "binary_sensor.smoke";
    smoke.state = "on";
    smoke.attributes_json = "{\"friendly_name\":\"Smoke\",\"device_class\":\"smoke\"}";
    state.on_ha_entity(smoke);
    ha::HaEntityUpdate lock;
    lock.entity_id = "lock.front";
    lock.state = "jammed";
    lock.attributes_json = "{\"friendly_name\":\"Front lock\"}";
    state.on_ha_entity(lock);
    ha::HaEntityUpdate light;
    light.entity_id = "light.kitchen";
    light.state = "unavailable";
    light.attributes_json = "{\"friendly_name\":\"Kitchen\"}";
    state.on_ha_entity(light);

    const AlertSummary a = state.alerts_summary();
    CHECK_EQ(a.openings, 1);
    CHECK_EQ(a.hazards, 1);
    CHECK_EQ(a.jammed_locks, 1);
    CHECK_EQ(a.unavailable, 1);
    CHECK_EQ(a.total(), 4);

    // History cache: fetch once, then served from cache within TTL.
    state.request_sensor_history("sensor.temp");
    state.on_entity_history("sensor.temp", {ha::HaHistoryPoint{20, 21.0f}, ha::HaHistoryPoint{10, 19.0f}});
    CHECK(state.history_for("sensor.temp") != nullptr);
    CHECK_EQ(state.history_for("sensor.temp")->points.size(), static_cast<std::size_t>(2));
    CHECK_EQ(state.history_for("sensor.temp")->points.front().value, 19.0f); // sorted oldest first
    CHECK_EQ(state.sensor_history().points.size(), static_cast<std::size_t>(2));
    // Legacy raw history_ now cached; request again uses cache.
    state.request_sensor_history("sensor.temp");
    CHECK(state.history_for("sensor.temp") != nullptr);

    // Unavailable entities are cleared when they recover.
    light.state = "on";
    state.on_ha_entity(light);
    CHECK_EQ(state.alerts_summary().unavailable, 0);
}

TEST_CASE(ota_manifest_version_and_install_flow) {
    OtaManifest m;
    const std::string body =
        "{\"version\":\"1.2.0\",\"url\":\"https://example.com/fw.bin\","
        "\"sha256\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\","
        "\"size\":1234}";
    CHECK(OtaManager::parse_manifest(body, m));
    CHECK_EQ(m.version, std::string("1.2.0"));
    CHECK(!OtaManager::parse_manifest("{\"version\":\"1.0.0\",\"url\":\"https://x\",\"sha256\":\"bad\"}", m));
    CHECK(!OtaManager::parse_manifest("{\"version\":\"1.0.0\",\"url\":\"ftp://x\",\"sha256\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}", m));

    CHECK(OtaManager::is_newer_version("1.2.0", "1.1.9"));
    CHECK(OtaManager::is_newer_version("v2.0", "1.9.9"));
    CHECK(!OtaManager::is_newer_version("1.0.0", "1.0.0"));
    CHECK(!OtaManager::is_newer_version("1.0.9", "1.1.0"));
    CHECK(OtaManager::is_newer_version("4.1.3", "4.1.3-beta"));
    CHECK(OtaManager::is_newer_version("v4.1.3", "4.1.3-beta"));
    CHECK(!OtaManager::is_newer_version("4.1.3-beta", "4.1.3"));
    CHECK(!OtaManager::is_newer_version("4.1.3-beta", "4.1.3-beta"));
    CHECK(OtaManager::is_newer_version("4.1.4", "4.1.3-beta"));
    CHECK(!OtaManager::is_newer_version("4.1.2", "4.1.3-beta"));
    CHECK(OtaManager::is_newer_version("4.1.3-beta.2", "4.1.3-beta.1"));
    CHECK(OtaManager::is_newer_version("4.1.3-rc.1", "4.1.3-beta"));

    MockOtaPlatform platform;
    platform.manifest_body = body;
    OtaManager ota;
    ota.set_platform(&platform);
    CHECK(ota.check("https://example.com/manifest.json", "1.1.0"));
    CHECK(ota.state() == OtaState::Available);
    CHECK(ota.install());
    CHECK(ota.state() == OtaState::Downloading);
    CHECK_EQ(platform.installed_url, std::string("https://example.com/fw.bin"));
    platform.progress = 50;
    ota.tick();
    CHECK_EQ(ota.progress(), 50);
    platform.done = true;
    platform.ok = true;
    platform.progress = 100;
    ota.tick();
    CHECK(ota.state() == OtaState::Installed);
    CHECK_EQ(platform.reboots, 1);

    // Up to date and failure paths.
    OtaManager ota2;
    ota2.set_platform(&platform);
    CHECK(ota2.check("https://example.com/manifest.json", "1.2.0"));
    CHECK(ota2.state() == OtaState::UpToDate);
    platform.ok_fetch = false;
    OtaManager ota3;
    ota3.set_platform(&platform);
    CHECK(!ota3.check("https://example.com/manifest.json", "1.0.0"));
    CHECK(ota3.state() == OtaState::Failed);
}

TEST_CASE(app_state_noop_updates_hidden_filters_and_url_reset) {
    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    AppState state(client, &store, &cache);
    state.on_ha_conn(ha::HaConnState::Connected, "ok");

    ha::HaEntityUpdate l1{"light.a", "on", "{\"friendly_name\":\"Light A\",\"brightness\":128}"};
    ha::HaEntityUpdate l2{"light.b", "on", "{\"friendly_name\":\"Light B\",\"brightness\":255}"};
    state.on_ha_entity(l1);
    state.on_ha_entity(l2);
    state.clear_dirty();

    // Identical no-op update must not mark values_dirty_.
    state.on_ha_entity(l1);
    CHECK(!state.is_values_dirty());

    // Unsupported domain must be ignored without setting values_dirty_.
    state.on_ha_entity(ha::HaEntityUpdate{"media_player.tv", "playing", "{\"friendly_name\":\"TV\"}"});
    CHECK(!state.is_values_dirty());

    // Hiding light.b excludes it from active_light_count() and turn_off_all_lights().
    CHECK_EQ(state.active_light_count(), 2);
    state.set_entity_hidden("light.b", true);
    CHECK_EQ(state.active_light_count(), 1);
    client.service_calls = 0;
    state.turn_off_all_lights();
    CHECK_EQ(client.service_calls, 1);
    CHECK_EQ(client.last_entity_id, std::string("light.a"));
    CHECK(state.lights()[1].is_on);

    // Hiding temperature sensors excludes them from indoor/outdoor resolution.
    state.on_ha_entity(ha::HaEntityUpdate{
        "sensor.out_temp", "5.0",
        "{\"friendly_name\":\"Outdoor\",\"device_class\":\"temperature\",\"unit_of_measurement\":\"°C\"}"
    });
    state.on_ha_entity(ha::HaEntityUpdate{
        "sensor.room_temp", "21.0",
        "{\"friendly_name\":\"Room\",\"device_class\":\"temperature\",\"unit_of_measurement\":\"°C\"}"
    });
    CHECK(state.resolve_outdoor_temp().has_value());
    CHECK_EQ(*state.resolve_outdoor_temp(), 5.0f);
    CHECK(state.resolve_indoor_temp().has_value());
    CHECK_EQ(*state.resolve_indoor_temp(), 21.0f);

    state.set_entity_hidden("sensor.out_temp", true);
    state.set_entity_hidden("sensor.room_temp", true);
    CHECK(!state.resolve_outdoor_temp().has_value());
    CHECK(!state.resolve_indoor_temp().has_value());

    // Changing HA URL clears stale entities; clearing URL/token disconnects.
    state.set_ha_config("ws://other.local:8123/api/websocket", "tok2", "");
    CHECK(state.lights().empty());
    CHECK(state.temp_sensors().empty());
    CHECK_EQ(client.last_url, std::string("ws://other.local:8123/api/websocket"));

    state.set_ha_config("", "", "");
    CHECK_EQ(client.disconnect_calls, 1);
}

TEST_CASE(app_state_actions_cache_history_cap_and_edge_cases) {
    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    AppState state(client, &store, &cache);

    state.on_ha_conn(ha::HaConnState::Connected, "ok");
    client.states_received = true;

    state.on_ha_entity(ha::HaEntityUpdate{"scene.movie", "unavailable", "{\"friendly_name\":\"Movie\"}"});
    CHECK_EQ(state.actions().size(), static_cast<std::size_t>(1));
    CHECK_EQ(state.alerts_summary().unavailable, 1);

    state.set_custom_name("scene.movie", "Cinema");
    CHECK_EQ(state.actions()[0].name, std::string("Cinema"));
    state.set_custom_name("scene.movie", "");
    CHECK_EQ(state.actions()[0].name, std::string("Movie"));

    state.save_cache_if_ready();
    CHECK(!cache.raw.empty());

    // Reload into a fresh AppState from cache and verify actions_ & using_cached_data().
    AppState restored(client, &store, &cache);
    CHECK_EQ(restored.actions().size(), static_cast<std::size_t>(1));
    CHECK_EQ(restored.actions()[0].entity_id, std::string("scene.movie"));
    CHECK(restored.using_cached_data());

    // History cache is capped at 32 entries.
    for (int i = 0; i < 40; ++i) {
        const std::string eid = "sensor.h" + std::to_string(i);
        restored.on_entity_history(eid, {ha::HaHistoryPoint{100 + i, static_cast<float>(i)}});
    }
    int present = 0;
    for (int i = 0; i < 40; ++i) {
        if (restored.history_for("sensor.h" + std::to_string(i)) != nullptr) ++present;
    }
    CHECK(present <= 32);

    // Wind direction handles negative bearings and NaN/Inf safely.
    CHECK_EQ(std::string(WeatherManager::wind_dir_label(-90.0f)), std::string(i18n::kWindDirs[6]));
    CHECK_EQ(std::string(WeatherManager::wind_dir_label(std::numeric_limits<float>::quiet_NaN())),
             std::string(i18n::kWindDirs[0]));
    CHECK_EQ(std::string(WeatherManager::wind_dir_label(std::numeric_limits<float>::infinity())),
             std::string(i18n::kWindDirs[0]));

    // OTA manifest size clamping and version overflow guard.
    OtaManifest m;
    CHECK(OtaManager::parse_manifest(
        "{\"version\":\"99999999999999999999.0.0\",\"url\":\"https://example.com/fw.bin\","
        "\"sha256\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\","
        "\"size\":-50}",
        m));
    CHECK_EQ(m.size, 0u);
    CHECK(OtaManager::is_newer_version("99999999999999999999.0.0", "1.0.0"));
}
