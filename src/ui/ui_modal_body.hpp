#pragma once

#include "../app/app_state.hpp"
#include "lvgl.h"

#include <functional>
#include <memory>
#include <string>

namespace ui {

/**
 * @brief Interface implemented by each device-specific body hosted inside DeviceDetailModal.
 */
class IDeviceModalBody {
public:
    virtual ~IDeviceModalBody() = default;

    /** @brief Synchronize live widget values with the latest AppState. */
    virtual void sync(lv_obj_t* icon_lbl) = 0;
};

namespace modal_helpers {

/** @brief Apply modal slider styling with the given accent color. */
void style_slider(lv_obj_t* slider, lv_color_t accent);

/** @brief Create a full-flex preset button inside a horizontal row. */
lv_obj_t* make_preset_btn(lv_obj_t* parent, const char* text, lv_coord_t height = 46);

/**
 * @brief Wire PRESSED, VALUE_CHANGED, RELEASED, and PRESS_LOST on a modal slider
 * without subscribing to LV_EVENT_ALL, preventing slider_dragging from sticking.
 */
void wire_slider_drag(
    lv_obj_t* slider,
    bool* dragging_flag,
    std::function<void(int)> on_change,
    std::function<void(int)> on_commit
);

} // namespace modal_helpers

std::unique_ptr<IDeviceModalBody> make_light_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id);

std::unique_ptr<IDeviceModalBody> make_cover_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id);

std::unique_ptr<IDeviceModalBody> make_climate_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id);

std::unique_ptr<IDeviceModalBody> make_alarm_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id, std::function<void()> on_close);

std::unique_ptr<IDeviceModalBody> make_pin_prompt_modal_body(
    lv_obj_t* body,
    std::function<bool(const std::string&)> on_submit,
    std::function<void()> on_close,
    std::function<void(const char*)> set_subtitle,
    const char* subtitle,
    const char* confirm_subtitle,
    const char* error_text);

std::unique_ptr<IDeviceModalBody> make_vacuum_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id, std::function<void()> on_close);

std::unique_ptr<IDeviceModalBody> make_history_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id);

} // namespace ui
