#pragma once

#include "../app/app_state.hpp"
#include "lvgl.h"

#include <array>

namespace ui {

/** @brief Day/Night ambiance mode for the Lock Screen. */
enum class AmbianceMode {
    Auto = 0,
    Day,
    Night
};

/**
 * @brief Figma Lock Screen ("Accueil") with dynamic sky color, Day/Night
 * mountain landscape, giant clock, and weather icon + range.
 */
class LockScreenView {
public:
    LockScreenView(lv_obj_t* parent, const app::AppState& state);

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    void set_ambiance(AmbianceMode mode);
    [[nodiscard]] AmbianceMode ambiance() const { return ambiance_; }

    /** @brief Refresh clock, date, sky, mountains, and weather from AppState. */
    void sync(const app::AppState& state);

private:
    bool is_night_now() const;
    void build_snow_layer();
    void step_snow();

    struct Snowflake {
        lv_obj_t* dot = nullptr;
        int16_t x = 0;
        int16_t y = 0;
        int8_t speed = 2;
    };

    static constexpr std::size_t kSnowflakeCount = 36;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* snow_layer_ = nullptr;
    std::array<Snowflake, kSnowflakeCount> snowflakes_{};
    bool snow_active_ = false;
    lv_obj_t* img_mountains_ = nullptr;
    lv_obj_t* lbl_date_ = nullptr;
    lv_obj_t* lbl_time_ = nullptr;
    lv_obj_t* weather_row_ = nullptr;
    lv_obj_t* lbl_weather_title_ = nullptr;
    lv_obj_t* lbl_weather_range_ = nullptr;
    lv_obj_t* img_weather_ = nullptr;

    AmbianceMode ambiance_ = AmbianceMode::Auto;
};

} // namespace ui
