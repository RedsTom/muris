#include "ui_modal_body.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace ui {
namespace {

constexpr std::size_t kMaxChartPoints = 48;

class HistoryModalBody final : public IDeviceModalBody {
public:
    HistoryModalBody(lv_obj_t* body, app::AppState& state, std::string entity_id)
        : body_(body), state_(state), entity_id_(std::move(entity_id)) {
        render();
    }

    void sync(lv_obj_t* /*icon_lbl*/) override {
        const auto& h = state_.sensor_history();
        if (h.entity_id != entity_id_) return;
        const int64_t first_ts = h.points.empty() ? 0 : h.points.front().timestamp;
        const int64_t last_ts = h.points.empty() ? 0 : h.points.back().timestamp;
        if (rendered_loading_ != h.loading || rendered_count_ != h.points.size() ||
            rendered_first_ts_ != first_ts || rendered_last_ts_ != last_ts ||
            rendered_min_ != h.min_val || rendered_max_ != h.max_val || rendered_avg_ != h.avg_val) {
            render();
        }
    }

private:
    void render() {
        lv_obj_clean(body_);

        const auto* sensor = state_.find_temp_or_humidity_sensor(entity_id_);
        const std::string unit = sensor ? sensor->unit : "";
        const lv_color_t accent = (sensor && sensor->kind == app::SensorKind::Humidity)
            ? theme::col_primary() : theme::col_amber();

        const auto& h = state_.sensor_history();
        rendered_loading_ = h.loading;
        rendered_count_ = h.points.size();
        rendered_first_ts_ = h.points.empty() ? 0 : h.points.front().timestamp;
        rendered_last_ts_ = h.points.empty() ? 0 : h.points.back().timestamp;
        rendered_min_ = h.min_val;
        rendered_max_ = h.max_val;
        rendered_avg_ = h.avg_val;

        if (h.loading) {
            lv_obj_t* lbl = lv_label_create(body_);
            lv_label_set_text(lbl, i18n::kHistoryLoading);
            lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);
            return;
        }

        if (h.points.empty()) {
            lv_obj_t* lbl = lv_label_create(body_);
            lv_label_set_text(lbl, i18n::kHistoryEmpty);
            lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);
            return;
        }

        // Min / Avg / Max come from AppState's SensorHistory (single source of truth).
        const float min_v = h.min_val;
        const float max_v = h.max_val;
        const double avg_v = static_cast<double>(h.avg_val);

        // Min / Avg / Max metric row.
        lv_obj_t* stats_row = theme::make_row(body_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(stats_row, 10, 0);

        auto add_stat = [&](const char* label, double val, lv_color_t col) {
            lv_obj_t* box = lv_obj_create(stats_row);
            theme::style_card(box);
            lv_obj_set_style_bg_color(box, theme::col_surface_alt(), 0);
            lv_obj_set_style_pad_all(box, 10, 0);
            lv_obj_set_flex_grow(box, 1);
            lv_obj_set_height(box, LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_row(box, 2, 0);

            lv_obj_t* l_cap = lv_label_create(box);
            lv_label_set_text(l_cap, label);
            lv_obj_set_style_text_font(l_cap, &font_inter_18, 0);
            lv_obj_set_style_text_color(l_cap, theme::col_text_muted(), 0);

            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.1f %s", val, unit.c_str());
            lv_obj_t* l_val = lv_label_create(box);
            lv_label_set_text(l_val, buf);
            lv_obj_set_style_text_font(l_val, &font_inter_24, 0);
            lv_obj_set_style_text_color(l_val, col, 0);
        };

        add_stat(i18n::kHistoryMin, min_v, theme::col_primary());
        add_stat(i18n::kHistoryAvg, avg_v, theme::col_text());
        add_stat(i18n::kHistoryMax, max_v, theme::col_amber());

        // 24h line chart (values scaled by 10 for 0.1 resolution).
        // Most recent on the right: assume points are oldest->newest (front oldest, back newest).
        const std::size_t n = std::min(h.points.size(), kMaxChartPoints);
        lv_obj_t* chart = lv_chart_create(body_);
        lv_obj_set_width(chart, LV_PCT(100));
        lv_obj_set_height(chart, 210);
        lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
        lv_chart_set_point_count(chart, static_cast<uint32_t>(n));
        lv_chart_set_div_line_count(chart, 4, 6);

        int32_t y_min = static_cast<int32_t>(std::floor(min_v * 10.0f)) - 10;
        int32_t y_max = static_cast<int32_t>(std::ceil(max_v * 10.0f)) + 10;
        if (y_max <= y_min) y_max = y_min + 20;
        lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, y_min, y_max);

        lv_obj_set_style_bg_color(chart, theme::col_surface_alt(), 0);
        lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(chart, theme::col_border(), 0);
        lv_obj_set_style_border_width(chart, 1, 0);
        lv_obj_set_style_radius(chart, 14, 0);
        lv_obj_set_style_line_color(chart, theme::col_border(), LV_PART_MAIN);
        lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
        lv_obj_set_style_line_width(chart, 3, LV_PART_ITEMS);

        lv_chart_series_t* ser = lv_chart_add_series(chart, accent, LV_CHART_AXIS_PRIMARY_Y);
        for (std::size_t i = 0; i < n; ++i) {
            const std::size_t idx = (n == 1)
                ? 0
                : (i * (h.points.size() - 1)) / (n - 1);
            const int32_t scaled = static_cast<int32_t>(std::lround(h.points[idx].value * 10.0));
            lv_chart_set_value_by_id(chart, ser, static_cast<uint32_t>(i), scaled);
        }
        lv_chart_refresh(chart);

        // X-axis legend: 5 evenly spaced local-time labels, oldest on the left, newest on the right.
        lv_obj_t* axis = theme::make_row(body_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
        const int64_t t0 = h.points.front().timestamp;
        const int64_t t1 = h.points.back().timestamp;
        for (int i = 0; i < 5; ++i) {
            const std::time_t ts = static_cast<std::time_t>(t0 + (t1 - t0) * i / 4);
            std::tm tmv{};
#ifdef _WIN32
            localtime_s(&tmv, &ts);
#else
            localtime_r(&ts, &tmv);
#endif
            char tb[16];
            if (i == 4) {
                std::snprintf(tb, sizeof(tb), "%s", i18n::kHistoryNow);
            } else {
                std::snprintf(tb, sizeof(tb), "%02dh", tmv.tm_hour);
            }
            lv_obj_t* l = lv_label_create(axis);
            lv_label_set_text(l, tb);
            lv_obj_set_style_text_font(l, &font_inter_18, 0);
            lv_obj_set_style_text_color(l, theme::col_text_muted(), 0);
        }
    }

    lv_obj_t* body_ = nullptr;
    app::AppState& state_;
    std::string entity_id_;
    bool rendered_loading_ = true;
    std::size_t rendered_count_ = 0;
    int64_t rendered_first_ts_ = 0;
    int64_t rendered_last_ts_ = 0;
    float rendered_min_ = 0.0f;
    float rendered_max_ = 0.0f;
    float rendered_avg_ = 0.0f;
};

} // namespace

std::unique_ptr<IDeviceModalBody> make_history_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id
) {
    return std::make_unique<HistoryModalBody>(body, state, entity_id);
}

} // namespace ui
