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
constexpr uint32_t kSheetOpenMs = 220;
constexpr uint32_t kSheetCloseMs = 180;
constexpr lv_opa_t kBackdropOpa = LV_OPA_70;

} // namespace

QuickPanel::QuickPanel(app::AppState& state, platform::IBacklight& backlight)
    : state_(state), backlight_(backlight) {}

QuickPanel::~QuickPanel() {
    destroy();
}

void QuickPanel::build(
    lv_obj_t* parent,
    std::function<void()> on_restart,
    std::function<void()> on_resync,
    std::function<void()> on_state_changed
) {
    on_restart_ = std::move(on_restart);
    on_resync_ = std::move(on_resync);
    on_state_changed_ = std::move(on_state_changed);

    trigger_ = lv_obj_create(parent);
    lv_obj_set_size(trigger_, theme::kScreenWidth, kTriggerHeight);
    lv_obj_set_pos(trigger_, 0, 0);
    lv_obj_set_style_bg_opa(trigger_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(trigger_, 0, 0);
    lv_obj_set_style_radius(trigger_, 0, 0);
    lv_obj_set_style_pad_all(trigger_, 0, 0);
    lv_obj_add_flag(trigger_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(trigger_, LV_OBJ_FLAG_SCROLLABLE);

    // Visible hint bar centered in the top bar (one third of the screen wide).
    handle_ = lv_obj_create(trigger_);
    lv_obj_set_size(handle_, theme::kScreenWidth / 3, 6);
    lv_obj_align(handle_, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_set_style_bg_color(handle_, theme::col_text_muted(), 0);
    lv_obj_set_style_bg_opa(handle_, LV_OPA_70, 0);
    lv_obj_set_style_radius(handle_, 3, 0);
    lv_obj_set_style_border_width(handle_, 0, 0);
    lv_obj_remove_flag(handle_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(handle_, LV_OBJ_FLAG_SCROLLABLE);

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
    lv_obj_set_size(card_, theme::kScreenWidth, LV_SIZE_CONTENT);
    lv_obj_align(card_, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_radius(card_, 0, 0);
    lv_obj_set_style_border_side(card_, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(card_, 1, 0);
    lv_obj_set_style_pad_hor(card_, 40, 0);
    lv_obj_set_style_pad_top(card_, 12, 0);
    lv_obj_set_style_pad_bottom(card_, 28, 0);
    lv_obj_set_style_pad_row(card_, 16, 0);
    lv_obj_set_flex_flow(card_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(card_, LV_OBJ_FLAG_CLICKABLE);

    // Swipe-up drag on the sheet background closes it (Android style).
    auto handle_card = [](lv_event_t* e) {
        auto* self = static_cast<QuickPanel*>(lv_event_get_user_data(e));
        if (!self || !self->card_ || !self->overlay_) return;
        const lv_event_code_t code = lv_event_get_code(e);
        if (code == LV_EVENT_PRESSED) {
            if (self->closing_) return;
            lv_indev_t* indev = lv_indev_active();
            if (!indev) return;
            lv_point_t p;
            lv_indev_get_point(indev, &p);
            self->drag_start_x_ = p.x;
            self->drag_start_y_ = p.y;
            self->dragging_ = true;
            self->dragged_ = false;
            lv_anim_delete(self->card_, nullptr);
            lv_anim_delete(self->overlay_, nullptr);
        } else if (code == LV_EVENT_PRESSING) {
            if (!self->dragging_ || self->closing_) return;
            lv_indev_t* indev = lv_indev_active();
            if (!indev) return;
            lv_point_t p;
            lv_indev_get_point(indev, &p);
            const lv_coord_t dy = p.y - self->drag_start_y_;
            const lv_coord_t dx = p.x - self->drag_start_x_;
            if (dy < 0 && LV_ABS(dy) > LV_ABS(dx)) {
                self->dragged_ = true;
                const lv_coord_t h = lv_obj_get_height(self->card_);
                lv_coord_t y = dy;
                if (h > 0 && y < -h) y = -h;
                lv_obj_set_y(self->card_, y);
                if (h > 0) {
                    const int32_t remain = static_cast<int32_t>(h + y);
                    const lv_opa_t opa = static_cast<lv_opa_t>((kBackdropOpa * remain) / h);
                    lv_obj_set_style_bg_opa(self->overlay_, opa, 0);
                }
            }
        } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
            if (!self->dragging_) return;
            self->dragging_ = false;
            if (!self->dragged_) return;
            self->dragged_ = false;
            const lv_coord_t h = lv_obj_get_height(self->card_);
            const lv_coord_t y = lv_obj_get_y(self->card_);
            const lv_coord_t threshold = (h / 4) > 80 ? (h / 4) : 80;
            if (y <= -threshold) self->close();
            else self->snap_back();
        }
    };
    lv_obj_add_event_cb(card_, handle_card, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(card_, handle_card, LV_EVENT_PRESSING, this);
    lv_obj_add_event_cb(card_, handle_card, LV_EVENT_RELEASED, this);
    lv_obj_add_event_cb(card_, handle_card, LV_EVENT_PRESS_LOST, this);

    // Grabber pill hinting that the sheet can be dragged up to close.
    lv_obj_t* grab_row = theme::make_row(card_, 14, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(grab_row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* grabber = lv_obj_create(grab_row);
    lv_obj_set_size(grabber, 64, 5);
    lv_obj_set_style_bg_color(grabber, theme::col_border(), 0);
    lv_obj_set_style_bg_opa(grabber, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(grabber, 3, 0);
    lv_obj_set_style_border_width(grabber, 0, 0);
    lv_obj_remove_flag(grabber, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(grabber, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* b_row = theme::make_row(card_, 32, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_remove_flag(b_row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* b_left = theme::make_row(b_row, 32, LV_FLEX_ALIGN_START);
    lv_obj_set_width(b_left, LV_SIZE_CONTENT);
    lv_obj_remove_flag(b_left, LV_OBJ_FLAG_CLICKABLE);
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
        if (self->on_state_changed_) self->on_state_changed_();
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* night_row = theme::make_row(card_, 44, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_remove_flag(night_row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* n_left = theme::make_row(night_row, 44, LV_FLEX_ALIGN_START);
    lv_obj_set_width(n_left, LV_SIZE_CONTENT);
    lv_obj_remove_flag(n_left, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_column(n_left, 10, 0);
    lv_obj_t* n_ico = lv_label_create(n_left);
    lv_label_set_text(n_ico, icons::kMoon);
    lv_obj_set_style_text_font(n_ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(n_ico, theme::col_primary(), 0);
    night_lbl_ = lv_label_create(n_left);
    lv_obj_set_style_text_font(night_lbl_, &font_inter_24, 0);
    lv_obj_set_style_text_color(night_lbl_, theme::col_text(), 0);

    sw_night_ = lv_switch_create(night_row);
    theme::style_switch(sw_night_);
    if (state_.night_mode_enabled()) lv_obj_add_state(sw_night_, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw_night_, [](lv_event_t* e) {
        auto* self = static_cast<QuickPanel*>(lv_event_get_user_data(e));
        auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
        const bool on = lv_obj_has_state(s, LV_STATE_CHECKED);
        self->state_.set_night_mode(on, self->state_.night_brightness());
        self->update_night_label();
        if (self->on_state_changed_) self->on_state_changed_();
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* actions = theme::make_row(card_, 56, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(actions, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_column(actions, 14, 0);

    lv_obj_t* restart_btn = theme::make_icon_button(
        actions, icons::kPower, i18n::kQuickPanelRestart, 0, 56, theme::col_btn(), 18, 10);
    lv_obj_set_flex_grow(restart_btn, 1);
    theme::on_click(restart_btn, [this]() {
        close();
        if (on_restart_) on_restart_();
    });

    lv_obj_t* resync_btn = theme::make_icon_button(
        actions, icons::kRefresh, i18n::kQuickPanelResync, 0, 56, theme::col_btn(), 18, 10);
    lv_obj_set_flex_grow(resync_btn, 1);
    theme::on_click(resync_btn, [this]() {
        close();
        if (on_resync_) on_resync_();
    });

    update_brightness_label(state_.brightness());
    update_night_label();
}

void QuickPanel::destroy() {
    if (card_) lv_anim_delete(card_, nullptr);
    if (overlay_) lv_anim_delete(overlay_, nullptr);
    if (trigger_) {
        lv_obj_delete(trigger_);
        trigger_ = nullptr;
    }
    if (overlay_) {
        lv_obj_delete(overlay_);
        overlay_ = nullptr;
    }
    handle_ = nullptr;
    card_ = nullptr;
    slider_ = nullptr;
    brightness_lbl_ = nullptr;
    night_lbl_ = nullptr;
    sw_night_ = nullptr;
    pressing_ = false;
    fired_ = false;
    dragging_ = false;
    dragged_ = false;
    closing_ = false;
}

void QuickPanel::update_brightness_label(int value) {
    if (!brightness_lbl_) return;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d%%", value);
    lv_label_set_text(brightness_lbl_, buf);
}

void QuickPanel::update_night_label() {
    if (!night_lbl_) return;
    char buf[64];
    std::snprintf(buf, sizeof(buf), i18n::kNightModeLabel, state_.night_brightness());
    lv_label_set_text(night_lbl_, buf);
}

void QuickPanel::sync_controls() {
    if (slider_) lv_slider_set_value(slider_, state_.brightness(), LV_ANIM_OFF);
    update_brightness_label(state_.brightness());
    update_night_label();
    if (sw_night_) {
        if (state_.night_mode_enabled()) lv_obj_add_state(sw_night_, LV_STATE_CHECKED);
        else lv_obj_remove_state(sw_night_, LV_STATE_CHECKED);
    }
}

void QuickPanel::snap_back() {
    if (!card_ || !overlay_) return;
    lv_anim_delete(card_, nullptr);
    lv_anim_delete(overlay_, nullptr);
    const lv_coord_t from_y = lv_obj_get_y(card_);
    if (from_y != 0) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, card_);
        lv_anim_set_exec_cb(&a, [](void* var, int32_t v) {
            lv_obj_set_y(static_cast<lv_obj_t*>(var), static_cast<lv_coord_t>(v));
        });
        lv_anim_set_values(&a, from_y, 0);
        lv_anim_set_duration(&a, 160);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }
    const lv_opa_t from_opa = lv_obj_get_style_bg_opa(overlay_, 0);
    if (from_opa != kBackdropOpa) {
        lv_anim_t b;
        lv_anim_init(&b);
        lv_anim_set_var(&b, overlay_);
        lv_anim_set_exec_cb(&b, [](void* var, int32_t v) {
            lv_obj_set_style_bg_opa(static_cast<lv_obj_t*>(var), static_cast<lv_opa_t>(v), 0);
        });
        lv_anim_set_values(&b, from_opa, kBackdropOpa);
        lv_anim_set_duration(&b, 160);
        lv_anim_set_path_cb(&b, lv_anim_path_ease_out);
        lv_anim_start(&b);
    }
}

void QuickPanel::open() {
    if (!overlay_ || !card_) return;
    sync_controls();
    closing_ = false;
    dragging_ = false;
    dragged_ = false;
    lv_anim_delete(card_, nullptr);
    lv_anim_delete(overlay_, nullptr);
    lv_obj_remove_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(overlay_);
    lv_obj_set_y(card_, 0);
    lv_obj_set_style_bg_opa(overlay_, LV_OPA_TRANSP, 0);
    lv_obj_update_layout(card_);
    const lv_coord_t h = lv_obj_get_height(card_);
    if (h > 0) {
        lv_obj_set_y(card_, -h);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, card_);
        lv_anim_set_exec_cb(&a, [](void* var, int32_t v) {
            lv_obj_set_y(static_cast<lv_obj_t*>(var), static_cast<lv_coord_t>(v));
        });
        lv_anim_set_values(&a, -h, 0);
        lv_anim_set_duration(&a, kSheetOpenMs);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }
    lv_anim_t b;
    lv_anim_init(&b);
    lv_anim_set_var(&b, overlay_);
    lv_anim_set_exec_cb(&b, [](void* var, int32_t v) {
        lv_obj_set_style_bg_opa(static_cast<lv_obj_t*>(var), static_cast<lv_opa_t>(v), 0);
    });
    lv_anim_set_values(&b, LV_OPA_TRANSP, kBackdropOpa);
    lv_anim_set_duration(&b, kSheetOpenMs);
    lv_anim_set_path_cb(&b, lv_anim_path_ease_out);
    lv_anim_start(&b);
}

void QuickPanel::close() {
    if (!overlay_ || !card_ || closing_) return;
    if (lv_obj_has_flag(overlay_, LV_OBJ_FLAG_HIDDEN)) return;
    closing_ = true;
    dragging_ = false;
    dragged_ = false;
    lv_anim_delete(card_, nullptr);
    lv_anim_delete(overlay_, nullptr);
    const lv_coord_t h = lv_obj_get_height(card_);
    const lv_coord_t from_y = lv_obj_get_y(card_);
    const lv_coord_t to_y = -(h > 0 ? h : 1);
    const lv_opa_t from_opa = lv_obj_get_style_bg_opa(overlay_, 0);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, card_);
    lv_anim_set_exec_cb(&a, [](void* var, int32_t v) {
        lv_obj_set_y(static_cast<lv_obj_t*>(var), static_cast<lv_coord_t>(v));
    });
    lv_anim_set_values(&a, from_y, to_y);
    lv_anim_set_duration(&a, kSheetCloseMs);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_user_data(&a, this);
    lv_anim_set_completed_cb(&a, [](lv_anim_t* anim) {
        auto* self = static_cast<QuickPanel*>(lv_anim_get_user_data(anim));
        if (!self || !self->overlay_ || !self->card_) return;
        lv_obj_add_flag(self->overlay_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_y(self->card_, 0);
        lv_obj_set_style_bg_opa(self->overlay_, kBackdropOpa, 0);
        self->closing_ = false;
    });
    lv_anim_start(&a);

    lv_anim_t b;
    lv_anim_init(&b);
    lv_anim_set_var(&b, overlay_);
    lv_anim_set_exec_cb(&b, [](void* var, int32_t v) {
        lv_obj_set_style_bg_opa(static_cast<lv_obj_t*>(var), static_cast<lv_opa_t>(v), 0);
    });
    lv_anim_set_values(&b, from_opa, LV_OPA_TRANSP);
    lv_anim_set_duration(&b, kSheetCloseMs);
    lv_anim_set_path_cb(&b, lv_anim_path_ease_in);
    lv_anim_start(&b);
}

bool QuickPanel::is_open() const {
    return overlay_ && !lv_obj_has_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
}

} // namespace ui
