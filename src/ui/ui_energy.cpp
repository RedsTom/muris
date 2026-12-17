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
constexpr lv_coord_t kNavCardH = 68;
constexpr lv_coord_t kRootGap = 16;
constexpr lv_coord_t kCardsH = theme::kPanelHeight - 2 * kPagePadVer - kNavCardH - kRootGap;

int32_t chart_range_max(const app::EnergySensorEntity& m) {
    float max_val = 0.01f;
    const int n = std::clamp(m.bucket_count, 0, static_cast<int>(m.buckets.size()));
    for (int i = 0; i < n; ++i) {
        max_val = std::max(max_val, m.buckets[static_cast<std::size_t>(i)]);
    }
    return std::max<int32_t>(
        10, static_cast<int32_t>(std::ceil(max_val * kChartMilliScale * kChartHeadroom))
    );
}

std::string energy_signature(const app::EnergyState& en) {
    std::string s = en.available ? "1|" : "0|";
    s += std::to_string(static_cast<int>(en.period)) + "|" +
         std::to_string(en.day_offset) + "|" + (en.loading ? "1|" : "0|");
    auto add = [&](const std::vector<app::EnergySensorEntity>& list) {
        for (const auto& m : list) {
            s += m.entity_id + "," + m.name + "," +
                 (m.has_buckets ? ("b" + std::to_string(m.bucket_count)) : "c") +
                 (m.has_cost ? "c" : "-") + ";";
        }
        s += "|";
    };
    add(en.electricity);
    add(en.water);
    return s;
}

bool buckets_equal(const app::EnergySensorEntity& m, const EnergyMeterRef& ref) {
    if (m.bucket_count != ref.last_bucket_count) return false;
    const int n = std::clamp(m.bucket_count, 0, static_cast<int>(m.buckets.size()));
    for (int i = 0; i < n; ++i) {
        if (m.buckets[static_cast<std::size_t>(i)] != ref.last_buckets[static_cast<std::size_t>(i)]) {
            return false;
        }
    }
    return true;
}

void fill_bucket_series(EnergyMeterRef& ref, const app::EnergySensorEntity& m, bool loading) {
    if (!ref.chart || !ref.series) return;
    if (ref.cache_valid &&
        ref.last_loading == loading &&
        ref.last_available == m.available &&
        buckets_equal(m, ref)) {
        return;
    }
    const int n = std::clamp(m.bucket_count, 1, static_cast<int>(m.buckets.size()));
    ref.last_bucket_count = m.bucket_count;
    ref.last_buckets = m.buckets;
    lv_chart_set_range(ref.chart, LV_CHART_AXIS_PRIMARY_Y, 0, chart_range_max(m));
    for (int i = 0; i < n; ++i) {
        const int32_t v = loading || !m.available
            ? 0
            : static_cast<int32_t>(m.buckets[static_cast<std::size_t>(i)] * kChartMilliScale);
        lv_chart_set_value_by_id(ref.chart, ref.series, static_cast<uint32_t>(i), v);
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

void build_bucket_meter_card(
    lv_obj_t* parent,
    const char* icon,
    lv_color_t accent,
    const app::EnergySensorEntity& m,
    app::EnergyPeriod period,
    bool full_width,
    bool loading,
    std::vector<EnergyMeterRef>& refs
) {
    lv_obj_t* card = lv_obj_create(parent);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 12, 0);
    if (full_width) {
        lv_obj_set_width(card, LV_PCT(100));
        lv_obj_set_height(card, kCardsH);
    } else {
        lv_obj_set_size(card, kMeterCardW, kCardsH);
    }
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

    const int point_count = std::clamp(m.bucket_count, 1, 31);
    const int32_t range_max = chart_range_max(m);

    lv_obj_t* chart = lv_chart_create(card);
    lv_obj_set_width(chart, LV_PCT(100));
    lv_obj_set_height(chart, 0);
    lv_obj_set_flex_grow(chart, 1);
    lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
    lv_chart_set_point_count(chart, static_cast<uint32_t>(point_count));
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, range_max);
    lv_chart_set_div_line_count(chart, 3, 0);
    lv_obj_set_style_bg_color(chart, theme::col_surface_alt(), 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_set_style_radius(chart, 12, 0);
    lv_obj_set_style_pad_all(chart, 10, 0);
    lv_obj_set_style_line_color(chart, theme::col_border(), LV_PART_MAIN);
    const int32_t bar_gap = (period == app::EnergyPeriod::Week) ? 14
                          : (period == app::EnergyPeriod::Month) ? 2 : 3;
    lv_obj_set_style_pad_column(chart, bar_gap, LV_PART_ITEMS);
    lv_obj_set_style_radius(chart, 4, LV_PART_ITEMS);

    lv_chart_series_t* ser = lv_chart_add_series(chart, accent, LV_CHART_AXIS_PRIMARY_Y);

    lv_obj_t* axis = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    auto add_axis_lbl = [&](const char* txt) {
        lv_obj_t* l = lv_label_create(axis);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, &font_inter_18, 0);
        lv_obj_set_style_text_color(l, theme::col_text_muted(), 0);
    };
    if (period == app::EnergyPeriod::Day) {
        for (const char* hl : i18n::kEnergyAxisHours) add_axis_lbl(hl);
    } else if (period == app::EnergyPeriod::Week) {
        static constexpr int kMonFirst[7] = {1, 2, 3, 4, 5, 6, 0};
        for (int idx : kMonFirst) add_axis_lbl(i18n::kDaysShort[idx]);
    } else {
        char last_day[8];
        std::snprintf(last_day, sizeof(last_day), "%d", point_count);
        add_axis_lbl("1");
        add_axis_lbl("8");
        add_axis_lbl("15");
        add_axis_lbl("22");
        add_axis_lbl(last_day);
    }

    EnergyMeterRef ref;
    ref.entity_id = m.entity_id;
    ref.value_lbl = val;
    ref.cost_lbl = cost;
    ref.chart = chart;
    ref.series = ser;
    ref.accent = accent;
    ref.has_buckets = true;
    ref.bucket_count = point_count;
    fill_bucket_series(ref, m, loading);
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
    bool full_width,
    bool loading,
    std::vector<EnergyMeterRef>& refs
) {
    lv_obj_t* card = lv_obj_create(parent);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 10, 0);
    if (full_width) {
        lv_obj_set_width(card, LV_PCT(100));
        lv_obj_set_height(card, kCardsH);
    } else {
        lv_obj_set_size(card, kMeterCardW, kCardsH);
    }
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
    ref.has_buckets = false;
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
            (!ref.has_buckets || buckets_equal(m, ref))) {
            return;
        }
        if (ref.has_buckets) {
            char vbuf[48];
            std::snprintf(vbuf, sizeof(vbuf), "%.2f %s", m.value, m.unit.c_str());
            set_label_text_if_changed(ref.value_lbl, en.loading ? i18n::kLoadingShort : vbuf);
            if (ref.cost_lbl) {
                char cbuf[32];
                std::snprintf(cbuf, sizeof(cbuf), i18n::kCurrencyFmt, m.daily_cost);
                set_label_text_if_changed(ref.cost_lbl, cbuf);
            }
            fill_bucket_series(ref, m, en.loading);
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

    // Date & period navigation bar: title on the left, period selector + Today + < / > on the right.
    lv_obj_t* nav = lv_obj_create(root_);
    theme::style_card(nav);
    lv_obj_set_size(nav, LV_PCT(100), kNavCardH);
    lv_obj_set_style_pad_hor(nav, 18, 0);
    lv_obj_set_style_pad_ver(nav, 10, 0);
    lv_obj_set_style_pad_column(nav, 14, 0);
    lv_obj_set_flex_flow(nav, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* day_lbl = lv_label_create(nav);
    lv_label_set_text(day_lbl, app::EnergyManager::format_period_title(en.period, en.day_offset).c_str());
    lv_obj_set_flex_grow(day_lbl, 1);
    lv_label_set_long_mode(day_lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(day_lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(day_lbl, theme::col_text(), 0);

    lv_obj_t* controls = theme::make_row(nav, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(controls, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(controls, 12, 0);

    // Segmented period selector (Jour / Semaine / Mois)
    lv_obj_t* seg = lv_obj_create(controls);
    lv_obj_set_size(seg, LV_SIZE_CONTENT, 48);
    lv_obj_remove_flag(seg, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(seg, theme::col_surface_alt(), 0);
    lv_obj_set_style_bg_opa(seg, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(seg, 0, 0);
    lv_obj_set_style_radius(seg, 12, 0);
    lv_obj_set_style_pad_all(seg, 4, 0);
    lv_obj_set_style_pad_column(seg, 4, 0);
    lv_obj_set_flex_flow(seg, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(seg, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    struct PeriodBtn {
        app::EnergyPeriod period;
        const char* label;
        lv_coord_t w;
    };
    const PeriodBtn period_btns[] = {
        {app::EnergyPeriod::Day,   i18n::kEnergyPeriodDay,   76},
        {app::EnergyPeriod::Week,  i18n::kEnergyPeriodWeek,  108},
        {app::EnergyPeriod::Month, i18n::kEnergyPeriodMonth, 76},
    };
    for (const auto& pb : period_btns) {
        const bool active = (en.period == pb.period);
        lv_obj_t* btn = lv_button_create(seg);
        lv_obj_set_size(btn, pb.w, 40);
        theme::style_button_base(btn, active ? theme::col_primary() : theme::col_surface_alt(), 9);
        lv_obj_set_style_border_width(btn, 0, 0);
        if (!active) {
            lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
        }
        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, pb.label);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, active ? lv_color_hex(0xFFFFFF) : theme::col_text_muted(), 0);
        lv_obj_center(lbl);
        const app::EnergyPeriod target_p = pb.period;
        theme::on_click(btn, [&state, target_p]() {
            state.set_energy_period(target_p);
        });
    }

    // "Aujourd'hui" button
    lv_obj_t* today_btn = theme::make_button(controls, i18n::kEnergyToday, 128, 44, theme::col_btn(), &font_inter_18);
    lv_obj_set_style_radius(today_btn, 10, 0);
    if (en.day_offset == 0) {
        lv_obj_add_state(today_btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(today_btn, LV_OPA_40, 0);
    }
    theme::on_click(today_btn, [&state]() {
        state.reset_energy_today();
    });

    // Previous / Next icon buttons
    auto make_nav_icon_btn = [&](const char* icon_txt, bool disabled, int delta) {
        lv_obj_t* btn = lv_button_create(controls);
        lv_obj_set_size(btn, 44, 44);
        theme::style_button_base(btn, theme::col_btn(), 10);
        lv_obj_t* ico = lv_label_create(btn);
        lv_label_set_text(ico, icon_txt);
        lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
        lv_obj_set_style_text_color(ico, theme::col_text(), 0);
        lv_obj_center(ico);
        if (disabled) {
            lv_obj_add_state(btn, LV_STATE_DISABLED);
            lv_obj_set_style_opa(btn, LV_OPA_40, 0);
        }
        theme::on_click(btn, [&state, delta]() {
            state.shift_energy_day(delta);
        });
    };
    make_nav_icon_btn(icons::kChevronLeft, false, -1);
    make_nav_icon_btn(icons::kChevronRight, en.day_offset >= 0, +1);

    // Horizontal card row: full width if 1 meter, half width and horizontal scroll if 2+.
    const std::size_t total_meters = en.electricity.size() + en.water.size();
    const bool single_meter = (total_meters == 1);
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
            if (m.has_buckets) {
                build_bucket_meter_card(cards, icon, accent, m, en.period, single_meter, en.loading, meters_);
            } else {
                build_compact_meter_card(cards, icon, accent, m, single_meter, en.loading, meters_);
            }
        }
    };
    add_meters(en.electricity, icons::kBolt, theme::col_amber());
    add_meters(en.water, icons::kDroplet, theme::col_primary());
}

} // namespace ui
