#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace app {

inline constexpr std::size_t kMaxHomeWidgets = 12;
inline constexpr std::size_t kMaxWidgetEntities = 6;

/** @brief Widget types available on the home / lock screen. */
struct HomeWidgetConfig {
    std::string type; ///< clock, weather, scenes, lights, sensors, energy, alerts
    bool enabled = false;
    std::vector<std::string> entities; ///< Optional selected entity IDs (max 6).
    int option = 0;                    ///< Widget-specific option (days, period, ...).
};

struct HomeLayout {
    int version = 1;
    std::vector<HomeWidgetConfig> widgets;
};

/** @brief Default layout: only clock + weather, matching the historical home screen. */
HomeLayout default_home_layout();

/** @brief Parse and normalize a persisted home layout (invalid/unknown types ignored). */
HomeLayout parse_home_layout(const std::string& json_text);

/** @brief Serialize a normalized home layout to compact JSON. */
std::string serialize_home_layout(const HomeLayout& layout);

/** @brief Return the single enabled non-clock widget type, or empty if none. */
std::string selected_home_widget(const HomeLayout& layout);

/** @brief Enable only the given non-clock widget type (empty or "none" disables all). */
void set_home_widget_type(HomeLayout& layout, const std::string& type);

/** @brief Return true if the type key is part of the widget catalog. */
bool is_known_home_widget(const std::string& type);

/** @brief Catalog of widget type keys, in display order. */
const std::vector<const char*>& home_widget_types();

} // namespace app
