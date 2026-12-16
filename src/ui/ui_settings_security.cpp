#include "ui_settings_security.hpp"

#include "ui_settings_helpers.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cctype>

namespace ui {
namespace {

bool is_valid_pin_format(const std::string& pin) {
    if (pin.size() < 4 || pin.size() > 8) return false;
    for (char ch : pin) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) return false;
    }
    return true;
}

} // namespace

SettingsSecurityTab::SettingsSecurityTab(lv_obj_t* parent, app::AppState& state, DeviceDetailModal* modal)
    : state_(state), modal_(modal) {
    root_ = settings::make_page_root(parent, 28);

    build_pin_card();
}

void SettingsSecurityTab::build_pin_card() {
    lv_obj_t* card = settings::make_card(root_, 12, settings::kCardWidth, 180);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    theme::make_card_header(card, icons::kLock, i18n::kPinLockCard, theme::col_amber());

    lbl_pin_status_ = lv_label_create(card);
    lv_obj_set_style_text_font(lbl_pin_status_, &font_inter_18, 0);

    lv_obj_t* row = theme::make_row(card, 48, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 12, 0);

    btn_pin_set_ = theme::make_button(row, i18n::kPinSetBtn, 0, 44, theme::col_btn(), &font_inter_18);
    lv_obj_set_flex_grow(btn_pin_set_, 1);
    lv_obj_add_event_cb(btn_pin_set_, [](lv_event_t* e) {
        auto* self = static_cast<SettingsSecurityTab*>(lv_event_get_user_data(e));
        if (!self->modal_) return;
        auto ask_new = [self](const std::string& current) {
            self->modal_->open_pin_prompt(
                icons::kLock, theme::col_amber(), i18n::kPinLockCard, i18n::kPinEnterNew,
                [self, current](const std::string& pin) {
                    if (!is_valid_pin_format(pin)) return false; // shows error and retries
                    self->state_.set_settings_pin(pin, current);
                    if (!self->state_.verify_settings_pin(pin)) return false;
                    self->update_pin_ui();
                    return true;
                },
                i18n::kPinConfirmNew,
                i18n::kPinInvalid
            );
        };
        if (self->state_.has_settings_pin()) {
            self->modal_->open_pin_prompt(
                icons::kLock, theme::col_amber(), i18n::kPinLockCard, i18n::kPinEnterSettings,
                [self, ask_new](const std::string& current) {
                    if (!self->state_.verify_settings_pin(current)) return false;
                    ask_new(current);
                    return true;
                }
            );
        } else {
            ask_new("");
        }
    }, LV_EVENT_CLICKED, this);

    btn_pin_disable_ = theme::make_button(row, i18n::kPinDisableBtn, 0, 44, theme::col_red_dark(), &font_inter_18);
    lv_obj_set_flex_grow(btn_pin_disable_, 1);
    lv_obj_add_event_cb(btn_pin_disable_, [](lv_event_t* e) {
        auto* self = static_cast<SettingsSecurityTab*>(lv_event_get_user_data(e));
        if (!self->modal_) {
            if (self->state_.has_settings_pin()) return;
            self->state_.set_settings_pin("");
            self->update_pin_ui();
            return;
        }
        // Require the current PIN before clearing it.
        self->modal_->open_pin_prompt(
            icons::kLock, theme::col_red(), i18n::kPinLockCard, i18n::kPinEnterSettings,
            [self](const std::string& pin) {
                if (!self->state_.verify_settings_pin(pin)) return false;
                self->state_.set_settings_pin("", pin);
                self->update_pin_ui();
                return true;
            }
        );
    }, LV_EVENT_CLICKED, this);

    update_pin_ui();
}

void SettingsSecurityTab::update_pin_ui() {
    const bool has_pin = state_.has_settings_pin();
    if (lbl_pin_status_) {
        lv_label_set_text(lbl_pin_status_, has_pin ? i18n::kPinLockEnabled : i18n::kPinLockDisabled);
        lv_obj_set_style_text_color(lbl_pin_status_, has_pin ? theme::col_green() : theme::col_text_muted(), 0);
    }
    if (btn_pin_set_) {
        if (auto* l = lv_obj_get_child(btn_pin_set_, 0)) {
            lv_label_set_text(l, has_pin ? i18n::kPinChangeBtn : i18n::kPinSetBtn);
        }
    }
    if (btn_pin_disable_) {
        if (has_pin) lv_obj_remove_flag(btn_pin_disable_, LV_OBJ_FLAG_HIDDEN);
        else         lv_obj_add_flag(btn_pin_disable_, LV_OBJ_FLAG_HIDDEN);
    }
}

} // namespace ui
