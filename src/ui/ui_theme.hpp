#pragma once

#include "assets/ui_fonts.h"
#include "lvgl.h"

namespace ui::theme {

inline constexpr lv_coord_t kScreenWidth   = 1280;
inline constexpr lv_coord_t kScreenHeight  = 800;
inline constexpr lv_coord_t kTopbarHeight  = 112;
inline constexpr lv_coord_t kBottomBarY    = 715;
inline constexpr lv_coord_t kBottomBarH    = 85;

/* Modern dark slate palette */
inline lv_color_t col_bg()          { return lv_color_hex(0x14161D); }
inline lv_color_t col_bar()         { return lv_color_hex(0x191C24); }
inline lv_color_t col_surface()     { return lv_color_hex(0x1E222D); }
inline lv_color_t col_surface_alt() { return lv_color_hex(0x272C3A); }
inline lv_color_t col_btn()         { return lv_color_hex(0x232734); }
inline lv_color_t col_btn_active()  { return lv_color_hex(0x31384A); }
inline lv_color_t col_border()      { return lv_color_hex(0x32384A); }
inline lv_color_t col_text()        { return lv_color_hex(0xF8FAFC); }
inline lv_color_t col_text_muted()  { return lv_color_hex(0x94A3B8); }

/* Lock Screen sky colors */
inline lv_color_t col_sky_day_sun()    { return lv_color_hex(0x0FBCF9); }
inline lv_color_t col_sky_day_storm()  { return lv_color_hex(0x6593A3); }
inline lv_color_t col_sky_night_sun()  { return lv_color_hex(0x171750); }
inline lv_color_t col_sky_night_storm(){ return lv_color_hex(0x272740); }

/* Semantic accents */
inline lv_color_t col_primary()     { return lv_color_hex(0x0FBCF9); }
inline lv_color_t col_amber()       { return lv_color_hex(0xF59E0B); }
inline lv_color_t col_amber_dark()  { return lv_color_hex(0x452B08); }
inline lv_color_t col_green()       { return lv_color_hex(0x10B981); }
inline lv_color_t col_green_dark()  { return lv_color_hex(0x064E3B); }
inline lv_color_t col_red()         { return lv_color_hex(0xEF4444); }
inline lv_color_t col_red_dark()    { return lv_color_hex(0x4C1118); }

/** @brief Apply modern dark card styling to an LVGL container. */
inline void style_card(lv_obj_t* obj) {
    lv_obj_set_style_bg_color(obj, col_surface(), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(obj, col_border(), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_radius(obj, 14, 0);
    lv_obj_set_style_pad_all(obj, 18, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

/** @brief Create a transparent, non-scrollable flex row container. */
inline lv_obj_t* make_row(lv_obj_t* parent, lv_coord_t h, lv_flex_align_t main_align) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_set_size(row, LV_PCT(100), h);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, main_align, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    return row;
}

/** @brief Create a Figma-styled text button. */
inline lv_obj_t* make_button(
    lv_obj_t* parent,
    const char* text,
    lv_coord_t w,
    lv_coord_t h,
    lv_color_t bg_color,
    const lv_font_t* font = &font_inter_18
) {
    lv_obj_t* btn = lv_button_create(parent);
    if (w > 0) lv_obj_set_width(btn, w);
    if (h > 0) lv_obj_set_height(btn, h);
    lv_obj_set_style_bg_color(btn, bg_color, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, col_border(), 0);

    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_color(lbl, col_text(), 0);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_center(lbl);
    return btn;
}

/** @brief Create a compact button with a Feather icon + Inter label. */
inline lv_obj_t* make_icon_button(
    lv_obj_t* parent,
    const char* icon_utf8,
    const char* text,
    lv_coord_t w,
    lv_coord_t h,
    lv_color_t bg_color
) {
    lv_obj_t* btn = lv_button_create(parent);
    if (w > 0) lv_obj_set_width(btn, w);
    if (h > 0) lv_obj_set_height(btn, h);
    lv_obj_set_style_bg_color(btn, bg_color, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, col_border(), 0);
    lv_obj_set_style_pad_hor(btn, 14, 0);
    lv_obj_set_style_pad_ver(btn, (h > 0) ? 0 : 8, 0);
    lv_obj_set_style_pad_column(btn, 8, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* ico = lv_label_create(btn);
    lv_label_set_text(ico, icon_utf8);
    lv_obj_set_style_text_font(ico, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico, col_text(), 0);

    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl, col_text(), 0);
    return btn;
}

/** @brief Create a Figma bottom-bar navigation button with a Feather icon + Inter label. */
inline lv_obj_t* make_nav_button(
    lv_obj_t* parent,
    const char* icon_utf8,
    const char* text
) {
    lv_obj_t* btn = lv_button_create(parent);
    lv_obj_set_height(btn, 48);
    lv_obj_set_width(btn, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(btn, col_btn(), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, col_border(), 0);
    lv_obj_set_style_pad_hor(btn, 16, 0);
    lv_obj_set_style_pad_ver(btn, 10, 0);
    lv_obj_set_style_pad_column(btn, 10, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* ico = lv_label_create(btn);
    lv_label_set_text(ico, icon_utf8);
    lv_obj_set_style_text_font(ico, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico, col_text(), 0);

    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl, col_text(), 0);

    return btn;
}

} // namespace ui::theme
