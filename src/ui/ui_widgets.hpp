#pragma once

#include "../app/app_state.hpp"
#include "lvgl.h"

#include <string>

namespace ui {

class DeviceDetailModal;

/** @brief Widget handles for a toggleable light or switch card. */
struct LightCardView {
    std::string entity_id;
    lv_obj_t* btn = nullptr;
    lv_obj_t* icon_lbl = nullptr;
    lv_obj_t* state_lbl = nullptr;

    void sync(const app::LightEntity& entity) const;
};

/** @brief Widget handles for a shutter/cover card (open/stop/close + slider). */
struct CoverCardView {
    std::string entity_id;
    lv_obj_t* pos_lbl = nullptr;
    lv_obj_t* slider = nullptr;

    void sync(const app::CoverEntity& entity) const;
};

/** @brief Widget handles for a climate/thermostat card. */
struct ThermostatCardView {
    std::string entity_id;
    lv_obj_t* icon_lbl = nullptr;
    lv_obj_t* current_lbl = nullptr;
    lv_obj_t* target_lbl = nullptr;
    lv_obj_t* mode_btn = nullptr;
    lv_obj_t* mode_lbl = nullptr;

    void sync(const app::ClimateEntity& entity) const;
};

/** @brief Widget handles for an alarm control panel card. */
struct AlarmCardView {
    std::string entity_id;
    lv_obj_t* status_lbl = nullptr;

    void sync(const char* text, lv_color_t color) const;
};

/** @brief Widget handles for a temperature sensor card. */
struct TempSensorCardView {
    std::string entity_id;
    lv_obj_t* value_lbl = nullptr;

    void sync(const app::TempSensorEntity& entity) const;
};

/** @brief Widget handles for a robot vacuum card. */
struct VacuumCardView {
    std::string entity_id;
    lv_obj_t* status_lbl = nullptr;

    void sync(const app::VacuumEntity& entity) const;
};

LightCardView create_light_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::LightEntity& entity,
    DeviceDetailModal* modal = nullptr
);

CoverCardView create_cover_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::CoverEntity& entity,
    DeviceDetailModal* modal = nullptr
);

ThermostatCardView create_thermostat_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::ClimateEntity& entity,
    DeviceDetailModal* modal = nullptr
);

AlarmCardView create_alarm_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::AlarmEntity& entity,
    DeviceDetailModal* modal = nullptr
);

TempSensorCardView create_temp_sensor_card(
    lv_obj_t* parent,
    const app::TempSensorEntity& entity,
    const std::string& area_name = {}
);

VacuumCardView create_vacuum_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::VacuumEntity& entity,
    DeviceDetailModal* modal = nullptr
);

} // namespace ui
