#pragma once

#include "../app/app_state.hpp"
#include <lvgl.h>

#include <array>
#include <string>
#include <vector>

namespace ui {

/** @brief Widget handles for one energy/water meter card (kept for in-place value sync). */
struct EnergyMeterRef {
    std::string entity_id;
    lv_obj_t* value_lbl = nullptr;
    lv_obj_t* cost_lbl = nullptr;
    lv_obj_t* chart = nullptr;
    lv_chart_series_t* series = nullptr;
    lv_color_t accent{};
    bool has_buckets = false;
    int bucket_count = 0;

    bool cache_valid = false;
    bool last_loading = false;
    bool last_available = false;
    float last_value = 0.0f;
    float last_daily_cost = 0.0f;
    int last_bucket_count = 0;
    std::array<float, 31> last_buckets{};
};

/**
 * @brief Daily Energy consumption page (electricity & water, hourly charts when available, and cost).
 */
class EnergyView {
public:
    explicit EnergyView(lv_obj_t* parent);

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /**
     * @brief Rebuild the day navigation bar and meter cards when the structure changes,
     * otherwise update values in place.
     * Takes mutable AppState& because day-navigation buttons invoke shift_energy_day().
     */
    void rebuild(app::AppState& state);

private:
    void rebuild_contents(app::AppState& state);
    void sync_values(const app::EnergyState& en);

    lv_obj_t* root_ = nullptr;
    std::string rendered_sig_;
    std::vector<EnergyMeterRef> meters_;
};

} // namespace ui
