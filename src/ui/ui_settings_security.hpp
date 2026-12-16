#pragma once

#include "../app/app_state.hpp"
#include "ui_device_modal.hpp"
#include "lvgl.h"

namespace ui {

/**
 * @brief "Security" settings tab: Settings PIN lock configuration.
 */
class SettingsSecurityTab {
public:
    SettingsSecurityTab(lv_obj_t* parent, app::AppState& state, DeviceDetailModal* modal);

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Re-sync PIN status widgets from AppState. */
    void refresh() { update_pin_ui(); }

private:
    void build_pin_card();
    void update_pin_ui();

    app::AppState& state_;
    DeviceDetailModal* modal_ = nullptr;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* lbl_pin_status_ = nullptr;
    lv_obj_t* btn_pin_set_ = nullptr;
    lv_obj_t* btn_pin_disable_ = nullptr;
};

} // namespace ui
