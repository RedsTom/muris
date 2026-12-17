#pragma once

#include "../app/domain_types.hpp"
#include "lvgl.h"

#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

namespace ui {

inline constexpr const char* kAllAreasId = "__all__";

/** @brief Reusable left room-drawer + top filter pills bar + scrollable card grid layout. */
struct DrawerLayout {
    lv_obj_t* root = nullptr;
    lv_obj_t* drawer = nullptr;
    lv_obj_t* pills_bar = nullptr;
    lv_obj_t* grid = nullptr;
};

/** @brief Entry inside a room navigation drawer. */
struct RoomNavItem {
    std::string area_id;
    std::string name;
    lv_obj_t* btn = nullptr;
    lv_obj_t* lbl = nullptr;
};

/** @brief Build a full-panel drawer + pills bar + wrapping grid layout. */
DrawerLayout create_drawer_layout(lv_obj_t* parent);

/**
 * @brief Rebuild room navigation buttons in a drawer for all areas present in used_areas.
 * Resets active_area_id to kAllAreasId if the previous selection disappeared.
 */
void rebuild_room_nav(
    lv_obj_t* drawer,
    const std::vector<app::AreaInfo>& all_areas,
    const std::unordered_set<std::string>& used_areas,
    std::string& active_area_id,
    std::vector<RoomNavItem>& out_items,
    std::function<void(const std::string&)> on_select
);

/** @brief Update visual highlight state on room navigation buttons. */
void highlight_room_nav(const std::vector<RoomNavItem>& items, const std::string& active_area_id);

/** @brief Append a muted section header spanning full width inside a wrapping grid. */
void add_grid_section_header(lv_obj_t* grid, const char* title);

/** @brief Append a flexible transparent spacer inside a horizontal pills bar. */
void add_pills_spacer(lv_obj_t* pills_bar);

} // namespace ui
