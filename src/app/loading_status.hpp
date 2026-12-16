#pragma once

/**
 * @file loading_status.hpp
 * @brief Formatting of the Home Assistant initial-load progress for the UI.
 */

#include "../platform/ha_client.h"

#include <string>

namespace app {

/** @brief Human-readable loading progress (percent 0..100 + localized label). */
struct LoadingStatus {
    int percent = 0; // 0..100
    std::string label;
};

/** @brief Compute the current loading status from the connection state and client progress. */
[[nodiscard]] LoadingStatus compute_loading_status(
    ha::HaConnState conn_state,
    const ha::IHaClient::HaLoadProgress& prog
);

} // namespace app
