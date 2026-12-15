#include "ui_lockscreen.hpp"

#include "../app/i18n.hpp"
#include "../app/json_helpers.hpp"
#include "assets/ui_fonts.h"
#include "assets/ui_images.h"
#include "ui_theme.hpp"

#include <cstdio>

namespace ui {
namespace {

constexpr lv_coord_t kMountainsY = 325;
constexpr lv_coord_t kHeaderPad = 96;
constexpr lv_coord_t kSnowLayerH = 560;
constexpr int16_t kSnowResetY = 545;
constexpr uint32_t kSnowTickMs = 50;
constexpr int kNightEndHour = 7;
constexpr int kNightStartHour = 20;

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

    build_snow_layer();

    // Mountain landscape anchored to the lower half of the screen.
    img_mountains_ = lv_image_create(root_);
    lv_image_set_src(img_mountains_, &img_mountains_day);
    lv_obj_set_pos(img_mountains_, 0, kMountainsY);

    build_header();

    snow_timer_ = lv_timer_create([](lv_timer_t* t) {
        static_cast<LockScreenView*>(lv_timer_get_user_data(t))->step_snow();
    }, kSnowTickMs, this);
    lv_timer_pause(snow_timer_);

    sync(state);
}

LockScreenView::~LockScreenView() {
    if (snow_timer_) {
        lv_timer_delete(snow_timer_);
        snow_timer_ = nullptr;
    }
}

void LockScreenView::build_header() {
    lv_obj_t* header = lv_obj_create(root_);
    lv_obj_set_size(header, theme::kScreenWidth, LV_SIZE_CONTENT);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_hor(header, kHeaderPad, 0);
    lv_obj_set_style_pad_ver(header, kHeaderPad, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    // Left: Date + Giant Clock
    lv_obj_t* dt_col = theme::make_col(header, 4, LV_FLEX_ALIGN_START);

    lbl_date_ = lv_label_create(dt_col);
    lv_obj_set_style_text_font(lbl_date_, &font_inter_48, 0);
    lv_obj_set_style_text_color(lbl_date_, theme::col_text(), 0);

    lbl_time_ = lv_label_create(dt_col);
    lv_obj_set_style_text_font(lbl_time_, &font_inter_128, 0);
    lv_obj_set_style_text_color(lbl_time_, theme::col_text(), 0);

    // Right: Weather Info + 128x128 Icon
    weather_row_ = theme::make_row(header, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(weather_row_, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(weather_row_, 23, 0);

    lv_obj_t* w_col = theme::make_col(weather_row_, 6, LV_FLEX_ALIGN_END);

    lbl_weather_title_ = lv_label_create(w_col);
    lv_obj_set_style_text_font(lbl_weather_title_, &font_inter_48, 0);
    lv_obj_set_style_text_color(lbl_weather_title_, theme::col_text(), 0);

    lbl_weather_range_ = lv_label_create(w_col);
    lv_obj_set_style_text_font(lbl_weather_range_, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl_weather_range_, theme::col_text(), 0);

    img_weather_ = lv_image_create(weather_row_);
    lv_image_set_src(img_weather_, &img_weather_sunny);
}

void LockScreenView::build_snow_layer() {
    snow_layer_ = lv_obj_create(root_);
    lv_obj_set_size(snow_layer_, theme::kScreenWidth, kSnowLayerH);
    lv_obj_set_pos(snow_layer_, 0, 0);
    lv_obj_set_style_bg_opa(snow_layer_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(snow_layer_, 0, 0);
    lv_obj_set_style_pad_all(snow_layer_, 0, 0);
    lv_obj_remove_flag(snow_layer_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_add_flag(snow_layer_, LV_OBJ_FLAG_HIDDEN);

    // Deterministic LCG so flake distribution is consistent across runs without <random> overhead.
    uint32_t seed = 42u;
    auto next_rand = [&seed]() -> uint32_t {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 16;
    };

    for (auto& sf : snowflakes_) {
        const int16_t size = static_cast<int16_t>(4 + (next_rand() % 7));
        sf.x = static_cast<int16_t>(next_rand() % (theme::kScreenWidth - 16));
        sf.y = static_cast<int16_t>(next_rand() % (kSnowResetY - 5));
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
        if (!sf.dot) continue;
        sf.y += sf.speed;
        if (sf.y > kSnowResetY) sf.y = -10;
        lv_obj_set_y(sf.dot, sf.y);
    }
}

void LockScreenView::set_ambiance(AmbianceMode mode) {
    ambiance_ = mode;
}

bool LockScreenView::is_night_at(int local_hour) const {
    if (ambiance_ == AmbianceMode::Day) return false;
    if (ambiance_ == AmbianceMode::Night) return true;
    return auto_night_;
}

void LockScreenView::sync(const app::AppState& state) {
    const std::tm tm_now = app::util::local_time_now();

    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s %d %s %d",
                  i18n::kDaysFull[tm_now.tm_wday % 7],
                  tm_now.tm_mday,
                  i18n::kMonthsFull[tm_now.tm_mon % 12],
                  tm_now.tm_year + 1900);
    if (last_date_ != buf) {
        lv_label_set_text(lbl_date_, buf);
        last_date_ = buf;
    }

    std::snprintf(buf, sizeof(buf), "%02d:%02d", tm_now.tm_hour, tm_now.tm_min);
    if (last_time_ != buf) {
        lv_label_set_text(lbl_time_, buf);
        last_time_ = buf;
    }

    const auto& w = state.weather();
    auto_night_ = state.is_night(tm_now.tm_hour);
    const bool night = is_night_at(tm_now.tm_hour);
    const bool stormy = (w.condition == app::WeatherCondition::Rainy ||
                         w.condition == app::WeatherCondition::RainThunder ||
                         w.condition == app::WeatherCondition::Snowy);

    const int sky_key = (night ? 2 : 0) + (stormy ? 1 : 0);
    if (sky_key != last_sky_key_) {
        lv_obj_set_style_bg_color(root_, sky_color_for(night, w.condition), 0);
        last_sky_key_ = sky_key;
    }
    const int mountain_key = night ? 1 : 0;
    if (mountain_key != last_mountain_key_) {
        lv_image_set_src(img_mountains_, night ? &img_mountains_night : &img_mountains_day);
        last_mountain_key_ = mountain_key;
    }

    const int weather_key = w.available ? static_cast<int>(w.condition) : -1;
    if (weather_key != last_weather_key_) {
        if (w.available) {
            lv_obj_remove_flag(weather_row_, LV_OBJ_FLAG_HIDDEN);
            lv_image_set_src(img_weather_, theme::weather_image_for(w.condition));
        } else {
            lv_obj_add_flag(weather_row_, LV_OBJ_FLAG_HIDDEN);
        }
        last_weather_key_ = weather_key;
    }
    if (w.available) {
        if (last_weather_title_ != w.label) {
            lv_label_set_text(lbl_weather_title_, w.label.c_str());
            last_weather_title_ = w.label;
        }
        std::snprintf(buf, sizeof(buf), i18n::kWeatherBetweenFmt, w.temp_low, w.temp_high);
        if (last_weather_range_ != buf) {
            lv_label_set_text(lbl_weather_range_, buf);
            last_weather_range_ = buf;
        }
    }

    const bool is_snow = (w.available && w.condition == app::WeatherCondition::Snowy);
    if (is_snow != snow_active_) {
        snow_active_ = is_snow;
        if (is_snow) {
            lv_obj_remove_flag(snow_layer_, LV_OBJ_FLAG_HIDDEN);
            if (snow_timer_) lv_timer_resume(snow_timer_);
        } else {
            lv_obj_add_flag(snow_layer_, LV_OBJ_FLAG_HIDDEN);
            if (snow_timer_) lv_timer_pause(snow_timer_);
        }
    }
}

} // namespace ui
