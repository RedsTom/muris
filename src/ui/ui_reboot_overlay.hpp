#pragma once

#include "app/i18n.hpp"
#include "lvgl.h"
#include "ui/assets/ui_fonts.h"

namespace ui {

/**
 * @brief Displays a full-screen pure black overlay on `lv_layer_top()` with a
 *        centered white spinner and status text (e.g. "Redémarrage...").
 */
inline lv_obj_t* show_reboot_overlay(const char* text = i18n::kUpdateRestarting) {
    lv_obj_t* overlay = lv_obj_create(lv_layer_top());
    lv_obj_set_size(overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(overlay, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_radius(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);

    lv_obj_t* box = lv_obj_create(overlay);
    lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_center(box);
    lv_obj_remove_flag(box, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(box, 24, 0);

    lv_obj_t* spinner = lv_spinner_create(box);
    lv_spinner_set_anim_params(spinner, 900, 75);
    lv_obj_set_size(spinner, 64, 64);
    lv_obj_set_style_arc_color(spinner, lv_color_hex(0x262626), LV_PART_MAIN);
    lv_obj_set_style_arc_width(spinner, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_color(spinner, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(spinner, 6, LV_PART_INDICATOR);

    lv_obj_t* lbl = lv_label_create(box);
    lv_label_set_text(lbl, text ? text : i18n::kUpdateRestarting);
    lv_obj_set_style_text_font(lbl, &font_outfit_24, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xFFFFFF), 0);

    return overlay;
}

} // namespace ui
