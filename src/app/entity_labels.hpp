#pragma once

/**
 * @file entity_labels.hpp
 * @brief Shared localized labels for Home Assistant enum-like entity states.
 */

#include <string>

namespace app {

/** @brief Localized label for a climate HVAC mode (off, heat, cool, auto, dry, fan...). */
std::string hvac_mode_label(const std::string& mode);

/** @brief Localized label for a climate preset mode (none, eco, comfort, boost...). */
std::string preset_mode_label(const std::string& preset);

/**
 * @brief Localized label for a vacuum state.
 * @param full Use the longer phrasing when true ("Cleaning in progress").
 */
std::string vacuum_state_label(const std::string& state, bool full = false);

} // namespace app
