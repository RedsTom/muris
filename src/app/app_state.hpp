#pragma once

#include "../platform/ha_client.h"
#include "domain_types.hpp"
#include "settings_store.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace app {

/**
 * @brief Dynamic application state store and Home Assistant service dispatcher.
 *
 * Discovers entities and areas dynamically from Home Assistant without any
 * hardcoded entity IDs or room names. Separates structural changes
 * (new entities/areas) from value updates so the UI only rebuilds when needed.
 */
class AppState {
public:
    explicit AppState(ha::IHaClient& client);

    void on_ha_conn(ha::HaConnState new_state, const std::string& detail);
    void reconnect_ha();
    void on_ha_entity(const ha::HaEntityUpdate& update);
    void on_ha_registry(
        const std::vector<ha::HaAreaInfo>& areas,
        const std::unordered_map<std::string, std::string>& entity_to_area
    );
    void on_weather_forecast(
        const std::string& entity_id,
        bool is_hourly,
        const std::vector<ha::HaForecastEntry>& entries
    );
    void on_energy_prefs(const std::vector<ha::HaEnergyMeterDef>& meters);
    void on_energy_stats(int day_offset, const std::vector<ha::HaEnergyDayStat>& stats);
    void shift_energy_day(int delta);

    void toggle_light(const std::string& entity_id);
    void set_light_brightness(const std::string& entity_id, int percent);
    void turn_off_all_lights();
    void send_cover_command(const std::string& entity_id, CoverCommand cmd, int position = 0);
    void adjust_climate_temp(const std::string& entity_id, float delta);
    void toggle_climate_mode(const std::string& entity_id);
    void set_climate_hvac_mode(const std::string& entity_id, const std::string& mode);
    void set_climate_preset_mode(const std::string& entity_id, const std::string& preset);
    void send_alarm_command(const std::string& entity_id, const std::string& service, const std::string& code = "1234");
    void send_vacuum_command(const std::string& entity_id, const std::string& service);
    void clean_vacuum_rooms(const std::string& entity_id, const std::vector<std::string>& rooms);

    [[nodiscard]] bool is_entity_hidden(const std::string& entity_id) const;
    void set_entity_hidden(const std::string& entity_id, bool hidden);

    [[nodiscard]] std::string custom_name(const std::string& entity_id) const;
    void set_custom_name(const std::string& entity_id, const std::string& name);

    [[nodiscard]] int ambiance_mode() const { return settings_.ambiance_mode; }
    void set_ambiance_mode(int mode);

    [[nodiscard]] int brightness() const { return settings_.brightness; }
    void set_brightness(int percent);

    [[nodiscard]] int sleep_timeout_sec() const { return settings_.sleep_timeout_sec; }
    void set_sleep_timeout_sec(int seconds);

    [[nodiscard]] const std::string& wifi_ssid() const { return settings_.wifi_ssid; }
    [[nodiscard]] const std::string& wifi_password() const { return settings_.wifi_password; }
    void set_wifi_credentials(const std::string& ssid, const std::string& password);

    [[nodiscard]] const std::string& indoor_temp_entity() const { return settings_.indoor_temp_entity; }
    void set_indoor_temp_entity(const std::string& entity_id);

    [[nodiscard]] int active_light_count() const;
    [[nodiscard]] std::string area_name(const std::string& area_id) const;
    [[nodiscard]] ha::HaConnState conn_state() const { return conn_state_; }
    [[nodiscard]] const std::string& conn_detail() const { return conn_detail_; }

    [[nodiscard]] const std::vector<AreaInfo>& areas() const { return areas_; }
    [[nodiscard]] const std::vector<LightEntity>& lights() const { return lights_; }
    [[nodiscard]] const std::vector<CoverEntity>& covers() const { return covers_; }
    [[nodiscard]] const std::vector<ClimateEntity>& climates() const { return climates_; }
    [[nodiscard]] const std::vector<AlarmEntity>& alarms() const { return alarms_; }
    [[nodiscard]] const std::vector<VacuumEntity>& vacuums() const { return vacuums_; }
    [[nodiscard]] const std::vector<TempSensorEntity>& temp_sensors() const { return temp_sensors_; }
    [[nodiscard]] const std::vector<TempSensorEntity>& humidity_sensors() const { return humidity_sensors_; }
    [[nodiscard]] const WeatherEntity& weather() const { return weather_; }
    [[nodiscard]] const EnergyState& energy() const { return energy_; }

    /** @brief Configure the weather.* entity_id to track (empty = widget hidden). */
    void set_weather_entity_id(const std::string& entity_id);

    /** @brief Configure electricity & water sensor entity IDs for the Energy page. */
    void set_energy_entities(
        const std::vector<std::string>& elec_ids,
        const std::vector<std::string>& water_ids
    );

    /** @brief Override weather condition for previewing Lock Screen ambiances. */
    void set_preview_weather(WeatherCondition cond);

    [[nodiscard]] bool is_loading_devices() const;
    [[nodiscard]] bool is_structure_dirty() const { return structure_dirty_; }
    [[nodiscard]] bool is_devices_list_dirty() const { return devices_list_dirty_; }
    [[nodiscard]] bool is_weather_dirty() const { return weather_dirty_; }
    [[nodiscard]] bool is_energy_dirty() const { return energy_dirty_; }
    [[nodiscard]] bool is_values_dirty() const { return values_dirty_; }
    void clear_dirty() {
        structure_dirty_ = false;
        devices_list_dirty_ = false;
        weather_dirty_ = false;
        energy_dirty_ = false;
        values_dirty_ = false;
    }

private:
    void dispatch_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& data_json = {}
    );
    [[nodiscard]] std::string resolve_area(const std::string& entity_id) const;
    [[nodiscard]] std::string resolve_display_name(const std::string& entity_id, const std::string& ha_name) const;
    void rebuild_energy_meters();
    void request_energy_day(int day_offset);

    ha::IHaClient& client_;
    ha::HaConnState conn_state_ = ha::HaConnState::Disconnected;
    std::string conn_detail_ = "Hors ligne";

    std::vector<AreaInfo> areas_;
    std::unordered_map<std::string, std::string> entity_to_area_;
    struct KnownSensor {
        std::string name;
        std::string unit;
        float value = 0.0f;
        bool valid = false;
    };
    std::unordered_map<std::string, std::string> ha_names_;
    std::unordered_map<std::string, KnownSensor> known_sensors_;

    std::vector<LightEntity> lights_;
    std::vector<CoverEntity> covers_;
    std::vector<ClimateEntity> climates_;
    std::vector<AlarmEntity> alarms_;
    std::vector<VacuumEntity> vacuums_;
    std::vector<TempSensorEntity> temp_sensors_;
    std::vector<TempSensorEntity> humidity_sensors_;
    std::string configured_weather_entity_;
    WeatherEntity weather_;
    std::vector<std::string> configured_elec_entities_;
    std::vector<std::string> configured_water_entities_;
    std::vector<ha::HaEnergyMeterDef> ha_energy_meters_;
    EnergyState energy_;

    SettingsStore settings_store_;
    PersistedSettings settings_;

    bool initial_states_received_ = false;
    bool structure_dirty_ = true;
    bool devices_list_dirty_ = true;
    bool weather_dirty_ = true;
    bool energy_dirty_ = true;
    bool values_dirty_ = true;
};

} // namespace app
