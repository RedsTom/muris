#pragma once

#include "../app/app_state.hpp"
#include "ui_deferred.hpp"
#include "ui_device_modal.hpp"
#include "ui_drawer_layout.hpp"
#include "ui_widgets.hpp"
#include "lvgl.h"

#include <string>
#include <vector>

namespace ui {

/** @brief Device type filter in the Control Panel. */
enum class DeviceTypeFilter {
    All = 0,
    Lights,
    Covers,
    Locks,
    Sensors,
    Alarms,
    Vacuums,
    Scenes
};

/**
 * @brief Control Panel page ("Panneau de contrôle") hosting room navigation,
 * type filters, "Turn off all" action, and dynamic device cards.
 */
class ControlPanelView {
public:
    ControlPanelView(lv_obj_t* parent, app::AppState& state, DeviceDetailModal* modal);

    [[nodiscard]] lv_obj_t* root() const { return layout_.root; }

    /** @brief Rebuild room menu, filter pills, and device cards after structural changes. */
    void rebuild();

    /** @brief Synchronize live values on all displayed cards. */
    void sync_values();

    /** @brief Filter by Home Assistant area_id (kAllAreasId for all rooms). */
    void select_room(const std::string& area_id);

    /** @brief Filter by device type category. */
    void select_type(DeviceTypeFilter filter);

private:
    struct TypePillItem {
        DeviceTypeFilter filter;
        lv_obj_t* btn = nullptr;
    };

    void rebuild_room_menu();
    void rebuild_type_pills();
    void rebuild_grid();
    void defer_refresh(bool rooms, bool pills, bool grid);

    app::AppState& state_;
    DeviceDetailModal* modal_ = nullptr;
    DrawerLayout layout_{};

    std::string active_area_id_ = kAllAreasId;
    DeviceTypeFilter active_type_ = DeviceTypeFilter::All;

    std::vector<RoomNavItem> room_nav_items_;
    std::vector<TypePillItem> type_pills_;
    std::vector<LightCardView> light_views_;
    std::vector<CoverCardView> cover_views_;
    std::vector<LockCardView> lock_views_;
    std::vector<BinarySensorCardView> sensor_views_;
    std::vector<AlarmCardView> alarm_views_;
    std::vector<VacuumCardView> vacuum_views_;
    std::vector<ActionCardView> action_views_;
    lv_obj_t* lbl_loading_status_ = nullptr;
    std::string last_loading_status_;
    Deferred refresh_deferred_;
    bool pending_rooms_ = false;
    bool pending_pills_ = false;
    bool pending_grid_ = false;
};

} // namespace ui
