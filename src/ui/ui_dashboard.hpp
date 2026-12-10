#pragma once

#include "../app/app_state.hpp"
#include "../platform/backlight.h"
#include "../platform/wifi_manager.h"
#include "ui_device_modal.hpp"
#include "ui_energy.hpp"
#include "ui_lockscreen.hpp"
#include "ui_settings.hpp"
#include "ui_weather.hpp"
#include "ui_widgets.hpp"
#include "lvgl.h"

#include <memory>
#include <string>
#include <vector>

namespace ui {

/** @brief Top-level pages matching the Figma navigation bar. */
enum class PageId {
    LockScreen = 0,
    ControlPanel,
    Temperatures,
    Weather,
    Energy,
    Settings
};

/** @brief Device type filter in the Control Panel. */
enum class DeviceTypeFilter {
    All = 0,
    Lights,
    Covers,
    Alarms,
    Vacuums
};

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
    ValueDesc
};

/**
 * @brief Top-level LVGL 9 wall dashboard controller (1280x800 landscape).
 *
 * Orchestrates the Figma Lock Screen ("Accueil"), dynamic Home Assistant
 * Control Panel ("Panneau de contrôle"), and Settings ("Paramètres") views.
 */
class UiDashboard {
public:
    explicit UiDashboard(
        app::AppState& state,
        platform::IWifiManager& wifi_mgr,
        platform::IBacklight& backlight
    );

    /** @brief Rebuild dynamic entity cards if structure changed, then sync values. */
    void sync();

    /** @brief Switch between Accueil, Panneau de contrôle, Températures, and Paramètres. */
    void select_page(PageId page);

    /** @brief Enter sleep mode: switch to LockScreen, brightness 0%, show touch wake overlay. */
    void enter_sleep();

    /** @brief Wake up from sleep mode: restore brightness and hide wake overlay. */
    void wake_up();

    /** @brief Filter the Control Panel by Home Assistant area_id ("__all__" for all). */
    void select_room(const std::string& area_id);

    /** @brief Filter the Temperatures page by Home Assistant area_id ("__all__" for all). */
    void select_temps_room(const std::string& area_id);

    /** @brief Filter the Temperatures page by category (Thermostats/Temps/Humidity). */
    void select_temps_type(TempsTypeFilter filter);

    /** @brief Cycle sort mode in the Temperatures page. */
    void cycle_temps_sort();

    /** @brief Filter the Control Panel by device type. */
    void select_type(DeviceTypeFilter filter);

private:
    struct RoomNavItem {
        std::string area_id;
        lv_obj_t* btn = nullptr;
    };

    struct TypePillItem {
        DeviceTypeFilter filter;
        lv_obj_t* btn = nullptr;
    };

    struct TempsPillItem {
        TempsTypeFilter filter;
        lv_obj_t* btn = nullptr;
    };

    void build_topbar(lv_obj_t* scr);
    void build_control_panel(lv_obj_t* scr);
    void build_temperatures_panel(lv_obj_t* scr);
    void build_bottom_bar(lv_obj_t* scr);
    void build_sleep_overlay(lv_obj_t* scr);
    void rebuild_room_menu();
    void rebuild_temps_room_menu();
    void rebuild_temps_pills();
    void rebuild_type_pills();
    void rebuild_entities_grid();
    void rebuild_temperatures_grid();
    void sync_values();
    void update_optional_tabs();
    void update_clock();

    app::AppState& state_;
    platform::IBacklight& backlight_;
    PageId active_page_ = PageId::LockScreen;
    std::string active_area_id_ = "__all__";
    std::string active_temps_area_id_ = "__all__";
    DeviceTypeFilter active_type_ = DeviceTypeFilter::All;
    TempsTypeFilter active_temps_type_ = TempsTypeFilter::All;
    TempsSortMode temps_sort_ = TempsSortMode::Default;

    /* Top-level views */
    std::unique_ptr<LockScreenView> lockscreen_;
    lv_obj_t* topbar_ = nullptr;
    lv_obj_t* ico_top_ = nullptr;
    lv_obj_t* lbl_top_title_ = nullptr;
    lv_obj_t* lbl_top_datetime_ = nullptr;
    lv_obj_t* lbl_top_temps_ = nullptr;
    lv_obj_t* ha_status_dot_ = nullptr;

    /* Control Panel: left rooms menu + right (type filter + grouped grid) */
    lv_obj_t* control_panel_ = nullptr;
    lv_obj_t* room_nav_panel_ = nullptr;
    lv_obj_t* type_pills_bar_ = nullptr;
    lv_obj_t* entities_grid_ = nullptr;
    std::vector<RoomNavItem> room_nav_items_;
    std::vector<TypePillItem> type_pills_;

    lv_obj_t* temps_panel_ = nullptr;
    lv_obj_t* temps_room_nav_panel_ = nullptr;
    lv_obj_t* temps_pills_bar_ = nullptr;
    lv_obj_t* temps_grid_ = nullptr;
    std::vector<RoomNavItem> temps_room_nav_items_;
    std::vector<TempsPillItem> temps_pills_;

    std::unique_ptr<WeatherView> weather_view_;
    std::unique_ptr<EnergyView> energy_view_;
    std::unique_ptr<SettingsView> settings_;
    std::unique_ptr<DeviceDetailModal> device_modal_;

    /* Bottom navigation bar */
    lv_obj_t* bottom_bar_ = nullptr;
    lv_obj_t* btn_nav_home_ = nullptr;
    lv_obj_t* btn_nav_panel_ = nullptr;
    lv_obj_t* btn_nav_temps_ = nullptr;
    lv_obj_t* btn_nav_weather_ = nullptr;
    lv_obj_t* btn_nav_energy_ = nullptr;
    lv_obj_t* btn_nav_settings_ = nullptr;

    /* Fullscreen sleep wake-absorber overlay */
    lv_obj_t* sleep_overlay_ = nullptr;

    /* Dynamic widget views */
    std::vector<LightCardView> light_views_;
    std::vector<CoverCardView> cover_views_;
    std::vector<ThermostatCardView> climate_views_;
    std::vector<AlarmCardView> alarm_views_;
    std::vector<VacuumCardView> vacuum_views_;
    std::vector<TempSensorCardView> sensor_views_;
};

} // namespace ui
