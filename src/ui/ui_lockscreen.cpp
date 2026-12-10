#include "ui_lockscreen.hpp"
#include "ui_theme.hpp"
#include "assets/ui_fonts.h"
#include "assets/ui_images.h"

#include <cstdio>
#include <ctime>

namespace ui {
namespace {

constexpr const char* kDaysFr[] = {
    "Dimanche", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"
};
constexpr const char* kMonthsFr[] = {
    "janvier", "février", "mars", "avril", "mai", "juin",
    "juillet", "août", "septembre", "octobre", "novembre", "décembre"
};

const lv_image_dsc_t* weather_image_for(app::WeatherCondition cond) {
    switch (cond) {
        case app::WeatherCondition::Sunny:        return &img_weather_sunny;
        case app::WeatherCondition::PartlyCloudy: return &img_weather_partly_cloudy;
        case app::WeatherCondition::Rainy:        return &img_weather_rainy;
        case app::WeatherCondition::RainThunder:  return &img_weather_rain_thunder;
        case app::WeatherCondition::Snowy:        return &img_weather_snowy;
    }
    return &img_weather_sunny;
}

lv_color_t sky_color_for(bool night, app::WeatherCondition cond) {
    const bool stormy = (cond == app::WeatherCondition::Rainy ||
                         cond == app::WeatherCondition::RainThunder ||
                         cond == app::WeatherCondition::Snowy);
    if (night) return stormy ? theme::col_sky_night_storm() : theme::col_sky_night_sun();
    return stormy ? theme::col_sky_day_storm() : theme::col_sky_day_sun();
}

} // namespace

LockScreenView::LockScreenView(lv_obj_t* parent, const app::AppState& state) {
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, theme::kScreenWidth, theme::kScreenHeight);
    lv_obj_set_pos(root_, 0, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_radius(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    /* Snow layer in the sky (behind the mountains) */
    build_snow_layer();

    /* Mountain landscape at bottom (y=325..800) */
    img_mountains_ = lv_image_create(root_);
    lv_image_set_src(img_mountains_, &img_mountains_day);
    lv_obj_set_pos(img_mountains_, 0, 325);

    /* Header row at top (padding 96px, space-between) */
    lv_obj_t* header = lv_obj_create(root_);
    lv_obj_set_size(header, theme::kScreenWidth, LV_SIZE_CONTENT);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_hor(header, 96, 0);
    lv_obj_set_style_pad_ver(header, 96, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    /* Left: Date + Giant Clock */
    lv_obj_t* dt_col = lv_obj_create(header);
    lv_obj_set_size(dt_col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(dt_col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(dt_col, 0, 0);
    lv_obj_set_style_pad_all(dt_col, 0, 0);
    lv_obj_set_style_pad_row(dt_col, 4, 0);
    lv_obj_set_flex_flow(dt_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(dt_col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(dt_col, LV_OBJ_FLAG_SCROLLABLE);

    lbl_date_ = lv_label_create(dt_col);
    lv_obj_set_style_text_font(lbl_date_, &font_inter_48, 0);
    lv_obj_set_style_text_color(lbl_date_, theme::col_text(), 0);

    lbl_time_ = lv_label_create(dt_col);
    lv_obj_set_style_text_font(lbl_time_, &font_inter_128, 0);
    lv_obj_set_style_text_color(lbl_time_, theme::col_text(), 0);

    /* Right: Weather Info + 128x128 Icon */
    weather_row_ = lv_obj_create(header);
    lv_obj_set_size(weather_row_, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(weather_row_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(weather_row_, 0, 0);
    lv_obj_set_style_pad_all(weather_row_, 0, 0);
    lv_obj_set_style_pad_column(weather_row_, 23, 0);
    lv_obj_set_flex_flow(weather_row_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(weather_row_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(weather_row_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* w_col = lv_obj_create(weather_row_);
    lv_obj_set_size(w_col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(w_col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(w_col, 0, 0);
    lv_obj_set_style_pad_all(w_col, 0, 0);
    lv_obj_set_style_pad_row(w_col, 6, 0);
    lv_obj_set_flex_flow(w_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(w_col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_remove_flag(w_col, LV_OBJ_FLAG_SCROLLABLE);

    lbl_weather_title_ = lv_label_create(w_col);
    lv_obj_set_style_text_font(lbl_weather_title_, &font_inter_48, 0);
    lv_obj_set_style_text_color(lbl_weather_title_, theme::col_text(), 0);

    lbl_weather_range_ = lv_label_create(w_col);
    lv_obj_set_style_text_font(lbl_weather_range_, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl_weather_range_, theme::col_text(), 0);

    img_weather_ = lv_image_create(weather_row_);
    lv_image_set_src(img_weather_, &img_weather_sunny);

    lv_timer_create([](lv_timer_t* t) {
        static_cast<LockScreenView*>(lv_timer_get_user_data(t))->step_snow();
    }, 50, this);

    sync(state);
}

void LockScreenView::build_snow_layer() {
    snow_layer_ = lv_obj_create(root_);
    lv_obj_set_size(snow_layer_, theme::kScreenWidth, 560);
    lv_obj_set_pos(snow_layer_, 0, 0);
    lv_obj_set_style_bg_opa(snow_layer_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(snow_layer_, 0, 0);
    lv_obj_set_style_pad_all(snow_layer_, 0, 0);
    lv_obj_remove_flag(snow_layer_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_add_flag(snow_layer_, LV_OBJ_FLAG_HIDDEN);

    uint32_t seed = 42u;
    auto next_rand = [&seed]() -> uint32_t {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 16;
    };

    for (auto& sf : snowflakes_) {
        const int16_t size = static_cast<int16_t>(4 + (next_rand() % 7));
        sf.x = static_cast<int16_t>(next_rand() % (theme::kScreenWidth - 16));
        sf.y = static_cast<int16_t>(next_rand() % 540);
        sf.speed = static_cast<int8_t>(1 + (size / 3));

        sf.dot = lv_obj_create(snow_layer_);
        lv_obj_set_size(sf.dot, size, size);
        lv_obj_set_pos(sf.dot, sf.x, sf.y);
        lv_obj_set_style_radius(sf.dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(sf.dot, theme::col_text(), 0);
        lv_obj_set_style_bg_opa(sf.dot, static_cast<lv_opa_t>(110 + (next_rand() % 130)), 0);
        lv_obj_set_style_border_width(sf.dot, 0, 0);
        lv_obj_remove_flag(sf.dot, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    }
}

void LockScreenView::step_snow() {
    if (!snow_active_) return;
    for (auto& sf : snowflakes_) {
        sf.y += sf.speed;
        if (sf.y > 545) sf.y = -10;
        lv_obj_set_y(sf.dot, sf.y);
    }
}

void LockScreenView::set_ambiance(AmbianceMode mode) {
    ambiance_ = mode;
}

bool LockScreenView::is_night_now() const {
    if (ambiance_ == AmbianceMode::Day) return false;
    if (ambiance_ == AmbianceMode::Night) return true;
    std::time_t now = std::time(nullptr);
    std::tm tm_now{};
#ifdef _WIN32
    localtime_s(&tm_now, &now);
#else
    localtime_r(&now, &tm_now);
#endif
    return (tm_now.tm_hour < 7 || tm_now.tm_hour >= 20);
}

void LockScreenView::sync(const app::AppState& state) {
    std::time_t now = std::time(nullptr);
    std::tm tm_now{};
#ifdef _WIN32
    localtime_s(&tm_now, &now);
#else
    localtime_r(&now, &tm_now);
#endif

    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s %d %s %d",
                  kDaysFr[tm_now.tm_wday % 7],
                  tm_now.tm_mday,
                  kMonthsFr[tm_now.tm_mon % 12],
                  tm_now.tm_year + 1900);
    lv_label_set_text(lbl_date_, buf);

    std::snprintf(buf, sizeof(buf), "%02d:%02d", tm_now.tm_hour, tm_now.tm_min);
    lv_label_set_text(lbl_time_, buf);

    const auto& w = state.weather();
    const bool night = is_night_now();

    lv_obj_set_style_bg_color(root_, sky_color_for(night, w.condition), 0);
    lv_image_set_src(img_mountains_, night ? &img_mountains_night : &img_mountains_day);

    if (w.available) {
        lv_obj_remove_flag(weather_row_, LV_OBJ_FLAG_HIDDEN);
        lv_image_set_src(img_weather_, weather_image_for(w.condition));
        lv_label_set_text(lbl_weather_title_, w.label.c_str());
        std::snprintf(buf, sizeof(buf), "Entre %.0f°C et %.0f°C", w.temp_low, w.temp_high);
        lv_label_set_text(lbl_weather_range_, buf);
    } else {
        lv_obj_add_flag(weather_row_, LV_OBJ_FLAG_HIDDEN);
    }

    const bool is_snow = (w.available && w.condition == app::WeatherCondition::Snowy);
    if (is_snow != snow_active_) {
        snow_active_ = is_snow;
        if (is_snow) lv_obj_remove_flag(snow_layer_, LV_OBJ_FLAG_HIDDEN);
        else         lv_obj_add_flag(snow_layer_, LV_OBJ_FLAG_HIDDEN);
    }
}

} // namespace ui
