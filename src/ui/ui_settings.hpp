#pragma once

#include "../app/app_state.hpp"
#include "../platform/backlight.h"
#include "../platform/wifi_manager.h"
#include "ui_lockscreen.hpp"
#include "lvgl.h"

#include <array>
#include <functional>

namespace ui {

enum class SettingsTab : std::size_t {
    General = 0,
    Devices,
    Wifi,
    Count
};

/**
 * @brief Settings page ("Paramètres") using the same left-drawer layout as
 * the Control Panel, with General, Device Visibility, and Wi-Fi (on-screen keyboard).
 */
class SettingsView {
public:
    SettingsView(
        lv_obj_t* parent,
        app::AppState& state,
        platform::IWifiManager& wifi_mgr,
        platform::IBacklight& backlight,
        LockScreenView& lockscreen,
        std::function<void()> on_sync_ui
    );

    [[nodiscard]] lv_obj_t* root() const { return root_; }
    void select_tab(SettingsTab tab);
    void sync(const app::AppState& state);
    void rebuild_devices_list();

private:
    void build_drawer(lv_coord_t panel_h);
    void build_general_page();
    void build_devices_page();
    void build_wifi_page();
    void open_rename_modal(const std::string& entity_id, const std::string& current_name);
    void on_wifi_scan_result(const std::vector<platform::WifiNetwork>& networks, const std::string& status);

    app::AppState& state_;
    platform::IWifiManager& wifi_mgr_;
    platform::IBacklight& backlight_;
    LockScreenView& lockscreen_;
    std::function<void()> on_sync_ui_;

    SettingsTab active_tab_ = SettingsTab::General;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* drawer_ = nullptr;
    lv_obj_t* content_ = nullptr;

    std::array<lv_obj_t*, static_cast<std::size_t>(SettingsTab::Count)> nav_btns_{};
    std::array<lv_obj_t*, static_cast<std::size_t>(SettingsTab::Count)> pages_{};

    /* General tab */
    lv_obj_t* lbl_ha_status_ = nullptr;
    lv_obj_t* lbl_devices_summary_ = nullptr;
    lv_obj_t* lbl_brightness_ = nullptr;
    lv_obj_t* indoor_temp_wrap_ = nullptr;
    std::array<lv_obj_t*, 4> timeout_btns_{};

    /* Devices visibility tab */
    lv_obj_t* devices_list_ = nullptr;

    /* Wi-Fi tab */
    lv_obj_t* ta_ssid_ = nullptr;
    lv_obj_t* ta_pass_ = nullptr;
    lv_obj_t* lbl_wifi_status_ = nullptr;
    lv_obj_t* wifi_list_ = nullptr;
    lv_obj_t* keyboard_ = nullptr;

    /* Rename modal */
    lv_obj_t* rename_overlay_ = nullptr;
    lv_obj_t* rename_ta_ = nullptr;
    std::string rename_entity_id_;
};

} // namespace ui
