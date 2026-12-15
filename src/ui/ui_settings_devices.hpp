#pragma once

#include "../app/app_state.hpp"
#include "ui_deferred.hpp"
#include "lvgl.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace ui {

/** @brief Filter categories for the Settings -> Devices tab. */
enum class SettingsDeviceFilter {
    All = 0,
    Lights,
    Covers,
    Locks,
    Sensors,
    Climates,
    Alarms,
    Vacuums,
    Temperatures,
    Humidity
};

/**
 * @brief "Devices" settings tab: indoor temp sensor picker, type filter bar,
 * show/hide switches, and per-device rename modal.
 */
class SettingsDevicesTab {
public:
    SettingsDevicesTab(lv_obj_t* parent, app::AppState& state, std::function<void()> on_sync_ui = {});
    ~SettingsDevicesTab();

    SettingsDevicesTab(const SettingsDevicesTab&) = delete;
    SettingsDevicesTab& operator=(const SettingsDevicesTab&) = delete;

    [[nodiscard]] lv_obj_t* root() const { return root_; }

    /** @brief Rebuild the filter bar, indoor sensor label, and scrollable list of discovered devices. */
    void rebuild();

private:
    void rebuild_filters();
    void update_filter_styles();
    void rebuild_list(bool reset_scroll = false);
    void update_indoor_btn_label();
    void open_indoor_sensor_modal();
    void rebuild_indoor_choices();
    void open_rename_modal(const std::string& entity_id, const std::string& current_name);

    app::AppState& state_;
    std::function<void()> on_sync_ui_;
    SettingsDeviceFilter active_filter_ = SettingsDeviceFilter::All;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* lbl_indoor_btn_ = nullptr;
    lv_obj_t* filters_bar_ = nullptr;
    std::vector<std::pair<SettingsDeviceFilter, lv_obj_t*>> filter_pills_;
    lv_obj_t* devices_list_ = nullptr;

    lv_obj_t* indoor_overlay_ = nullptr;
    lv_obj_t* indoor_wrap_ = nullptr;

    lv_obj_t* rename_overlay_ = nullptr;
    lv_obj_t* rename_ta_ = nullptr;
    std::string rename_entity_id_;
    Deferred filter_rebuild_;
    bool pending_reset_scroll_ = false;
};

} // namespace ui
