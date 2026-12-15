#include "ui_weather.hpp"

#include "../app/i18n.hpp"
#include "../app/weather_manager.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

namespace ui {
namespace {

lv_obj_t* make_scaled_weather_icon(lv_obj_t* parent, app::WeatherCondition cond, int target_px) {
    lv_obj_t* img = lv_image_create(parent);
    lv_image_set_src(img, theme::weather_image_for(cond));
    lv_obj_set_size(img, target_px, target_px);
    lv_image_set_inner_align(img, LV_IMAGE_ALIGN_STRETCH);
    return img;
}

void add_metric_pill(lv_obj_t* parent, const char* label, const std::string& value) {
    lv_obj_t* pill = lv_obj_create(parent);
    theme::style_card(pill);
    lv_obj_set_style_bg_color(pill, theme::col_surface_alt(), 0);
    lv_obj_set_style_pad_hor(pill, 16, 0);
    lv_obj_set_style_pad_ver(pill, 12, 0);
    lv_obj_set_size(pill, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_min_width(pill, 150, 0);
    lv_obj_set_flex_flow(pill, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(pill, 4, 0);

    lv_obj_t* k = lv_label_create(pill);
    lv_label_set_text(k, label);
    lv_obj_set_style_text_font(k, &font_inter_18, 0);
    lv_obj_set_style_text_color(k, theme::col_text_muted(), 0);

    lv_obj_t* v = lv_label_create(pill);
    lv_label_set_text(v, value.c_str());
    lv_obj_set_style_text_font(v, &font_inter_24, 0);
    lv_obj_set_style_text_color(v, theme::col_text(), 0);
}

void build_metrics_grid(lv_obj_t* hero, const app::WeatherEntity& w) {
    if (!(w.has_humidity || w.has_wind_speed || w.has_pressure || w.has_uv_index ||
          w.has_visibility || w.has_dew_point || w.has_cloud_coverage)) {
        return;
    }

    lv_obj_t* metrics = theme::make_wrap_row(hero, 12);
    char val[48];

    if (w.has_humidity) {
        std::snprintf(val, sizeof(val), "%.0f %%", w.humidity);
        add_metric_pill(metrics, i18n::kWeatherHumidity, val);
    }
    if (w.has_wind_speed) {
        if (w.has_wind_bearing) {
            std::snprintf(val, sizeof(val), "%.0f %s (%s)",
                          w.wind_speed, w.wind_speed_unit.c_str(),
                          app::WeatherManager::wind_dir_label(w.wind_bearing));
        } else {
            std::snprintf(val, sizeof(val), "%.0f %s", w.wind_speed, w.wind_speed_unit.c_str());
        }
        add_metric_pill(metrics, i18n::kWeatherWind, val);
    }
    if (w.has_pressure) {
        std::snprintf(val, sizeof(val), "%.0f %s", w.pressure, w.pressure_unit.c_str());
        add_metric_pill(metrics, i18n::kWeatherPressure, val);
    }
    if (w.has_uv_index) {
        std::snprintf(val, sizeof(val), "%.1f", w.uv_index);
        add_metric_pill(metrics, i18n::kWeatherUv, val);
    }
    if (w.has_visibility) {
        std::snprintf(val, sizeof(val), "%.1f %s", w.visibility, w.visibility_unit.c_str());
        add_metric_pill(metrics, i18n::kWeatherVisibility, val);
    }
    if (w.has_dew_point) {
        std::snprintf(val, sizeof(val), "%.1f°C", w.dew_point);
        add_metric_pill(metrics, i18n::kWeatherDewPoint, val);
    }
    if (w.has_cloud_coverage) {
        std::snprintf(val, sizeof(val), "%.0f %%", w.cloud_coverage);
        add_metric_pill(metrics, i18n::kWeatherClouds, val);
    }
}

void build_hero_card(lv_obj_t* parent, const app::WeatherEntity& w) {
    lv_obj_t* hero = lv_obj_create(parent);
    theme::style_card(hero);
    lv_obj_set_width(hero, LV_PCT(100));
    lv_obj_set_height(hero, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(hero, 22, 0);
    lv_obj_set_flex_flow(hero, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(hero, 18, 0);

    lv_obj_t* top_row = theme::make_row(hero, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* left = theme::make_row(top_row, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(left, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(left, 20, 0);

    make_scaled_weather_icon(left, w.condition, 84);

    lv_obj_t* cond_col = theme::make_col(left, 4, LV_FLEX_ALIGN_START);
    lv_obj_t* cond_lbl = lv_label_create(cond_col);
    lv_label_set_text(cond_lbl, w.label.c_str());
    lv_obj_set_style_text_font(cond_lbl, &font_inter_32, 0);
    lv_obj_set_style_text_color(cond_lbl, theme::col_text(), 0);

    if (!w.friendly_name.empty()) {
        lv_obj_t* src_lbl = lv_label_create(cond_col);
        lv_label_set_text(src_lbl, w.friendly_name.c_str());
        lv_obj_set_style_text_font(src_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(src_lbl, theme::col_text_muted(), 0);
    }

    lv_obj_t* right_col = theme::make_col(top_row, 4, LV_FLEX_ALIGN_END);

    char t_buf[32];
    std::snprintf(t_buf, sizeof(t_buf), "%.1f°C", w.temp_current);
    lv_obj_t* temp_lbl = lv_label_create(right_col);
    lv_label_set_text(temp_lbl, t_buf);
    lv_obj_set_style_text_font(temp_lbl, &font_inter_48, 0);
    lv_obj_set_style_text_color(temp_lbl, theme::col_primary(), 0);

    char mm_buf[64];
    if (w.has_apparent_temp) {
        std::snprintf(mm_buf, sizeof(mm_buf), i18n::kWeatherMinMaxFeelsFmt,
                      w.temp_low, w.temp_high, w.apparent_temp);
    } else {
        std::snprintf(mm_buf, sizeof(mm_buf), i18n::kWeatherMinMaxFmt, w.temp_low, w.temp_high);
    }
    lv_obj_t* mm_lbl = lv_label_create(right_col);
    lv_label_set_text(mm_lbl, mm_buf);
    lv_obj_set_style_text_font(mm_lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(mm_lbl, theme::col_text_muted(), 0);

    build_metrics_grid(hero, w);
}

void build_hourly_strip(lv_obj_t* parent, const app::WeatherEntity& w) {
    if (w.hourly_forecast.empty()) return;

    theme::make_section_title(parent, i18n::kWeatherHourly);
    lv_obj_t* strip = lv_obj_create(parent);
    lv_obj_set_width(strip, LV_PCT(100));
    lv_obj_set_height(strip, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(strip, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(strip, 0, 0);
    lv_obj_set_style_pad_all(strip, 0, 0);
    lv_obj_set_style_pad_bottom(strip, 14, 0);
    lv_obj_set_style_pad_column(strip, 12, 0);
    lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
    lv_obj_set_scrollbar_mode(strip, LV_SCROLLBAR_MODE_AUTO);

    const std::size_t count = std::min<std::size_t>(w.hourly_forecast.size(), 24);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& item = w.hourly_forecast[i];
        lv_obj_t* card = lv_obj_create(strip);
        theme::style_card(card);
        lv_obj_set_size(card, 132, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_all(card, 14, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(card, 8, 0);

        lv_obj_t* hr = lv_label_create(card);
        lv_label_set_text(hr, app::WeatherManager::format_hour_label(item.datetime).c_str());
        lv_obj_set_style_text_font(hr, &font_inter_18, 0);
        lv_obj_set_style_text_color(hr, theme::col_text_muted(), 0);

        make_scaled_weather_icon(card, item.condition, 48);

        if (item.has_temp) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%.0f°C", item.temp);
            lv_obj_t* t = lv_label_create(card);
            lv_label_set_text(t, buf);
            lv_obj_set_style_text_font(t, &font_inter_24, 0);
            lv_obj_set_style_text_color(t, theme::col_text(), 0);
        }

        if (item.has_precip_prob || item.has_precipitation) {
            char buf[32];
            if (item.has_precip_prob && item.has_precipitation && item.precipitation > 0.0f) {
                std::snprintf(buf, sizeof(buf), "%d%% • %.1fmm", item.precip_prob, item.precipitation);
            } else if (item.has_precip_prob) {
                std::snprintf(buf, sizeof(buf), i18n::kWeatherRainPctFmt, item.precip_prob);
            } else {
                std::snprintf(buf, sizeof(buf), "%.1f mm", item.precipitation);
            }
            lv_obj_t* p = lv_label_create(card);
            lv_label_set_text(p, buf);
            lv_obj_set_style_text_font(p, &font_inter_18, 0);
            lv_obj_set_style_text_color(p, theme::col_primary(), 0);
        }
    }
}

void build_daily_list(lv_obj_t* parent, const app::WeatherEntity& w) {
    if (w.daily_forecast.empty()) return;

    theme::make_section_title(parent, i18n::kWeatherDaily);
    lv_obj_t* list = lv_obj_create(parent);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_set_height(list, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    for (const auto& item : w.daily_forecast) {
        lv_obj_t* row = lv_obj_create(list);
        theme::style_card(row);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, 60);
        lv_obj_set_style_pad_hor(row, 20, 0);
        lv_obj_set_style_pad_ver(row, 6, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* day_lbl = lv_label_create(row);
        lv_label_set_text(day_lbl, app::WeatherManager::format_day_label(item.datetime).c_str());
        lv_obj_set_width(day_lbl, 180);
        lv_obj_set_style_text_font(day_lbl, &font_inter_24, 0);
        lv_obj_set_style_text_color(day_lbl, theme::col_text(), 0);

        lv_obj_t* mid = theme::make_row(row, 40, LV_FLEX_ALIGN_START);
        lv_obj_set_width(mid, 240);
        lv_obj_set_style_pad_column(mid, 12, 0);
        make_scaled_weather_icon(mid, item.condition, 40);
        lv_obj_t* c_lbl = lv_label_create(mid);
        lv_label_set_text(c_lbl, item.label.c_str());
        lv_obj_set_style_text_font(c_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(c_lbl, theme::col_text_muted(), 0);

        lv_obj_t* extra_lbl = lv_label_create(row);
        lv_obj_set_width(extra_lbl, 220);
        lv_obj_set_style_text_font(extra_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(extra_lbl, theme::col_primary(), 0);
        char ex[48] = "";
        if (item.has_precip_prob && item.has_precipitation) {
            std::snprintf(ex, sizeof(ex), "%d%% • %.1f mm", item.precip_prob, item.precipitation);
        } else if (item.has_precip_prob) {
            std::snprintf(ex, sizeof(ex), i18n::kWeatherRainLabelFmt, item.precip_prob);
        } else if (item.has_wind_speed) {
            std::snprintf(ex, sizeof(ex), i18n::kWeatherWindFmt, item.wind_speed, w.wind_speed_unit.c_str());
        }
        lv_label_set_text(extra_lbl, ex);

        char range_buf[32] = "--";
        if (item.has_temp_low && item.has_temp) {
            std::snprintf(range_buf, sizeof(range_buf), "%.0f° / %.0f°", item.temp_low, item.temp);
        } else if (item.has_temp) {
            std::snprintf(range_buf, sizeof(range_buf), "%.0f°C", item.temp);
        }
        lv_obj_t* r_lbl = lv_label_create(row);
        lv_label_set_text(r_lbl, range_buf);
        lv_obj_set_width(r_lbl, 130);
        lv_obj_set_style_text_align(r_lbl, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_style_text_font(r_lbl, &font_inter_24, 0);
        lv_obj_set_style_text_color(r_lbl, theme::col_text(), 0);
    }
}

} // namespace

WeatherView::WeatherView(lv_obj_t* parent) {
    root_ = theme::make_page_root(parent, 32, 20, 18);
}

void WeatherView::rebuild(const app::AppState& state) {
    lv_obj_clean(root_);
    const auto& w = state.weather();
    if (!w.available) {
        lv_obj_t* empty = lv_label_create(root_);
        lv_label_set_text(empty, i18n::kWeatherUnavailable);
        lv_obj_set_style_text_font(empty, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
        return;
    }

    build_hero_card(root_, w);
    build_hourly_strip(root_, w);
    build_daily_list(root_, w);
}

} // namespace ui
