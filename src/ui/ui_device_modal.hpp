#pragma once

#include "../app/app_state.hpp"
#include <lvgl.h>
#include <string>
#include <vector>

namespace ui {

/**
 * @brief Fullscreen modal overlay for detailed per-device controls and alarm PIN entry.
 *
 * Triggered by long-press on device cards (lights, covers, thermostats) or when
 * disarming an alarm panel. Absorbs background clicks and closes on backdrop tap.
 */
class DeviceDetailModal {
public:
    DeviceDetailModal(lv_obj_t* parent, app::AppState& state);

    void open_light(const std::string& entity_id);
    void open_cover(const std::string& entity_id);
    void open_climate(const std::string& entity_id);
    void open_alarm_pin(const std::string& entity_id);
    void open_vacuum(const std::string& entity_id);

    void close();
    void sync();

    [[nodiscard]] bool is_open() const;

private:
    enum class Mode { None, Light, Cover, Climate, AlarmPin, Vacuum };

    void begin_open(Mode mode, const std::string& entity_id, const char* icon,
                    const std::string& title, const std::string& subtitle);
    void build_light_body();
    void build_cover_body();
    void build_climate_body();
    void build_alarm_pin_body();
    void build_vacuum_body();
    void update_pin_display();

    app::AppState& state_;
    Mode mode_ = Mode::None;
    std::string entity_id_;
    std::string pin_code_;
    std::vector<std::string> selected_rooms_;

    lv_obj_t* overlay_ = nullptr;
    lv_obj_t* dialog_ = nullptr;
    lv_obj_t* icon_lbl_ = nullptr;
    lv_obj_t* title_lbl_ = nullptr;
    lv_obj_t* subtitle_lbl_ = nullptr;
    lv_obj_t* body_ = nullptr;

    // Live-synced sub-widgets (reset on every rebuild)
    lv_obj_t* primary_val_lbl_ = nullptr;
    lv_obj_t* secondary_val_lbl_ = nullptr;
    lv_obj_t* slider_ = nullptr;
    lv_obj_t* toggle_btn_ = nullptr;
    lv_obj_t* toggle_lbl_ = nullptr;
    lv_obj_t* pin_lbl_ = nullptr;
    std::vector<std::pair<std::string, lv_obj_t*>> climate_hvac_btns_;
    std::vector<std::pair<std::string, lv_obj_t*>> climate_preset_btns_;
    bool slider_dragging_ = false;
};

} // namespace ui
