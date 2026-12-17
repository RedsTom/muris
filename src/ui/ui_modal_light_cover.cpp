#include "ui_modal_body.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cstdio>

namespace ui {
namespace modal_helpers {

void style_slider(lv_obj_t* slider, lv_color_t accent) {
    lv_obj_set_width(slider, LV_PCT(100));
    lv_obj_set_height(slider, 22);
    lv_obj_set_style_bg_color(slider, theme::col_surface_alt(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(slider, 11, LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, accent, LV_PART_INDICATOR);
    lv_obj_set_style_radius(slider, 11, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, theme::col_text(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 6, LV_PART_KNOB);
}

lv_obj_t* make_preset_btn(lv_obj_t* parent, const char* text, lv_coord_t height) {
    lv_obj_t* btn = theme::make_button(parent, text, 0, height, theme::col_btn(), &font_inter_18);
    lv_obj_set_flex_grow(btn, 1);
    return btn;
}

void wire_slider_drag(
    lv_obj_t* slider,
    bool* dragging_flag,
    std::function<void(int)> on_change,
    std::function<void(int)> on_commit
) {
    struct SliderCtx {
        bool* dragging;
        std::function<void(int)> on_change;
        std::function<void(int)> on_commit;
    };
    auto* ctx = theme::attach_ctx(slider, SliderCtx{dragging_flag, std::move(on_change), std::move(on_commit)});

    lv_obj_add_event_cb(slider, [](lv_event_t* e) {
        auto* c = static_cast<SliderCtx*>(lv_event_get_user_data(e));
        if (c->dragging) *c->dragging = true;
    }, LV_EVENT_PRESSED, ctx);

    lv_obj_add_event_cb(slider, [](lv_event_t* e) {
        auto* c = static_cast<SliderCtx*>(lv_event_get_user_data(e));
        auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
        if (c->on_change) c->on_change(lv_slider_get_value(s));
    }, LV_EVENT_VALUE_CHANGED, ctx);

    lv_obj_add_event_cb(slider, [](lv_event_t* e) {
        auto* c = static_cast<SliderCtx*>(lv_event_get_user_data(e));
        auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
        if (c->dragging) *c->dragging = false;
        if (c->on_commit) c->on_commit(lv_slider_get_value(s));
    }, LV_EVENT_RELEASED, ctx);

    // Ensure dragging state recovers if the touch slides off the slider before release.
    lv_obj_add_event_cb(slider, [](lv_event_t* e) {
        auto* c = static_cast<SliderCtx*>(lv_event_get_user_data(e));
        if (c->dragging) *c->dragging = false;
    }, LV_EVENT_PRESS_LOST, ctx);
}

} // namespace modal_helpers

namespace {

void build_pct_presets(
    lv_obj_t* parent,
    const int* values,
    std::size_t count,
    lv_coord_t height,
    lv_coord_t gap,
    std::function<void(int)> on_select
) {
    lv_obj_t* row = theme::make_row(parent, height, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, gap, 0);

    struct PctCtx {
        int value;
        std::function<void(int)> cb;
    };
    for (std::size_t i = 0; i < count; ++i) {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%d%%", values[i]);
        lv_obj_t* btn = modal_helpers::make_preset_btn(row, buf, height);
        auto* ctx = theme::attach_ctx(btn, PctCtx{values[i], on_select});
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* c = static_cast<PctCtx*>(lv_event_get_user_data(e));
            if (c->cb) c->cb(c->value);
        }, LV_EVENT_CLICKED, ctx);
    }
}

class LightModalBody final : public IDeviceModalBody {
public:
    LightModalBody(lv_obj_t* body, app::AppState& state, std::string entity_id)
        : state_(state), entity_id_(std::move(entity_id)) {
        const auto* target = state_.find_light(entity_id_);
        if (!target) return;

        toggle_btn_ = theme::make_button(
            body,
            target->is_on ? i18n::kLightModalOn : i18n::kLightModalOff,
            LV_PCT(100), 54,
            target->is_on ? theme::col_amber_dark() : theme::col_btn(),
            &font_inter_18
        );
        toggle_lbl_ = lv_obj_get_child(toggle_btn_, 0);
        lv_obj_add_event_cb(toggle_btn_, [](lv_event_t* e) {
            auto* self = static_cast<LightModalBody*>(lv_event_get_user_data(e));
            self->state_.toggle_light(self->entity_id_);
        }, LV_EVENT_CLICKED, this);

        if (target->supports_brightness) {
            lv_obj_t* row = theme::make_row(body, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
            lv_obj_t* lbl = lv_label_create(row);
            lv_label_set_text(lbl, i18n::kBrightness);
            lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);

            val_lbl_ = lv_label_create(row);
            lv_obj_set_style_text_font(val_lbl_, &font_inter_24, 0);
            lv_obj_set_style_text_color(val_lbl_, theme::col_amber(), 0);

            slider_ = lv_slider_create(body);
            lv_slider_set_range(slider_, 0, 100);
            modal_helpers::style_slider(slider_, theme::col_amber());
            modal_helpers::wire_slider_drag(
                slider_,
                &dragging_,
                [this](int val) {
                    char buf[16];
                    std::snprintf(buf, sizeof(buf), "%d%%", val);
                    lv_label_set_text(val_lbl_, buf);
                },
                [this](int val) { state_.set_light_brightness(entity_id_, val); }
            );

            static constexpr int kPcts[] = {25, 50, 75, 100};
            build_pct_presets(body, kPcts, 4, 46, 10, [this](int pct) {
                state_.set_light_brightness(entity_id_, pct);
            });
        }

        if (target->supports_color_temp) {
            lv_obj_t* cct_row = theme::make_row(body, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
            lv_obj_t* lbl = lv_label_create(cct_row);
            lv_label_set_text(lbl, i18n::kColorTemp);
            lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);

            cct_lbl_ = lv_label_create(cct_row);
            lv_obj_set_style_text_font(cct_lbl_, &font_inter_18, 0);
            lv_obj_set_style_text_color(cct_lbl_, theme::col_amber(), 0);

            cct_slider_ = lv_slider_create(body);
            lv_slider_set_range(cct_slider_, target->min_kelvin, target->max_kelvin);
            modal_helpers::style_slider(cct_slider_, theme::col_amber());
            modal_helpers::wire_slider_drag(
                cct_slider_,
                &cct_dragging_,
                [this](int k) {
                    char buf[24];
                    std::snprintf(buf, sizeof(buf), "%d K", k);
                    lv_label_set_text(cct_lbl_, buf);
                },
                [this](int k) { state_.set_light_color_temp(entity_id_, k); }
            );

            lv_obj_t* ends = theme::make_row(body, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
            lv_obj_t* l_warm = lv_label_create(ends);
            lv_label_set_text(l_warm, i18n::kColorTempWarm);
            lv_obj_set_style_text_font(l_warm, &font_inter_18, 0);
            lv_obj_set_style_text_color(l_warm, theme::col_amber(), 0);

            lv_obj_t* l_cool = lv_label_create(ends);
            lv_label_set_text(l_cool, i18n::kColorTempCool);
            lv_obj_set_style_text_font(l_cool, &font_inter_18, 0);
            lv_obj_set_style_text_color(l_cool, theme::col_primary(), 0);
        }

        if (target->supports_rgb) {
            lv_obj_t* c_lbl = lv_label_create(body);
            lv_label_set_text(c_lbl, i18n::kColor);
            lv_obj_set_style_text_font(c_lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(c_lbl, theme::col_text_muted(), 0);

            lv_obj_t* swatches = theme::make_row(body, 44, LV_FLEX_ALIGN_SPACE_BETWEEN);
            lv_obj_set_style_pad_column(swatches, 8, 0);

            struct SwatchDef { int r; int g; int b; };
            static constexpr SwatchDef kSwatches[] = {
                {255, 244, 229}, // Warm white
                {239,  68,  68}, // Red
                {249, 115,  22}, // Orange
                {250, 204,  21}, // Yellow
                { 34, 197,  94}, // Green
                { 56, 189, 248}, // Cyan
                { 59, 130, 246}, // Blue
                {168,  85, 247}, // Purple
            };
            struct SwatchCtx { LightModalBody* self; int r; int g; int b; };
            for (const auto& sw : kSwatches) {
                lv_obj_t* btn = lv_button_create(swatches);
                theme::style_button_no_press_morph(btn);
                lv_obj_set_height(btn, 42);
                lv_obj_set_flex_grow(btn, 1);
                lv_obj_set_style_radius(btn, 10, 0);
                lv_obj_set_style_bg_color(btn, lv_color_make(sw.r, sw.g, sw.b), 0);
                lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
                lv_obj_set_style_border_color(btn, theme::col_border(), 0);
                lv_obj_set_style_border_width(btn, 2, 0);
                lv_obj_set_style_shadow_width(btn, 0, 0);

                auto* ctx = theme::attach_ctx(btn, SwatchCtx{this, sw.r, sw.g, sw.b});
                lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                    auto* c = static_cast<SwatchCtx*>(lv_event_get_user_data(e));
                    c->self->state_.set_light_rgb(c->self->entity_id_, c->r, c->g, c->b);
                }, LV_EVENT_CLICKED, ctx);
            }
        }
    }

    void sync(lv_obj_t* icon_lbl) override {
        const auto* l = state_.find_light(entity_id_);
        if (!l) return;
        if (!last_init_ || last_is_on_ != l->is_on) {
            if (icon_lbl) {
                lv_obj_set_style_text_color(icon_lbl, l->is_on ? theme::col_amber() : theme::col_text_muted(), 0);
            }
            if (toggle_btn_ && toggle_lbl_) {
                lv_obj_set_style_bg_color(toggle_btn_, l->is_on ? theme::col_amber_dark() : theme::col_btn(), 0);
                lv_obj_set_style_text_color(toggle_lbl_, l->is_on ? theme::col_amber() : theme::col_text(), 0);
                lv_label_set_text(toggle_lbl_, l->is_on ? i18n::kLightModalOn : i18n::kLightModalOff);
            }
            last_is_on_ = l->is_on;
        }
        if (slider_ && val_lbl_ && !dragging_) {
            const int pct = l->is_on ? l->brightness_pct : 0;
            if (!last_init_ || pct != last_pct_) {
                lv_slider_set_value(slider_, pct, LV_ANIM_OFF);
                char buf[16];
                std::snprintf(buf, sizeof(buf), "%d%%", pct);
                lv_label_set_text(val_lbl_, buf);
                last_pct_ = pct;
            }
        }
        if (cct_slider_ && cct_lbl_ && !cct_dragging_) {
            const int k = l->color_temp_kelvin > 0 ? l->color_temp_kelvin : 3500;
            if (!last_init_ || k != last_kelvin_) {
                lv_slider_set_value(cct_slider_, k, LV_ANIM_OFF);
                char buf[24];
                std::snprintf(buf, sizeof(buf), "%d K", k);
                lv_label_set_text(cct_lbl_, buf);
                last_kelvin_ = k;
            }
        }
        last_init_ = true;
    }

private:
    app::AppState& state_;
    std::string entity_id_;
    lv_obj_t* toggle_btn_ = nullptr;
    lv_obj_t* toggle_lbl_ = nullptr;
    lv_obj_t* val_lbl_ = nullptr;
    lv_obj_t* slider_ = nullptr;
    bool dragging_ = false;
    lv_obj_t* cct_lbl_ = nullptr;
    lv_obj_t* cct_slider_ = nullptr;
    bool cct_dragging_ = false;
    bool last_init_ = false;
    bool last_is_on_ = false;
    int last_pct_ = -1;
    int last_kelvin_ = -1;
};

class CoverModalBody final : public IDeviceModalBody {
public:
    CoverModalBody(lv_obj_t* body, app::AppState& state, std::string entity_id)
        : state_(state), entity_id_(std::move(entity_id)) {
        lv_obj_t* main_row = theme::make_row(body, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(main_row, 22, 0);

        // Left: Interactive vertical window + shutter slider (top = 100% open, bottom = 0% closed).
        lv_obj_t* win_col = theme::make_col(main_row, 8, LV_FLEX_ALIGN_CENTER);

        slider_ = lv_slider_create(win_col);
        lv_obj_set_size(slider_, 180, 210);
        // Reversed vertical range (lv_slider_set_range(100, 0)): LVGL sets val_reversed=true with
        // value=0 at the TOP and value=100 at the BOTTOM, so slider value represents closure % (100 - open_pct).
        lv_slider_set_range(slider_, 100, 0);
        lv_obj_set_style_clip_corner(slider_, true, 0);

        // Main part = open window glass; indicator (top-down) = descending shutter with bottom handle bar.
        lv_obj_set_style_bg_color(slider_, theme::col_primary(), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(slider_, LV_OPA_20, LV_PART_MAIN);
        lv_obj_set_style_border_color(slider_, theme::col_border(), LV_PART_MAIN);
        lv_obj_set_style_border_width(slider_, 2, LV_PART_MAIN);
        lv_obj_set_style_radius(slider_, 14, LV_PART_MAIN);

        lv_obj_set_style_bg_color(slider_, theme::col_surface_alt(), LV_PART_INDICATOR);
        lv_obj_set_style_bg_opa(slider_, LV_OPA_COVER, LV_PART_INDICATOR);
        lv_obj_set_style_radius(slider_, 0, LV_PART_INDICATOR);
        lv_obj_set_style_border_color(slider_, theme::col_text(), LV_PART_INDICATOR);
        lv_obj_set_style_border_width(slider_, 4, LV_PART_INDICATOR);
        lv_obj_set_style_border_side(slider_, LV_BORDER_SIDE_BOTTOM, LV_PART_INDICATOR);

        // Hide the default square LVGL knob (which spans full slider width on vertical sliders).
        lv_obj_set_style_bg_opa(slider_, LV_OPA_TRANSP, LV_PART_KNOB);
        lv_obj_set_style_border_width(slider_, 0, LV_PART_KNOB);
        lv_obj_set_style_pad_all(slider_, 0, LV_PART_KNOB);

        modal_helpers::wire_slider_drag(
            slider_,
            &dragging_,
            [this](int closure_pct) { update_status_label(100 - closure_pct); },
            [this](int closure_pct) { state_.send_cover_command(entity_id_, app::CoverCommand::SetPosition, 100 - closure_pct); }
        );

        lv_obj_t* hint = lv_label_create(win_col);
        lv_label_set_text(hint, i18n::kCoverDragHint);
        lv_obj_set_style_text_font(hint, &font_inter_18, 0);
        lv_obj_set_style_text_color(hint, theme::col_text_muted(), 0);

        // Right: Clear status + semantic vertical presets (Open / Half / Vent / Closed).
        lv_obj_t* right_col = theme::make_col(main_row, 10, LV_FLEX_ALIGN_START);
        lv_obj_set_flex_grow(right_col, 1);

        val_lbl_ = lv_label_create(right_col);
        lv_obj_set_style_text_font(val_lbl_, &font_inter_24, 0);
        lv_obj_set_style_text_color(val_lbl_, theme::col_primary(), 0);

        struct PresetDef { const char* label; int pct; };
        const PresetDef presets[] = {
            {i18n::kCoverPresetOpen,   100},
            {i18n::kCoverPresetHalf,    50},
            {i18n::kCoverPresetVent,    25},
            {i18n::kCoverPresetClosed,   0},
        };
        struct PresetCtx { CoverModalBody* self; int pct; };
        for (const auto& p : presets) {
            lv_obj_t* btn = theme::make_button(right_col, p.label, LV_PCT(100), 42, theme::col_btn(), &font_inter_18);
            auto* ctx = theme::attach_ctx(btn, PresetCtx{this, p.pct});
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* c = static_cast<PresetCtx*>(lv_event_get_user_data(e));
                c->self->state_.send_cover_command(c->self->entity_id_, app::CoverCommand::SetPosition, c->pct);
            }, LV_EVENT_CLICKED, ctx);
        }

        // Bottom: Open / Stop / Close action bar.
        lv_obj_t* actions = theme::make_row(body, 52, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(actions, 10, 0);
        struct CmdCtx { CoverModalBody* self; app::CoverCommand cmd; };
        auto add_cmd = [&](const char* icon, const char* txt, app::CoverCommand cmd) {
            lv_obj_t* b = theme::make_icon_button(actions, icon, txt, 0, 52, theme::col_btn());
            lv_obj_set_flex_grow(b, 1);
            auto* ctx = theme::attach_ctx(b, CmdCtx{this, cmd});
            lv_obj_add_event_cb(b, [](lv_event_t* e) {
                auto* c = static_cast<CmdCtx*>(lv_event_get_user_data(e));
                c->self->state_.send_cover_command(c->self->entity_id_, c->cmd);
            }, LV_EVENT_CLICKED, ctx);
        };
        add_cmd(icons::kArrowUp,   i18n::kCoverOpen,  app::CoverCommand::Open);
        add_cmd(icons::kStop,      i18n::kCoverStop,  app::CoverCommand::Stop);
        add_cmd(icons::kArrowDown, i18n::kCoverClose, app::CoverCommand::Close);
    }

    void sync(lv_obj_t* /*icon_lbl*/) override {
        const auto* c = state_.find_cover(entity_id_);
        if (!c || !slider_ || !val_lbl_ || dragging_) return;
        if (c->position == last_pos_) return;
        last_pos_ = c->position;
        lv_slider_set_value(slider_, 100 - c->position, LV_ANIM_OFF);
        update_status_label(c->position);
    }

private:
    void update_status_label(int pos) {
        if (!val_lbl_) return;
        if (pos >= 98) {
            lv_label_set_text(val_lbl_, i18n::kCoverStateOpen);
            lv_obj_set_style_text_color(val_lbl_, theme::col_primary(), 0);
        } else if (pos <= 2) {
            lv_label_set_text(val_lbl_, i18n::kCoverStateClosed);
            lv_obj_set_style_text_color(val_lbl_, theme::col_text_muted(), 0);
        } else {
            char buf[32];
            std::snprintf(buf, sizeof(buf), i18n::kCoverStateOpenPctFmt, pos);
            lv_label_set_text(val_lbl_, buf);
            lv_obj_set_style_text_color(val_lbl_, theme::col_primary(), 0);
        }
    }

    app::AppState& state_;
    std::string entity_id_;
    lv_obj_t* val_lbl_ = nullptr;
    lv_obj_t* slider_ = nullptr;
    bool dragging_ = false;
    int last_pos_ = -1;
};

} // namespace

std::unique_ptr<IDeviceModalBody> make_light_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id
) {
    return std::make_unique<LightModalBody>(body, state, entity_id);
}

std::unique_ptr<IDeviceModalBody> make_cover_modal_body(
    lv_obj_t* body, app::AppState& state, const std::string& entity_id
) {
    return std::make_unique<CoverModalBody>(body, state, entity_id);
}

} // namespace ui
