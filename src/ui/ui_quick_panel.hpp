#pragma once

#include "../app/app_state.hpp"
#include "../platform/backlight.h"
#include "lvgl.h"

#include <functional>

namespace ui {

/**
 * @brief Swipe-down quick panel available from the top edge of every page.
 *
 * Hosts a brightness slider, a device restart action and a Home Assistant
 * resynchronization action.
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
     */
    void build(lv_obj_t* parent, std::function<void()> on_restart, std::function<void()> on_resync);

    /** @brief Delete the LVGL objects created by build(). */
    void destroy();

    /** @brief Show the panel above every other widget. */
    void open();

    /** @brief Hide the panel. */
    void close();

    [[nodiscard]] bool is_open() const;

private:
    void update_brightness_label(int value);

    app::AppState& state_;
    platform::IBacklight& backlight_;

    lv_obj_t* trigger_ = nullptr;
    lv_obj_t* overlay_ = nullptr;
    lv_obj_t* card_ = nullptr;
    lv_obj_t* slider_ = nullptr;
    lv_obj_t* brightness_lbl_ = nullptr;

    std::function<void()> on_restart_;
    std::function<void()> on_resync_;

    lv_coord_t press_x_ = 0;
    lv_coord_t press_y_ = 0;
    bool pressing_ = false;
    bool fired_ = false;
};

} // namespace ui
