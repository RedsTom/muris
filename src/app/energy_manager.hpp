#pragma once

/**
 * @file energy_manager.hpp
 * @brief Self-contained business logic for Energy meters, day navigation, and cost resolution.
 */

#include "../platform/ha_client.h"
#include "domain_types.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct cJSON;

namespace app {

/**
 * @brief Manages electricity and water energy meters, recorder statistics requests,
 * and daily cost calculations (dedicated cost stat > fixed price > tariff entity).
 */
class EnergyManager {
public:
    using NameResolver = std::function<std::string(const std::string& entity_id, const std::string& ha_name)>;

    void set_configured_entities(
        const std::vector<std::string>& elec_ids,
        const std::vector<std::string>& water_ids,
        const std::unordered_map<std::string, KnownSensor>& known_sensors,
        const NameResolver& resolve_name
    );

    void on_energy_prefs(
        const std::vector<ha::HaEnergyMeterDef>& meters,
        const std::unordered_map<std::string, KnownSensor>& known_sensors,
        const NameResolver& resolve_name
    );

    void request_day(int day_offset, ha::IHaClient& client, ha::HaConnState conn_state);
    void shift_day(int delta, ha::IHaClient& client, ha::HaConnState conn_state);
    void set_period(EnergyPeriod period, ha::IHaClient& client, ha::HaConnState conn_state);
    void reset_today(ha::IHaClient& client, ha::HaConnState conn_state);

    /** @brief Apply recorder statistics and compute period costs. Returns true if applied. */
    bool on_stats(
        EnergyPeriod period,
        int day_offset,
        const std::vector<ha::HaEnergyDayStat>& stats,
        const std::unordered_map<std::string, KnownSensor>& known_sensors
    );

    /** @brief Update meter display name and unit when its corresponding entity updates. */
    bool on_entity_metadata(const std::string& entity_id, const std::string& friendly, const cJSON* attrs);

    /** @brief Update meter display name after a user rename. */
    bool rename_entity(const std::string& entity_id, const std::string& new_name);

    /** @brief Clear loading flag if the Home Assistant connection drops. */
    void on_disconnected();

    /** @brief Format a localized date heading for a given period and offset (0 = current, -1 = previous). */
    [[nodiscard]] static std::string format_period_title(EnergyPeriod period, int offset);
    [[nodiscard]] static std::string format_day_title(int day_offset);

    [[nodiscard]] const EnergyState& state() const { return energy_; }

private:
    void rebuild_meters(
        const std::unordered_map<std::string, KnownSensor>& known_sensors,
        const NameResolver& resolve_name
    );

    std::vector<std::string> configured_elec_entities_;
    std::vector<std::string> configured_water_entities_;
    std::vector<ha::HaEnergyMeterDef> ha_energy_meters_;
    EnergyState energy_;
};

} // namespace app
