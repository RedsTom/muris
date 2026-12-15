#pragma once

#include "../app/app_state.hpp"
#include <lvgl.h>

namespace ui {

/**
 * @brief Weather details & forecasts page (current metrics, hourly, and daily forecasts).
 */
class WeatherView {
public:
    explicit WeatherView(lv_obj_t* parent);

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Rebuild the weather hero card, metrics, hourly strip, and daily list. */
    void rebuild(const app::AppState& state);

private:
    lv_obj_t* root_ = nullptr;
};

} // namespace ui
