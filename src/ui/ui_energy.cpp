#include "ui_energy.hpp"

#include "../app/energy_manager.hpp"
#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ui {
namespace {

// LVGL lv_chart stores integer points; multiply kWh/m3 by 1000 (milli-units) for sub-unit precision.
constexpr float kChartMilliScale = 1000.0f;
constexpr float kChartHeadroom = 1.15f;

void build_hourly_meter_card(
    lv_obj_t* parent,
    const char* icon,
    lv_color_t accent,
    const app::EnergySensorEntity& m
) {
    lv_obj_t* card = lv_obj_create(parent);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 12, 0);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(card, 16, 0);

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
    lv_obj_set_style_text_font(name, &font_inter_18, 0);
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
        std::snprintf(cbuf, sizeof(cbuf), i18n::kCurrencyFmt, m.daily_cost);
        lv_obj_t* cost = lv_label_create(right);
        lv_label_set_text(cost, cbuf);
        lv_obj_set_style_text_font(cost, &font_inter_24, 0);
        lv_obj_set_style_text_color(cost, theme::col_green(), 0);
    }

    float max_val = 0.01f;
    for (float h : m.hourly) max_val = std::max(max_val, h);
    const int32_t range_max = std::max<int32_t>(
        10, static_cast<int32_t>(std::ceil(max_val * kChartMilliScale * kChartHeadroom))
    );

    lv_obj_t* chart = lv_chart_create(card);
    lv_obj_set_size(chart, LV_PCT(100), 110);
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
        lv_chart_set_next_value(chart, ser, static_cast<int32_t>(m.hourly[static_cast<std::size_t>(h)] * kChartMilliScale));
    }
    lv_chart_refresh(chart);

    lv_obj_t* axis = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    for (const char* hl : i18n::kEnergyAxisHours) {
        lv_obj_t* l = lv_label_create(axis);
        lv_label_set_text(l, hl);
        lv_obj_set_style_text_font(l, &font_inter_18, 0);
        lv_obj_set_style_text_color(l, theme::col_text_muted(), 0);
    }
}

void build_compact_meter_card(
    lv_obj_t* parent,
    const char* icon,
    lv_color_t accent,
    const app::EnergySensorEntity& m,
    bool loading
) {
    lv_obj_t* card = lv_obj_create(parent);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 12, 0);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_height(card, 148);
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
        lv_label_set_text(val, i18n::kLoadingShort);
        lv_obj_set_style_text_font(val, &font_inter_24, 0);
        lv_obj_set_style_text_color(val, theme::col_amber(), 0);
    } else if (m.available) {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%.2f %s", m.value, m.unit.c_str());
        lv_label_set_text(val, buf);
        lv_obj_set_style_text_font(val, &font_inter_32, 0);
        lv_obj_set_style_text_color(val, accent, 0);
    } else {
        lv_label_set_text(val, i18n::kNoData);
        lv_obj_set_style_text_font(val, &font_inter_24, 0);
        lv_obj_set_style_text_color(val, theme::col_text_muted(), 0);
    }

    if (m.has_cost && !loading) {
        char cbuf[32];
        std::snprintf(cbuf, sizeof(cbuf), i18n::kCurrencyFmt, m.daily_cost);
        lv_obj_t* cost = lv_label_create(val_row);
        lv_label_set_text(cost, cbuf);
        lv_obj_set_style_text_font(cost, &font_inter_24, 0);
        lv_obj_set_style_text_color(cost, theme::col_green(), 0);
    }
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
    lv_obj_t* hdr = theme::make_section_title(parent, title);
    lv_obj_set_style_pad_top(hdr, 4, 0);

    lv_obj_t* wrap = theme::make_wrap_row(parent, 16);
    for (const auto& m : meters) {
        if (m.has_hourly) build_hourly_meter_card(wrap, icon, accent, m);
        else              build_compact_meter_card(wrap, icon, accent, m, loading);
    }
}

} // namespace

EnergyView::EnergyView(lv_obj_t* parent) {
    root_ = theme::make_page_root(parent, 32, 18, 16);
}

void EnergyView::rebuild(app::AppState& state) {
    lv_obj_clean(root_);
    const auto& en = state.energy();
    if (!en.available) {
        lv_obj_t* empty = lv_label_create(root_);
        lv_label_set_text(empty, i18n::kEnergyEmpty);
        lv_obj_set_style_text_font(empty, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
        return;
    }

    lv_obj_t* nav = lv_obj_create(root_);
    theme::style_card(nav);
    lv_obj_set_size(nav, LV_PCT(100), 56);
    lv_obj_set_style_pad_hor(nav, 18, 0);
    lv_obj_set_style_pad_ver(nav, 10, 0);
    lv_obj_set_flex_flow(nav, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* prev_btn = theme::make_button(nav, i18n::kPrevDay, 170, 42, theme::col_btn(), &font_inter_18);
    lv_obj_add_event_cb(prev_btn, [](lv_event_t* e) {
        static_cast<app::AppState*>(lv_event_get_user_data(e))->shift_energy_day(-1);
    }, LV_EVENT_CLICKED, &state);

    lv_obj_t* day_lbl = lv_label_create(nav);
    lv_label_set_text(day_lbl, app::EnergyManager::format_day_title(en.day_offset).c_str());
    lv_obj_set_style_text_font(day_lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(day_lbl, theme::col_text(), 0);

    lv_obj_t* next_btn = theme::make_button(nav, i18n::kNextDay, 170, 42, theme::col_btn(), &font_inter_18);
    if (en.day_offset >= 0) {
        lv_obj_add_state(next_btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(next_btn, LV_OPA_40, 0);
    }
    lv_obj_add_event_cb(next_btn, [](lv_event_t* e) {
        static_cast<app::AppState*>(lv_event_get_user_data(e))->shift_energy_day(+1);
    }, LV_EVENT_CLICKED, &state);

    add_meter_section(root_, i18n::kElectricity, icons::kBolt, theme::col_amber(), en.electricity, en.loading);
    add_meter_section(root_, i18n::kWater, icons::kDroplet, theme::col_primary(), en.water, en.loading);
}

} // namespace ui
