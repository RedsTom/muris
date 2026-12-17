#include "ui_energy.hpp"

#include "../app/energy_manager.hpp"
#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ui {
namespace {

// LVGL lv_chart stores integer points; multiply kWh/m3 by 1000 (milli-units) for sub-unit precision.
constexpr float kChartMilliScale = 1000.0f;
constexpr float kChartHeadroom = 1.15f;
// Horizontal layout: each card takes half of the content width and the full available height.
constexpr lv_coord_t kMeterCardW = 600;
constexpr lv_coord_t kPagePadVer = 18;
constexpr lv_coord_t kNavCardH = 64;
constexpr lv_coord_t kRootGap = 16;
constexpr lv_coord_t kCardsH = theme::kPanelHeight - 2 * kPagePadVer - kNavCardH - kRootGap;

int32_t chart_range_max(const app::EnergySensorEntity& m) {
    float max_val = 0.01f;
    for (float h : m.hourly) max_val = std::max(max_val, h);
    return std::max<int32_t>(
        10, static_cast<int32_t>(std::ceil(max_val * kChartMilliScale * kChartHeadroom))
    );
}

std::string energy_signature(const app::EnergyState& en) {
    std::string s = en.available ? "1|" : "0|";
    s += std::to_string(en.day_offset) + "|" + (en.loading ? "1|" : "0|");
    auto add = [&](const std::vector<app::EnergySensorEntity>& list) {
        for (const auto& m : list) {
            s += m.entity_id + "," + m.name + "," + (m.has_hourly ? "h" : "c") +
                 (m.has_cost ? "c" : "-") + ";";
        }
        s += "|";
    };
    add(en.electricity);
    add(en.water);
    return s;
}

void fill_hourly_series(EnergyMeterRef& ref, const app::EnergySensorEntity& m, bool loading) {
    if (!ref.chart || !ref.series) return;
    if (ref.cache_valid &&
        ref.last_loading == loading &&
        ref.last_available == m.available &&
        ref.last_hourly == m.hourly) {
        return;
    }
    ref.last_hourly = m.hourly;
    lv_chart_set_range(ref.chart, LV_CHART_AXIS_PRIMARY_Y, 0, chart_range_max(m));
    for (int h = 0; h < 24; ++h) {
        const int32_t v = loading || !m.available
            ? 0
            : static_cast<int32_t>(m.hourly[static_cast<std::size_t>(h)] * kChartMilliScale);
        lv_chart_set_value_by_id(ref.chart, ref.series, static_cast<uint32_t>(h), v);
    }
    lv_chart_refresh(ref.chart);
}

void set_label_text_if_changed(lv_obj_t* lbl, const char* text) {
    if (!lbl) return;
    const char* cur = lv_label_get_text(lbl);
    if (!cur || std::strcmp(cur, text) != 0) lv_label_set_text(lbl, text);
}

lv_obj_t* make_card_header(lv_obj_t* parent, const char* icon, lv_color_t accent, const char* name,
                           lv_color_t name_color) {
    lv_obj_t* left = theme::make_row(parent, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(left, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(left, 1);
    lv_obj_set_style_pad_column(left, 10, 0);

    lv_obj_t* ico = lv_label_create(left);
    lv_label_set_text(ico, icon);
    lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico, accent, 0);

    lv_obj_t* lbl = lv_label_create(left);
    lv_label_set_text(lbl, name);
    lv_obj_set_flex_grow(lbl, 1);
    lv_obj_set_height(lbl, 30);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl, name_color, 0);
    return left;
}

void build_hourly_meter_card(
    lv_obj_t* parent,
    const char* icon,
    lv_color_t accent,
    const app::EnergySensorEntity& m,
    bool loading,
    std::vector<EnergyMeterRef>& refs
) {
    lv_obj_t* card = lv_obj_create(parent);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 12, 0);
    lv_obj_set_size(card, kMeterCardW, kCardsH);
    lv_obj_set_style_pad_all(card, 18, 0);

    lv_obj_t* top = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(top, 12, 0);
    make_card_header(top, icon, accent, m.name.c_str(), theme::col_text());

    lv_obj_t* right = theme::make_row(top, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(right, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(right, 14, 0);

    char vbuf[48];
    lv_obj_t* val = lv_label_create(right);
    if (loading) {
        lv_label_set_text(val, i18n::kLoadingShort);
        lv_obj_set_style_text_font(val, &font_inter_24, 0);
        lv_obj_set_style_text_color(val, theme::col_amber(), 0);
    } else {
        std::snprintf(vbuf, sizeof(vbuf), "%.2f %s", m.value, m.unit.c_str());
        lv_label_set_text(val, vbuf);
        lv_obj_set_style_text_font(val, &font_inter_32, 0);
        lv_obj_set_style_text_color(val, accent, 0);
    }

    lv_obj_t* cost = nullptr;
    if (m.has_cost && !loading) {
        char cbuf[32];
        std::snprintf(cbuf, sizeof(cbuf), i18n::kCurrencyFmt, m.daily_cost);
        cost = lv_label_create(right);
        lv_label_set_text(cost, cbuf);
        lv_obj_set_style_text_font(cost, &font_inter_24, 0);
        lv_obj_set_style_text_color(cost, theme::col_green(), 0);
    }

    const int32_t range_max = chart_range_max(m);

    lv_obj_t* chart = lv_chart_create(card);
    lv_obj_set_width(chart, LV_PCT(100));
    lv_obj_set_height(chart, 0);
    lv_obj_set_flex_grow(chart, 1);
    lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
    lv_chart_set_point_count(chart, 24);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, range_max);
    lv_chart_set_div_line_count(chart, 3, 0);
    lv_obj_set_style_bg_color(chart, theme::col_surface_alt(), 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_set_style_radius(chart, 12, 0);
    lv_obj_set_style_pad_all(chart, 10, 0);
    lv_obj_set_style_line_color(chart, theme::col_border(), LV_PART_MAIN);
    lv_obj_set_style_pad_column(chart, 3, LV_PART_ITEMS);
    lv_obj_set_style_radius(chart, 4, LV_PART_ITEMS);

    lv_chart_series_t* ser = lv_chart_add_series(chart, accent, LV_CHART_AXIS_PRIMARY_Y);

    lv_obj_t* axis = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    for (const char* hl : i18n::kEnergyAxisHours) {
        lv_obj_t* l = lv_label_create(axis);
        lv_label_set_text(l, hl);
        lv_obj_set_style_text_font(l, &font_inter_18, 0);
        lv_obj_set_style_text_color(l, theme::col_text_muted(), 0);
    }

    EnergyMeterRef ref;
    ref.entity_id = m.entity_id;
    ref.value_lbl = val;
    ref.cost_lbl = cost;
    ref.chart = chart;
    ref.series = ser;
    ref.accent = accent;
    ref.hourly = true;
    fill_hourly_series(ref, m, loading);
    ref.cache_valid = true;
    ref.last_loading = loading;
    ref.last_available = m.available;
    ref.last_value = m.value;
    ref.last_daily_cost = m.daily_cost;
    refs.push_back(ref);
}

void build_compact_meter_card(
    lv_obj_t* parent,
    const char* icon,
    lv_color_t accent,
    const app::EnergySensorEntity& m,
    bool loading,
    std::vector<EnergyMeterRef>& refs
) {
    lv_obj_t* card = lv_obj_create(parent);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 10, 0);
    lv_obj_set_size(card, kMeterCardW, kCardsH);
    lv_obj_set_style_pad_all(card, 18, 0);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* header = theme::make_row(card, 30, LV_FLEX_ALIGN_START);
    make_card_header(header, icon, accent, m.name.c_str(), theme::col_text());

    lv_obj_t* val_col = theme::make_col(card, 8, LV_FLEX_ALIGN_START);
    lv_obj_t* val = lv_label_create(val_col);
    if (loading) {
        lv_label_set_text(val, i18n::kLoadingShort);
        lv_obj_set_style_text_font(val, &font_inter_24, 0);
        lv_obj_set_style_text_color(val, theme::col_amber(), 0);
    } else if (m.available) {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%.2f %s", m.value, m.unit.c_str());
        lv_label_set_text(val, buf);
        lv_obj_set_style_text_font(val, &font_inter_48, 0);
        lv_obj_set_style_text_color(val, accent, 0);
    } else {
        lv_label_set_text(val, i18n::kNoData);
        lv_obj_set_style_text_font(val, &font_inter_24, 0);
        lv_obj_set_style_text_color(val, theme::col_text_muted(), 0);
    }

    lv_obj_t* cost = nullptr;
    if (m.has_cost && !loading) {
        char cbuf[32];
        std::snprintf(cbuf, sizeof(cbuf), i18n::kCurrencyFmt, m.daily_cost);
        cost = lv_label_create(val_col);
        lv_label_set_text(cost, cbuf);
        lv_obj_set_style_text_font(cost, &font_inter_24, 0);
        lv_obj_set_style_text_color(cost, theme::col_green(), 0);
    }

    EnergyMeterRef ref;
    ref.entity_id = m.entity_id;
    ref.value_lbl = val;
    ref.cost_lbl = cost;
    ref.accent = accent;
    ref.hourly = false;
    ref.cache_valid = true;
    ref.last_loading = loading;
    ref.last_available = m.available;
    ref.last_value = m.value;
    ref.last_daily_cost = m.daily_cost;
    refs.push_back(ref);
}

} // namespace

EnergyView::EnergyView(lv_obj_t* parent) {
    root_ = theme::make_page_root(parent, 32, kPagePadVer, kRootGap);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(root_, LV_SCROLLBAR_MODE_OFF);
}

void EnergyView::sync_values(const app::EnergyState& en) {
    auto apply = [&](EnergyMeterRef& ref, const app::EnergySensorEntity& m) {
        if (!ref.value_lbl) return;
        if (ref.cache_valid &&
            ref.last_loading == en.loading &&
            ref.last_available == m.available &&
            ref.last_value == m.value &&
            ref.last_daily_cost == m.daily_cost &&
            (!ref.hourly || ref.last_hourly == m.hourly)) {
            return;
        }
        if (ref.hourly) {
            char vbuf[48];
            std::snprintf(vbuf, sizeof(vbuf), "%.2f %s", m.value, m.unit.c_str());
            set_label_text_if_changed(ref.value_lbl, en.loading ? i18n::kLoadingShort : vbuf);
            if (ref.cost_lbl) {
                char cbuf[32];
                std::snprintf(cbuf, sizeof(cbuf), i18n::kCurrencyFmt, m.daily_cost);
                set_label_text_if_changed(ref.cost_lbl, cbuf);
            }
            fill_hourly_series(ref, m, en.loading);
        } else if (en.loading) {
            set_label_text_if_changed(ref.value_lbl, i18n::kLoadingShort);
        } else if (m.available) {
            char buf[48];
            std::snprintf(buf, sizeof(buf), "%.2f %s", m.value, m.unit.c_str());
            set_label_text_if_changed(ref.value_lbl, buf);
        } else {
            set_label_text_if_changed(ref.value_lbl, i18n::kNoData);
        }
        ref.cache_valid = true;
        ref.last_loading = en.loading;
        ref.last_available = m.available;
        ref.last_value = m.value;
        ref.last_daily_cost = m.daily_cost;
    };

    for (auto& ref : meters_) {
        const app::EnergySensorEntity* found = nullptr;
        for (const auto& m : en.electricity) {
            if (m.entity_id == ref.entity_id) { found = &m; break; }
        }
        if (!found) {
            for (const auto& m : en.water) {
                if (m.entity_id == ref.entity_id) { found = &m; break; }
            }
        }
        if (found) apply(ref, *found);
    }
}

void EnergyView::rebuild(app::AppState& state) {
    const auto& en = state.energy();
    const std::string sig = energy_signature(en);
    if (sig == rendered_sig_) {
        sync_values(en);
        return;
    }
    rendered_sig_ = sig;
    rebuild_contents(state);
    sync_values(state.energy());
}

void EnergyView::rebuild_contents(app::AppState& state) {
    lv_obj_clean(root_);
    meters_.clear();
    const auto& en = state.energy();
    if (!en.available) {
        lv_obj_t* empty = lv_label_create(root_);
        lv_label_set_text(empty, i18n::kEnergyEmpty);
        lv_obj_set_style_text_font(empty, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
        return;
    }

    // Day navigation card.
    lv_obj_t* nav = lv_obj_create(root_);
    theme::style_card(nav);
    lv_obj_set_size(nav, LV_PCT(100), kNavCardH);
    lv_obj_set_style_pad_hor(nav, 20, 0);
    lv_obj_set_style_pad_ver(nav, 10, 0);
    lv_obj_set_flex_flow(nav, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* prev_btn = theme::make_button(nav, i18n::kPrevDay, 180, 44, theme::col_btn(), &font_inter_18);
    lv_obj_set_style_radius(prev_btn, 10, 0);
    lv_obj_add_event_cb(prev_btn, [](lv_event_t* e) {
        static_cast<app::AppState*>(lv_event_get_user_data(e))->shift_energy_day(-1);
    }, LV_EVENT_CLICKED, &state);

    lv_obj_t* day_lbl = lv_label_create(nav);
    lv_label_set_text(day_lbl, app::EnergyManager::format_day_title(en.day_offset).c_str());
    lv_obj_set_style_text_font(day_lbl, &font_inter_32, 0);
    lv_obj_set_style_text_color(day_lbl, theme::col_text(), 0);

    lv_obj_t* next_btn = theme::make_button(nav, i18n::kNextDay, 180, 44, theme::col_btn(), &font_inter_18);
    lv_obj_set_style_radius(next_btn, 10, 0);
    if (en.day_offset >= 0) {
        lv_obj_add_state(next_btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(next_btn, LV_OPA_40, 0);
    }
    lv_obj_add_event_cb(next_btn, [](lv_event_t* e) {
        static_cast<app::AppState*>(lv_event_get_user_data(e))->shift_energy_day(+1);
    }, LV_EVENT_CLICKED, &state);

    // Horizontal card row: half width and full height per card.
    lv_obj_t* cards = lv_obj_create(root_);
    lv_obj_set_size(cards, LV_PCT(100), kCardsH);
    lv_obj_set_style_bg_opa(cards, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cards, 0, 0);
    lv_obj_set_style_pad_all(cards, 0, 0);
    lv_obj_set_style_pad_column(cards, kRootGap, 0);
    lv_obj_set_flex_flow(cards, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(cards, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scroll_dir(cards, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(cards, LV_SCROLLBAR_MODE_AUTO);

    auto add_meters = [&](const std::vector<app::EnergySensorEntity>& list, const char* icon, lv_color_t accent) {
        for (const auto& m : list) {
            if (m.has_hourly) build_hourly_meter_card(cards, icon, accent, m, en.loading, meters_);
            else              build_compact_meter_card(cards, icon, accent, m, en.loading, meters_);
        }
    };
    add_meters(en.electricity, icons::kBolt, theme::col_amber());
    add_meters(en.water, icons::kDroplet, theme::col_primary());
}

} // namespace ui
