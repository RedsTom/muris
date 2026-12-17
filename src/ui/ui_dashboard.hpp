#pragma once

#include "../app/app_state.hpp"
#include "../platform/backlight.h"
#include "../platform/wifi_manager.h"
#include "ui_control_panel.hpp"
#include "ui_device_modal.hpp"
#include "ui_energy.hpp"
#include "ui_lockscreen.hpp"
#include "ui_quick_panel.hpp"
#include "ui_settings.hpp"
#include "ui_temperatures.hpp"
#include "ui_weather.hpp"
#include "lvgl.h"

#include <functional>
#include <memory>
#include <string>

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

/** @brief Static description of a page (icon + title) shared by nav bar and topbar. */
struct PageDef {
    PageId id;
    const char* icon;
    const char* title;
};

/** @brief Return the PageDef for a page id, or nullptr. */
[[nodiscard]] const PageDef* find_page_def(PageId page);

/** @brief Topbar with page title, alerts badge, sync status, HA/Wi-Fi icons, and date/time. */
class TopBarView {
public:
    void build(lv_obj_t* parent);
    void set_visible(bool visible);
    void set_home_mode(bool home);
    void set_page(const PageDef& def);
    void update_status(const app::AppState& state, const platform::IWifiManager& wifi_mgr);
    void update_clock_text();
    void update_sync_indicator(const app::AppState& state);
    void update_alerts(const app::AppState& state);
    [[nodiscard]] lv_obj_t* root() const { return topbar_; }

private:
    lv_obj_t* topbar_ = nullptr;
    lv_obj_t* left_ = nullptr;
    lv_obj_t* ico_ = nullptr;
    lv_obj_t* title_ = nullptr;
    lv_obj_t* alerts_ = nullptr;
    lv_obj_t* sync_ = nullptr;
    lv_obj_t* datetime_ = nullptr;
    lv_obj_t* ha_ico_ = nullptr;
    lv_obj_t* wifi_ico_ = nullptr;
    std::string last_datetime_;
    std::string last_sync_text_;
    std::string last_alerts_text_;
    int last_ha_icon_state_ = -1;
    int last_wifi_icon_state_ = -1;
    int last_alerts_tone_ = -1;
    bool home_mode_ = false;
};

/** @brief Bottom navigation bar (home, grouped page tabs, sleep, settings). */
class BottomNavView {
public:
    using NavFn = std::function<void(PageId)>;

    void build(lv_obj_t* parent, NavFn on_select, std::function<void()> on_sleep, std::function<void()> on_overflow);
    void set_lock_screen_mode(bool lock_screen);
    void highlight(PageId active);
    void update_visible(bool temps, bool weather, bool energy, uint32_t hidden_mask, PageId active, const NavFn& on_select);
    [[nodiscard]] lv_obj_t* root() const { return bottom_bar_; }

private:
    lv_obj_t* make_group_btn(lv_obj_t* group, const PageDef& def, bool has_divider);
    void bind_nav(lv_obj_t* btn, PageId page, const NavFn& on_select);

    lv_obj_t* bottom_bar_ = nullptr;
    lv_obj_t* btn_home_ = nullptr;
    lv_obj_t* btn_panel_ = nullptr;
    lv_obj_t* btn_temps_ = nullptr;
    lv_obj_t* btn_weather_ = nullptr;
    lv_obj_t* btn_energy_ = nullptr;
    lv_obj_t* btn_settings_ = nullptr;
    lv_obj_t* btn_overflow_ = nullptr;
};

/** @brief Fullscreen touch-absorber overlay used while the display is asleep. */
class SleepController {
public:
    void build(lv_obj_t* parent, std::function<void()> on_wake);
    void show();
    void hide();
    [[nodiscard]] lv_obj_t* overlay() const { return overlay_; }

private:
    lv_obj_t* overlay_ = nullptr;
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
    void build_ui();
    void destroy_ui();
    void navigate(PageId page);
    void on_tick();
    void sync_values();
    void rebuild_visible_page();
    void update_optional_tabs();
    void update_clock();
    void update_feedback();
    void update_banner();
    void update_ota_button();
    void open_overflow_dialog();
    void close_overflow_dialog();
    void rebuild_for_theme();
    [[nodiscard]] bool has_pending_updates() const;

    app::AppState& state_;
    platform::IWifiManager& wifi_mgr_;
    platform::IBacklight& backlight_;
    PageId active_page_ = PageId::LockScreen;
    lv_timer_t* poll_timer_ = nullptr;
    int last_brightness_ = -1;

    /* Lazy per-view rebuild flags (kept until the view becomes visible). */
    bool control_pending_ = true;
    bool temps_pending_ = true;
    bool weather_pending_ = true;
    bool energy_pending_ = true;
    bool devices_pending_ = true;

    /* Chrome */
    TopBarView topbar_;
    BottomNavView nav_;
    SleepController sleep_;
    QuickPanel quick_panel_;

    /* Top-level views */
    std::unique_ptr<LockScreenView> lockscreen_;
    std::unique_ptr<ControlPanelView> control_panel_;
    std::unique_ptr<TemperaturesView> temps_view_;
    std::unique_ptr<WeatherView> weather_view_;
    std::unique_ptr<EnergyView> energy_view_;
    std::unique_ptr<SettingsView> settings_;
    std::unique_ptr<DeviceDetailModal> device_modal_;

    /* Connection banner, toast, overflow dialog */
    lv_obj_t* banner_ = nullptr;
    lv_obj_t* banner_lbl_ = nullptr;
    lv_obj_t* banner_retry_ = nullptr;
    std::string banner_text_;
    lv_obj_t* toast_ = nullptr;
    lv_obj_t* toast_lbl_ = nullptr;
    uint32_t toast_until_ms_ = 0;
    lv_obj_t* ota_btn_ = nullptr;
    lv_obj_t* ota_btn_lbl_ = nullptr;
    std::string ota_btn_text_;
    lv_obj_t* overflow_overlay_ = nullptr;
    lv_obj_t* overflow_list_ = nullptr;
    bool applied_light_ = false;
};

} // namespace ui
