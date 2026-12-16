#pragma once

#include "../app/domain_types.hpp"
#include "assets/ui_fonts.h"
#include "assets/ui_images.h"
#include "lvgl.h"

#include <functional>
#include <utility>

namespace ui::theme {

inline constexpr lv_coord_t kScreenWidth   = 1280;
inline constexpr lv_coord_t kScreenHeight  = 800;
inline constexpr lv_coord_t kTopbarHeight  = 48;
inline constexpr lv_coord_t kBottomBarY    = 715;
inline constexpr lv_coord_t kBottomBarH    = 85;
inline constexpr lv_coord_t kPanelHeight   = kBottomBarY - kTopbarHeight;
inline constexpr lv_coord_t kDrawerWidth   = 220;
inline constexpr lv_coord_t kCardRadius    = 14;
inline constexpr lv_coord_t kButtonRadius  = 8;

/* Shared grid / card geometry (calibrated for 1280x800) */
inline constexpr lv_coord_t kGridGap        = 16;
inline constexpr lv_coord_t kGridPadHor     = 28;
inline constexpr lv_coord_t kGridPadTop     = 8;
inline constexpr lv_coord_t kGridPadBottom  = 24;
inline constexpr lv_coord_t kPillsBarH      = 74;
inline constexpr lv_coord_t kCardPad        = 16;

inline constexpr lv_coord_t kLightCardW        = 310;
inline constexpr lv_coord_t kLightCardH        = 150;
inline constexpr lv_coord_t kCoverCardW        = 440;
inline constexpr lv_coord_t kCoverCardH        = 152;
inline constexpr lv_coord_t kClimateCardW      = 494;
inline constexpr lv_coord_t kClimateCardH      = 176;
inline constexpr lv_coord_t kAlarmCardW        = 520;
inline constexpr lv_coord_t kAlarmCardH        = 140;
inline constexpr lv_coord_t kSensorCardW       = 324;
inline constexpr lv_coord_t kSensorCardH       = 146;
inline constexpr lv_coord_t kLockCardW         = 324;
inline constexpr lv_coord_t kLockCardH         = 140;
inline constexpr lv_coord_t kBinarySensorCardW = 324;
inline constexpr lv_coord_t kBinarySensorCardH = 132;
inline constexpr lv_coord_t kVacuumCardW       = 440;
inline constexpr lv_coord_t kVacuumCardH       = 140;

/* Runtime palette (dark / light) so every screen can switch theme by rebuilding. */
struct Palette {
    uint32_t bg, bar, surface, surface_alt, btn, btn_active, border, text, text_muted, backdrop;
    uint32_t primary, amber, amber_dark, green, green_dark, red, red_dark;
};

inline constexpr Palette kDarkPalette = {
    0x14161D, 0x191C24, 0x1E222D, 0x272C3A, 0x232734, 0x31384A, 0x32384A, 0xF8FAFC, 0x94A3B8, 0x000000,
    0x0FBCF9, 0xF59E0B, 0x452B08, 0x10B981, 0x064E3B, 0xEF4444, 0x4C1118
};
inline constexpr Palette kLightPalette = {
    0xF1F5F9, 0xFFFFFF, 0xFFFFFF, 0xE2E8F0, 0xE8EDF4, 0xCFE8F7, 0xCBD5E1, 0x0F172A, 0x64748B, 0x0F172A,
    0x0284C7, 0xB45309, 0xFDE68A, 0x059669, 0xA7F3D0, 0xDC2626, 0xFECACA
};

inline bool g_light_theme = false;
inline void set_theme(bool light) { g_light_theme = light; }
inline bool is_light_theme() { return g_light_theme; }
inline const Palette& palette() { return g_light_theme ? kLightPalette : kDarkPalette; }

inline lv_color_t col_bg()          { return lv_color_hex(palette().bg); }
inline lv_color_t col_bar()         { return lv_color_hex(palette().bar); }
inline lv_color_t col_surface()     { return lv_color_hex(palette().surface); }
inline lv_color_t col_surface_alt() { return lv_color_hex(palette().surface_alt); }
inline lv_color_t col_btn()         { return lv_color_hex(palette().btn); }
inline lv_color_t col_btn_active()  { return lv_color_hex(palette().btn_active); }
inline lv_color_t col_border()      { return lv_color_hex(palette().border); }
inline lv_color_t col_text()        { return lv_color_hex(palette().text); }
inline lv_color_t col_text_muted()  { return lv_color_hex(palette().text_muted); }
inline lv_color_t col_backdrop()    { return lv_color_hex(palette().backdrop); }

/* Fixed colors for the lock-screen sky overlay (always light text on the sky). */
inline lv_color_t col_on_sky()      { return lv_color_hex(0xF8FAFC); }

/* Lock Screen sky colors */
inline lv_color_t col_sky_day_sun()     { return lv_color_hex(0x0FBCF9); }
inline lv_color_t col_sky_day_storm()   { return lv_color_hex(0x6593A3); }
inline lv_color_t col_sky_night_sun()   { return lv_color_hex(0x171750); }
inline lv_color_t col_sky_night_storm() { return lv_color_hex(0x272740); }

/* Semantic accents */
inline lv_color_t col_primary()     { return lv_color_hex(palette().primary); }
inline lv_color_t col_amber()       { return lv_color_hex(palette().amber); }
inline lv_color_t col_amber_dark()  { return lv_color_hex(palette().amber_dark); }
inline lv_color_t col_green()       { return lv_color_hex(palette().green); }
inline lv_color_t col_green_dark()  { return lv_color_hex(palette().green_dark); }
inline lv_color_t col_red()         { return lv_color_hex(palette().red); }
inline lv_color_t col_red_dark()    { return lv_color_hex(palette().red_dark); }

/**
 * @brief Allocate a heap context bound to an LVGL object's lifetime (deleted on LV_EVENT_DELETE).
 */
template <typename T>
inline T* attach_ctx(lv_obj_t* obj, T value) {
    auto* ptr = new T(std::move(value));
    lv_obj_add_event_cb(obj, [](lv_event_t* e) {
        delete static_cast<T*>(lv_event_get_user_data(e));
    }, LV_EVENT_DELETE, ptr);
    return ptr;
}

/** @brief Bind a click handler to an LVGL object whose context is freed on LV_EVENT_DELETE. */
inline void on_click(lv_obj_t* obj, std::function<void()> fn) {
    struct ClickCtx { std::function<void()> fn; };
    auto* ctx = attach_ctx(obj, ClickCtx{std::move(fn)});
    lv_obj_add_event_cb(obj, [](lv_event_t* e) {
        auto* c = static_cast<ClickCtx*>(lv_event_get_user_data(e));
        if (c && c->fn) c->fn();
    }, LV_EVENT_CLICKED, ctx);
}

/**
 * @brief Bind a long-press handler to an LVGL object.
 *
 * Waits for the touch release (AGENTS.md LVGL 9 rule) so opening a modal from
 * the handler cannot immediately close it or trigger underlying widgets.
 */
inline void on_long_press(lv_obj_t* obj, std::function<void()> fn) {
    struct PressCtx { std::function<void()> fn; };
    auto* ctx = attach_ctx(obj, PressCtx{std::move(fn)});
    lv_obj_add_event_cb(obj, [](lv_event_t* e) {
        auto* c = static_cast<PressCtx*>(lv_event_get_user_data(e));
        lv_indev_wait_release(lv_indev_active());
        if (c && c->fn) c->fn();
    }, LV_EVENT_LONG_PRESSED, ctx);
}

/** @brief Map a normalized WeatherCondition to its embedded LVGL image descriptor. */
inline const lv_image_dsc_t* weather_image_for(app::WeatherCondition cond) {
    switch (cond) {
        case app::WeatherCondition::Sunny:        return &img_weather_sunny;
        case app::WeatherCondition::PartlyCloudy: return &img_weather_partly_cloudy;
        case app::WeatherCondition::Rainy:        return &img_weather_rainy;
        case app::WeatherCondition::RainThunder:  return &img_weather_rain_thunder;
        case app::WeatherCondition::Snowy:        return &img_weather_snowy;
    }
    return &img_weather_sunny;
}

/** @brief Apply modern dark card styling to an LVGL container. */
inline void style_card(lv_obj_t* obj) {
    lv_obj_set_style_bg_color(obj, col_surface(), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(obj, col_border(), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_radius(obj, kCardRadius, 0);
    lv_obj_set_style_pad_all(obj, 18, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

/**
 * @brief Create a transparent, non-scrollable flex row container.
 *
 * LVGL 9 pitfall: never combine LV_SIZE_CONTENT width with LV_FLEX_ALIGN_END;
 * use LV_FLEX_ALIGN_START inside a LV_FLEX_ALIGN_SPACE_BETWEEN parent instead.
 */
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

/** @brief Create a transparent, non-scrollable flex column container. */
inline lv_obj_t* make_col(
    lv_obj_t* parent,
    lv_coord_t pad_row = 4,
    lv_flex_align_t cross_align = LV_FLEX_ALIGN_START
) {
    lv_obj_t* col = lv_obj_create(parent);
    lv_obj_set_size(col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, pad_row, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_START, cross_align, cross_align);
    lv_obj_remove_flag(col, LV_OBJ_FLAG_SCROLLABLE);
    return col;
}

/** @brief Create a transparent, non-scrollable wrapping flex row container. */
inline lv_obj_t* make_wrap_row(lv_obj_t* parent, lv_coord_t gap = 12) {
    lv_obj_t* wrap = lv_obj_create(parent);
    lv_obj_set_width(wrap, LV_PCT(100));
    lv_obj_set_height(wrap, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(wrap, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wrap, 0, 0);
    lv_obj_set_style_pad_all(wrap, 0, 0);
    lv_obj_set_style_pad_row(wrap, gap, 0);
    lv_obj_set_style_pad_column(wrap, gap, 0);
    lv_obj_set_flex_flow(wrap, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_remove_flag(wrap, LV_OBJ_FLAG_SCROLLABLE);
    return wrap;
}

/**
 * @brief Tune pointer scrolling for a responsive wall-panel touch feel.
 *
 * A shorter drag threshold starts moving content sooner, and a faster throw
 * decay gives a shorter, more controlled glide after release.
 */
inline void apply_scroll_feel(lv_indev_t* indev) {
    if (!indev || lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER) return;
    lv_indev_set_scroll_limit(indev, 6);
    lv_indev_set_scroll_throw(indev, 16);
}

/** @brief Apply the shared scroll feel to every pointer input device currently registered. */
inline void apply_scroll_feel_all() {
    for (lv_indev_t* indev = lv_indev_get_next(nullptr); indev; indev = lv_indev_get_next(indev)) {
        apply_scroll_feel(indev);
    }
}

/** @brief Create a scrollable full-width page root positioned between topbar and bottom bar. */
inline lv_obj_t* make_page_root(
    lv_obj_t* parent,
    lv_coord_t pad_hor = 32,
    lv_coord_t pad_ver = 18,
    lv_coord_t pad_row = 16
) {
    lv_obj_t* root = lv_obj_create(parent);
    lv_obj_set_size(root, kScreenWidth, kPanelHeight);
    lv_obj_set_pos(root, 0, kTopbarHeight);
    lv_obj_set_style_bg_opa(root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root, 0, 0);
    lv_obj_set_style_pad_hor(root, pad_hor, 0);
    lv_obj_set_style_pad_ver(root, pad_ver, 0);
    lv_obj_set_style_pad_row(root, pad_row, 0);
    lv_obj_set_flex_flow(root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(root, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(root, LV_SCROLLBAR_MODE_AUTO);
    return root;
}

/** @brief Create a muted section title label spanning full width. */
inline lv_obj_t* make_section_title(lv_obj_t* parent, const char* title) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_label_set_text(lbl, title);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_set_style_text_font(lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl, col_text_muted(), 0);
    return lbl;
}

/** @brief Create a card header row containing a Feather icon and an Inter 24 title. */
inline lv_obj_t* make_card_header(
    lv_obj_t* parent,
    const char* icon_utf8,
    const char* title,
    lv_color_t icon_color = col_primary()
) {
    lv_obj_t* hdr = make_row(parent, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(hdr, 10, 0);

    lv_obj_t* ico = lv_label_create(hdr);
    lv_label_set_text(ico, icon_utf8);
    lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico, icon_color, 0);

    lv_obj_t* lbl = lv_label_create(hdr);
    lv_label_set_text(lbl, title);
    lv_obj_set_style_text_font(lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl, col_text(), 0);
    return hdr;
}

/** @brief Create a full-screen semi-transparent modal backdrop overlay. */
inline lv_obj_t* make_backdrop(lv_obj_t* parent) {
    lv_obj_t* overlay = lv_obj_create(parent);
    lv_obj_set_size(overlay, kScreenWidth, kScreenHeight);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, col_backdrop(), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_70, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_radius(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
    return overlay;
}

inline constexpr uint32_t kBackdropFadeMs = 180;

/**
 * @brief Timing-only animation callback used to detect and complete an overlay fade.
 *
 * The full-screen backdrop must never animate its own opacity: on the
 * ESP32-P4 software renderer a full-screen alpha pass (1280x800 plus all
 * layers behind it) takes far too long per frame. Only the dialog content
 * fades, which invalidates a small area and stays smooth on hardware.
 */
inline void backdrop_timer_anim_cb(void* var, int32_t v) {
    (void)var;
    (void)v;
}

/** @brief Shared animation callback: fade a dialog content object via its opa style. */
inline void dialog_opa_anim_cb(void* var, int32_t v) {
    lv_obj_set_style_opa(static_cast<lv_obj_t*>(var), static_cast<lv_opa_t>(v), 0);
}

inline bool is_keyboard_child(lv_obj_t* obj) {
#if LV_USE_KEYBOARD
    return lv_obj_check_type(obj, &lv_keyboard_class);
#else
    (void)obj;
    return false;
#endif
}

/** @brief Fade the dialog children of an overlay (keyboards stay fully visible). */
inline void fade_dialog_children(
    lv_obj_t* overlay,
    bool reset_to_transp,
    lv_opa_t to,
    lv_anim_path_cb_t path
) {
    const uint32_t cnt = lv_obj_get_child_count(overlay);
    for (uint32_t i = 0; i < cnt; ++i) {
        lv_obj_t* child = lv_obj_get_child(overlay, static_cast<int32_t>(i));
        if (!child || is_keyboard_child(child)) continue;
        lv_anim_delete(child, dialog_opa_anim_cb);
        if (reset_to_transp) lv_obj_set_style_opa(child, LV_OPA_TRANSP, 0);
        const lv_opa_t from = lv_obj_get_style_opa(child, 0);
        if (from == to) continue;
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, child);
        lv_anim_set_exec_cb(&a, dialog_opa_anim_cb);
        lv_anim_set_values(&a, from, to);
        lv_anim_set_duration(&a, kBackdropFadeMs);
        lv_anim_set_path_cb(&a, path);
        lv_anim_start(&a);
    }
}

/** @brief Show a modal overlay: backdrop appears instantly, dialog content fades in. */
inline void backdrop_fade_in(lv_obj_t* overlay) {
    if (!overlay) return;
    const bool hidden = lv_obj_has_flag(overlay, LV_OBJ_FLAG_HIDDEN);
    const bool fading = lv_anim_get(overlay, backdrop_timer_anim_cb) != nullptr;
    lv_obj_remove_flag(overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(overlay);
    if (!hidden && !fading) return;
    lv_anim_delete(overlay, backdrop_timer_anim_cb);
    fade_dialog_children(overlay, hidden, LV_OPA_COVER, lv_anim_path_ease_out);
    lv_anim_t c;
    lv_anim_init(&c);
    lv_anim_set_var(&c, overlay);
    lv_anim_set_exec_cb(&c, backdrop_timer_anim_cb);
    lv_anim_set_values(&c, 0, 1);
    lv_anim_set_duration(&c, kBackdropFadeMs);
    lv_anim_set_path_cb(&c, lv_anim_path_linear);
    lv_anim_start(&c);
}

inline void backdrop_fade_out_impl(lv_obj_t* overlay, bool delete_after) {
    if (!overlay) return;
    if (lv_obj_has_flag(overlay, LV_OBJ_FLAG_HIDDEN)) {
        if (delete_after) lv_obj_delete(overlay);
        return;
    }
    lv_anim_delete(overlay, backdrop_timer_anim_cb);
    fade_dialog_children(overlay, false, LV_OPA_TRANSP, lv_anim_path_ease_in);
    lv_anim_t c;
    lv_anim_init(&c);
    lv_anim_set_var(&c, overlay);
    lv_anim_set_exec_cb(&c, backdrop_timer_anim_cb);
    lv_anim_set_values(&c, 0, 1);
    lv_anim_set_duration(&c, kBackdropFadeMs);
    lv_anim_set_path_cb(&c, lv_anim_path_linear);
    lv_anim_set_user_data(&c, overlay);
    if (delete_after) {
        lv_anim_set_completed_cb(&c, [](lv_anim_t* anim) {
            auto* obj = static_cast<lv_obj_t*>(lv_anim_get_user_data(anim));
            if (obj) lv_obj_delete(obj);
        });
    } else {
        lv_anim_set_completed_cb(&c, [](lv_anim_t* anim) {
            auto* obj = static_cast<lv_obj_t*>(lv_anim_get_user_data(anim));
            if (!obj) return;
            lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
            const uint32_t cnt = lv_obj_get_child_count(obj);
            for (uint32_t i = 0; i < cnt; ++i) {
                lv_obj_t* child = lv_obj_get_child(obj, static_cast<int32_t>(i));
                if (child && !is_keyboard_child(child)) {
                    lv_obj_set_style_opa(child, LV_OPA_COVER, 0);
                }
            }
        });
    }
    lv_anim_start(&c);
}

/** @brief Fade out a modal overlay, then hide it. */
inline void backdrop_fade_out(lv_obj_t* overlay) {
    backdrop_fade_out_impl(overlay, false);
}

/** @brief Fade out a modal overlay, then delete it. */
inline void backdrop_fade_out_delete(lv_obj_t* overlay) {
    backdrop_fade_out_impl(overlay, true);
}

/** @brief Prevent LVGL default theme from morphing button dimensions/outline on press and enlarge touch hitbox. */
inline void style_button_no_press_morph(lv_obj_t* btn) {
    lv_obj_set_style_transform_width(btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_transform_height(btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUS_KEY);
    lv_obj_set_ext_click_area(btn, 10);
}

/** @brief Apply shared button styling (no press morph, rounded dark background, subtle border). */
inline void style_button_base(lv_obj_t* btn, lv_color_t bg_color, lv_coord_t radius = kButtonRadius) {
    style_button_no_press_morph(btn);
    lv_obj_set_style_bg_color(btn, bg_color, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, radius, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, col_border(), 0);
}

/** @brief Enlarge LVGL switch visuals and touch hitbox for comfortable wall-panel tapping. */
inline void style_switch(lv_obj_t* sw) {
    lv_obj_set_size(sw, 62, 34);
    lv_obj_set_ext_click_area(sw, 16);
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
    style_button_base(btn, bg_color);
    if (w > 0) lv_obj_set_width(btn, w);
    if (h > 0) lv_obj_set_height(btn, h);

    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_color(lbl, col_text(), 0);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_center(lbl);
    return btn;
}

/** @brief Create a square icon-only close (X) button for dialogs. */
inline lv_obj_t* make_close_button(lv_obj_t* parent, lv_coord_t size = 42, lv_color_t bg_color = col_btn()) {
    lv_obj_t* btn = lv_button_create(parent);
    style_button_base(btn, bg_color);
    lv_obj_set_size(btn, size, size);

    lv_obj_t* ico = lv_label_create(btn);
    lv_label_set_text(ico, icons::kX);
    lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico, col_text_muted(), 0);
    lv_obj_center(ico);
    return btn;
}

/** @brief Create a compact button with a Feather icon + Inter label. */
inline lv_obj_t* make_icon_button(
    lv_obj_t* parent,
    const char* icon_utf8,
    const char* text,
    lv_coord_t w,
    lv_coord_t h,
    lv_color_t bg_color,
    lv_coord_t pad_hor = 14,
    lv_coord_t pad_col = 8
) {
    lv_obj_t* btn = lv_button_create(parent);
    style_button_base(btn, bg_color);
    if (w > 0) lv_obj_set_width(btn, w);
    else       lv_obj_set_width(btn, LV_SIZE_CONTENT);
    if (h > 0) lv_obj_set_height(btn, h);
    lv_obj_set_style_pad_hor(btn, pad_hor, 0);
    lv_obj_set_style_pad_ver(btn, (h > 0) ? 0 : 8, 0);
    lv_obj_set_style_pad_column(btn, pad_col, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* ico = lv_label_create(btn);
    lv_label_set_text(ico, icon_utf8);
    lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico, col_text(), 0);

    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl, col_text(), 0);
    return btn;
}

/** @brief Create a square icon-only button (bottom navigation home/settings, toolbar actions). */
inline lv_obj_t* make_square_icon_button(
    lv_obj_t* parent,
    const char* icon_utf8,
    lv_coord_t size = 48,
    lv_color_t bg_color = col_btn()
) {
    lv_obj_t* btn = lv_button_create(parent);
    style_button_base(btn, bg_color);
    lv_obj_set_size(btn, size, size);

    lv_obj_t* ico = lv_label_create(btn);
    lv_label_set_text(ico, icon_utf8);
    lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico, col_text(), 0);
    lv_obj_center(ico);
    return btn;
}

/** @brief Create a Figma bottom-bar navigation button with a Feather icon + Inter label. */
inline lv_obj_t* make_nav_button(
    lv_obj_t* parent,
    const char* icon_utf8,
    const char* text
) {
    return make_icon_button(parent, icon_utf8, text, 0, 48, col_btn(), 16, 10);
}

/** @brief Create a filter pill button shared by the device and temperature filter bars. */
inline lv_obj_t* make_filter_pill(lv_obj_t* parent, const char* icon_utf8, const char* text) {
    return make_icon_button(parent, icon_utf8, text, 0, 40, col_btn(), 14, 8);
}

/** @brief Apply the shared selected/unselected look to a filter pill. */
inline void style_filter_pill(lv_obj_t* pill, bool active) {
    if (!pill) return;
    lv_obj_set_style_bg_color(pill, active ? col_btn_active() : col_btn(), 0);
    lv_obj_set_style_border_color(pill, active ? col_primary() : col_border(), 0);
}

} // namespace ui::theme
