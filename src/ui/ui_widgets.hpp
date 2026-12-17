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

    struct Cache {
        bool valid = false;
        bool is_on = false;
        bool supports_brightness = false;
        int brightness_pct = 0;
    };
    mutable Cache cache_{};

    /** @brief Synchronize card colors, brightness, and on/off label with entity state. */
    void sync(const app::LightEntity& entity) const;
};

/** @brief Widget handles for a shutter/cover card (visual window indicator + open/stop/close). */
struct CoverCardView {
    std::string entity_id;
    lv_obj_t* pos_lbl = nullptr;
    lv_obj_t* shutter_fill = nullptr;

    struct Cache {
        bool valid = false;
        int position = -1;
    };
    mutable Cache cache_{};

    /** @brief Synchronize cover status label and visual shutter descent. */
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

    struct Cache {
        bool valid = false;
        float current_temp = 0.0f;
        float target_temp = 0.0f;
        std::string hvac_mode;
    };
    mutable Cache cache_{};

    /** @brief Synchronize temperatures, HVAC mode pill, and accent colors. */
    void sync(const app::ClimateEntity& entity) const;
};

/** @brief Widget handles for an alarm control panel card. */
struct AlarmCardView {
    std::string entity_id;
    lv_obj_t* status_lbl = nullptr;

    struct Cache {
        bool valid = false;
        std::string state;
    };
    mutable Cache cache_{};

    /** @brief Synchronize alarm status text and semantic color from entity state. */
    void sync(const app::AlarmEntity& entity) const;
};

/** @brief Widget handles for a temperature or humidity sensor card. */
struct TempSensorCardView {
    std::string entity_id;
    lv_obj_t* value_lbl = nullptr;
    lv_obj_t* chart = nullptr;

    struct Cache {
        bool valid = false;
        float value = 0.0f;
        std::string unit;
    };
    mutable Cache cache_{};

    struct SparklineCache {
        bool valid = false;
        bool visible = false;
        std::size_t point_count = 0;
        int64_t first_timestamp = 0;
        float first_value = 0.0f;
        int64_t last_timestamp = 0;
        float last_value = 0.0f;
    };
    SparklineCache sparkline_cache{};

    /** @brief Synchronize sensor numeric value and unit label. */
    void sync(const app::TempSensorEntity& entity) const;
};

/** @brief Widget handles for a scene or script quick-action card. */
struct ActionCardView {
    std::string entity_id;
    lv_obj_t* status_lbl = nullptr;

    struct Cache {
        bool valid = false;
        bool available = false;
        bool running = false;
        bool is_script = false;
    };
    mutable Cache cache_{};

    /** @brief Synchronize running/available status. */
    void sync(const app::ActionEntity& entity) const;
};

/** @brief Widget handles for a robot vacuum card. */
struct VacuumCardView {
    std::string entity_id;
    lv_obj_t* status_lbl = nullptr;

    struct Cache {
        bool valid = false;
        std::string state;
        int battery_level = -1;
    };
    mutable Cache cache_{};

    /** @brief Synchronize vacuum status, battery percentage, and accent color. */
    void sync(const app::VacuumEntity& entity) const;
};

/** @brief Widget handles for a smart lock card. */
struct LockCardView {
    std::string entity_id;
    lv_obj_t* icon_lbl = nullptr;
    lv_obj_t* status_lbl = nullptr;

    struct Cache {
        bool valid = false;
        std::string state;
    };
    mutable Cache cache_{};

    /** @brief Synchronize lock icon, state label, and semantic color. */
    void sync(const app::LockEntity& entity) const;
};

/** @brief Widget handles for a door/window/motion/safety binary sensor card. */
struct BinarySensorCardView {
    std::string entity_id;
    lv_obj_t* card = nullptr;
    lv_obj_t* icon_lbl = nullptr;
    lv_obj_t* state_lbl = nullptr;

    struct Cache {
        bool valid = false;
        std::string device_class;
        bool is_on = false;
    };
    mutable Cache cache_{};

    /** @brief Synchronize open/alert state, border accent, and icon color. */
    void sync(const app::BinarySensorEntity& entity) const;
};

/** @brief Create a light/switch card (tap toggles, long-press opens detail modal if non-null). */
LightCardView create_light_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::LightEntity& entity,
    DeviceDetailModal* modal = nullptr
);

/** @brief Create a cover/shutter card with slider and Open/Stop/Close controls. */
CoverCardView create_cover_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::CoverEntity& entity,
    DeviceDetailModal* modal = nullptr
);

/** @brief Create a thermostat card with +/- 0.5°C steppers and quick mode toggle. */
ThermostatCardView create_thermostat_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::ClimateEntity& entity,
    DeviceDetailModal* modal = nullptr
);

/** @brief Create an alarm panel card with Disarm (PIN modal), Night, and Away buttons. */
AlarmCardView create_alarm_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::AlarmEntity& entity,
    DeviceDetailModal* modal = nullptr
);

/** @brief Create a temperature or humidity sensor card (long-press opens 24h history if modal != nullptr).
 *
 * The room name is the primary title and the sensor name the secondary line
 * (hidden when show_sensor_name is false, e.g. single sensor in that room). */
TempSensorCardView create_temp_sensor_card(
    lv_obj_t* parent,
    const app::TempSensorEntity& entity,
    const std::string& area_name = {},
    bool show_sensor_name = true,
    DeviceDetailModal* modal = nullptr,
    app::AppState* state = nullptr
);

/** @brief Update the sensor card sparkline from cached history (hides it when empty). */
void sync_sensor_sparkline(TempSensorCardView& view, const app::SensorHistory* history);

/** @brief Create a scene/script card (tap runs the action). */
ActionCardView create_action_card(lv_obj_t* parent, app::AppState& state, const app::ActionEntity& entity);

/** @brief Create a robot vacuum card with Start/Pause/Dock buttons and room-cleaning modal. */
VacuumCardView create_vacuum_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::VacuumEntity& entity,
    DeviceDetailModal* modal = nullptr
);

/** @brief Create a smart lock card with Lock/Unlock actions (PIN-gated unlock when Settings PIN is enabled). */
LockCardView create_lock_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::LockEntity& entity,
    DeviceDetailModal* modal = nullptr
);

/** @brief Create a door/window/motion/safety binary sensor card. */
BinarySensorCardView create_binary_sensor_card(
    lv_obj_t* parent,
    const app::BinarySensorEntity& entity,
    const std::string& area_name = {}
);

} // namespace ui
