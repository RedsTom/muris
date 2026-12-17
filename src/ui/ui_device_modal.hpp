#pragma once

#include "../app/app_state.hpp"
#include "ui_deferred.hpp"
#include "ui_modal_body.hpp"

#include <lvgl.h>
#include <memory>
#include <string>

namespace ui {

/**
 * @brief Fullscreen modal overlay for detailed per-device controls and alarm PIN entry.
 *
 * Triggered by long-press on device cards (lights, covers, thermostats, vacuums)
 * or when disarming an alarm panel. Callers opening from LV_EVENT_LONG_PRESSED
 * must call `lv_indev_wait_release(lv_indev_active())` first so the release does
 * not immediately close the backdrop.
 */
class DeviceDetailModal {
public:
    DeviceDetailModal(lv_obj_t* parent, app::AppState& state);
    ~DeviceDetailModal();

    /** @brief Open detail modal for a light or switch entity. */
    void open_light(const std::string& entity_id);

    /** @brief Open detail modal for a cover/shutter entity. */
    void open_cover(const std::string& entity_id);

    /** @brief Open detail modal for a climate/thermostat entity. */
    void open_climate(const std::string& entity_id);

    /** @brief Open numeric PIN pad modal to disarm an alarm panel. */
    void open_alarm_pin(const std::string& entity_id);

    /**
     * @brief Open a generic numeric PIN pad modal (for locks, settings PIN, etc.).
     * @param on_submit Return true to accept and close, false to show an error and retry.
     *                   It runs on a later timer tick, so it may open another modal.
     * @param confirm_subtitle When set, the PIN is asked a second time (confirmation).
     * @param error_text Error shown when on_submit rejects (defaults to "Incorrect PIN").
     */
    void open_pin_prompt(
        const char* icon,
        lv_color_t icon_color,
        const std::string& title,
        const std::string& subtitle,
        std::function<bool(const std::string&)> on_submit,
        const char* confirm_subtitle = nullptr,
        const char* error_text = nullptr
    );

    /** @brief Open detail modal for a robot vacuum (actions + room cleaning). */
    void open_vacuum(const std::string& entity_id);

    /** @brief Open 24h sensor history chart modal for a temperature/humidity sensor. */
    void open_history(const std::string& entity_id);

    /** @brief Hide the modal and release its active body. */
    void close();

    /** @brief Refresh the active modal body from AppState. */
    void sync();

    [[nodiscard]] bool is_open() const;

private:
    void begin_open(const char* icon, lv_color_t icon_color,
                    const std::string& title, const std::string& subtitle);

    app::AppState& state_;
    std::unique_ptr<IDeviceModalBody> active_body_;

    lv_obj_t* overlay_ = nullptr;
    lv_obj_t* dialog_ = nullptr;
    lv_obj_t* icon_lbl_ = nullptr;
    lv_obj_t* title_lbl_ = nullptr;
    lv_obj_t* subtitle_lbl_ = nullptr;
    lv_obj_t* body_ = nullptr;
    Deferred close_deferred_;
    uint32_t body_generation_ = 0;
};

} // namespace ui
