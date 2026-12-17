#include "ui_weather.hpp"

#include "../app/i18n.hpp"
#include "../app/weather_manager.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

namespace ui {

// Home Assistant weather entities do not expose a temperature unit in our domain model yet.
constexpr const char* kTempUnit = "°C";

namespace {

std::string weather_signature(const app::WeatherEntity& w) {
    std::string s = w.available ? "1|" : "0|";
    s += w.friendly_name + "|";
    s += std::string(w.has_apparent_temp ? "a" : "-") +
         (w.has_humidity ? "h" : "-") +
         (w.has_wind_speed ? "w" : "-") +
         (w.has_pressure ? "p" : "-") +
         (w.has_uv_index ? "u" : "-") +
         (w.has_visibility ? "v" : "-") +
         (w.has_dew_point ? "d" : "-") +
         (w.has_cloud_coverage ? "c" : "-") + "|";
    s += w.wind_speed_unit + "|" + w.pressure_unit + "|" + w.visibility_unit + "|";
    s += "H" + std::to_string(w.hourly_forecast.size()) + "|";
    for (const auto& item : w.hourly_forecast) {
        s += item.datetime + "," + weather_condition_label(item.condition) + "," +
             (item.has_temp ? "t" : "-") + (item.has_precip_prob ? "p" : "-") +
             (item.has_precipitation ? "r" : "-") + ";";
    }
    s += "|D" + std::to_string(w.daily_forecast.size()) + "|";
    for (const auto& item : w.daily_forecast) {
        s += item.datetime + "," + weather_condition_label(item.condition) + "," +
             (item.has_precip_prob ? "p" : "-") + (item.has_precipitation ? "r" : "-") +
             (item.has_wind_speed ? "w" : "-") + (item.has_temp_low ? "l" : "-") +
             (item.has_temp ? "t" : "-") + ";";
    }
    return s;
}

void format_mm_buf(const app::WeatherEntity& w, char* buf, std::size_t size) {
    if (w.has_apparent_temp) {
        std::snprintf(buf, size, i18n::kWeatherMinMaxFeelsUnitFmt,
                      w.temp_low, kTempUnit, w.temp_high, kTempUnit, w.apparent_temp, kTempUnit);
    } else {
        std::snprintf(buf, size, i18n::kWeatherMinMaxUnitFmt,
                      w.temp_low, kTempUnit, w.temp_high, kTempUnit);
    }
}

void format_daily_extra(const app::WeatherEntity& w, const app::WeatherForecastItem& item, char* ex, std::size_t size) {
    ex[0] = '\0';
    if (item.has_precip_prob && item.has_precipitation) {
        std::snprintf(ex, size, "%d%% • %.1f mm", item.precip_prob, item.precipitation);
    } else if (item.has_precip_prob) {
        std::snprintf(ex, size, i18n::kWeatherRainLabelFmt, item.precip_prob);
    } else if (item.has_wind_speed) {
        std::snprintf(ex, size, i18n::kWeatherWindFmt, item.wind_speed, w.wind_speed_unit.c_str());
    }
}

void format_daily_range(const app::WeatherForecastItem& item, char* buf, std::size_t size) {
    if (item.has_temp_low && item.has_temp) {
        std::snprintf(buf, size, "%.0f° / %.0f°", item.temp_low, item.temp);
    } else if (item.has_temp) {
        std::snprintf(buf, size, "%.0f°C", item.temp);
    } else {
        std::snprintf(buf, size, "--");
    }
}

void set_label_text_if_changed(lv_obj_t* lbl, const char* text) {
    if (!lbl) return;
    const char* cur = lv_label_get_text(lbl);
    if (!cur || std::strcmp(cur, text) != 0) lv_label_set_text(lbl, text);
}

void set_image_src_if_changed(lv_obj_t* img, const lv_image_dsc_t* src) {
    if (!img) return;
    if (lv_image_get_src(img) != reinterpret_cast<const void*>(src)) {
        lv_image_set_src(img, src);
    }
}

lv_obj_t* make_scaled_weather_icon(lv_obj_t* parent, app::WeatherCondition cond, int target_px) {
    lv_obj_t* img = lv_image_create(parent);
    lv_image_set_src(img, theme::weather_image_for(cond));
    lv_obj_set_size(img, target_px, target_px);
    lv_image_set_inner_align(img, LV_IMAGE_ALIGN_STRETCH);
    return img;
}

lv_obj_t* add_metric_tile(lv_obj_t* parent, const char* label, lv_obj_t** value_lbl_out) {
    lv_obj_t* tile = lv_obj_create(parent);
    lv_obj_set_size(tile, 168, 62);
    theme::style_card(tile);
    lv_obj_set_style_bg_color(tile, theme::col_surface_alt(), 0);
    lv_obj_set_style_border_width(tile, 0, 0);
    lv_obj_set_style_radius(tile, 12, 0);
    lv_obj_set_style_pad_hor(tile, 14, 0);
    lv_obj_set_style_pad_ver(tile, 8, 0);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(tile, 2, 0);

    lv_obj_t* k = lv_label_create(tile);
    lv_label_set_text(k, label);
    lv_obj_set_style_text_font(k, &font_inter_18, 0);
    lv_obj_set_style_text_color(k, theme::col_text_muted(), 0);

    lv_obj_t* v = lv_label_create(tile);
    lv_obj_set_style_text_font(v, &font_inter_24, 0);
    lv_obj_set_style_text_color(v, theme::col_text(), 0);
    if (value_lbl_out) *value_lbl_out = v;
    return tile;
}

lv_obj_t* make_transparent_col(lv_obj_t* parent, lv_coord_t width, lv_coord_t pad_row) {
    lv_obj_t* col = lv_obj_create(parent);
    if (width > 0) lv_obj_set_width(col, width);
    else           lv_obj_set_flex_grow(col, 1);
    lv_obj_set_height(col, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, pad_row, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(col, LV_OBJ_FLAG_SCROLLABLE);
    return col;
}

} // namespace

WeatherView::WeatherView(lv_obj_t* parent) {
    root_ = theme::make_page_root(parent, 32, 20, 18);
    // The page itself does not scroll: only the daily forecast list scrolls vertically.
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(root_, LV_SCROLLBAR_MODE_OFF);
}

void WeatherView::sync_values(const app::WeatherEntity& w) {
    set_image_src_if_changed(hero_icon_, theme::weather_image_for(w.condition));
    set_label_text_if_changed(cond_lbl_, weather_condition_label(w.condition));

    char buf[48];
    if (temp_lbl_) {
        std::snprintf(buf, sizeof(buf), "%.1f°C", w.temp_current);
        set_label_text_if_changed(temp_lbl_, buf);
    }
    if (mm_lbl_) {
        char mm[96];
        format_mm_buf(w, mm, sizeof(mm));
        set_label_text_if_changed(mm_lbl_, mm);
    }
    if (humidity_lbl_) {
        std::snprintf(buf, sizeof(buf), "%.0f %%", w.humidity);
        set_label_text_if_changed(humidity_lbl_, buf);
    }
    if (wind_lbl_) {
        if (w.has_wind_bearing) {
            std::snprintf(buf, sizeof(buf), "%.0f %s (%s)",
                          w.wind_speed, w.wind_speed_unit.c_str(),
                          app::WeatherManager::wind_dir_label(w.wind_bearing));
        } else {
            std::snprintf(buf, sizeof(buf), "%.0f %s", w.wind_speed, w.wind_speed_unit.c_str());
        }
        set_label_text_if_changed(wind_lbl_, buf);
    }
    if (pressure_lbl_) {
        std::snprintf(buf, sizeof(buf), "%.0f %s", w.pressure, w.pressure_unit.c_str());
        set_label_text_if_changed(pressure_lbl_, buf);
    }
    if (uv_lbl_) {
        std::snprintf(buf, sizeof(buf), "%.1f", w.uv_index);
        set_label_text_if_changed(uv_lbl_, buf);
    }
    if (visibility_lbl_) {
        std::snprintf(buf, sizeof(buf), "%.1f %s", w.visibility, w.visibility_unit.c_str());
        set_label_text_if_changed(visibility_lbl_, buf);
    }
    if (dew_lbl_) {
        std::snprintf(buf, sizeof(buf), "%.1f°C", w.dew_point);
        set_label_text_if_changed(dew_lbl_, buf);
    }
    if (clouds_lbl_) {
        std::snprintf(buf, sizeof(buf), "%.0f %%", w.cloud_coverage);
        set_label_text_if_changed(clouds_lbl_, buf);
    }

    const std::size_t hcount = std::min(hours_.size(), w.hourly_forecast.size());
    for (std::size_t i = 0; i < hcount; ++i) {
        const auto& item = w.hourly_forecast[i];
        set_label_text_if_changed(hours_[i].hour_lbl,
                                  app::WeatherManager::format_hour_label(item.datetime).c_str());
        set_image_src_if_changed(hours_[i].icon, theme::weather_image_for(item.condition));
        if (hours_[i].temp_lbl && item.has_temp) {
            std::snprintf(buf, sizeof(buf), "%.0f°C", item.temp);
            set_label_text_if_changed(hours_[i].temp_lbl, buf);
        }
        if (hours_[i].precip_lbl) {
            char pb[48];
            if (item.has_precip_prob && item.has_precipitation && item.precipitation > 0.0f) {
                std::snprintf(pb, sizeof(pb), "%d%% • %.1fmm", item.precip_prob, item.precipitation);
            } else if (item.has_precip_prob) {
                std::snprintf(pb, sizeof(pb), i18n::kWeatherRainPctFmt, item.precip_prob);
            } else {
                std::snprintf(pb, sizeof(pb), "%.1f mm", item.precipitation);
            }
            set_label_text_if_changed(hours_[i].precip_lbl, pb);
        }
    }

    const std::size_t dcount = std::min(days_.size(), w.daily_forecast.size());
    for (std::size_t i = 0; i < dcount; ++i) {
        const auto& item = w.daily_forecast[i];
        set_label_text_if_changed(days_[i].day_lbl,
                                  app::WeatherManager::format_day_label(item.datetime).c_str());
        set_image_src_if_changed(days_[i].icon, theme::weather_image_for(item.condition));
        if (days_[i].cond_lbl) set_label_text_if_changed(days_[i].cond_lbl, weather_condition_label(item.condition));
        if (days_[i].extra_lbl) {
            char ex[64];
            format_daily_extra(w, item, ex, sizeof(ex));
            set_label_text_if_changed(days_[i].extra_lbl, ex);
        }
        if (days_[i].range_lbl) {
            char rb[32];
            format_daily_range(item, rb, sizeof(rb));
            set_label_text_if_changed(days_[i].range_lbl, rb);
        }
    }
}

void WeatherView::rebuild(const app::AppState& state) {
    const auto& w = state.weather();
    const std::string sig = weather_signature(w);
    if (sig == rendered_sig_) {
        sync_values(w);
        return;
    }
    rendered_sig_ = sig;
    rebuild_contents(state);
    sync_values(state.weather());
}

void WeatherView::rebuild_contents(const app::AppState& state) {
    lv_obj_clean(root_);
    hero_icon_ = cond_lbl_ = temp_lbl_ = mm_lbl_ = nullptr;
    humidity_lbl_ = wind_lbl_ = pressure_lbl_ = uv_lbl_ = visibility_lbl_ = dew_lbl_ = clouds_lbl_ = nullptr;
    hours_.clear();
    days_.clear();

    const auto& w = state.weather();
    if (!w.available) {
        lv_obj_t* empty = lv_label_create(root_);
        lv_label_set_text(empty, i18n::kWeatherUnavailable);
        lv_obj_set_style_text_font(empty, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
        return;
    }

    // Two-column dashboard: current conditions + metrics on the left, forecasts on the right.
    lv_obj_t* columns = lv_obj_create(root_);
    lv_obj_set_width(columns, LV_PCT(100));
    lv_obj_set_height(columns, LV_PCT(100));
    lv_obj_set_style_bg_opa(columns, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(columns, 0, 0);
    lv_obj_set_style_pad_all(columns, 0, 0);
    lv_obj_set_style_pad_column(columns, 18, 0);
    lv_obj_set_flex_flow(columns, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(columns, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(columns, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* left = make_transparent_col(columns, 380, 16);

    // Current conditions card.
    {
        lv_obj_t* hero = lv_obj_create(left);
        theme::style_card(hero);
        lv_obj_set_width(hero, LV_PCT(100));
        lv_obj_set_height(hero, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_all(hero, 20, 0);
        lv_obj_set_flex_flow(hero, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(hero, 8, 0);

        lv_obj_t* top_row = theme::make_row(hero, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(top_row, 16, 0);

        hero_icon_ = make_scaled_weather_icon(top_row, w.condition, 88);

        lv_obj_t* cond_col = theme::make_col(top_row, 4, LV_FLEX_ALIGN_START);
        cond_lbl_ = lv_label_create(cond_col);
        lv_obj_set_style_text_font(cond_lbl_, &font_inter_32, 0);
        lv_obj_set_style_text_color(cond_lbl_, theme::col_text(), 0);

        if (!w.friendly_name.empty()) {
            lv_obj_t* src_lbl = lv_label_create(cond_col);
            lv_label_set_text(src_lbl, w.friendly_name.c_str());
            lv_obj_set_style_text_font(src_lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(src_lbl, theme::col_text_muted(), 0);
        }

        temp_lbl_ = lv_label_create(hero);
        lv_obj_set_style_text_font(temp_lbl_, &font_inter_48, 0);
        lv_obj_set_style_text_color(temp_lbl_, theme::col_primary(), 0);

        mm_lbl_ = lv_label_create(hero);
        lv_obj_set_style_text_font(mm_lbl_, &font_inter_18, 0);
        lv_obj_set_style_text_color(mm_lbl_, theme::col_text_muted(), 0);
    }

    // Metrics tiles (two per row).
    if (w.has_humidity || w.has_wind_speed || w.has_pressure || w.has_uv_index ||
        w.has_visibility || w.has_dew_point || w.has_cloud_coverage) {
        lv_obj_t* metrics_card = lv_obj_create(left);
        theme::style_card(metrics_card);
        lv_obj_set_width(metrics_card, LV_PCT(100));
        lv_obj_set_height(metrics_card, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_all(metrics_card, 16, 0);
        lv_obj_set_flex_flow(metrics_card, LV_FLEX_FLOW_COLUMN);

        lv_obj_t* metrics = theme::make_wrap_row(metrics_card, 10);
        if (w.has_humidity)       add_metric_tile(metrics, i18n::kWeatherHumidity, &humidity_lbl_);
        if (w.has_wind_speed)     add_metric_tile(metrics, i18n::kWeatherWind, &wind_lbl_);
        if (w.has_pressure)       add_metric_tile(metrics, i18n::kWeatherPressure, &pressure_lbl_);
        if (w.has_uv_index)       add_metric_tile(metrics, i18n::kWeatherUv, &uv_lbl_);
        if (w.has_visibility)     add_metric_tile(metrics, i18n::kWeatherVisibility, &visibility_lbl_);
        if (w.has_dew_point)      add_metric_tile(metrics, i18n::kWeatherDewPoint, &dew_lbl_);
        if (w.has_cloud_coverage) add_metric_tile(metrics, i18n::kWeatherClouds, &clouds_lbl_);
    }

    lv_obj_t* right = make_transparent_col(columns, 0, 10);
    lv_obj_set_height(right, LV_PCT(100));

    // Hourly forecast strip.
    if (!w.hourly_forecast.empty()) {
        theme::make_section_title(right, i18n::kWeatherHourly);
        lv_obj_t* strip = lv_obj_create(right);
        lv_obj_set_width(strip, LV_PCT(100));
        lv_obj_set_height(strip, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(strip, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(strip, 0, 0);
        lv_obj_set_style_pad_all(strip, 0, 0);
        // Reserve a margin under the cards so the horizontal scrollbar never overlaps them.
        lv_obj_set_style_pad_bottom(strip, 12, 0);
        lv_obj_set_style_pad_column(strip, 10, 0);
        lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
        lv_obj_set_scroll_dir(strip, LV_DIR_HOR);
        lv_obj_set_scrollbar_mode(strip, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_pad_all(strip, 0, LV_PART_SCROLLBAR);

        const std::size_t count = std::min<std::size_t>(w.hourly_forecast.size(), 24);
        hours_.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& item = w.hourly_forecast[i];
            lv_obj_t* card = lv_obj_create(strip);
            theme::style_card(card);
            lv_obj_set_size(card, 110, LV_SIZE_CONTENT);
            lv_obj_set_style_radius(card, 12, 0);
            lv_obj_set_style_pad_all(card, 10, 0);
            if (i == 0) {
                lv_obj_set_style_bg_color(card, theme::col_surface_alt(), 0);
                lv_obj_set_style_border_color(card, theme::col_primary(), 0);
                lv_obj_set_style_border_width(card, 2, 0);
            }
            lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_row(card, 4, 0);

            lv_obj_t* hr = lv_label_create(card);
            lv_label_set_text(hr, app::WeatherManager::format_hour_label(item.datetime).c_str());
            lv_obj_set_style_text_font(hr, &font_inter_18, 0);
            lv_obj_set_style_text_color(hr, theme::col_text_muted(), 0);

            lv_obj_t* hour_icon = make_scaled_weather_icon(card, item.condition, 40);

            HourRef ref;
            ref.hour_lbl = hr;
            ref.icon = hour_icon;
            if (item.has_temp) {
                lv_obj_t* t = lv_label_create(card);
                lv_obj_set_style_text_font(t, &font_inter_24, 0);
                lv_obj_set_style_text_color(t, theme::col_text(), 0);
                ref.temp_lbl = t;
            }
            if (item.has_precip_prob || item.has_precipitation) {
                lv_obj_t* p = lv_label_create(card);
                lv_obj_set_style_text_font(p, &font_inter_18, 0);
                lv_obj_set_style_text_color(p, theme::col_primary(), 0);
                ref.precip_lbl = p;
            }
            hours_.push_back(ref);
        }
    }

    // Daily forecast list.
    if (!w.daily_forecast.empty()) {
        theme::make_section_title(right, i18n::kWeatherDaily);
        lv_obj_t* list = lv_obj_create(right);
        lv_obj_set_width(list, LV_PCT(100));
        lv_obj_set_height(list, 0);
        lv_obj_set_flex_grow(list, 1);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 0, 0);
        lv_obj_set_style_pad_row(list, 6, 0);
        lv_obj_set_style_pad_right(list, 8, 0);
        lv_obj_set_style_pad_bottom(list, 4, 0);
        lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_scroll_dir(list, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        days_.reserve(w.daily_forecast.size());
        for (const auto& item : w.daily_forecast) {
            lv_obj_t* row = lv_obj_create(list);
            theme::style_card(row);
            lv_obj_set_style_radius(row, 12, 0);
            lv_obj_set_width(row, LV_PCT(100));
            lv_obj_set_height(row, 44);
            lv_obj_set_style_min_height(row, 44, 0);
            lv_obj_set_flex_grow(row, 1);
            lv_obj_set_style_pad_hor(row, 18, 0);
            lv_obj_set_style_pad_ver(row, 2, 0);
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

            lv_obj_t* day_lbl = lv_label_create(row);
            lv_label_set_text(day_lbl, app::WeatherManager::format_day_label(item.datetime).c_str());
            lv_obj_set_width(day_lbl, 150);
            lv_obj_set_style_text_font(day_lbl, &font_inter_24, 0);
            lv_obj_set_style_text_color(day_lbl, theme::col_text(), 0);

            lv_obj_t* mid = theme::make_row(row, 36, LV_FLEX_ALIGN_START);
            lv_obj_set_width(mid, 200);
            lv_obj_set_style_pad_column(mid, 10, 0);
            lv_obj_t* day_icon = make_scaled_weather_icon(mid, item.condition, 36);
            lv_obj_t* c_lbl = lv_label_create(mid);
            lv_obj_set_style_text_font(c_lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(c_lbl, theme::col_text_muted(), 0);

            lv_obj_t* extra_lbl = lv_label_create(row);
            lv_obj_set_width(extra_lbl, 190);
            lv_obj_set_style_text_font(extra_lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(extra_lbl, theme::col_primary(), 0);

            lv_obj_t* r_lbl = lv_label_create(row);
            lv_obj_set_width(r_lbl, 110);
            lv_obj_set_style_text_align(r_lbl, LV_TEXT_ALIGN_RIGHT, 0);
            lv_obj_set_style_text_font(r_lbl, &font_inter_24, 0);
            lv_obj_set_style_text_color(r_lbl, theme::col_text(), 0);

            days_.push_back(DayRef{day_lbl, day_icon, c_lbl, extra_lbl, r_lbl});
        }
    }
}

} // namespace ui
