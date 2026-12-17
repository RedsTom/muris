#pragma once

#include "../platform/ha_client.h"
#include "device_cache.hpp"
#include "device_commands.hpp"
#include "domain_types.hpp"
#include "energy_manager.hpp"
#include "home_layout.hpp"
#include "i18n.hpp"
#include "ota_manager.hpp"
#include "loading_status.hpp"
#include "settings_store.hpp"
#include "weather_manager.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace app {

/**
 * @brief Dynamic application state store and Home Assistant service dispatcher.
 *
 * Single-threaded contract: all methods must be invoked on the main/UI thread
 * (callbacks from IHaClient are dispatched inside poll()).
 *
 * Discovers entities and areas dynamically from Home Assistant without any
 * hardcoded entity IDs or room names. Separates structural changes
 * (new entities/areas) from value updates via dirty flags so the UI only
 * rebuilds what changed.
 */
class AppState {
public:
    using LoadingStatus = app::LoadingStatus;

    /** @brief Dirty flags returned by consume_dirty() so the UI applies one consistent refresh. */
    /** @brief One-shot UI feedback emitted after a service call succeeds or fails. */
    struct CommandFeedback {
        std::string entity_id;
        std::string name;
        std::string detail;
        bool ok = true;
        uint32_t seq = 0;
    };

    struct DirtyFlags {
        bool structure = false;
        bool devices_list = false;
        bool weather = false;
        bool energy = false;
        bool history = false;
        bool values = false;
    };

    /** @brief Construct with an optional custom settings store (defaults to local JSON store). */
    explicit AppState(
        ha::IHaClient& client,
        ISettingsStore* store = nullptr,
        IDeviceCacheStore* cache_store = nullptr
    );

    /** @brief Wire this state as the client's callback target (called by the constructor). */
    void attach_client();

    /* Home Assistant ingestion callbacks */
    void on_ha_conn(ha::HaConnState new_state, const std::string& detail);
    void reconnect_ha();
    void on_ha_entity(const ha::HaEntityUpdate& update);
    void on_ha_registry(
        const std::vector<ha::HaAreaInfo>& areas,
        const std::unordered_map<std::string, std::string>& entity_to_area,
        const std::unordered_set<std::string>& ha_hidden_entities = {}
    );
    void on_weather_forecast(
        const std::string& entity_id,
        bool is_hourly,
        const std::vector<ha::HaForecastEntry>& entries
    );
    void on_energy_prefs(const std::vector<ha::HaEnergyMeterDef>& meters);
    void on_energy_stats(EnergyPeriod period, int day_offset, const std::vector<ha::HaEnergyDayStat>& stats);
    void shift_energy_day(int delta);
    void set_energy_period(EnergyPeriod period);
    void reset_energy_today();
    void on_request_error(int request_id, const std::string& detail);
    void on_entity_history(const std::string& entity_id, const std::vector<ha::HaHistoryPoint>& points);
    void request_sensor_history(const std::string& entity_id);
    void request_sensor_histories(const std::vector<std::string>& entity_ids);
    void on_service_result(const std::string& entity_id, bool ok, const std::string& detail);

    /* Optimistic device commands (rolled back when the service call cannot be sent) */
    void toggle_light(const std::string& entity_id);
    void set_light_brightness(const std::string& entity_id, int percent);
    void set_light_color_temp(const std::string& entity_id, int kelvin);
    void set_light_rgb(const std::string& entity_id, uint8_t r, uint8_t g, uint8_t b);
    void turn_off_all_lights();
    void send_cover_command(const std::string& entity_id, CoverCommand cmd, int position = 0);
    void adjust_climate_temp(const std::string& entity_id, float delta);
    void set_climate_temp(const std::string& entity_id, float target_temp);
    void toggle_climate_mode(const std::string& entity_id);
    void set_climate_hvac_mode(const std::string& entity_id, const std::string& mode);
    void set_climate_preset_mode(const std::string& entity_id, const std::string& preset);
    void send_alarm_command(const std::string& entity_id, const std::string& service, const std::string& code = {});
    void send_vacuum_command(const std::string& entity_id, const std::string& service);
    void clean_vacuum_rooms(const std::string& entity_id, const std::vector<std::string>& room_ids);
    void send_lock_command(const std::string& entity_id, bool lock);
    void run_scene(const std::string& entity_id);
    void run_script(const std::string& entity_id);

    /* User preferences */
    [[nodiscard]] bool is_ha_hidden(const std::string& entity_id) const;
    [[nodiscard]] bool is_entity_hidden(const std::string& entity_id) const;
    void set_entity_hidden(const std::string& entity_id, bool hidden);

    [[nodiscard]] std::string custom_name(const std::string& entity_id) const;
    void set_custom_name(const std::string& entity_id, const std::string& name);

    [[nodiscard]] int ambiance_mode() const { return settings_.ambiance_mode; }
    void set_ambiance_mode(int mode);

    [[nodiscard]] int brightness() const { return settings_.brightness; }
    void set_brightness(int percent);

    [[nodiscard]] bool night_mode_enabled() const { return settings_.night_mode_enabled; }
    [[nodiscard]] int night_brightness() const { return settings_.night_brightness; }
    void set_night_mode(bool enabled, int night_brightness_pct);
    /** @brief Return effective target brightness (applies night dim between 22:00 and 07:00 if enabled). */
    [[nodiscard]] uint8_t effective_target_brightness(int local_hour) const;

    [[nodiscard]] int sleep_timeout_sec() const { return settings_.sleep_timeout_sec; }
    void set_sleep_timeout_sec(int seconds);

    [[nodiscard]] bool has_settings_pin() const { return !settings_.pin_hash.empty() || !settings_.settings_pin.empty(); }
    [[nodiscard]] bool verify_settings_pin(const std::string& pin) const;
    /** @brief Set or clear (empty string) the 4..8 digit PIN. Invalid values are ignored. */
    void set_settings_pin(const std::string& pin, const std::string& current_pin = {});

    [[nodiscard]] bool light_theme() const { return settings_.ui_theme != 0; }
    void set_light_theme(bool light);

    [[nodiscard]] uint32_t bottom_nav_hidden_mask() const { return settings_.bottom_nav_hidden_mask; }
    void set_bottom_nav_hidden_mask(uint32_t mask);
    void set_bottom_nav_page_hidden(uint32_t bit, bool hidden);

    [[nodiscard]] const HomeLayout& home_layout() const { return cached_home_layout_; }
    void set_home_layout(const HomeLayout& layout);

    [[nodiscard]] const std::string& ota_manifest_url() const { return settings_.ota_manifest_url; }
    void set_ota_manifest_url(const std::string& url);
    void set_ota_platform(IOtaPlatform* platform) { ota_.set_platform(platform); }
    void set_firmware_version(const std::string& version) { firmware_version_ = version; }
    [[nodiscard]] const std::string& firmware_version() const { return firmware_version_; }
    /** @brief Start a firmware update check (non-blocking on hardware). */
    bool ota_check();
    bool ota_install();
    /** @brief Reboot the device (no-op when the platform has no reboot hook). */
    bool reboot_device();
    [[nodiscard]] const OtaManager& ota() const { return ota_; }
    [[nodiscard]] OtaManager& ota() { return ota_; }

    [[nodiscard]] const std::string& ha_url() const { return settings_.ha_url; }
    [[nodiscard]] const std::string& ha_token() const { return settings_.ha_token; }
    [[nodiscard]] const std::string& ha_weather_entity() const { return settings_.ha_weather_entity; }
    void set_ha_config(const std::string& url, const std::string& token, const std::string& weather_entity);
    /** @brief Apply build-time .env defaults only when no HA config is stored, and persist them. */
    void apply_baked_ha_defaults(const std::string& url, const std::string& token, const std::string& weather_entity);
    [[nodiscard]] bool is_ha_config_locked() const { return ha_config_locked_; }
    void set_ha_config_locked(bool locked) { ha_config_locked_ = locked; }

    [[nodiscard]] const std::string& wifi_ssid() const { return settings_.wifi_ssid; }
    [[nodiscard]] const std::string& wifi_password() const { return settings_.wifi_password; }
    /** @brief Look up the stored password for a saved Wi-Fi profile. */
    [[nodiscard]] bool wifi_password_for(const std::string& ssid, std::string& out) const;
    void set_wifi_credentials(const std::string& ssid, const std::string& password);
    [[nodiscard]] const std::vector<WifiProfile>& wifi_profiles() const { return settings_.wifi_profiles; }
    void add_or_update_wifi_profile(const std::string& ssid, const std::string& password);
    void remove_wifi_profile(const std::string& ssid);
    void forget_active_wifi_profile();

    [[nodiscard]] const std::string& indoor_temp_entity() const { return settings_.indoor_temp_entity; }
    void set_indoor_temp_entity(const std::string& entity_id);

    /* Settings export / import (JSON backup file) */
    enum class BackupResult {
        Ok = 0,
        IoError,
        InvalidFormat
    };
    void set_settings_backup_path(const std::string& path) { settings_backup_path_ = path; }
    [[nodiscard]] const std::string& settings_backup_path() const { return settings_backup_path_; }
    [[nodiscard]] std::string export_settings_json() const;
    [[nodiscard]] BackupResult export_settings_backup() const;
    [[nodiscard]] BackupResult import_settings_backup();

    /* Read-only queries & lookups */
    [[nodiscard]] int active_light_count() const;
    [[nodiscard]] int open_binary_sensor_count() const;
    [[nodiscard]] int alert_binary_sensor_count() const;
    [[nodiscard]] AlertSummary alerts_summary() const;
    [[nodiscard]] std::vector<CommandFeedback> take_feedback();
    [[nodiscard]] uint64_t last_sync_epoch() const { return last_sync_epoch_; }
    [[nodiscard]] bool using_cached_data() const;
    [[nodiscard]] std::string area_name(const std::string& area_id) const;

    [[nodiscard]] ha::HaConnState conn_state() const { return conn_state_; }
    [[nodiscard]] ha::IHaClient::HaLoadProgress ha_load_progress() const { return client_.load_progress(); }
    [[nodiscard]] LoadingStatus loading_status() const;
    [[nodiscard]] const std::string& conn_detail() const { return conn_detail_; }

    /** @brief Resolve outdoor temperature (weather entity, or fallback to outdoor sensor). */
    [[nodiscard]] std::optional<float> resolve_outdoor_temp() const;

    /** @brief Resolve indoor temperature (configured sensor, or average of indoor sensors / first thermostat). */
    [[nodiscard]] std::optional<float> resolve_indoor_temp() const;

    /**
     * @brief Find helpers return pointers into internal vectors. They stay valid
     * until the next ingestion call that inserts a new entity (vector reallocation).
     */
    [[nodiscard]] const LightEntity* find_light(const std::string& entity_id) const;
    [[nodiscard]] const CoverEntity* find_cover(const std::string& entity_id) const;
    [[nodiscard]] const ClimateEntity* find_climate(const std::string& entity_id) const;
    [[nodiscard]] const AlarmEntity* find_alarm(const std::string& entity_id) const;
    [[nodiscard]] const VacuumEntity* find_vacuum(const std::string& entity_id) const;
    [[nodiscard]] const LockEntity* find_lock(const std::string& entity_id) const;
    [[nodiscard]] const BinarySensorEntity* find_binary_sensor(const std::string& entity_id) const;
    [[nodiscard]] const TempSensorEntity* find_temp_or_humidity_sensor(const std::string& entity_id) const;

    [[nodiscard]] const std::vector<AreaInfo>& areas() const { return areas_; }
    [[nodiscard]] const std::vector<LightEntity>& lights() const { return lights_; }
    [[nodiscard]] const std::vector<CoverEntity>& covers() const { return covers_; }
    [[nodiscard]] const std::vector<ClimateEntity>& climates() const { return climates_; }
    [[nodiscard]] const std::vector<AlarmEntity>& alarms() const { return alarms_; }
    [[nodiscard]] const std::vector<VacuumEntity>& vacuums() const { return vacuums_; }
    [[nodiscard]] const std::vector<ActionEntity>& actions() const { return actions_; }
    [[nodiscard]] const ActionEntity* find_action(const std::string& entity_id) const;
    [[nodiscard]] const std::vector<LockEntity>& locks() const { return locks_; }
    [[nodiscard]] const std::vector<BinarySensorEntity>& binary_sensors() const { return binary_sensors_; }
    [[nodiscard]] const std::vector<TempSensorEntity>& temp_sensors() const { return temp_sensors_; }
    [[nodiscard]] const std::vector<TempSensorEntity>& humidity_sensors() const { return humidity_sensors_; }
    [[nodiscard]] const SensorHistory& sensor_history() const { return history_; }
    [[nodiscard]] const SensorHistory* history_for(const std::string& entity_id) const;
    [[nodiscard]] const WeatherEntity& weather() const { return weather_mgr_.state(); }
    [[nodiscard]] const EnergyState& energy() const { return energy_mgr_.state(); }

    /** @brief Configure the weather.* entity_id to track (empty = widget hidden). */
    void set_weather_entity_id(const std::string& entity_id);

    /** @brief Configure electricity & water sensor entity IDs for the Energy page. */
    void set_energy_entities(
        const std::vector<std::string>& elec_ids,
        const std::vector<std::string>& water_ids
    );

    /** @brief Override weather condition for previewing Lock Screen ambiances. */
    void set_preview_weather(WeatherCondition cond);

    /* Dirty flags for incremental UI synchronization */
    [[nodiscard]] bool is_loading_devices() const;
    [[nodiscard]] bool is_structure_dirty() const { return structure_dirty_; }
    [[nodiscard]] bool is_devices_list_dirty() const { return devices_list_dirty_; }
    [[nodiscard]] bool is_weather_dirty() const { return weather_dirty_; }
    [[nodiscard]] bool is_energy_dirty() const { return energy_dirty_; }
    /** @brief True at night: uses HA sun.sun when available, else an hour-based fallback. */
    [[nodiscard]] bool is_night(int local_hour) const;
    [[nodiscard]] bool is_history_dirty() const { return history_dirty_; }
    [[nodiscard]] bool is_values_dirty() const { return values_dirty_; }

    /** @brief Return pending dirty flags and clear them in one call. */
    DirtyFlags consume_dirty();
    void clear_dirty() {
        structure_dirty_ = false;
        devices_list_dirty_ = false;
        weather_dirty_ = false;
        energy_dirty_ = false;
        history_dirty_ = false;
        values_dirty_ = false;
    }

    /** @brief Persist the fresh device snapshot once after initial sync finishes. */
    void save_cache_if_ready();

    /**
     * @brief Periodic maintenance driven by the UI timer (monotonic milliseconds).
     *
     * Refreshes weather forecasts every 5 minutes and requests a full state
     * snapshot every 5 minutes as a safety net for missed real-time events.
     */
    void tick(uint32_t now_ms);

private:
    bool dispatch_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& data_json
    );
    void apply_settings(const PersistedSettings& loaded);
    void refresh_home_layout_cache();
    void clear_ha_entities();
    [[nodiscard]] std::string entity_display_name(const std::string& entity_id) const;
    void refresh_entity_names();
    void persist_settings();
    void load_device_cache();
    [[nodiscard]] std::string resolve_area(const std::string& entity_id) const;
    [[nodiscard]] std::string resolve_display_name(const std::string& entity_id, const std::string& ha_name) const;
    [[nodiscard]] bool states_received() const { return client_.load_progress().states_received; }

    ha::IHaClient& client_;
    DeviceCommandService commands_;
    ha::HaConnState conn_state_ = ha::HaConnState::Disconnected;
    std::string conn_detail_ = i18n::kOffline;

    std::vector<AreaInfo> areas_;
    std::unordered_map<std::string, std::string> entity_to_area_;
    std::unordered_set<std::string> ha_hidden_entities_;
    std::unordered_map<std::string, std::string> ha_names_;
    std::unordered_map<std::string, KnownSensor> known_sensors_;

    std::vector<LightEntity> lights_;
    std::vector<CoverEntity> covers_;
    std::vector<ClimateEntity> climates_;
    std::vector<AlarmEntity> alarms_;
    std::vector<VacuumEntity> vacuums_;
    std::vector<ActionEntity> actions_;
    std::vector<LockEntity> locks_;
    std::vector<BinarySensorEntity> binary_sensors_;
    std::vector<TempSensorEntity> temp_sensors_;
    std::vector<TempSensorEntity> humidity_sensors_;
    SensorHistory history_;
    std::unordered_map<std::string, SensorHistory> history_cache_;
    std::unordered_set<std::string> history_inflight_;
    std::unordered_set<std::string> unavailable_entities_;
    std::vector<CommandFeedback> feedback_;
    uint32_t feedback_seq_ = 0;
    uint64_t last_sync_epoch_ = 0;
    uint32_t next_reconnect_ms_ = 0;
    uint32_t reconnect_backoff_ms_ = 2000;

    WeatherManager weather_mgr_;
    OtaManager ota_;
    std::string firmware_version_ = "dev";
    bool ota_auto_check_armed_ = false;
    uint32_t ota_next_check_ms_ = 0;
    EnergyManager energy_mgr_;

    SettingsStore default_store_;
    ISettingsStore* settings_store_ = nullptr;
    FileDeviceCacheStore default_cache_store_{"controlscreen_devices_cache.json"};
    IDeviceCacheStore* cache_store_ = nullptr;
    bool cache_saved_this_session_ = false;
    int cache_save_attempts_ = 0;
    PersistedSettings settings_;
    HomeLayout cached_home_layout_;
    std::string cached_home_layout_json_;
    bool home_layout_cached_ = false;
    std::string settings_backup_path_ = "controlscreen_settings_backup.json";
    bool ha_config_locked_ = false;

    bool initial_states_requested_ = false;
    bool initial_states_received_ = false;
    bool initial_load_done_ = false;
    uint32_t now_ms_ = 0;
    uint32_t last_state_resync_ms_ = 0;
    bool structure_dirty_ = true;
    bool devices_list_dirty_ = true;
    bool weather_dirty_ = true;
    bool energy_dirty_ = true;
    bool sun_known_ = false;
    bool sun_below_horizon_ = false;
    bool history_dirty_ = false;
    bool values_dirty_ = true;
};

} // namespace app
