#include "ui_weather.hpp"
#include "assets/ui_fonts.h"
#include "assets/ui_images.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <string>

namespace ui {
namespace {

const lv_image_dsc_t* weather_img(app::WeatherCondition cond) {
    switch (cond) {
        case app::WeatherCondition::Sunny:        return &img_weather_sunny;
        case app::WeatherCondition::PartlyCloudy: return &img_weather_partly_cloudy;
        case app::WeatherCondition::Rainy:        return &img_weather_rainy;
        case app::WeatherCondition::RainThunder:  return &img_weather_rain_thunder;
        case app::WeatherCondition::Snowy:        return &img_weather_snowy;
    }
    return &img_weather_sunny;
}

lv_obj_t* make_scaled_weather_icon(lv_obj_t* parent, app::WeatherCondition cond, int target_px) {
    lv_obj_t* img = lv_image_create(parent);
    lv_image_set_src(img, weather_img(cond));
    lv_obj_set_size(img, target_px, target_px);
    lv_image_set_inner_align(img, LV_IMAGE_ALIGN_STRETCH);
    return img;
}

const char* wind_dir_fr(float bearing) {
    static constexpr const char* kDirs[] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};
    int idx = static_cast<int>((bearing + 22.5f) / 45.0f) % 8;
    if (idx < 0) idx += 8;
    return kDirs[idx];
}

std::string format_hour_fr(const std::string& iso) {
    const auto t_pos = iso.find('T');
    if (t_pos != std::string::npos && iso.size() >= t_pos + 6) {
        return iso.substr(t_pos + 1, 2) + "h" + iso.substr(t_pos + 4, 2);
    }
    return iso.size() > 5 ? iso.substr(0, 5) : iso;
}

std::string format_day_fr(const std::string& iso) {
    static constexpr const char* kDays[] = {"Dim.", "Lun.", "Mar.", "Mer.", "Jeu.", "Ven.", "Sam."};
    static constexpr const char* kMonths[] = {
        "janv.", "févr.", "mars", "avr.", "mai", "juin",
        "juil.", "août", "sept.", "oct.", "nov.", "déc."
    };
    int y = 0, m = 0, d = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d) == 3 && m >= 1 && m <= 12) {
        std::tm tm_val{};
        tm_val.tm_year = y - 1900;
        tm_val.tm_mon  = m - 1;
        tm_val.tm_mday = d;
        tm_val.tm_hour = 12;
        if (std::mktime(&tm_val) != -1) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%s %d %s",
                          kDays[tm_val.tm_wday % 7], d, kMonths[(m - 1) % 12]);
            return buf;
        }
    }
    return iso.size() >= 10 ? iso.substr(0, 10) : iso;
}

void add_section_title(lv_obj_t* parent, const char* title) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_label_set_text(lbl, title);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_set_style_text_font(lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);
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

} // namespace

WeatherView::WeatherView(lv_obj_t* parent) {
    const lv_coord_t panel_h = theme::kBottomBarY - theme::kTopbarHeight;
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, theme::kScreenWidth, panel_h);
    lv_obj_set_pos(root_, 0, theme::kTopbarHeight);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_hor(root_, 32, 0);
    lv_obj_set_style_pad_ver(root_, 20, 0);
    lv_obj_set_style_pad_row(root_, 18, 0);
    lv_obj_set_flex_flow(root_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(root_, LV_SCROLLBAR_MODE_AUTO);
}

void WeatherView::rebuild(const app::AppState& state) {
    lv_obj_clean(root_);
    const auto& w = state.weather();
    if (!w.available) {
        lv_obj_t* empty = lv_label_create(root_);
        lv_label_set_text(empty, "Aucune donnée météo disponible.");
        lv_obj_set_style_text_font(empty, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
        return;
    }

    // 1. Hero card: Current weather + all available metrics
    lv_obj_t* hero = lv_obj_create(root_);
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

    lv_obj_t* cond_col = lv_obj_create(left);
    lv_obj_set_size(cond_col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(cond_col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cond_col, 0, 0);
    lv_obj_set_style_pad_all(cond_col, 0, 0);
    lv_obj_set_flex_flow(cond_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(cond_col, 4, 0);
    lv_obj_remove_flag(cond_col, LV_OBJ_FLAG_SCROLLABLE);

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

    lv_obj_t* right_col = lv_obj_create(top_row);
    lv_obj_set_size(right_col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(right_col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right_col, 0, 0);
    lv_obj_set_style_pad_all(right_col, 0, 0);
    lv_obj_set_flex_flow(right_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(right_col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_row(right_col, 4, 0);
    lv_obj_remove_flag(right_col, LV_OBJ_FLAG_SCROLLABLE);

    char t_buf[32];
    std::snprintf(t_buf, sizeof(t_buf), "%.1f°C", w.temp_current);
    lv_obj_t* temp_lbl = lv_label_create(right_col);
    lv_label_set_text(temp_lbl, t_buf);
    lv_obj_set_style_text_font(temp_lbl, &font_inter_48, 0);
    lv_obj_set_style_text_color(temp_lbl, theme::col_primary(), 0);

    char mm_buf[64];
    if (w.has_apparent_temp) {
        std::snprintf(mm_buf, sizeof(mm_buf), "Min %.0f° • Max %.0f° • Ressenti %.0f°",
                      w.temp_low, w.temp_high, w.apparent_temp);
    } else {
        std::snprintf(mm_buf, sizeof(mm_buf), "Min %.0f° • Max %.0f°", w.temp_low, w.temp_high);
    }
    lv_obj_t* mm_lbl = lv_label_create(right_col);
    lv_label_set_text(mm_lbl, mm_buf);
    lv_obj_set_style_text_font(mm_lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(mm_lbl, theme::col_text_muted(), 0);

    // Metrics grid (only populated with attributes actually provided by HA)
    if (w.has_humidity || w.has_wind_speed || w.has_pressure || w.has_uv_index ||
        w.has_visibility || w.has_dew_point || w.has_cloud_coverage) {
        lv_obj_t* metrics = lv_obj_create(hero);
        lv_obj_set_width(metrics, LV_PCT(100));
        lv_obj_set_height(metrics, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(metrics, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(metrics, 0, 0);
        lv_obj_set_style_pad_all(metrics, 0, 0);
        lv_obj_set_style_pad_column(metrics, 12, 0);
        lv_obj_set_style_pad_row(metrics, 12, 0);
        lv_obj_set_flex_flow(metrics, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_remove_flag(metrics, LV_OBJ_FLAG_SCROLLABLE);

        char val[48];
        if (w.has_humidity) {
            std::snprintf(val, sizeof(val), "%.0f %%", w.humidity);
            add_metric_pill(metrics, "Humidité", val);
        }
        if (w.has_wind_speed) {
            if (w.has_wind_bearing) {
                std::snprintf(val, sizeof(val), "%.0f %s (%s)",
                              w.wind_speed, w.wind_speed_unit.c_str(), wind_dir_fr(w.wind_bearing));
            } else {
                std::snprintf(val, sizeof(val), "%.0f %s", w.wind_speed, w.wind_speed_unit.c_str());
            }
            add_metric_pill(metrics, "Vent", val);
        }
        if (w.has_pressure) {
            std::snprintf(val, sizeof(val), "%.0f %s", w.pressure, w.pressure_unit.c_str());
            add_metric_pill(metrics, "Pression", val);
        }
        if (w.has_uv_index) {
            std::snprintf(val, sizeof(val), "%.1f", w.uv_index);
            add_metric_pill(metrics, "Indice UV", val);
        }
        if (w.has_visibility) {
            std::snprintf(val, sizeof(val), "%.1f %s", w.visibility, w.visibility_unit.c_str());
            add_metric_pill(metrics, "Visibilité", val);
        }
        if (w.has_dew_point) {
            std::snprintf(val, sizeof(val), "%.1f°C", w.dew_point);
            add_metric_pill(metrics, "Point de rosée", val);
        }
        if (w.has_cloud_coverage) {
            std::snprintf(val, sizeof(val), "%.0f %%", w.cloud_coverage);
            add_metric_pill(metrics, "Nébulosité", val);
        }
    }

    // 2. Hourly forecast strip
    if (!w.hourly_forecast.empty()) {
        add_section_title(root_, "Prévisions heure par heure");
        lv_obj_t* strip = lv_obj_create(root_);
        lv_obj_set_width(strip, LV_PCT(100));
        lv_obj_set_height(strip, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(strip, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(strip, 0, 0);
        lv_obj_set_style_pad_all(strip, 0, 0);
        lv_obj_set_style_pad_bottom(strip, 14, 0);
        lv_obj_set_style_pad_column(strip, 12, 0);
        lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
        lv_obj_set_scrollbar_mode(strip, LV_SCROLLBAR_MODE_AUTO);

        const size_t count = std::min<size_t>(w.hourly_forecast.size(), 24);
        for (size_t i = 0; i < count; ++i) {
            const auto& item = w.hourly_forecast[i];
            lv_obj_t* card = lv_obj_create(strip);
            theme::style_card(card);
            lv_obj_set_size(card, 132, LV_SIZE_CONTENT);
            lv_obj_set_style_pad_all(card, 14, 0);
            lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_row(card, 8, 0);

            lv_obj_t* hr = lv_label_create(card);
            lv_label_set_text(hr, format_hour_fr(item.datetime).c_str());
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
                    std::snprintf(buf, sizeof(buf), "%d%% pluie", item.precip_prob);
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

    // 3. Daily forecast list
    if (!w.daily_forecast.empty()) {
        add_section_title(root_, "Prévisions jour par jour");
        for (const auto& item : w.daily_forecast) {
            lv_obj_t* row = lv_obj_create(root_);
            theme::style_card(row);
            lv_obj_set_width(row, LV_PCT(100));
            lv_obj_set_height(row, 68);
            lv_obj_set_style_pad_hor(row, 20, 0);
            lv_obj_set_style_pad_ver(row, 10, 0);
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

            lv_obj_t* day_lbl = lv_label_create(row);
            lv_label_set_text(day_lbl, format_day_fr(item.datetime).c_str());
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
                std::snprintf(ex, sizeof(ex), "Pluie : %d%%", item.precip_prob);
            } else if (item.has_wind_speed) {
                std::snprintf(ex, sizeof(ex), "Vent %.0f %s", item.wind_speed, w.wind_speed_unit.c_str());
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
}

} // namespace ui
