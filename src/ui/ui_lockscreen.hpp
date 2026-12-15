#pragma once

#include "../app/app_state.hpp"
#include "lvgl.h"

#include <array>
#include <string>

namespace ui {

/** @brief Day/Night ambiance mode for the Lock Screen. */
enum class AmbianceMode {
    Auto = 0,
    Day,
    Night
};

/**
 * @brief Figma Lock Screen ("Accueil") with dynamic sky color, Day/Night
 * mountain landscape, giant clock, weather icon + range, and snow overlay.
 */
class LockScreenView {
public:
    LockScreenView(lv_obj_t* parent, const app::AppState& state);
    ~LockScreenView();

    LockScreenView(const LockScreenView&) = delete;
    LockScreenView& operator=(const LockScreenView&) = delete;

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Set the Day/Night ambiance override (call sync() to apply immediately). */
    void set_ambiance(AmbianceMode mode);
    [[nodiscard]] AmbianceMode ambiance() const { return ambiance_; }

    /** @brief Refresh clock, date, sky, mountains, snow animation, and weather from AppState. */
    void sync(const app::AppState& state);

private:
    void build_header();
    void build_snow_layer();
    void step_snow();
    [[nodiscard]] bool is_night_at(int local_hour) const;

    struct Snowflake {
        lv_obj_t* dot = nullptr;
        int16_t x = 0;
        int16_t y = 0;
        int8_t speed = 2;
    };

    static constexpr std::size_t kSnowflakeCount = 36;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* snow_layer_ = nullptr;
    lv_timer_t* snow_timer_ = nullptr;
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
    bool auto_night_ = false;

    // Last applied values: avoid invalidating the full-screen lockscreen every 250 ms.
    std::string last_date_;
    std::string last_time_;
    std::string last_weather_title_;
    std::string last_weather_range_;
    int last_sky_key_ = -1;
    int last_mountain_key_ = -1;
    int last_weather_key_ = -2;
};

} // namespace ui
