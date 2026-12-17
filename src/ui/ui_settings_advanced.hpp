#pragma once

#include "../app/app_state.hpp"
#include "lvgl.h"

#include <functional>
#include <string>

namespace ui {

/**
 * @brief "Advanced" settings tab: settings export/import backup card.
 */
class SettingsAdvancedTab {
public:
    SettingsAdvancedTab(lv_obj_t* parent, app::AppState& state, std::function<void()> on_settings_imported = {});
    ~SettingsAdvancedTab();

    SettingsAdvancedTab(const SettingsAdvancedTab&) = delete;
    SettingsAdvancedTab& operator=(const SettingsAdvancedTab&) = delete;

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Re-sync OTA manifest URL and status from AppState. */
    void refresh();

private:
    void build_backup_card();
    void build_update_card();
    void update_ota_ui();
    void open_backup_confirm(bool import);
    void show_backup_result(const char* text, lv_color_t color);

    app::AppState& state_;
    std::function<void()> on_settings_imported_;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* lbl_backup_result_ = nullptr;
    lv_obj_t* lbl_ota_status_ = nullptr;
    lv_obj_t* btn_ota_install_ = nullptr;
    lv_timer_t* ota_timer_ = nullptr;
    lv_obj_t* backup_overlay_ = nullptr;
    lv_obj_t* backup_msg_ = nullptr;
    bool backup_confirm_import_ = false;

    bool ota_cache_valid_ = false;
    app::OtaState last_ota_state_ = app::OtaState::Idle;
    std::string last_ota_text_;
    lv_color_t last_ota_col_{};
    bool last_show_install_ = false;
};

} // namespace ui
