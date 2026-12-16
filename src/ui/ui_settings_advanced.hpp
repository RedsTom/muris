#pragma once

#include "../app/app_state.hpp"
#include "lvgl.h"

#include <functional>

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

private:
    void build_backup_card();
    void open_backup_confirm(bool import);
    void show_backup_result(const char* text, lv_color_t color);

    app::AppState& state_;
    std::function<void()> on_settings_imported_;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* lbl_backup_result_ = nullptr;
    lv_obj_t* backup_overlay_ = nullptr;
    lv_obj_t* backup_msg_ = nullptr;
    bool backup_confirm_import_ = false;
};

} // namespace ui
