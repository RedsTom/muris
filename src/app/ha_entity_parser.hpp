#pragma once

/**
 * @file ha_entity_parser.hpp
 * @brief Domain-specific parsers converting Home Assistant entity updates into
 * typed domain structs (lights, covers, climates, alarms, vacuums, sensors).
 */

#include "../platform/ha_client.h"
#include "domain_types.hpp"

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

struct cJSON;

namespace app::parser {

/** @brief Return true if the entity domain is ingested by the dashboard. */
bool is_supported_domain(const std::string& entity_id);

/** @brief Attribute keys consumed by parsers/managers (kept when trimming payloads). */
const std::vector<const char*>& kept_attribute_keys();

/** @brief Map a Home Assistant weather state string to a normalized WeatherCondition. */
WeatherCondition map_ha_weather(const std::string& state);

/** @brief Upsert a light or switch entity; returns true if a new entity was inserted. */
bool upsert_light(
    std::vector<LightEntity>& lights,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& domain,
    const std::string& friendly,
    const std::string& area
);

/** @brief Upsert a cover entity; returns true if a new entity was inserted. */
bool upsert_cover(
    std::vector<CoverEntity>& covers,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area
);

/** @brief Upsert a climate entity; returns true if a new entity was inserted. */
bool upsert_climate(
    std::vector<ClimateEntity>& climates,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area
);

/** @brief Upsert an alarm control panel entity; returns true if a new entity was inserted. */
bool upsert_alarm(
    std::vector<AlarmEntity>& alarms,
    const ha::HaEntityUpdate& update,
    const std::string& friendly,
    const std::string& area
);

/** @brief Upsert a robot vacuum entity; returns true if a new entity was inserted. */
bool upsert_vacuum(
    std::vector<VacuumEntity>& vacuums,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area
);

/** @brief Upsert a smart lock entity; returns true if a new entity was inserted. */
bool upsert_lock(
    std::vector<LockEntity>& locks,
    const ha::HaEntityUpdate& update,
    const std::string& friendly,
    const std::string& area
);

/** @brief Upsert a relevant binary_sensor (door/window/motion/safety); returns {inserted, matched}. */
/** @brief Upsert a scene or script entity; returns true if a new entity was inserted. */
bool upsert_action(
    std::vector<ActionEntity>& actions,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& domain,
    const std::string& friendly,
    const std::string& area
);

std::pair<bool, bool> upsert_binary_sensor(
    std::vector<BinarySensorEntity>& sensors,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& friendly,
    const std::string& area
);

/**
 * @brief Update known_sensors_ and upsert temperature/humidity sensor entities.
 * @return Pair of {structure_changed, values_changed}.
 */
std::pair<bool, bool> upsert_sensor(
    std::unordered_map<std::string, KnownSensor>& known_sensors,
    std::vector<TempSensorEntity>& temp_sensors,
    std::vector<TempSensorEntity>& humidity_sensors,
    const ha::HaEntityUpdate& update,
    const cJSON* attrs,
    const std::string& ha_friendly,
    const std::string& friendly,
    const std::string& area
);

} // namespace app::parser
