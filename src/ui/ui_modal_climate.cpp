#include "ui_modal_body.hpp"

#include "../app/entity_labels.hpp"
#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace ui {
namespace {

class ClimateModalBody final : public IDeviceModalBody {
public:
    ClimateModalBody(lv_obj_t* body, app::AppState& state, std::string entity_id)
        : state_(state), entity_id_(std::move(entity_id)) {
        const auto* target = state_.find_climate(entity_id_);
        if (!target) return;

        lv_obj_t* row = theme::make_row(body, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);

        current_lbl_ = lv_label_create(row);
        lv_obj_set_style_text_font(current_lbl_, &font_inter_18, 0);
        lv_obj_set_style_text_color(current_lbl_, theme::col_text_muted(), 0);

        target_lbl_ = lv_label_create(row);
        lv_obj_set_style_text_font(target_lbl_, &font_inter_32, 0);
        lv_obj_set_style_text_color(target_lbl_, theme::col_amber(), 0);

        // LVGL sliders use integer steps; encode temperature in 0.5°C increments (* 2).
        slider_ = lv_slider_create(body);
        const int min_half = static_cast<int>(std::round(target->min_temp * 2.0f));
        int max_half = static_cast<int>(std::round(target->max_temp * 2.0f));
        if (max_half <= min_half) max_half = min_half + 20;
        lv_slider_set_range(slider_, min_half, max_half);
        modal_helpers::style_slider(slider_, theme::col_amber());
        modal_helpers::wire_slider_drag(
            slider_,
            &dragging_,
            [this](int val_half) {
                char buf[24];
                std::snprintf(buf, sizeof(buf), "%.1f°C", static_cast<float>(val_half) * 0.5f);
                lv_label_set_text(target_lbl_, buf);
            },
            [this](int val_half) {
                state_.set_climate_temp(entity_id_, static_cast<float>(val_half) * 0.5f);
            }
        );

        build_mode_buttons(body, *target);
        build_preset_buttons(body, *target);
    }

    void sync(lv_obj_t* /*icon_lbl*/) override {
        const auto* cl = state_.find_climate(entity_id_);
        if (!cl) return;

        if (current_lbl_) {
            char buf[48];
            std::snprintf(buf, sizeof(buf), i18n::kCurrentTempUnitFmt, cl->current_temp, "°C");
            if (last_current_text_ != buf) {
                lv_label_set_text(current_lbl_, buf);
                last_current_text_ = buf;
            }
        }
        if (slider_ && target_lbl_ && !dragging_) {
            const int target_half = static_cast<int>(std::round(cl->target_temp * 2.0f));
            char buf[24];
            std::snprintf(buf, sizeof(buf), "%.1f°C", cl->target_temp);
            if (target_half != last_target_half_) {
                lv_slider_set_value(slider_, target_half, LV_ANIM_OFF);
                last_target_half_ = target_half;
            }
            if (last_target_text_ != buf) {
                lv_label_set_text(target_lbl_, buf);
                last_target_text_ = buf;
            }
        }
        if (!last_modes_init_ || last_hvac_mode_ != cl->hvac_mode) {
            for (const auto& b : hvac_btns_) {
                const bool active = (b.key == cl->hvac_mode);
                const bool is_heat = (b.key == "heat");
                const bool is_cool = (b.key == "cool");
                lv_color_t bg = active ? (is_heat ? theme::col_amber_dark() : theme::col_btn_active()) : theme::col_btn();
                lv_color_t bd = active ? (is_heat ? theme::col_amber() : (is_cool ? theme::col_primary() : theme::col_text_muted())) : theme::col_border();
                lv_color_t fg = active ? (is_heat ? theme::col_amber() : (is_cool ? theme::col_primary() : theme::col_text())) : theme::col_text_muted();
                lv_obj_set_style_bg_color(b.btn, bg, 0);
                lv_obj_set_style_border_color(b.btn, bd, 0);
                if (b.lbl) lv_obj_set_style_text_color(b.lbl, fg, 0);
            }
            last_hvac_mode_ = cl->hvac_mode;
        }
        if (!last_modes_init_ || last_preset_mode_ != cl->preset_mode) {
            for (const auto& b : preset_btns_) {
                const bool active = (b.key == cl->preset_mode);
                lv_obj_set_style_bg_color(b.btn, active ? theme::col_btn_active() : theme::col_btn(), 0);
                lv_obj_set_style_border_color(b.btn, active ? theme::col_primary() : theme::col_border(), 0);
                if (b.lbl) lv_obj_set_style_text_color(b.lbl, active ? theme::col_primary() : theme::col_text_muted(), 0);
            }
            last_preset_mode_ = cl->preset_mode;
        }
        last_modes_init_ = true;
    }

private:
    struct ModeBtn {
        std::string key;
        lv_obj_t* btn = nullptr;
        lv_obj_t* lbl = nullptr;
    };

    void build_mode_buttons(lv_obj_t* body, const app::ClimateEntity& target) {
        lv_obj_t* modes_lbl = lv_label_create(body);
        lv_label_set_text(modes_lbl, i18n::kMode);
        lv_obj_set_style_text_font(modes_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(modes_lbl, theme::col_text_muted(), 0);

        lv_obj_t* wrap = theme::make_wrap_row(body, 8);
        std::vector<std::string> h_modes = target.hvac_modes;
        if (h_modes.empty()) h_modes = {"off", "heat"};

        struct Ctx { ClimateModalBody* self; std::string mode; };
        for (const auto& m : h_modes) {
            const std::string label = app::hvac_mode_label(m);
            lv_obj_t* btn = theme::make_button(wrap, label.c_str(), LV_SIZE_CONTENT, 44, theme::col_btn(), &font_inter_18);
            lv_obj_set_style_pad_hor(btn, 16, 0);
            auto* ctx = theme::attach_ctx(btn, Ctx{this, m});
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* c = static_cast<Ctx*>(lv_event_get_user_data(e));
                c->self->state_.set_climate_hvac_mode(c->self->entity_id_, c->mode);
            }, LV_EVENT_CLICKED, ctx);
            hvac_btns_.push_back(ModeBtn{m, btn, lv_obj_get_child(btn, 0)});
        }
    }

    void build_preset_buttons(lv_obj_t* body, const app::ClimateEntity& target) {
        if (target.preset_modes.empty()) return;

        lv_obj_t* p_lbl = lv_label_create(body);
        lv_label_set_text(p_lbl, i18n::kPreset);
        lv_obj_set_style_text_font(p_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(p_lbl, theme::col_text_muted(), 0);

        lv_obj_t* wrap = theme::make_wrap_row(body, 8);
        struct Ctx { ClimateModalBody* self; std::string preset; };
        for (const auto& p : target.preset_modes) {
            const std::string label = app::preset_mode_label(p);
            lv_obj_t* btn = theme::make_button(wrap, label.c_str(), LV_SIZE_CONTENT, 42, theme::col_btn(), &font_inter_18);
            lv_obj_set_style_pad_hor(btn, 14, 0);
            auto* ctx = theme::attach_ctx(btn, Ctx{this, p});
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* c = static_cast<Ctx*>(lv_event_get_user_data(e));
                c->self->state_.set_climate_preset_mode(c->self->entity_id_, c->preset);
            }, LV_EVENT_CLICKED, ctx);
            preset_btns_.push_back(ModeBtn{p, btn, lv_obj_get_child(btn, 0)});
        }
    }

    app::AppState& state_;
    std::string entity_id_;
    lv_obj_t* current_lbl_ = nullptr;
    lv_obj_t* target_lbl_ = nullptr;
    lv_obj_t* slider_ = nullptr;
    std::vector<ModeBtn> hvac_btns_;
    std::vector<ModeBtn> preset_btns_;
    bool dragging_ = false;
    std::string last_current_text_;
    std::string last_target_text_;
    int last_target_half_ = -9999;
    std::string last_hvac_mode_;
    std::string last_preset_mode_;
    bool last_modes_init_ = false;
};

} // namespace

std::unique_ptr<IDeviceModalBody> make_climate_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id
) {
    return std::make_unique<ClimateModalBody>(body, state, entity_id);
}

} // namespace ui
