#pragma once

#include "../app/app_state.hpp"
#include "../platform/backlight.h"
#include "ui_lockscreen.hpp"
#include "lvgl.h"

#include <array>
#include <functional>

namespace ui {

/**
 * @brief "Display" settings tab: home screen ambiance, backlight brightness,
 * auto-sleep timeout, and automatic night mode dimming.
 */
class SettingsDisplayTab {
public:
    SettingsDisplayTab(
        lv_obj_t* parent,
        app::AppState& state,
        platform::IBacklight& backlight,
        LockScreenView& lockscreen,
        std::function<void()> on_sync_ui
    );

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Re-sync widget states from AppState (e.g. after a settings import). */
    void refresh();

private:
    void build_ambiance_card();
    void build_brightness_card();
    void build_theme_card();
    void update_night_label();

    app::AppState& state_;
    platform::IBacklight& backlight_;
    LockScreenView& lockscreen_;
    std::function<void()> on_sync_ui_;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* lbl_brightness_ = nullptr;
    lv_obj_t* slider_ = nullptr;
    lv_obj_t* sw_night_ = nullptr;
    lv_obj_t* lbl_night_mode_ = nullptr;
    std::array<lv_obj_t*, 3> ambiance_btns_{};
    std::array<lv_obj_t*, 4> timeout_btns_{};
    std::array<lv_obj_t*, 4> night_pct_btns_{};
    std::array<lv_obj_t*, 2> theme_btns_{};
};

} // namespace ui
