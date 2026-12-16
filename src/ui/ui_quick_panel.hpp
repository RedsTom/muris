#pragma once

#include "../app/app_state.hpp"
#include "../platform/backlight.h"
#include "lvgl.h"

#include <functional>

namespace ui {

/**
 * @brief Swipe-down quick panel available from the top edge of every page.
 *
 * Android-style sheet sliding down from the top edge of the screen. It hosts a
 * brightness slider, an auto night mode switch, a device restart action and a
 * Home Assistant resynchronization action. Close it by swiping the sheet up,
 * tapping outside the sheet, or when entering sleep.
 */
class QuickPanel {
public:
    QuickPanel(app::AppState& state, platform::IBacklight& backlight);
    ~QuickPanel();

    QuickPanel(const QuickPanel&) = delete;
    QuickPanel& operator=(const QuickPanel&) = delete;

    /**
     * @brief Create the top-edge swipe strip and the hidden panel overlay.
     *
     * Call right after the top bar so page roots (which start below the top
     * bar) never cover the swipe strip, while modals and the sleep overlay
     * created later stay above it.
     *
     * @param on_state_changed Called after brightness or night mode changed from the panel.
     */
    void build(
        lv_obj_t* parent,
        std::function<void()> on_restart,
        std::function<void()> on_resync,
        std::function<void()> on_state_changed
    );

    /** @brief Delete the LVGL objects created by build(). */
    void destroy();

    /** @brief Show the panel above every other widget (slide-down animation). */
    void open();

    /** @brief Hide the panel (slide-up animation). */
    void close();

    /** @brief Style the top handle for the home (lock) screen sky or a normal top bar. */
    void set_home_mode(bool home);

    [[nodiscard]] bool is_open() const;

private:
    void update_brightness_label(int value);
    void update_night_label();
    void sync_controls();
    void snap_back();

    app::AppState& state_;
    platform::IBacklight& backlight_;

    lv_obj_t* trigger_ = nullptr;
    lv_obj_t* handle_ = nullptr;
    lv_obj_t* overlay_ = nullptr;
    lv_obj_t* card_ = nullptr;
    lv_obj_t* slider_ = nullptr;
    lv_obj_t* brightness_lbl_ = nullptr;
    lv_obj_t* night_lbl_ = nullptr;
    lv_obj_t* sw_night_ = nullptr;

    std::function<void()> on_restart_;
    std::function<void()> on_resync_;
    std::function<void()> on_state_changed_;

    lv_coord_t press_x_ = 0;
    lv_coord_t press_y_ = 0;
    lv_coord_t drag_start_x_ = 0;
    lv_coord_t drag_start_y_ = 0;
    bool pressing_ = false;
    bool fired_ = false;
    bool dragging_ = false;
    bool dragged_ = false;
    bool closing_ = false;
};

} // namespace ui
