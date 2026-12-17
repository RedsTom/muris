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
 * @brief Home / Lock Screen ("Accueil") with dynamic sky, Day/Night mountains,
 * giant clock, and one optional translucent widget in place of the weather.
 */
class LockScreenView {
public:
    LockScreenView(lv_obj_t* parent, app::AppState& state);
    ~LockScreenView();

    LockScreenView(const LockScreenView&) = delete;
    LockScreenView& operator=(const LockScreenView&) = delete;

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Set the Day/Night ambiance override (call sync() to apply immediately). */
    void set_ambiance(AmbianceMode mode);
    [[nodiscard]] AmbianceMode ambiance() const { return ambiance_; }

    /** @brief Refresh clock, date, sky, mountains, weather effects and the home widget. */
    void sync(app::AppState& state);

    /** @brief Pause or resume weather effect animations (e.g. when hidden or asleep). */
    void set_fx_paused(bool paused);

private:
    void build_header();
    void build_night_sky_layer();
    void draw_night_sky_layer(lv_event_t* e);
    void build_sun_layer();
    void draw_sun_layer(lv_event_t* e);
    void build_cloud_layer();
    void build_rain_layer();
    void draw_rain_layer(lv_event_t* e);
    void build_snow_layer();
    void draw_snow_layer(lv_event_t* e);
    void rebuild_widget(app::AppState& state);
    void step_fx();
    void update_fx_state(bool night_sky, bool sun, bool clouds, bool rain, bool snow);
    [[nodiscard]] bool is_night() const;

    struct Star {
        int16_t x = 0;
        int16_t y = 0;
        uint8_t size = 2;      ///< dot diameter (2..4) or sparkle arm half-length (4..5)
        uint8_t color_idx = 0; ///< 0=white, 1=cool blue-white, 2=pale gold
        bool sparkle = false;
        bool twinkles = false;
        lv_opa_t base_opa = 180;
        lv_opa_t amp_opa = 0;
        lv_opa_t opa = 180;
        uint16_t phase = 0;
        uint16_t speed = 0;    ///< phase units per second
    };

    struct Snowflake {
        int16_t x = 0;
        int16_t y = 0;
        int16_t size = 4;
        lv_opa_t opa = 180;
        int32_t y_milli = 0; ///< milli-pixels
        int16_t speed = 20;  ///< px per second
    };

    struct RainDrop {
        int16_t x = 0;
        int16_t y = 0;
        int16_t len = 18;
        int16_t dx = 4;      ///< horizontal tilt offset (p2.x = x - dx, p2.y = y + len)
        lv_opa_t opa = 120;
        int32_t x_milli = 0; ///< milli-pixels
        int32_t y_milli = 0; ///< milli-pixels
        int16_t speed = 300; ///< px per second
        int16_t drift = -60; ///< px per second
    };

    struct Cloud {
        lv_obj_t* root = nullptr;
        int32_t x_milli = 0;     ///< milli-pixels
        int16_t y = 0;
        int16_t w = 190;
        int16_t h = 76;
        int32_t speed_milli = 24000; ///< milli-pixels per second
        int16_t last_x = 0;          ///< last integer x applied to the widget
    };

    static constexpr std::size_t kMaxStars = 60;
    static constexpr std::size_t kSnowflakeCount = 36;
    // Keep rain + cloud dirty rects below LV_INV_BUF_SIZE (32) so partial refresh
    // never falls back to a full-screen 1280x800 redraw on the ESP32-P4.
    static constexpr std::size_t kRainDropCount = 22;
    static constexpr std::size_t kCloudCount = 5;
    static constexpr std::size_t kSunRayCount = 8;
    static constexpr int16_t kSunCx = 690;
    static constexpr int16_t kSunCy = 140;
    static constexpr int16_t kMoonCx = kSunCx;
    static constexpr int16_t kMoonCy = kSunCy;
    static constexpr int16_t kMoonRadius = 28;
    static constexpr int16_t kMoonCutoutDx = 13;
    static constexpr int16_t kMoonCutoutDy = -9;
    static constexpr int16_t kMoonCutoutRadius = 24;

    app::AppState* state_ = nullptr;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* header_ = nullptr;
    lv_obj_t* dt_col_ = nullptr;
    lv_obj_t* widget_slot_ = nullptr;
    lv_obj_t* night_sky_layer_ = nullptr;
    lv_obj_t* sun_layer_ = nullptr;
    lv_obj_t* cloud_layer_ = nullptr;
    lv_obj_t* rain_layer_ = nullptr;
    lv_obj_t* snow_layer_ = nullptr;
    lv_obj_t* sun_disc_ = nullptr;
    lv_timer_t* fx_timer_ = nullptr;
    std::array<Star, kMaxStars> stars_{};
    std::size_t star_count_ = 0;
    std::array<Snowflake, kSnowflakeCount> snowflakes_{};
    std::array<RainDrop, kRainDropCount> raindrops_{};
    std::array<Cloud, kCloudCount> clouds_{};
    int sun_angle_ = 0;
    int32_t sun_angle_acc_ = 0;
    int32_t night_twinkle_acc_ms_ = 0;
    uint32_t last_fx_ms_ = 0;
    bool fx_paused_ = false;
    bool night_sky_active_ = false;
    bool sun_active_ = false;
    bool clouds_active_ = false;
    bool rain_active_ = false;
    bool snow_active_ = false;
    lv_obj_t* img_mountains_ = nullptr;
    lv_obj_t* lbl_date_ = nullptr;
    lv_obj_t* lbl_time_ = nullptr;

    AmbianceMode ambiance_ = AmbianceMode::Auto;
    bool auto_night_ = false;

    std::string last_date_;
    std::string last_time_;
    std::string last_widget_sig_;
    int last_sky_key_ = -1;
    int last_mountain_key_ = -1;
    lv_color_t sky_color_{};
};

} // namespace ui
