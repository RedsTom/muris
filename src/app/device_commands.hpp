#pragma once

/**
 * @file device_commands.hpp
 * @brief Optimistic device command dispatcher with rollback on send failure.
 *
 * Keeps Home Assistant service calls out of AppState's ingestion logic.
 */

#include "domain_types.hpp"
#include "../platform/ha_client.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace app {

class DeviceCommandService {
public:
    /**
     * @brief Sends a service call. Returns false when the command could not be sent.
     */
    using DispatchFn = std::function<bool(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& data_json
    )>;

    explicit DeviceCommandService(DispatchFn dispatch) : dispatch_(std::move(dispatch)) {}

    void toggle_light(std::vector<LightEntity>& lights, const std::string& entity_id);
    void set_light_brightness(std::vector<LightEntity>& lights, const std::string& entity_id, int percent);
    void set_light_color_temp(std::vector<LightEntity>& lights, const std::string& entity_id, int kelvin);
    void set_light_rgb(std::vector<LightEntity>& lights, const std::string& entity_id, uint8_t r, uint8_t g, uint8_t b);
    void turn_off_all_lights(
        std::vector<LightEntity>& lights,
        const std::function<bool(const std::string&)>& is_hidden = {}
    );
    void send_cover_command(std::vector<CoverEntity>& covers, const std::string& entity_id, CoverCommand cmd, int position);
    void adjust_climate_temp(std::vector<ClimateEntity>& climates, const std::string& entity_id, float delta);
    void set_climate_temp(std::vector<ClimateEntity>& climates, const std::string& entity_id, float target_temp);
    void toggle_climate_mode(std::vector<ClimateEntity>& climates, const std::string& entity_id);
    void set_climate_hvac_mode(std::vector<ClimateEntity>& climates, const std::string& entity_id, const std::string& mode);
    void set_climate_preset_mode(std::vector<ClimateEntity>& climates, const std::string& entity_id, const std::string& preset);
    void send_alarm_command(std::vector<AlarmEntity>& alarms, const std::string& entity_id, const std::string& service, const std::string& code);
    void send_vacuum_command(std::vector<VacuumEntity>& vacuums, const std::string& entity_id, const std::string& service);
    void clean_vacuum_rooms(std::vector<VacuumEntity>& vacuums, const std::string& entity_id, const std::vector<std::string>& room_ids);
    void send_lock_command(std::vector<LockEntity>& locks, const std::string& entity_id, bool lock);

    /** @brief True when at least one command was sent (or rolled back) on this call. */
    [[nodiscard]] bool consumed_change() const { return changed_; }
    void clear_change() { changed_ = false; }

private:
    DispatchFn dispatch_;
    bool changed_ = false;
};

} // namespace app
