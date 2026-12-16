#include "ui_quick_panel.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cstdio>
#include <utility>

namespace ui {
namespace {

constexpr lv_coord_t kTriggerHeight = 48;
constexpr lv_coord_t kSwipeThreshold = 60;

} // namespace

QuickPanel::QuickPanel(app::AppState& state, platform::IBacklight& backlight)
    : state_(state), backlight_(backlight) {}

QuickPanel::~QuickPanel() {
    destroy();
}

void QuickPanel::build(
    lv_obj_t* parent,
    std::function<void()> on_restart,
    std::function<void()> on_resync
) {
    on_restart_ = std::move(on_restart);
    on_resync_ = std::move(on_resync);

    trigger_ = lv_obj_create(parent);
    lv_obj_set_size(trigger_, theme::kScreenWidth, kTriggerHeight);
    lv_obj_set_pos(trigger_, 0, 0);
    lv_obj_set_style_bg_opa(trigger_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(trigger_, 0, 0);
    lv_obj_set_style_radius(trigger_, 0, 0);
    lv_obj_set_style_pad_all(trigger_, 0, 0);
    lv_obj_add_flag(trigger_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(trigger_, LV_OBJ_FLAG_SCROLLABLE);

    auto handle_trigger = [](lv_event_t* e) {
        auto* self = static_cast<QuickPanel*>(lv_event_get_user_data(e));
        if (!self) return;
        const lv_event_code_t code = lv_event_get_code(e);
        if (code == LV_EVENT_PRESSED) {
            lv_indev_t* indev = lv_indev_active();
            if (!indev) return;
            lv_point_t p;
            lv_indev_get_point(indev, &p);
            self->press_x_ = p.x;
            self->press_y_ = p.y;
            self->pressing_ = true;
            self->fired_ = false;
        } else if (code == LV_EVENT_PRESSING) {
            if (!self->pressing_ || self->fired_) return;
            lv_indev_t* indev = lv_indev_active();
            if (!indev) return;
            lv_point_t p;
            lv_indev_get_point(indev, &p);
            const lv_coord_t dy = p.y - self->press_y_;
            const lv_coord_t dx = p.x - self->press_x_;
            if (dy >= kSwipeThreshold && dy > LV_ABS(dx)) {
                self->fired_ = true;
                self->open();
            }
        } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
            self->pressing_ = false;
        }
    };
    lv_obj_add_event_cb(trigger_, handle_trigger, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(trigger_, handle_trigger, LV_EVENT_PRESSING, this);
    lv_obj_add_event_cb(trigger_, handle_trigger, LV_EVENT_RELEASED, this);
    lv_obj_add_event_cb(trigger_, handle_trigger, LV_EVENT_PRESS_LOST, this);

    overlay_ = theme::make_backdrop(parent);
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(overlay_, [](lv_event_t* e) {
        auto* self = static_cast<QuickPanel*>(lv_event_get_user_data(e));
        if (lv_event_get_target(e) == self->overlay_) self->close();
    }, LV_EVENT_CLICKED, this);

    card_ = lv_obj_create(overlay_);
    theme::style_card(card_);
    lv_obj_set_size(card_, 640, LV_SIZE_CONTENT);
    lv_obj_align(card_, LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_set_style_pad_all(card_, 20, 0);
    lv_obj_set_style_pad_row(card_, 16, 0);
    lv_obj_set_flex_flow(card_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(card_, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* hdr = theme::make_row(card_, 40, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* title_row = theme::make_card_header(hdr, icons::kSliders, i18n::kQuickPanelTitle, theme::col_primary());
    lv_obj_set_width(title_row, LV_SIZE_CONTENT);
    lv_obj_t* close_btn = theme::make_square_icon_button(hdr, icons::kX, 40);
    theme::on_click(close_btn, [this]() { close(); });

    lv_obj_t* b_row = theme::make_row(card_, 32, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* b_left = theme::make_row(b_row, 32, LV_FLEX_ALIGN_START);
    lv_obj_set_width(b_left, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(b_left, 10, 0);
    lv_obj_t* b_ico = lv_label_create(b_left);
    lv_label_set_text(b_ico, icons::kSun);
    lv_obj_set_style_text_font(b_ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(b_ico, theme::col_amber(), 0);
    lv_obj_t* b_lbl = lv_label_create(b_left);
    lv_label_set_text(b_lbl, i18n::kBrightness);
    lv_obj_set_style_text_font(b_lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(b_lbl, theme::col_text(), 0);
    brightness_lbl_ = lv_label_create(b_row);
    lv_obj_set_style_text_font(brightness_lbl_, &font_inter_24, 0);
    lv_obj_set_style_text_color(brightness_lbl_, theme::col_primary(), 0);

    slider_ = lv_slider_create(card_);
    lv_obj_set_width(slider_, LV_PCT(100));
    lv_obj_set_height(slider_, 18);
    lv_slider_set_range(slider_, 10, 100);
    lv_slider_set_value(slider_, state_.brightness(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider_, theme::col_surface_alt(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider_, theme::col_primary(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider_, theme::col_text(), LV_PART_KNOB);
    lv_obj_add_event_cb(slider_, [](lv_event_t* e) {
        auto* self = static_cast<QuickPanel*>(lv_event_get_user_data(e));
        auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
        const int val = lv_slider_get_value(s);
        self->backlight_.set_brightness(static_cast<uint8_t>(val));
        self->state_.set_brightness(val);
        self->update_brightness_label(val);
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* restart_btn = theme::make_icon_button(
        card_, icons::kPower, i18n::kQuickPanelRestart, 0, 52, theme::col_btn(), 18, 10);
    lv_obj_set_width(restart_btn, LV_PCT(100));
    theme::on_click(restart_btn, [this]() {
        close();
        if (on_restart_) on_restart_();
    });

    lv_obj_t* resync_btn = theme::make_icon_button(
        card_, icons::kRefresh, i18n::kQuickPanelResync, 0, 52, theme::col_btn(), 18, 10);
    lv_obj_set_width(resync_btn, LV_PCT(100));
    theme::on_click(resync_btn, [this]() {
        close();
        if (on_resync_) on_resync_();
    });

    update_brightness_label(state_.brightness());
}

void QuickPanel::destroy() {
    if (trigger_) {
        lv_obj_delete(trigger_);
        trigger_ = nullptr;
    }
    if (overlay_) {
        lv_obj_delete(overlay_);
        overlay_ = nullptr;
    }
    card_ = nullptr;
    slider_ = nullptr;
    brightness_lbl_ = nullptr;
    pressing_ = false;
    fired_ = false;
}

void QuickPanel::update_brightness_label(int value) {
    if (!brightness_lbl_) return;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d%%", value);
    lv_label_set_text(brightness_lbl_, buf);
}

void QuickPanel::open() {
    if (!overlay_) return;
    if (slider_) lv_slider_set_value(slider_, state_.brightness(), LV_ANIM_OFF);
    update_brightness_label(state_.brightness());
    lv_obj_remove_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(overlay_);
}

void QuickPanel::close() {
    if (overlay_) lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
}

bool QuickPanel::is_open() const {
    return overlay_ && !lv_obj_has_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
}

} // namespace ui
