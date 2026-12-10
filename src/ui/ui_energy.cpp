#include "ui_energy.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace ui {
namespace {

std::string format_day_title(int day_offset) {
    static constexpr const char* kDays[] = {"Dim.", "Lun.", "Mar.", "Mer.", "Jeu.", "Ven.", "Sam."};
    static constexpr const char* kMonths[] = {
        "janv.", "févr.", "mars", "avr.", "mai", "juin",
        "juil.", "août", "sept.", "oct.", "nov.", "déc."
    };
    std::time_t now = std::time(nullptr);
    std::tm tm_loc{};
#ifdef _WIN32
    localtime_s(&tm_loc, &now);
#else
    localtime_r(&now, &tm_loc);
#endif
    tm_loc.tm_hour = 12;
    tm_loc.tm_mday += day_offset;
    std::mktime(&tm_loc);

    char buf[64];
    if (day_offset == 0) {
        std::snprintf(buf, sizeof(buf), "Aujourd'hui • %s %d %s",
                      kDays[tm_loc.tm_wday % 7], tm_loc.tm_mday, kMonths[tm_loc.tm_mon % 12]);
    } else if (day_offset == -1) {
        std::snprintf(buf, sizeof(buf), "Hier • %s %d %s",
                      kDays[tm_loc.tm_wday % 7], tm_loc.tm_mday, kMonths[tm_loc.tm_mon % 12]);
    } else {
        std::snprintf(buf, sizeof(buf), "%s %d %s %d",
                      kDays[tm_loc.tm_wday % 7], tm_loc.tm_mday, kMonths[tm_loc.tm_mon % 12], tm_loc.tm_year + 1900);
    }
    return buf;
}

void add_meter_section(
    lv_obj_t* parent,
    const char* title,
    const char* icon,
    lv_color_t accent,
    const std::vector<app::EnergySensorEntity>& meters,
    bool loading
) {
    if (meters.empty()) return;

    lv_obj_t* hdr = lv_label_create(parent);
    lv_label_set_text(hdr, title);
    lv_obj_set_width(hdr, LV_PCT(100));
    lv_obj_set_style_text_font(hdr, &font_inter_24, 0);
    lv_obj_set_style_text_color(hdr, theme::col_text_muted(), 0);
    lv_obj_set_style_pad_top(hdr, 4, 0);

    lv_obj_t* wrap = lv_obj_create(parent);
    lv_obj_set_width(wrap, LV_PCT(100));
    lv_obj_set_height(wrap, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(wrap, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wrap, 0, 0);
    lv_obj_set_style_pad_all(wrap, 0, 0);
    lv_obj_set_style_pad_row(wrap, 16, 0);
    lv_obj_set_style_pad_column(wrap, 16, 0);
    lv_obj_set_flex_flow(wrap, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_remove_flag(wrap, LV_OBJ_FLAG_SCROLLABLE);

    for (const auto& m : meters) {
        lv_obj_t* card = lv_obj_create(wrap);
        theme::style_card(card);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(card, 12, 0);

        if (m.has_hourly) {
            lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
            lv_obj_set_style_pad_all(card, 20, 0);

            lv_obj_t* top = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
            lv_obj_t* left = theme::make_row(top, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
            lv_obj_set_flex_grow(left, 1);
            lv_obj_set_style_pad_column(left, 10, 0);

            lv_obj_t* ico = lv_label_create(left);
            lv_label_set_text(ico, icon);
            lv_obj_set_style_text_font(ico, &font_feather_22, 0);
            lv_obj_set_style_text_color(ico, accent, 0);

            lv_obj_t* name = lv_label_create(left);
            lv_label_set_text(name, m.name.c_str());
            lv_obj_set_flex_grow(name, 1);
            lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_font(name, &font_inter_24, 0);
            lv_obj_set_style_text_color(name, theme::col_text(), 0);

            lv_obj_t* right = theme::make_row(top, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
            lv_obj_set_width(right, LV_SIZE_CONTENT);
            lv_obj_set_style_pad_column(right, 16, 0);

            char vbuf[48];
            std::snprintf(vbuf, sizeof(vbuf), "%.2f %s", m.value, m.unit.c_str());
            lv_obj_t* val = lv_label_create(right);
            lv_label_set_text(val, vbuf);
            lv_obj_set_style_text_font(val, &font_inter_24, 0);
            lv_obj_set_style_text_color(val, accent, 0);

            if (m.has_cost) {
                char cbuf[32];
                std::snprintf(cbuf, sizeof(cbuf), "%.2f EUR", m.daily_cost);
                lv_obj_t* cost = lv_label_create(right);
                lv_label_set_text(cost, cbuf);
                lv_obj_set_style_text_font(cost, &font_inter_24, 0);
                lv_obj_set_style_text_color(cost, theme::col_green(), 0);
            }

            // Hourly bar chart (00h..23h)
            float max_val = 0.01f;
            for (float h : m.hourly) max_val = std::max(max_val, h);
            int32_t range_max = std::max<int32_t>(10, static_cast<int32_t>(std::ceil(max_val * 1000.0f * 1.15f)));

            lv_obj_t* chart = lv_chart_create(card);
            lv_obj_set_size(chart, LV_PCT(100), 140);
            lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
            lv_chart_set_point_count(chart, 24);
            lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, range_max);
            lv_chart_set_div_line_count(chart, 3, 0);
            lv_obj_set_style_bg_color(chart, theme::col_surface_alt(), 0);
            lv_obj_set_style_border_width(chart, 0, 0);
            lv_obj_set_style_radius(chart, 10, 0);
            lv_obj_set_style_pad_all(chart, 8, 0);
            lv_obj_set_style_line_color(chart, theme::col_border(), LV_PART_MAIN);
            lv_obj_set_style_pad_column(chart, 4, LV_PART_ITEMS);
            lv_obj_set_style_radius(chart, 3, LV_PART_ITEMS);

            lv_chart_series_t* ser = lv_chart_add_series(chart, accent, LV_CHART_AXIS_PRIMARY_Y);
            for (int h = 0; h < 24; ++h) {
                lv_chart_set_next_value(chart, ser, static_cast<int32_t>(m.hourly[static_cast<size_t>(h)] * 1000.0f));
            }
            lv_chart_refresh(chart);

            lv_obj_t* axis = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
            static constexpr const char* kHours[] = {"00h", "06h", "12h", "18h", "23h"};
            for (const char* hl : kHours) {
                lv_obj_t* l = lv_label_create(axis);
                lv_label_set_text(l, hl);
                lv_obj_set_style_text_font(l, &font_inter_18, 0);
                lv_obj_set_style_text_color(l, theme::col_text_muted(), 0);
            }
        } else {
            // Daily-only meter: compact card without chart
            lv_obj_set_size(card, 388, 148);
            lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

            lv_obj_t* row = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
            lv_obj_set_style_pad_column(row, 10, 0);

            lv_obj_t* ico = lv_label_create(row);
            lv_label_set_text(ico, icon);
            lv_obj_set_style_text_font(ico, &font_feather_22, 0);
            lv_obj_set_style_text_color(ico, accent, 0);

            lv_obj_t* name = lv_label_create(row);
            lv_label_set_text(name, m.name.c_str());
            lv_obj_set_flex_grow(name, 1);
            lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_font(name, &font_inter_18, 0);
            lv_obj_set_style_text_color(name, theme::col_text_muted(), 0);

            lv_obj_t* val_row = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
            lv_obj_t* val = lv_label_create(val_row);
            if (loading) {
                lv_label_set_text(val, "Chargement...");
                lv_obj_set_style_text_font(val, &font_inter_24, 0);
                lv_obj_set_style_text_color(val, theme::col_amber(), 0);
            } else if (m.available) {
                char buf[48];
                std::snprintf(buf, sizeof(buf), "%.2f %s", m.value, m.unit.c_str());
                lv_label_set_text(val, buf);
                lv_obj_set_style_text_font(val, &font_inter_32, 0);
                lv_obj_set_style_text_color(val, accent, 0);
            } else {
                lv_label_set_text(val, "Aucune donnée");
                lv_obj_set_style_text_font(val, &font_inter_24, 0);
                lv_obj_set_style_text_color(val, theme::col_text_muted(), 0);
            }

            if (m.has_cost && !loading) {
                char cbuf[32];
                std::snprintf(cbuf, sizeof(cbuf), "%.2f EUR", m.daily_cost);
                lv_obj_t* cost = lv_label_create(val_row);
                lv_label_set_text(cost, cbuf);
                lv_obj_set_style_text_font(cost, &font_inter_24, 0);
                lv_obj_set_style_text_color(cost, theme::col_green(), 0);
            }
        }
    }
}

} // namespace

EnergyView::EnergyView(lv_obj_t* parent) {
    const lv_coord_t panel_h = theme::kBottomBarY - theme::kTopbarHeight;
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, theme::kScreenWidth, panel_h);
    lv_obj_set_pos(root_, 0, theme::kTopbarHeight);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_hor(root_, 32, 0);
    lv_obj_set_style_pad_ver(root_, 18, 0);
    lv_obj_set_style_pad_row(root_, 16, 0);
    lv_obj_set_flex_flow(root_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(root_, LV_SCROLLBAR_MODE_AUTO);
}

void EnergyView::rebuild(app::AppState& state) {
    lv_obj_clean(root_);
    const auto& en = state.energy();
    if (!en.available) {
        lv_obj_t* empty = lv_label_create(root_);
        lv_label_set_text(empty, "Aucun compteur d'énergie configuré.");
        lv_obj_set_style_text_font(empty, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
        return;
    }

    // Day navigation header bar
    lv_obj_t* nav = lv_obj_create(root_);
    theme::style_card(nav);
    lv_obj_set_size(nav, LV_PCT(100), 64);
    lv_obj_set_style_pad_hor(nav, 18, 0);
    lv_obj_set_style_pad_ver(nav, 10, 0);
    lv_obj_set_flex_flow(nav, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* prev_btn = theme::make_button(nav, "< Jour précédent", 170, 42, theme::col_btn(), &font_inter_18);
    lv_obj_add_event_cb(prev_btn, [](lv_event_t* e) {
        static_cast<app::AppState*>(lv_event_get_user_data(e))->shift_energy_day(-1);
    }, LV_EVENT_CLICKED, &state);

    lv_obj_t* day_lbl = lv_label_create(nav);
    lv_label_set_text(day_lbl, format_day_title(en.day_offset).c_str());
    lv_obj_set_style_text_font(day_lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(day_lbl, theme::col_text(), 0);

    lv_obj_t* next_btn = theme::make_button(nav, "Jour suivant >", 170, 42, theme::col_btn(), &font_inter_18);
    if (en.day_offset >= 0) {
        lv_obj_add_state(next_btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(next_btn, LV_OPA_40, 0);
    }
    lv_obj_add_event_cb(next_btn, [](lv_event_t* e) {
        static_cast<app::AppState*>(lv_event_get_user_data(e))->shift_energy_day(+1);
    }, LV_EVENT_CLICKED, &state);

    add_meter_section(root_, "Électricité", icons::kBolt, theme::col_amber(), en.electricity, en.loading);
    add_meter_section(root_, "Eau", icons::kGlobe, theme::col_primary(), en.water, en.loading);
}

} // namespace ui
