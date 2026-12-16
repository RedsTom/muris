#pragma once

#include "../app/app_state.hpp"
#include "ui_deferred.hpp"
#include "ui_device_modal.hpp"
#include "ui_drawer_layout.hpp"
#include "ui_widgets.hpp"
#include "lvgl.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace ui {

/** @brief Filter in the Temperatures & Humidity page. */
enum class TempsTypeFilter {
    All = 0,
    Thermostats,
    Temperatures,
    Humidity
};

/** @brief Sort order in the Temperatures & Humidity page. */
enum class TempsSortMode {
    Default = 0,
    NameAsc,
    ValueAsc,
    ValueDesc,
    Count
};

/**
 * @brief Temperatures & Humidity page hosting room navigation, category filters,
 * sort selector, thermostats, and temperature/humidity sensor cards.
 */
class TemperaturesView {
public:
    TemperaturesView(lv_obj_t* parent, app::AppState& state, DeviceDetailModal* modal);

    [[nodiscard]] lv_obj_t* root() const { return layout_.root; }

    /** @brief Return true if at least one visible climate, temperature, or humidity entity exists. */
    [[nodiscard]] bool has_visible_entities() const;

    /** @brief Rebuild room menu, filter pills, and sorted cards. */
    void rebuild();

    /** @brief Synchronize live values on displayed thermostat and sensor cards. */
    void sync_values();

    void select_room(const std::string& area_id);
    void select_type(TempsTypeFilter filter);
    void cycle_sort();

private:
    struct TempsPillItem {
        TempsTypeFilter filter;
        lv_obj_t* btn = nullptr;
    };

    void rebuild_room_menu();
    void rebuild_pills();
    void rebuild_grid();
    void defer_refresh(bool rooms, bool pills, bool grid);

    app::AppState& state_;
    DeviceDetailModal* modal_ = nullptr;
    DrawerLayout layout_{};

    std::string active_area_id_ = kAllAreasId;
    TempsTypeFilter active_type_ = TempsTypeFilter::All;
    TempsSortMode sort_mode_ = TempsSortMode::Default;

    std::vector<RoomNavItem> room_nav_items_;
    std::vector<TempsPillItem> pills_;
    std::vector<ThermostatCardView> climate_views_;
    std::vector<TempSensorCardView> sensor_views_;
    std::unordered_map<std::string, const app::TempSensorEntity*> sensor_index_;
    Deferred refresh_deferred_;
    bool pending_rooms_ = false;
    bool pending_pills_ = false;
    bool pending_grid_ = false;
};

} // namespace ui
