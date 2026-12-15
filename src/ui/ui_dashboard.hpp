#pragma once

#include "../app/app_state.hpp"
#include "../platform/backlight.h"
#include "../platform/wifi_manager.h"
#include "ui_control_panel.hpp"
#include "ui_device_modal.hpp"
#include "ui_energy.hpp"
#include "ui_lockscreen.hpp"
#include "ui_settings.hpp"
#include "ui_temperatures.hpp"
#include "ui_weather.hpp"
#include "lvgl.h"

#include <memory>

namespace ui {

/** @brief Top-level pages matching the bottom navigation bar. */
enum class PageId {
    LockScreen = 0,
    ControlPanel,
    Temperatures,
    Weather,
    Energy,
    Settings
};

/**
 * @brief Top-level LVGL 9 wall dashboard controller (1280x800 landscape).
 *
 * Orchestrates Lock Screen, Control Panel, Temperatures & Humidity, Weather,
 * Energy, Settings, device detail modals, sleep overlay, and periodic sync.
 */
class UiDashboard {
public:
    UiDashboard(
        app::AppState& state,
        platform::IWifiManager& wifi_mgr,
        platform::IBacklight& backlight
    );
    ~UiDashboard();

    UiDashboard(const UiDashboard&) = delete;
    UiDashboard& operator=(const UiDashboard&) = delete;

    /** @brief Rebuild dynamic views if dirty flags are set, then sync live values. */
    void sync();

    /** @brief Switch between LockScreen, ControlPanel, Temperatures, Weather, Energy, and Settings. */
    void select_page(PageId page);

    /** @brief Enter sleep mode: switch to LockScreen, brightness 0%, show touch wake overlay. */
    void enter_sleep();

    /** @brief Wake up from sleep mode: restore brightness and hide wake overlay. */
    void wake_up();

private:
    void build_topbar(lv_obj_t* scr);
    void build_bottom_bar(lv_obj_t* scr);
    void build_sleep_overlay(lv_obj_t* scr);
    void sync_values();
    void update_optional_tabs();
    void update_clock();
    void update_topbar_status();

    app::AppState& state_;
    platform::IWifiManager& wifi_mgr_;
    platform::IBacklight& backlight_;
    PageId active_page_ = PageId::LockScreen;
    lv_timer_t* poll_timer_ = nullptr;

    /* Top-level views */
    std::unique_ptr<LockScreenView> lockscreen_;
    std::unique_ptr<ControlPanelView> control_panel_;
    std::unique_ptr<TemperaturesView> temps_view_;
    std::unique_ptr<WeatherView> weather_view_;
    std::unique_ptr<EnergyView> energy_view_;
    std::unique_ptr<SettingsView> settings_;
    std::unique_ptr<DeviceDetailModal> device_modal_;

    /* Topbar widgets */
    lv_obj_t* topbar_ = nullptr;
    lv_obj_t* ico_top_ = nullptr;
    lv_obj_t* lbl_top_title_ = nullptr;
    lv_obj_t* lbl_top_alerts_ = nullptr;
    lv_obj_t* lbl_top_sync_ = nullptr;
    lv_obj_t* lbl_top_datetime_ = nullptr;
    lv_obj_t* ha_status_ico_ = nullptr;
    lv_obj_t* wifi_status_ico_ = nullptr;
    int last_ha_icon_state_ = -1;
    int last_wifi_icon_state_ = -1;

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
};

} // namespace ui
