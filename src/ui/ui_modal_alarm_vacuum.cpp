#include "ui_modal_body.hpp"

#include "../app/entity_labels.hpp"
#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_deferred.hpp"
#include "ui_theme.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace ui {
namespace {

constexpr std::size_t kMaxPinLength = 8;

/** @brief Typed keypad key: never identify actions by their translated label text. */
struct PinKey {
    enum class Kind { Digit, Clear, Submit };
    Kind kind = Kind::Digit;
    char digit = '0';
};

/** @brief Configuration of a PIN prompt (subtitle, optional confirmation step, error text). */
struct PinPromptOptions {
    std::string subtitle;
    const char* confirm_subtitle = nullptr;
    const char* error_text = nullptr;
};

class PinPromptModalBody final : public IDeviceModalBody {
public:
    PinPromptModalBody(
        lv_obj_t* body,
        std::function<bool(const std::string&)> on_submit,
        std::function<void()> on_close,
        std::function<void(const char*)> set_subtitle,
        PinPromptOptions options
    ) : on_submit_(std::move(on_submit)),
        on_close_(std::move(on_close)),
        set_subtitle_(std::move(set_subtitle)),
        options_(std::move(options)) {
        lv_obj_t* pin_box = lv_obj_create(body);
        theme::style_card(pin_box);
        lv_obj_set_style_bg_color(pin_box, theme::col_surface_alt(), 0);
        lv_obj_set_style_radius(pin_box, 12, 0);
        lv_obj_set_width(pin_box, LV_PCT(100));
        lv_obj_set_height(pin_box, 58);

        pin_lbl_ = lv_label_create(pin_box);
        lv_obj_set_style_text_font(pin_lbl_, &font_inter_32, 0);
        lv_obj_set_style_text_color(pin_lbl_, theme::col_text(), 0);
        lv_obj_center(pin_lbl_);
        update_pin_display();

        err_lbl_ = lv_label_create(body);
        lv_label_set_text(err_lbl_, i18n::kPinWrong);
        lv_obj_set_style_text_font(err_lbl_, &font_inter_18, 0);
        lv_obj_set_style_text_color(err_lbl_, theme::col_red(), 0);
        lv_obj_add_flag(err_lbl_, LV_OBJ_FLAG_HIDDEN);

        struct KeyCtx {
            PinPromptModalBody* self;
            PinKey key;
        };

        static constexpr const char* kDigitLabels[] = {
            "0", "1", "2", "3", "4", "5", "6", "7", "8", "9"
        };

        for (int r = 0; r < 4; ++r) {
            lv_obj_t* row = theme::make_row(body, 56, LV_FLEX_ALIGN_START);
            lv_obj_set_style_pad_column(row, 10, 0);
            for (int c = 0; c < 3; ++c) {
                PinKey key;
                if (r == 3 && c == 0) {
                    key = PinKey{PinKey::Kind::Clear, 0};
                } else if (r == 3 && c == 2) {
                    key = PinKey{PinKey::Kind::Submit, 0};
                } else {
                    const char digit = (r == 3) ? '0' : static_cast<char>('1' + r * 3 + c);
                    key = PinKey{PinKey::Kind::Digit, digit};
                }
                const bool is_ok = (key.kind == PinKey::Kind::Submit);
                const bool is_clr = (key.kind == PinKey::Kind::Clear);
                lv_color_t bg = is_ok ? theme::col_green_dark()
                              : (is_clr ? theme::col_surface_alt() : theme::col_btn());
                lv_color_t fg = is_ok ? theme::col_green()
                              : (is_clr ? theme::col_text_muted() : theme::col_text());

                lv_obj_t* btn = is_ok
                    ? theme::make_button(row, icons::kCheck, 0, 56, bg, &font_lucide_22)
                    : (is_clr
                        ? theme::make_button(row, icons::kDelete, 0, 56, bg, &font_lucide_22)
                        : theme::make_button(row, kDigitLabels[key.digit - '0'], 0, 56, bg, &font_inter_24));
                lv_obj_set_flex_grow(btn, 1);
                if (auto* lbl = lv_obj_get_child(btn, 0)) lv_obj_set_style_text_color(lbl, fg, 0);

                auto* ctx = theme::attach_ctx(btn, KeyCtx{this, key});
                lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                    auto* kctx = static_cast<KeyCtx*>(lv_event_get_user_data(e));
                    kctx->self->on_key(kctx->key);
                }, LV_EVENT_CLICKED, ctx);
            }
        }
    }

    void sync(lv_obj_t* /*icon_lbl*/) override {}

private:
    void on_key(const PinKey& key) {
        if (submit_pending_) return;
        hide_error();
        if (key.kind == PinKey::Kind::Clear) {
            if (!pin_code_.empty()) pin_code_.pop_back();
            update_pin_display();
        } else if (key.kind == PinKey::Kind::Submit) {
            if (pin_code_.empty()) return;
            if (options_.confirm_subtitle && !confirm_step_) {
                // First entry accepted: ask for the same PIN again.
                first_code_ = pin_code_;
                pin_code_.clear();
                confirm_step_ = true;
                update_pin_display();
                if (set_subtitle_) set_subtitle_(options_.confirm_subtitle);
                return;
            }
            if (options_.confirm_subtitle && pin_code_ != first_code_) {
                restart_flow();
                show_error(i18n::kPinMismatch);
                return;
            }
            submit_pending_ = true;
            // Run the callback outside the key event: it may rebuild or delete this body.
            submit_deferred_.schedule([this] { run_submit(); });
        } else if (pin_code_.size() < kMaxPinLength) {
            pin_code_ += key.digit;
            update_pin_display();
        }
    }

    void run_submit() {
        // Local copies: the callbacks can delete this body while they run.
        const auto on_submit = on_submit_;
        const auto on_close = on_close_;
        const std::string pin = pin_code_;
        const bool accepted = on_submit ? on_submit(pin) : true;
        if (accepted) {
            if (on_close) on_close();
            return;
        }
        restart_flow();
        show_error(options_.error_text ? options_.error_text : i18n::kPinWrong);
    }

    /** @brief Clear the entered PIN and return to the first entry step. */
    void restart_flow() {
        pin_code_.clear();
        first_code_.clear();
        confirm_step_ = false;
        submit_pending_ = false;
        update_pin_display();
        if (set_subtitle_) set_subtitle_(options_.subtitle.c_str());
    }

    void show_error(const char* text) {
        if (!err_lbl_) return;
        lv_label_set_text(err_lbl_, text);
        lv_obj_remove_flag(err_lbl_, LV_OBJ_FLAG_HIDDEN);
    }

    void hide_error() {
        if (err_lbl_ && !lv_obj_has_flag(err_lbl_, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_add_flag(err_lbl_, LV_OBJ_FLAG_HIDDEN);
        }
    }

    void update_pin_display() {
        if (!pin_lbl_) return;
        const bool empty = pin_code_.empty();
        std::string text = "_ _ _ _";
        if (!empty) {
            text.clear();
            text.reserve(pin_code_.size() * 2 + 1);
            for (std::size_t i = 0; i < pin_code_.size(); ++i) {
                if (i > 0) text += " ";
                text += "•";
            }
        }
        if (last_pin_text_ == text && last_pin_empty_ == empty) return;
        lv_label_set_text(pin_lbl_, text.c_str());
        if (last_pin_empty_ != empty) {
            lv_obj_set_style_text_color(pin_lbl_, empty ? theme::col_text_muted() : theme::col_text(), 0);
        }
        last_pin_text_ = std::move(text);
        last_pin_empty_ = empty;
    }

    std::function<bool(const std::string&)> on_submit_;
    std::function<void()> on_close_;
    std::function<void(const char*)> set_subtitle_;
    PinPromptOptions options_;
    Deferred submit_deferred_;
    std::string pin_code_;
    std::string first_code_;
    bool confirm_step_ = false;
    bool submit_pending_ = false;
    std::string last_pin_text_;
    bool last_pin_empty_ = false;
    lv_obj_t* pin_lbl_ = nullptr;
    lv_obj_t* err_lbl_ = nullptr;
};

class VacuumModalBody final : public IDeviceModalBody {
public:
    VacuumModalBody(
        lv_obj_t* body,
        app::AppState& state,
        std::string entity_id,
        std::function<void()> on_close
    ) : state_(state), entity_id_(std::move(entity_id)), on_close_(std::move(on_close)) {
        status_lbl_ = lv_label_create(body);
        lv_obj_set_style_text_font(status_lbl_, &font_inter_18, 0);
        lv_obj_set_style_text_color(status_lbl_, theme::col_text_muted(), 0);

        lv_obj_t* actions = theme::make_row(body, 48, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(actions, 10, 0);
        struct VacAct { const char* icon; const char* label; const char* service; };
        const VacAct acts[] = {
            {icons::kPlay, i18n::kVacStart, "start"},
            {icons::kPause, i18n::kVacPause, "pause"},
            {icons::kHome, i18n::kVacDock,  "return_to_base"},
        };
        struct ActCtx { VacuumModalBody* self; const char* service; };
        for (const auto& a : acts) {
            lv_obj_t* b = theme::make_icon_button(actions, a.icon, a.label, 0, 48, theme::col_btn());
            lv_obj_set_flex_grow(b, 1);
            auto* ctx = theme::attach_ctx(b, ActCtx{this, a.service});
            lv_obj_add_event_cb(b, [](lv_event_t* e) {
                auto* c = static_cast<ActCtx*>(lv_event_get_user_data(e));
                c->self->state_.send_vacuum_command(c->self->entity_id_, c->service);
            }, LV_EVENT_CLICKED, ctx);
        }

        if (!state_.areas().empty()) {
            lv_obj_t* r_title = lv_label_create(body);
            lv_label_set_text(r_title, i18n::kVacRoomsTitle);
            lv_obj_set_style_text_font(r_title, &font_inter_18, 0);
            lv_obj_set_style_text_color(r_title, theme::col_text_muted(), 0);

            lv_obj_t* rooms_wrap = theme::make_wrap_row(body, 8);
            struct RoomCtx { VacuumModalBody* self; std::string area_id; };
            for (const auto& area : state_.areas()) {
                if (area.area_id == app::kUnassignedAreaId || area.name.empty()) continue;
                lv_obj_t* btn = theme::make_button(rooms_wrap, area.name.c_str(), LV_SIZE_CONTENT, 42, theme::col_btn(), &font_inter_18);
                lv_obj_set_style_pad_hor(btn, 16, 0);
                auto* ctx = theme::attach_ctx(btn, RoomCtx{this, area.area_id});
                lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                    auto* c = static_cast<RoomCtx*>(lv_event_get_user_data(e));
                    auto* b = static_cast<lv_obj_t*>(lv_event_get_target(e));
                    auto& sel = c->self->selected_rooms_;
                    auto it = std::find(sel.begin(), sel.end(), c->area_id);
                    if (it != sel.end()) {
                        sel.erase(it);
                        lv_obj_set_style_bg_color(b, theme::col_btn(), 0);
                        lv_obj_set_style_border_color(b, theme::col_border(), 0);
                    } else {
                        sel.push_back(c->area_id);
                        lv_obj_set_style_bg_color(b, theme::col_btn_active(), 0);
                        lv_obj_set_style_border_color(b, theme::col_primary(), 0);
                    }
                }, LV_EVENT_CLICKED, ctx);
            }

            lv_obj_t* go_btn = theme::make_icon_button(
                body, icons::kCheck, i18n::kVacCleanRoomsBtn, LV_PCT(100), 48, theme::col_green_dark());
            lv_obj_add_event_cb(go_btn, [](lv_event_t* e) {
                auto* self = static_cast<VacuumModalBody*>(lv_event_get_user_data(e));
                if (!self->selected_rooms_.empty()) {
                    self->state_.clean_vacuum_rooms(self->entity_id_, self->selected_rooms_);
                    if (self->on_close_) self->on_close_();
                }
            }, LV_EVENT_CLICKED, this);
        }
    }

    void sync(lv_obj_t* /*icon_lbl*/) override {
        const auto* v = state_.find_vacuum(entity_id_);
        if (!v || !status_lbl_) return;

        const std::string st = app::vacuum_state_label(v->state, true);
        char buf[96];
        if (v->battery_level >= 0) {
            std::snprintf(buf, sizeof(buf), i18n::kVacStateBatFmt, st.c_str(), v->battery_level);
        } else {
            std::snprintf(buf, sizeof(buf), i18n::kVacStateFmt, st.c_str());
        }
        if (last_status_text_ != buf) {
            lv_label_set_text(status_lbl_, buf);
            last_status_text_ = buf;
        }
    }

private:
    app::AppState& state_;
    std::string entity_id_;
    std::function<void()> on_close_;
    std::vector<std::string> selected_rooms_; ///< selected area_ids (stable identifiers)
    lv_obj_t* status_lbl_ = nullptr;
    std::string last_status_text_;
};

} // namespace

std::unique_ptr<IDeviceModalBody> make_alarm_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id, std::function<void()> on_close
) {
    return std::make_unique<PinPromptModalBody>(
        body,
        [&state, entity_id](const std::string& pin) {
            if (state.conn_state() != ha::HaConnState::Connected) {
                return false; // stay open and show an error when HA is offline
            }
            state.send_alarm_command(entity_id, "alarm_disarm", pin);
            return true;
        },
        std::move(on_close),
        [](const char*) {},
        PinPromptOptions{}
    );
}

std::unique_ptr<IDeviceModalBody> make_pin_prompt_modal_body(
    lv_obj_t* body,
    std::function<bool(const std::string&)> on_submit,
    std::function<void()> on_close,
    std::function<void(const char*)> set_subtitle,
    const char* subtitle,
    const char* confirm_subtitle,
    const char* error_text
) {
    PinPromptOptions options;
    options.subtitle = subtitle ? subtitle : "";
    options.confirm_subtitle = confirm_subtitle;
    options.error_text = error_text;
    return std::make_unique<PinPromptModalBody>(
        body, std::move(on_submit), std::move(on_close), std::move(set_subtitle), std::move(options));
}

std::unique_ptr<IDeviceModalBody> make_vacuum_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id, std::function<void()> on_close
) {
    return std::make_unique<VacuumModalBody>(body, state, entity_id, std::move(on_close));
}

} // namespace ui
