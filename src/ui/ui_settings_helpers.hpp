#pragma once

/**
 * @file ui_settings_helpers.hpp
 * @brief Shared inline builders for the Settings tabs: page shell, cards,
 * dialogs, styled text fields, selected-button styling, and the entity-kind
 * descriptor table used by filter pills and device rows.
 */

#include "ui_settings_devices.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cstddef>
#include <vector>

namespace ui::settings {

/** @brief Common card width inside every settings tab. */
inline constexpr lv_coord_t kCardWidth = 980;

/** @brief Scrollable full-size page root inside a settings tab. */
inline lv_obj_t* make_page_root(lv_obj_t* parent, lv_coord_t pad_all = 28) {
    lv_obj_t* root = lv_obj_create(parent);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root, 0, 0);
    lv_obj_set_style_pad_all(root, pad_all, 0);
    lv_obj_set_style_pad_row(root, 20, 0);
    lv_obj_set_flex_flow(root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(root, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scroll_dir(root, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(root, LV_SCROLLBAR_MODE_AUTO);
    return root;
}

/** @brief Column card with the standard settings width (980) and row spacing. */
inline lv_obj_t* make_card(
    lv_obj_t* parent,
    lv_coord_t pad_row = 12,
    lv_coord_t width = kCardWidth,
    lv_coord_t height = LV_SIZE_CONTENT
) {
    lv_obj_t* card = lv_obj_create(parent);
    if (width > 0) lv_obj_set_width(card, width);
    lv_obj_set_height(card, height);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, pad_row, 0);
    return card;
}

/** @brief Modal dialog card inside an overlay backdrop. */
inline lv_obj_t* make_dialog(
    lv_obj_t* overlay,
    lv_coord_t width,
    lv_coord_t y_offset = 28,
    lv_coord_t pad_all = 22,
    lv_coord_t pad_row = 10
) {
    lv_obj_t* dlg = lv_obj_create(overlay);
    theme::style_card(dlg);
    lv_obj_set_width(dlg, width);
    lv_obj_set_height(dlg, LV_SIZE_CONTENT);
    lv_obj_align(dlg, LV_ALIGN_TOP_MID, 0, y_offset);
    lv_obj_set_style_pad_all(dlg, pad_all, 0);
    lv_obj_set_flex_flow(dlg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(dlg, pad_row, 0);
    return dlg;
}

/** @brief Row container for dialog action buttons. */
inline lv_obj_t* make_dialog_actions(lv_obj_t* parent, lv_coord_t h = 46) {
    lv_obj_t* row = theme::make_row(parent, h, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 10, 0);
    return row;
}

/** @brief Styled one-line text area used in settings dialogs. */
inline lv_obj_t* make_textfield(
    lv_obj_t* parent,
    const char* placeholder,
    bool password = false,
    const lv_font_t* font = &font_inter_18,
    std::size_t max_len = 0
) {
    lv_obj_t* ta = lv_textarea_create(parent);
    lv_obj_set_width(ta, LV_PCT(100));
    lv_textarea_set_one_line(ta, true);
    if (placeholder) lv_textarea_set_placeholder_text(ta, placeholder);
    if (password) lv_textarea_set_password_mode(ta, true);
    if (max_len > 0) lv_textarea_set_max_length(ta, static_cast<uint32_t>(max_len));
    lv_obj_set_style_bg_color(ta, theme::col_surface_alt(), 0);
    lv_obj_set_style_text_color(ta, theme::col_text(), 0);
    lv_obj_set_style_text_font(ta, font, 0);
    lv_obj_set_style_border_color(ta, theme::col_border(), 0);
    return ta;
}

/** @brief Apply the active/selected background to one button in a group. */
inline void set_selected(lv_obj_t* const* btns, std::size_t count, std::size_t idx) {
    for (std::size_t j = 0; j < count; ++j) {
        if (!btns[j]) continue;
        lv_obj_set_style_bg_color(btns[j], (j == idx) ? theme::col_btn_active() : theme::col_btn(), 0);
    }
}

/** @brief Single source of truth for entity-type icons, labels, and accent colors. */
struct DeviceKindDesc {
    SettingsDeviceFilter filter;
    const char* icon;
    const char* label;
    lv_color_t color;
};

inline const std::vector<DeviceKindDesc>& device_kind_descs() {
    static const std::vector<DeviceKindDesc> descs = {
        {SettingsDeviceFilter::Lights,       icons::kSun,         i18n::kFilterLights,      theme::col_amber()},
        {SettingsDeviceFilter::Covers,       icons::kArrowUp,     i18n::kFilterCovers,      theme::col_primary()},
        {SettingsDeviceFilter::Locks,        icons::kLock,        i18n::kFilterLocks,       theme::col_amber()},
        {SettingsDeviceFilter::Sensors,      icons::kEye,         i18n::kFilterSensors,     theme::col_primary()},
        {SettingsDeviceFilter::Climates,     icons::kThermometer, i18n::kFilterThermostats, theme::col_amber()},
        {SettingsDeviceFilter::Alarms,       icons::kShield,      i18n::kFilterAlarms,      theme::col_red()},
        {SettingsDeviceFilter::Vacuums,      icons::kPower,       i18n::kFilterVacuums,     theme::col_green()},
        {SettingsDeviceFilter::Temperatures, icons::kThermometer, i18n::kFilterTemperatures, theme::col_primary()},
        {SettingsDeviceFilter::Humidity,     icons::kDroplet,     i18n::kFilterHumidity,    theme::col_primary()},
    };
    return descs;
}

} // namespace ui::settings
