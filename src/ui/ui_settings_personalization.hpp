#pragma once

#include "../app/app_state.hpp"
#include "ui_deferred.hpp"
#include "lvgl.h"

#include <array>
#include <functional>
#include <string>

namespace ui {

/**
 * @brief "Personalization" settings tab with two sub-tabs:
 * bottom navigation bar visibility and the single home screen widget.
 */
class SettingsPersonalizationTab {
public:
    SettingsPersonalizationTab(
        lv_obj_t* parent,
        app::AppState& state,
        std::function<void()> on_sync_ui = {}
    );

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Re-sync switches and selections from AppState. */
    void refresh();

private:
    void select_sub(int index);
    void build_nav_page(lv_obj_t* page);
    void build_widgets_page(lv_obj_t* page);
    void rebuild_widget_choices();
    void open_entity_picker(const std::string& type);
    void close_modal();
    void defer(std::function<void()> fn);

    app::AppState& state_;
    std::function<void()> on_sync_ui_;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* nav_tab_btn_ = nullptr;
    lv_obj_t* widgets_tab_btn_ = nullptr;
    lv_obj_t* nav_page_ = nullptr;
    lv_obj_t* widgets_page_ = nullptr;
    lv_obj_t* widget_choices_ = nullptr;
    lv_obj_t* modal_ = nullptr;
    std::array<lv_obj_t*, 4> nav_switches_{};
    int active_sub_ = 0;
    Deferred deferred_;
};

} // namespace ui
