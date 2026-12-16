#pragma once

#include "../app/app_state.hpp"
#include "../platform/wifi_manager.h"
#include "ui_deferred.hpp"
#include "lvgl.h"

#include <string>
#include <vector>

namespace ui {

class SettingsWifiTab {
public:
    SettingsWifiTab(lv_obj_t* parent, app::AppState& state, platform::IWifiManager& wifi_mgr);
    ~SettingsWifiTab();

    SettingsWifiTab(const SettingsWifiTab&) = delete;
    SettingsWifiTab& operator=(const SettingsWifiTab&) = delete;

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    void hide_keyboard();
    void request_auto_scan();

    /** @brief Re-sync saved rows and connection card from AppState (e.g. after backup import). */
    void refresh();

private:
    void on_scan_result(bool failed, const std::vector<platform::WifiNetwork>& networks, const std::string& message);
    void note_scan_signal(const std::vector<platform::WifiNetwork>& networks);
    void apply_link_signal(int signal_percent);
    void build_saved_section(lv_obj_t* parent);
    void build_available_section(lv_obj_t* parent);
    void rebuild_saved_rows();
    void defer_saved_rebuild();
    bool connect_to(const std::string& ssid, const std::string& password);
    void rebuild_connected_card();
    void set_conn_status(int status);
    void open_wifi_connect_modal(const std::string& ssid, bool ssid_locked, const std::string& preset_password);
    void build_wifi_modal();
    void close_wifi_modal();
    void set_modal_error(const char* text);
    void set_status(const char* text, lv_color_t color);
    void show_keyboard_for(lv_obj_t* ta);

    app::AppState& state_;
    platform::IWifiManager& wifi_mgr_;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* connected_card_ = nullptr;
    lv_obj_t* lbl_conn_icon_ = nullptr;
    lv_obj_t* lbl_conn_title_ = nullptr;
    lv_obj_t* lbl_conn_ssid_ = nullptr;
    lv_obj_t* lbl_conn_sig_ = nullptr;
    lv_obj_t* lbl_conn_ip_ = nullptr;
    lv_obj_t* saved_wrap_ = nullptr;
    lv_obj_t* lbl_status_ = nullptr;
    lv_obj_t* wifi_list_ = nullptr;
    lv_obj_t* keyboard_ = nullptr;

    lv_obj_t* wifi_modal_overlay_ = nullptr;
    lv_obj_t* wifi_modal_title_ = nullptr;
    lv_obj_t* wifi_modal_ta_ssid_ = nullptr;
    lv_obj_t* wifi_modal_ta_pass_ = nullptr;
    lv_obj_t* wifi_modal_lbl_error_ = nullptr;

    Deferred saved_rebuild_;
    enum ConnStatus { ConnIdle = 0, ConnConnecting, ConnConnected, ConnFailed };
    int conn_status_ = ConnIdle;
    std::string last_ip_;
    int last_signal_ = -1;
    bool link_known_ = false;
};

} // namespace ui
