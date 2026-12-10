#pragma once

#include "../app/app_state.hpp"
#include <lvgl.h>

namespace ui {

/**
 * @brief Daily Energy consumption page (electricity & water, hourly charts when available, and cost).
 */
class EnergyView {
public:
    explicit EnergyView(lv_obj_t* parent);

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    void rebuild(app::AppState& state);

private:
    lv_obj_t* root_ = nullptr;
};

} // namespace ui
