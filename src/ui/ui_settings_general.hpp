#pragma once

#include "../app/app_state.hpp"
#include "lvgl.h"

namespace ui {

/**
 * @brief "Status" settings tab: Home Assistant connection status, live sync progress,
 * entity/device statistics grid, and optional HA server configuration.
 */
class SettingsGeneralTab {
public:
    SettingsGeneralTab(lv_obj_t* parent, app::AppState& state);
    ~SettingsGeneralTab();

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Synchronize connection status, progress bar, and live Home Assistant stats. */
    void sync(const app::AppState& state);

private:
    void build_status_card();
    void build_stats_grid();
    void build_ha_config_card();
    void open_ha_config_modal();
    lv_obj_t* make_stat_tile(lv_obj_t* parent, const char* icon, lv_color_t accent, const char* label);

    app::AppState& state_;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* badge_box_ = nullptr;
    lv_obj_t* badge_dot_ = nullptr;
    lv_obj_t* badge_lbl_ = nullptr;
    lv_obj_t* bar_ha_progress_ = nullptr;
    lv_obj_t* lbl_ha_detail_ = nullptr;
    lv_obj_t* lbl_ha_sub_ = nullptr;

    lv_obj_t* val_areas_ = nullptr;
    lv_obj_t* val_devices_ = nullptr;
    lv_obj_t* val_lights_ = nullptr;
    lv_obj_t* val_indoor_temp_ = nullptr;
    lv_obj_t* val_covers_ = nullptr;
    lv_obj_t* val_climates_ = nullptr;
    lv_obj_t* val_sensors_ = nullptr;
    lv_obj_t* val_security_ = nullptr;

    lv_obj_t* ha_cfg_overlay_ = nullptr;
    lv_obj_t* ha_cfg_ta_url_ = nullptr;
    lv_obj_t* ha_cfg_ta_token_ = nullptr;
    lv_obj_t* ha_cfg_ta_weather_ = nullptr;
    lv_obj_t* ha_cfg_kb_ = nullptr;
};

} // namespace ui
