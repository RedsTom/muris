#pragma once

#include "../app/app_state.hpp"
#include "../platform/backlight.h"
#include "../platform/wifi_manager.h"
#include "ui_lockscreen.hpp"
#include "ui_settings_advanced.hpp"
#include "ui_settings_devices.hpp"
#include "ui_settings_display.hpp"
#include "ui_settings_personalization.hpp"
#include "ui_settings_general.hpp"
#include "ui_settings_security.hpp"
#include "ui_settings_wifi.hpp"
#include "lvgl.h"

#include <array>
#include <functional>
#include <memory>

namespace ui {

/** @brief Navigation tabs in the Settings page. */
enum class SettingsTab : std::size_t {
    Status = 0,
    Devices,
    Wifi,
    Display,
    Personalization,
    Security,
    Advanced,
    Count
};

/**
 * @brief Settings page ("Paramètres") shell hosting the left navigation drawer
 * and delegating content to Status, Display, Devices, Security, and Wi-Fi tabs.
 */
class SettingsView {
public:
    SettingsView(
        lv_obj_t* parent,
        app::AppState& state,
        platform::IWifiManager& wifi_mgr,
        platform::IBacklight& backlight,
        LockScreenView& lockscreen,
        DeviceDetailModal* modal,
        std::function<void()> on_sync_ui
    );

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Switch active Settings tab and hide the Wi-Fi keyboard if leaving Wi-Fi. */
    void select_tab(SettingsTab tab);

    /** @brief Return the currently visible Settings tab. */
    [[nodiscard]] SettingsTab active_tab() const { return active_tab_; }

    /** @brief Called after select_tab() switched to another tab (used for lazy rebuilds). */
    void set_tab_changed_callback(std::function<void()> cb) { on_tab_changed_ = std::move(cb); }

    /** @brief Synchronize dynamic labels (HA status, stats). */
    void sync(const app::AppState& state);

    /** @brief Refresh the Display tab (brightness, night mode) from AppState. */
    void refresh_display();

    /** @brief Rebuild device visibility rows and indoor sensor selector choices. */
    void rebuild_devices_list();

    /**
     * @brief Refresh every settings tab from AppState (used after a backup import).
     */
    void refresh_all();

private:
    void build_drawer();

    app::AppState& state_;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* drawer_ = nullptr;
    lv_obj_t* content_ = nullptr;
    SettingsTab active_tab_ = SettingsTab::Status;
    std::function<void()> on_tab_changed_;

    std::array<lv_obj_t*, static_cast<std::size_t>(SettingsTab::Count)> nav_btns_{};
    std::array<lv_obj_t*, static_cast<std::size_t>(SettingsTab::Count)> pages_{};

    std::unique_ptr<SettingsGeneralTab> status_tab_;
    std::unique_ptr<SettingsDisplayTab> display_tab_;
    std::unique_ptr<SettingsPersonalizationTab> personalization_tab_;
    std::unique_ptr<SettingsDevicesTab> devices_tab_;
    std::unique_ptr<SettingsSecurityTab> security_tab_;
    std::unique_ptr<SettingsWifiTab> wifi_tab_;
    std::unique_ptr<SettingsAdvancedTab> advanced_tab_;
};

} // namespace ui
