#pragma once

#include "../app/app_state.hpp"
#include <lvgl.h>

#include <string>
#include <vector>

namespace ui {

/**
 * @brief Weather details & forecasts page (current metrics, hourly, and daily forecasts).
 */
class WeatherView {
public:
    explicit WeatherView(lv_obj_t* parent);

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /**
     * @brief Update the weather page. Rebuilds widgets only when the page structure
     * (metrics, forecast counts/conditions) changes; otherwise updates labels in place.
     */
    void rebuild(const app::AppState& state);

private:
    struct HourRef {
        lv_obj_t* hour_lbl = nullptr;
        lv_obj_t* icon = nullptr;
        lv_obj_t* temp_lbl = nullptr;
        lv_obj_t* precip_lbl = nullptr;
    };
    struct DayRef {
        lv_obj_t* day_lbl = nullptr;
        lv_obj_t* icon = nullptr;
        lv_obj_t* cond_lbl = nullptr;
        lv_obj_t* extra_lbl = nullptr;
        lv_obj_t* range_lbl = nullptr;
    };

    void rebuild_contents(const app::AppState& state);
    void sync_values(const app::WeatherEntity& w);

    lv_obj_t* root_ = nullptr;
    std::string rendered_sig_;
    lv_obj_t* hero_icon_ = nullptr;
    lv_obj_t* cond_lbl_ = nullptr;
    lv_obj_t* temp_lbl_ = nullptr;
    lv_obj_t* mm_lbl_ = nullptr;
    lv_obj_t* humidity_lbl_ = nullptr;
    lv_obj_t* wind_lbl_ = nullptr;
    lv_obj_t* pressure_lbl_ = nullptr;
    lv_obj_t* uv_lbl_ = nullptr;
    lv_obj_t* visibility_lbl_ = nullptr;
    lv_obj_t* dew_lbl_ = nullptr;
    lv_obj_t* clouds_lbl_ = nullptr;
    std::vector<HourRef> hours_;
    std::vector<DayRef> days_;
};

} // namespace ui
