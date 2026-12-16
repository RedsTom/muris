#pragma once

#include <string>
#include <vector>

namespace sim {

/**
 * @brief Home Assistant connection and optional entity overrides loaded from
 * environment variables and `.env` files.
 */
struct HaConfig {
    std::string url;
    std::string token;
    std::string weather_entity;
    std::vector<std::string> energy_elec_entities;
    std::vector<std::string> energy_water_entities;
    bool tls_insecure = false; ///< Accept self-signed certificates (HA_TLS_INSECURE=1).
};

/**
 * @brief Resolve configuration from process environment and nearby `.env` files.
 */
HaConfig resolve_ha_config();

/**
 * @brief Return true if the URL and token are present and not a placeholder value.
 */
bool has_valid_credentials(const HaConfig& cfg);

} // namespace sim
