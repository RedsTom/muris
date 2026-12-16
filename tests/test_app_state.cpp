#include "test_framework.hpp"
#include "mock_ha_client.hpp"

#include "app/app_state.hpp"

#include <cstdio>
#include <fstream>
#include <string>

using namespace app;

namespace {

class MemorySettingsStore final : public ISettingsStore {
public:
    mutable PersistedSettings stored;
    mutable int saves = 0;

    PersistedSettings load() const override { return stored; }
    bool save(const PersistedSettings& settings) const override {
        stored = settings;
        ++saves;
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

const char* kBackupPath = "controlscreen_test_backup.json";

void write_file(const char* path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

} // namespace

TEST_CASE(app_state_backup_export_import) {
    std::remove(kBackupPath);

    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    AppState state(client, &store, &cache);
    state.set_settings_backup_path(kBackupPath);

    state.set_wifi_credentials("Home", "pass");
    state.add_or_update_wifi_profile("Cabin", "abc");
    state.set_brightness(33);
    state.set_ambiance_mode(1);
    state.set_indoor_temp_entity("sensor.living_temp");

    state.set_settings_pin("4321");
    state.set_ha_config("http://ha", "secret-token", "");
    const std::string exported = state.export_settings_json();
    CHECK(exported.find("Home") != std::string::npos);
    CHECK(exported.find("secret-token") == std::string::npos);
    CHECK(exported.find("\"password\":\"pass\"") == std::string::npos);
    CHECK(exported.find("\"password\":\"abc\"") == std::string::npos);
    CHECK(exported.find("pin_hash") == std::string::npos || exported.find("\"pin_hash\":\"\"") != std::string::npos);

    CHECK(state.export_settings_backup() == AppState::BackupResult::Ok);
    {
        std::ifstream in(kBackupPath);
        CHECK(in.is_open());
        std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(content.find("\"wifi_ssid\"") != std::string::npos);
        CHECK(content.find("secret-token") == std::string::npos);
        CHECK(content.find("\"password\":\"pass\"") == std::string::npos);
        CHECK(content.find("\"password\":\"abc\"") == std::string::npos);
    }
    state.set_ha_config("http://ha", "new-token", "");

    // Mutate settings after export.
    state.set_wifi_credentials("Other", "xyz");
    state.set_brightness(90);
    state.set_ambiance_mode(0);
    state.set_indoor_temp_entity("");
    state.clear_dirty();

    CHECK(state.import_settings_backup() == AppState::BackupResult::Ok);
    CHECK_EQ(state.wifi_ssid(), std::string("Home"));
    CHECK_EQ(state.wifi_password(), std::string("pass"));
    CHECK_EQ(state.brightness(), 33);
    CHECK_EQ(state.ambiance_mode(), 1);
    CHECK_EQ(state.indoor_temp_entity(), std::string("sensor.living_temp"));
    CHECK_EQ(state.wifi_profiles().size(), static_cast<std::size_t>(2));
    CHECK(state.is_structure_dirty());
    CHECK(state.is_devices_list_dirty());
    CHECK(state.is_values_dirty());
    CHECK_EQ(store.stored.wifi_ssid, std::string("Home"));
    CHECK_EQ(state.ha_token(), std::string("new-token"));
    CHECK(state.verify_settings_pin("4321"));

    // Invalid backup is rejected and does not modify current settings.
    write_file(kBackupPath, "not json");
    CHECK(state.import_settings_backup() == AppState::BackupResult::InvalidFormat);
    CHECK_EQ(state.wifi_ssid(), std::string("Home"));
    write_file(kBackupPath, "{}");
    CHECK(state.import_settings_backup() == AppState::BackupResult::InvalidFormat);

    // Missing file returns IoError.
    std::remove(kBackupPath);
    CHECK(state.import_settings_backup() == AppState::BackupResult::IoError);

    // Export to an impossible path returns IoError.
    state.set_settings_backup_path("nonexistent_dir_xyz/backup.json");
    CHECK(state.export_settings_backup() == AppState::BackupResult::IoError);
    std::remove(kBackupPath);
}

TEST_CASE(app_state_migrates_legacy_plaintext_pin) {
    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    store.stored.settings_pin = "2468";
    AppState state(client, &store, &cache);
    CHECK(state.has_settings_pin());
    CHECK(state.verify_settings_pin("2468"));
    CHECK(!state.verify_settings_pin("0000"));
    CHECK(store.stored.settings_pin.empty());
    CHECK(!store.stored.pin_hash.empty());
    CHECK(!store.stored.pin_salt.empty());
}

TEST_CASE(app_state_settings_persist_and_queries) {
    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    store.stored.ha_url = "ws://ha.local:8123/api/websocket";
    store.stored.ha_token = "tok";
    store.stored.ha_weather_entity = "weather.home";
    store.stored.wifi_ssid = "Home";
    store.stored.wifi_password = "pass";

    AppState state(client, &store, &cache);
    // Legacy single credential is migrated into wifi_profiles on load.
    CHECK_EQ(state.wifi_profiles().size(), static_cast<std::size_t>(1));
    CHECK_EQ(state.wifi_profiles()[0].ssid, std::string("Home"));

    state.set_ha_config("ws://ha.local:8123/api/websocket", "tok", "weather.home");
    CHECK_EQ(client.last_url, std::string("ws://ha.local:8123/api/websocket"));
    state.set_weather_entity_id("weather.home");

    // Ingest a light, a temp sensor and weather to verify discovery and dirty flags.
    state.on_ha_conn(ha::HaConnState::Connected, "ok");
    state.on_ha_registry(
        {ha::HaAreaInfo{"kitchen", "Kitchen"}},
        {{"light.kitchen", "kitchen"}},
        {}
    );
    CHECK(client.get_states_calls == 1);

    ha::HaEntityUpdate light;
    light.entity_id = "light.kitchen";
    light.state = "on";
    light.attributes_json = "{\"friendly_name\":\"Kitchen light\",\"brightness\":255}";
    state.on_ha_entity(light);
    CHECK_EQ(state.lights().size(), static_cast<std::size_t>(1));
    CHECK_EQ(state.lights()[0].area_id, std::string("kitchen"));
    CHECK_EQ(state.active_light_count(), 1);

    ha::HaEntityUpdate sensor;
    sensor.entity_id = "sensor.living_temp";
    sensor.state = "21.5";
    sensor.attributes_json =
        "{\"friendly_name\":\"Living temp\",\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\"}";
    state.on_ha_entity(sensor);
    CHECK_EQ(state.temp_sensors().size(), static_cast<std::size_t>(1));
    CHECK(state.resolve_indoor_temp().has_value());
    CHECK_EQ(*state.resolve_indoor_temp(), 21.5f);

    state.set_custom_name("light.kitchen", "Cuisine");
    CHECK_EQ(state.custom_name("light.kitchen"), std::string("Cuisine"));
    CHECK_EQ(state.find_light("light.kitchen")->name, std::string("Cuisine"));

    state.set_entity_hidden("light.kitchen", true);
    CHECK(state.is_entity_hidden("light.kitchen"));
    state.set_entity_hidden("light.kitchen", false);
    CHECK(!state.is_entity_hidden("light.kitchen"));

    // Service dispatch is optimistic and forwarded when connected.
    state.toggle_light("light.kitchen");
    CHECK(!state.find_light("light.kitchen")->is_on);
    CHECK_EQ(client.last_domain, std::string("light"));
    CHECK_EQ(client.last_service, std::string("turn_off"));
    CHECK_EQ(client.last_entity_id, std::string("light.kitchen"));

    state.set_energy_entities({"sensor.energy"}, {});
    CHECK(state.energy().available);
    CHECK_EQ(state.energy().electricity.size(), static_cast<std::size_t>(1));

    // Night brightness clamp and effective brightness.
    state.set_night_mode(true, 2);
    CHECK_EQ(state.night_brightness(), 10);
    state.set_brightness(50);
    CHECK_EQ(state.effective_target_brightness(12), 50);
    CHECK_EQ(state.effective_target_brightness(23), 10);

    // PIN persistence with validation (digits only, 4..8).
    state.set_settings_pin("12");
    CHECK(!state.has_settings_pin());
    state.set_settings_pin("abcd");
    CHECK(!state.has_settings_pin());
    state.set_settings_pin("123456789");
    CHECK(!state.has_settings_pin());
    state.set_settings_pin("1234");
    CHECK(state.has_settings_pin());
    CHECK(state.verify_settings_pin("1234"));
    CHECK(!state.verify_settings_pin("0000"));
    CHECK(store.stored.settings_pin.empty());
    CHECK(!store.stored.pin_hash.empty());
    CHECK(!store.stored.pin_salt.empty());
    // Changing or clearing the PIN requires the current PIN.
    state.set_settings_pin("5678", "0000");
    CHECK(state.verify_settings_pin("1234"));
    state.set_settings_pin("5678", "1234");
    CHECK(state.verify_settings_pin("5678"));
    CHECK(!state.verify_settings_pin("1234"));
    state.set_settings_pin("", "0000");
    CHECK(state.has_settings_pin());
    state.set_settings_pin("", "5678");
    CHECK(!state.has_settings_pin());
    CHECK(store.stored.pin_hash.empty());

    // consume_dirty returns pending flags and clears them.
    state.set_entity_hidden("light.kitchen", true);
    const AppState::DirtyFlags f = state.consume_dirty();
    CHECK(f.structure);
    CHECK(f.energy);
    CHECK(f.values);
    CHECK(!state.is_structure_dirty());
    CHECK(!state.is_energy_dirty());
}

TEST_CASE(app_state_commands_rollback_when_offline) {
    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    AppState state(client, &store, &cache);
    state.on_ha_conn(ha::HaConnState::Connected, "ok");

    ha::HaEntityUpdate light;
    light.entity_id = "light.kitchen";
    light.state = "on";
    light.attributes_json = "{\"friendly_name\":\"Kitchen light\"}";
    state.on_ha_entity(light);
    CHECK(state.find_light("light.kitchen")->is_on);

    // Disconnected: optimistic state must not change.
    state.on_ha_conn(ha::HaConnState::Disconnected, "offline");
    state.toggle_light("light.kitchen");
    CHECK(state.find_light("light.kitchen")->is_on);

    // Connected but call_service fails: state rolls back.
    state.on_ha_conn(ha::HaConnState::Connected, "ok");
    client.fail_services = true;
    state.toggle_light("light.kitchen");
    CHECK(state.find_light("light.kitchen")->is_on);

    client.fail_services = false;
    state.toggle_light("light.kitchen");
    CHECK(!state.find_light("light.kitchen")->is_on);
}

TEST_CASE(app_state_cache_keeps_raw_names_and_custom_name_reset) {
    test::MockHaClient client;
    MemorySettingsStore store;
    MemoryCacheStore cache;
    {
        AppState state(client, &store, &cache);
        state.on_ha_conn(ha::HaConnState::Connected, "ok");
        ha::HaEntityUpdate light;
        light.entity_id = "light.kitchen";
        light.state = "on";
        light.attributes_json = "{\"friendly_name\":\"Kitchen light\"}";
        state.on_ha_entity(light);
        state.set_custom_name("light.kitchen", "Cuisine");
        state.save_cache_if_ready();
        CHECK(cache.raw.find("Kitchen light") != std::string::npos);
        CHECK(cache.raw.find("Cuisine") == std::string::npos);
    }
    // New session from cache: custom name applies, then resetting it restores HA name.
    {
        MemorySettingsStore store2;
        store2.stored.custom_names["light.kitchen"] = "Cuisine";
        AppState state(client, &store2, &cache);
        CHECK(state.find_light("light.kitchen") != nullptr);
        CHECK_EQ(state.find_light("light.kitchen")->name, std::string("Cuisine"));
        state.set_custom_name("light.kitchen", "");
        CHECK_EQ(state.find_light("light.kitchen")->name, std::string("Kitchen light"));
    }
}
