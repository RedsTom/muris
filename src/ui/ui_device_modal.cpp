#include "ui_device_modal.hpp"
#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ui {

namespace {

void style_modal_slider(lv_obj_t* slider, lv_color_t accent) {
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

lv_obj_t* make_preset_btn(lv_obj_t* parent, const char* text, lv_coord_t height = 46) {
    lv_obj_t* btn = theme::make_button(parent, text, 0, height, theme::col_btn(), &font_inter_18);
    lv_obj_set_flex_grow(btn, 1);
    return btn;
}

const char* translate_hvac_mode(const std::string& m) {
    if (m == "off")       return i18n::kModeOff;
    if (m == "heat")      return i18n::kModeHeat;
    if (m == "cool")      return i18n::kModeCool;
    if (m == "heat_cool" || m == "auto") return i18n::kModeAuto;
    if (m == "dry")       return i18n::kModeDry;
    if (m == "fan_only")  return i18n::kModeFan;
    return m.c_str();
}

const char* translate_preset_mode(const std::string& p) {
    if (p == "none")     return i18n::kPresetNone;
    if (p == "eco")      return i18n::kPresetEco;
    if (p == "comfort")  return i18n::kPresetComfort;
    if (p == "boost")    return i18n::kPresetBoost;
    if (p == "away")     return i18n::kPresetAway;
    if (p == "sleep")    return i18n::kPresetSleep;
    if (p == "home")     return i18n::kPresetHome;
    if (p == "activity") return i18n::kPresetActivity;
    return p.c_str();
}

} // namespace

DeviceDetailModal::DeviceDetailModal(lv_obj_t* parent, app::AppState& state) : state_(state) {
    overlay_ = lv_obj_create(parent);
    lv_obj_set_size(overlay_, theme::kScreenWidth, theme::kScreenHeight);
    lv_obj_set_pos(overlay_, 0, 0);
    lv_obj_set_style_bg_color(overlay_, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(overlay_, LV_OPA_70, 0);
    lv_obj_set_style_border_width(overlay_, 0, 0);
    lv_obj_set_style_radius(overlay_, 0, 0);
    lv_obj_set_style_pad_all(overlay_, 0, 0);
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(overlay_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_add_event_cb(overlay_, [](lv_event_t* e) {
        auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
        if (lv_event_get_target(e) == self->overlay_) {
            self->close();
        }
    }, LV_EVENT_CLICKED, this);

    dialog_ = lv_obj_create(overlay_);
    theme::style_card(dialog_);
    lv_obj_set_style_radius(dialog_, 20, 0);
    lv_obj_set_width(dialog_, 560);
    lv_obj_set_height(dialog_, LV_SIZE_CONTENT);
    lv_obj_center(dialog_);
    lv_obj_set_style_pad_all(dialog_, 24, 0);
    lv_obj_set_flex_flow(dialog_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(dialog_, 18, 0);
    lv_obj_add_flag(dialog_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(dialog_, LV_OBJ_FLAG_SCROLLABLE);

    // Header
    lv_obj_t* header = theme::make_row(dialog_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(header, 12, 0);

    lv_obj_t* title_wrap = theme::make_row(header, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(title_wrap, 12, 0);
    lv_obj_set_flex_grow(title_wrap, 1);

    icon_lbl_ = lv_label_create(title_wrap);
    lv_obj_set_style_text_font(icon_lbl_, &font_feather_22, 0);
    lv_obj_set_style_text_color(icon_lbl_, theme::col_primary(), 0);

    lv_obj_t* text_col = lv_obj_create(title_wrap);
    lv_obj_set_size(text_col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(text_col, 1);
    lv_obj_set_style_bg_opa(text_col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(text_col, 0, 0);
    lv_obj_set_style_pad_all(text_col, 0, 0);
    lv_obj_set_flex_flow(text_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(text_col, 2, 0);
    lv_obj_remove_flag(text_col, LV_OBJ_FLAG_SCROLLABLE);

    title_lbl_ = lv_label_create(text_col);
    lv_obj_set_style_text_font(title_lbl_, &font_inter_24, 0);
    lv_obj_set_style_text_color(title_lbl_, theme::col_text(), 0);
    lv_label_set_long_mode(title_lbl_, LV_LABEL_LONG_DOT);
    lv_obj_set_width(title_lbl_, LV_PCT(100));

    subtitle_lbl_ = lv_label_create(text_col);
    lv_obj_set_style_text_font(subtitle_lbl_, &font_inter_18, 0);
    lv_obj_set_style_text_color(subtitle_lbl_, theme::col_text_muted(), 0);

    lv_obj_t* close_btn = theme::make_button(header, i18n::kClose, 104, 42, theme::col_btn(), &font_inter_18);
    lv_obj_set_style_text_color(lv_obj_get_child(close_btn, 0), theme::col_text_muted(), 0);
    lv_obj_add_event_cb(close_btn, [](lv_event_t* e) {
        static_cast<DeviceDetailModal*>(lv_event_get_user_data(e))->close();
    }, LV_EVENT_CLICKED, this);

    body_ = lv_obj_create(dialog_);
    lv_obj_set_width(body_, LV_PCT(100));
    lv_obj_set_height(body_, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(body_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(body_, 0, 0);
    lv_obj_set_style_pad_all(body_, 0, 0);
    lv_obj_set_flex_flow(body_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body_, 14, 0);
    lv_obj_remove_flag(body_, LV_OBJ_FLAG_SCROLLABLE);
}

bool DeviceDetailModal::is_open() const {
    return overlay_ && !lv_obj_has_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
}

void DeviceDetailModal::close() {
    mode_ = Mode::None;
    entity_id_.clear();
    pin_code_.clear();
    selected_rooms_.clear();
    slider_dragging_ = false;
    if (overlay_) {
        lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    }
}

void DeviceDetailModal::begin_open(Mode mode, const std::string& entity_id, const char* icon,
                                   const std::string& title, const std::string& subtitle) {
    mode_ = mode;
    entity_id_ = entity_id;
    slider_dragging_ = false;
    primary_val_lbl_ = nullptr;
    secondary_val_lbl_ = nullptr;
    slider_ = nullptr;
    toggle_btn_ = nullptr;
    toggle_lbl_ = nullptr;
    pin_lbl_ = nullptr;
    climate_hvac_btns_.clear();
    climate_preset_btns_.clear();

    lv_label_set_text(icon_lbl_, icon);
    lv_label_set_text(title_lbl_, title.c_str());
    lv_label_set_text(subtitle_lbl_, subtitle.c_str());
    lv_obj_clean(body_);

    lv_obj_remove_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(overlay_);
}

void DeviceDetailModal::open_light(const std::string& entity_id) {
    for (const auto& l : state_.lights()) {
        if (l.entity_id == entity_id) {
            const char* ico = (l.domain == "light") ? icons::kSun : icons::kBolt;
            begin_open(Mode::Light, entity_id, ico, l.name, state_.area_name(l.area_id));
            lv_obj_set_style_text_color(icon_lbl_, l.is_on ? theme::col_amber() : theme::col_text_muted(), 0);
            build_light_body();
            return;
        }
    }
}

void DeviceDetailModal::open_cover(const std::string& entity_id) {
    for (const auto& c : state_.covers()) {
        if (c.entity_id == entity_id) {
            begin_open(Mode::Cover, entity_id, icons::kSliders, c.name, state_.area_name(c.area_id));
            lv_obj_set_style_text_color(icon_lbl_, theme::col_primary(), 0);
            build_cover_body();
            return;
        }
    }
}

void DeviceDetailModal::open_climate(const std::string& entity_id) {
    for (const auto& cl : state_.climates()) {
        if (cl.entity_id == entity_id) {
            begin_open(Mode::Climate, entity_id, icons::kThermometer, cl.name, state_.area_name(cl.area_id));
            lv_obj_set_style_text_color(icon_lbl_, theme::col_amber(), 0);
            build_climate_body();
            return;
        }
    }
}

void DeviceDetailModal::open_alarm_pin(const std::string& entity_id) {
    for (const auto& a : state_.alarms()) {
        if (a.entity_id == entity_id) {
            pin_code_.clear();
            begin_open(Mode::AlarmPin, entity_id, icons::kShield, a.name, i18n::kAlarmEnterPin);
            lv_obj_set_style_text_color(icon_lbl_, theme::col_green(), 0);
            build_alarm_pin_body();
            return;
        }
    }
}

void DeviceDetailModal::open_vacuum(const std::string& entity_id) {
    for (const auto& v : state_.vacuums()) {
        if (v.entity_id == entity_id) {
            selected_rooms_.clear();
            begin_open(Mode::Vacuum, entity_id, icons::kBolt, v.name, state_.area_name(v.area_id));
            lv_obj_set_style_text_color(icon_lbl_, theme::col_primary(), 0);
            build_vacuum_body();
            return;
        }
    }
}

void DeviceDetailModal::build_light_body() {
    const app::LightEntity* target = nullptr;
    for (const auto& l : state_.lights()) {
        if (l.entity_id == entity_id_) {
            target = &l;
            break;
        }
    }
    if (!target) {
        close();
        return;
    }

    toggle_btn_ = theme::make_button(
        body_,
        target->is_on ? i18n::kLightModalOn : i18n::kLightModalOff,
        LV_PCT(100),
        54,
        target->is_on ? theme::col_amber_dark() : theme::col_btn(),
        &font_inter_18
    );
    toggle_lbl_ = lv_obj_get_child(toggle_btn_, 0);
    lv_obj_set_style_text_color(toggle_lbl_, target->is_on ? theme::col_amber() : theme::col_text(), 0);
    lv_obj_add_event_cb(toggle_btn_, [](lv_event_t* e) {
        auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
        self->state_.toggle_light(self->entity_id_);
    }, LV_EVENT_CLICKED, this);

    if (target->supports_brightness) {
        lv_obj_t* row = theme::make_row(body_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);

        lv_obj_t* lbl = lv_label_create(row);
        lv_label_set_text(lbl, i18n::kBrightness);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);

        primary_val_lbl_ = lv_label_create(row);
        lv_obj_set_style_text_font(primary_val_lbl_, &font_inter_24, 0);
        lv_obj_set_style_text_color(primary_val_lbl_, theme::col_amber(), 0);

        slider_ = lv_slider_create(body_);
        lv_slider_set_range(slider_, 0, 100);
        style_modal_slider(slider_, theme::col_amber());

        lv_obj_add_event_cb(slider_, [](lv_event_t* e) {
            auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
            lv_event_code_t code = lv_event_get_code(e);
            int val = lv_slider_get_value(self->slider_);
            if (code == LV_EVENT_PRESSED) {
                self->slider_dragging_ = true;
            } else if (code == LV_EVENT_VALUE_CHANGED) {
                char buf[16];
                std::snprintf(buf, sizeof(buf), "%d%%", val);
                lv_label_set_text(self->primary_val_lbl_, buf);
            } else if (code == LV_EVENT_RELEASED) {
                self->slider_dragging_ = false;
                self->state_.set_light_brightness(self->entity_id_, val);
            }
        }, LV_EVENT_ALL, this);

        lv_obj_t* presets = theme::make_row(body_, 46, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(presets, 10, 0);
        static constexpr int kPcts[] = {25, 50, 75, 100};
        for (int pct : kPcts) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "%d%%", pct);
            lv_obj_t* btn = make_preset_btn(presets, buf);
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
                const char* txt = lv_label_get_text(lv_obj_get_child(static_cast<lv_obj_t*>(lv_event_get_target(e)), 0));
                int val = std::atoi(txt);
                self->state_.set_light_brightness(self->entity_id_, val);
            }, LV_EVENT_CLICKED, this);
        }
    }
    sync();
}

void DeviceDetailModal::build_cover_body() {
    lv_obj_t* row = theme::make_row(body_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);

    lv_obj_t* lbl = lv_label_create(row);
    lv_label_set_text(lbl, i18n::kPosition);
    lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);

    primary_val_lbl_ = lv_label_create(row);
    lv_obj_set_style_text_font(primary_val_lbl_, &font_inter_24, 0);
    lv_obj_set_style_text_color(primary_val_lbl_, theme::col_primary(), 0);

    slider_ = lv_slider_create(body_);
    lv_slider_set_range(slider_, 0, 100);
    style_modal_slider(slider_, theme::col_primary());

    lv_obj_add_event_cb(slider_, [](lv_event_t* e) {
        auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
        lv_event_code_t code = lv_event_get_code(e);
        int val = lv_slider_get_value(self->slider_);
        if (code == LV_EVENT_PRESSED) {
            self->slider_dragging_ = true;
        } else if (code == LV_EVENT_VALUE_CHANGED) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%d%%", val);
            lv_label_set_text(self->primary_val_lbl_, buf);
        } else if (code == LV_EVENT_RELEASED) {
            self->slider_dragging_ = false;
            self->state_.send_cover_command(self->entity_id_, app::CoverCommand::SetPosition, val);
        }
    }, LV_EVENT_ALL, this);

    lv_obj_t* presets = theme::make_row(body_, 44, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(presets, 8, 0);
    static constexpr int kPcts[] = {0, 25, 50, 75, 100};
    for (int pct : kPcts) {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%d%%", pct);
        lv_obj_t* btn = make_preset_btn(presets, buf, 44);
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
            const char* txt = lv_label_get_text(lv_obj_get_child(static_cast<lv_obj_t*>(lv_event_get_target(e)), 0));
            self->state_.send_cover_command(self->entity_id_, app::CoverCommand::SetPosition, std::atoi(txt));
        }, LV_EVENT_CLICKED, this);
    }

    lv_obj_t* actions = theme::make_row(body_, 52, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(actions, 10, 0);
    auto add_cmd = [&](const char* icon, const char* txt, app::CoverCommand cmd) {
        lv_obj_t* b = theme::make_icon_button(actions, icon, txt, 0, 52, theme::col_btn());
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_user_data(b, reinterpret_cast<void*>(static_cast<intptr_t>(cmd)));
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
            auto c = static_cast<app::CoverCommand>(
                reinterpret_cast<intptr_t>(lv_obj_get_user_data(static_cast<lv_obj_t*>(lv_event_get_target(e)))));
            self->state_.send_cover_command(self->entity_id_, c);
        }, LV_EVENT_CLICKED, this);
    };
    add_cmd(icons::kArrowUp, i18n::kCoverOpen, app::CoverCommand::Open);
    add_cmd(icons::kStop, i18n::kCoverStop, app::CoverCommand::Stop);
    add_cmd(icons::kArrowDown, i18n::kCoverClose, app::CoverCommand::Close);

    sync();
}

void DeviceDetailModal::build_climate_body() {
    const app::ClimateEntity* target = nullptr;
    for (const auto& cl : state_.climates()) {
        if (cl.entity_id == entity_id_) {
            target = &cl;
            break;
        }
    }
    if (!target) {
        close();
        return;
    }

    lv_obj_t* row = theme::make_row(body_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);

    secondary_val_lbl_ = lv_label_create(row);
    lv_obj_set_style_text_font(secondary_val_lbl_, &font_inter_18, 0);
    lv_obj_set_style_text_color(secondary_val_lbl_, theme::col_text_muted(), 0);

    primary_val_lbl_ = lv_label_create(row);
    lv_obj_set_style_text_font(primary_val_lbl_, &font_inter_32, 0);
    lv_obj_set_style_text_color(primary_val_lbl_, theme::col_amber(), 0);

    slider_ = lv_slider_create(body_);
    int min_half = static_cast<int>(std::round(target->min_temp * 2.0f));
    int max_half = static_cast<int>(std::round(target->max_temp * 2.0f));
    if (max_half <= min_half) max_half = min_half + 20;
    lv_slider_set_range(slider_, min_half, max_half);
    style_modal_slider(slider_, theme::col_amber());

    lv_obj_add_event_cb(slider_, [](lv_event_t* e) {
        auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
        lv_event_code_t code = lv_event_get_code(e);
        int val_half = lv_slider_get_value(self->slider_);
        float target_t = static_cast<float>(val_half) * 0.5f;
        if (code == LV_EVENT_PRESSED) {
            self->slider_dragging_ = true;
        } else if (code == LV_EVENT_VALUE_CHANGED) {
            char buf[24];
            std::snprintf(buf, sizeof(buf), "%.1f°C", target_t);
            lv_label_set_text(self->primary_val_lbl_, buf);
        } else if (code == LV_EVENT_RELEASED) {
            self->slider_dragging_ = false;
            for (const auto& cl : self->state_.climates()) {
                if (cl.entity_id == self->entity_id_) {
                    float delta = target_t - cl.target_temp;
                    if (std::abs(delta) >= 0.1f) {
                        self->state_.adjust_climate_temp(self->entity_id_, delta);
                    }
                    break;
                }
            }
        }
    }, LV_EVENT_ALL, this);

    lv_obj_t* modes_lbl = lv_label_create(body_);
    lv_label_set_text(modes_lbl, i18n::kMode);
    lv_obj_set_style_text_font(modes_lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(modes_lbl, theme::col_text_muted(), 0);

    lv_obj_t* modes_wrap = lv_obj_create(body_);
    lv_obj_set_width(modes_wrap, LV_PCT(100));
    lv_obj_set_height(modes_wrap, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(modes_wrap, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(modes_wrap, 0, 0);
    lv_obj_set_style_pad_all(modes_wrap, 0, 0);
    lv_obj_set_style_pad_row(modes_wrap, 8, 0);
    lv_obj_set_style_pad_column(modes_wrap, 8, 0);
    lv_obj_set_flex_flow(modes_wrap, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_remove_flag(modes_wrap, LV_OBJ_FLAG_SCROLLABLE);

    std::vector<std::string> h_modes = target->hvac_modes;
    if (h_modes.empty()) h_modes = {"off", "heat"};

    struct ModeCtx { DeviceDetailModal* modal; std::string mode; };
    for (const auto& m : h_modes) {
        lv_obj_t* btn = theme::make_button(modes_wrap, translate_hvac_mode(m), LV_SIZE_CONTENT, 44, theme::col_btn(), &font_inter_18);
        lv_obj_set_style_pad_hor(btn, 16, 0);
        auto* ctx = new ModeCtx{this, m};
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* c = static_cast<ModeCtx*>(lv_event_get_user_data(e));
            c->modal->state_.set_climate_hvac_mode(c->modal->entity_id_, c->mode);
        }, LV_EVENT_CLICKED, ctx);
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            delete static_cast<ModeCtx*>(lv_event_get_user_data(e));
        }, LV_EVENT_DELETE, ctx);
        climate_hvac_btns_.emplace_back(m, btn);
    }

    if (!target->preset_modes.empty()) {
        lv_obj_t* p_lbl = lv_label_create(body_);
        lv_label_set_text(p_lbl, i18n::kPreset);
        lv_obj_set_style_text_font(p_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(p_lbl, theme::col_text_muted(), 0);

        lv_obj_t* p_wrap = lv_obj_create(body_);
        lv_obj_set_width(p_wrap, LV_PCT(100));
        lv_obj_set_height(p_wrap, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(p_wrap, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(p_wrap, 0, 0);
        lv_obj_set_style_pad_all(p_wrap, 0, 0);
        lv_obj_set_style_pad_row(p_wrap, 8, 0);
        lv_obj_set_style_pad_column(p_wrap, 8, 0);
        lv_obj_set_flex_flow(p_wrap, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_remove_flag(p_wrap, LV_OBJ_FLAG_SCROLLABLE);

        for (const auto& p : target->preset_modes) {
            lv_obj_t* btn = theme::make_button(p_wrap, translate_preset_mode(p), LV_SIZE_CONTENT, 42, theme::col_btn(), &font_inter_18);
            lv_obj_set_style_pad_hor(btn, 14, 0);
            auto* ctx = new ModeCtx{this, p};
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* c = static_cast<ModeCtx*>(lv_event_get_user_data(e));
                c->modal->state_.set_climate_preset_mode(c->modal->entity_id_, c->mode);
            }, LV_EVENT_CLICKED, ctx);
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                delete static_cast<ModeCtx*>(lv_event_get_user_data(e));
            }, LV_EVENT_DELETE, ctx);
            climate_preset_btns_.emplace_back(p, btn);
        }
    }

    sync();
}

void DeviceDetailModal::build_alarm_pin_body() {
    lv_obj_t* pin_box = lv_obj_create(body_);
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

    static constexpr const char* kRows[4][3] = {
        {"1", "2", "3"},
        {"4", "5", "6"},
        {"7", "8", "9"},
        {i18n::kPinClear, "0", i18n::kPinOk},
    };

    for (int r = 0; r < 4; ++r) {
        lv_obj_t* row = theme::make_row(body_, 56, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(row, 10, 0);
        for (int c = 0; c < 3; ++c) {
            const char* key = kRows[r][c];
            bool is_ok = (r == 3 && c == 2);
            bool is_clr = (r == 3 && c == 0);
            lv_color_t bg = is_ok ? theme::col_green_dark()
                          : (is_clr ? theme::col_surface_alt() : theme::col_btn());
            lv_color_t fg = is_ok ? theme::col_green()
                          : (is_clr ? theme::col_text_muted() : theme::col_text());

            lv_obj_t* btn = theme::make_button(row, key, 0, 56, bg, &font_inter_24);
            lv_obj_set_flex_grow(btn, 1);
            lv_obj_set_style_text_color(lv_obj_get_child(btn, 0), fg, 0);
            lv_obj_set_user_data(btn, const_cast<char*>(key));

            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
                const char* k = static_cast<const char*>(lv_obj_get_user_data(static_cast<lv_obj_t*>(lv_event_get_target(e))));
                if (std::string(k) == i18n::kPinClear) {
                    if (!self->pin_code_.empty()) {
                        self->pin_code_.pop_back();
                    }
                    self->update_pin_display();
                } else if (std::string(k) == i18n::kPinOk) {
                    if (!self->pin_code_.empty()) {
                        self->state_.send_alarm_command(self->entity_id_, "alarm_disarm", self->pin_code_);
                        self->close();
                    }
                } else if (self->pin_code_.size() < 8) {
                    self->pin_code_ += k;
                    self->update_pin_display();
                }
            }, LV_EVENT_CLICKED, this);
        }
    }
}

void DeviceDetailModal::update_pin_display() {
    if (!pin_lbl_) return;
    if (pin_code_.empty()) {
        lv_label_set_text(pin_lbl_, "_ _ _ _");
        lv_obj_set_style_text_color(pin_lbl_, theme::col_text_muted(), 0);
        return;
    }
    std::string masked;
    for (size_t i = 0; i < pin_code_.size(); ++i) {
        if (i > 0) masked += " ";
        masked += "•";
    }
    lv_label_set_text(pin_lbl_, masked.c_str());
    lv_obj_set_style_text_color(pin_lbl_, theme::col_text(), 0);
}

void DeviceDetailModal::build_vacuum_body() {
    secondary_val_lbl_ = lv_label_create(body_);
    lv_obj_set_style_text_font(secondary_val_lbl_, &font_inter_18, 0);
    lv_obj_set_style_text_color(secondary_val_lbl_, theme::col_text_muted(), 0);

    lv_obj_t* actions = theme::make_row(body_, 48, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(actions, 10, 0);
    struct VacAct { const char* icon; const char* label; const char* service; };
    const VacAct acts[] = {
        {icons::kBolt, i18n::kVacStart, "start"},
        {icons::kStop, i18n::kVacPause, "pause"},
        {icons::kHome, i18n::kVacDock,  "return_to_base"},
    };
    for (const auto& a : acts) {
        lv_obj_t* b = theme::make_icon_button(actions, a.icon, a.label, 0, 48, theme::col_btn());
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_user_data(b, const_cast<char*>(a.service));
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
            const char* srv = static_cast<const char*>(lv_obj_get_user_data(static_cast<lv_obj_t*>(lv_event_get_target(e))));
            self->state_.send_vacuum_command(self->entity_id_, srv);
        }, LV_EVENT_CLICKED, this);
    }

    if (!state_.areas().empty()) {
        lv_obj_t* r_title = lv_label_create(body_);
        lv_label_set_text(r_title, i18n::kVacRoomsTitle);
        lv_obj_set_style_text_font(r_title, &font_inter_18, 0);
        lv_obj_set_style_text_color(r_title, theme::col_text_muted(), 0);

        lv_obj_t* rooms_wrap = lv_obj_create(body_);
        lv_obj_set_width(rooms_wrap, LV_PCT(100));
        lv_obj_set_height(rooms_wrap, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(rooms_wrap, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(rooms_wrap, 0, 0);
        lv_obj_set_style_pad_all(rooms_wrap, 0, 0);
        lv_obj_set_style_pad_row(rooms_wrap, 8, 0);
        lv_obj_set_style_pad_column(rooms_wrap, 8, 0);
        lv_obj_set_flex_flow(rooms_wrap, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_remove_flag(rooms_wrap, LV_OBJ_FLAG_SCROLLABLE);

        struct RoomSelCtx { DeviceDetailModal* modal; std::string name; };
        for (const auto& area : state_.areas()) {
            if (area.area_id == app::kUnassignedAreaId || area.name.empty()) continue;
            lv_obj_t* btn = theme::make_button(rooms_wrap, area.name.c_str(), LV_SIZE_CONTENT, 42, theme::col_btn(), &font_inter_18);
            lv_obj_set_style_pad_hor(btn, 16, 0);
            auto* ctx = new RoomSelCtx{this, area.name};
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* c = static_cast<RoomSelCtx*>(lv_event_get_user_data(e));
                auto* b = static_cast<lv_obj_t*>(lv_event_get_target(e));
                auto& sel = c->modal->selected_rooms_;
                auto it = std::find(sel.begin(), sel.end(), c->name);
                if (it != sel.end()) {
                    sel.erase(it);
                    lv_obj_set_style_bg_color(b, theme::col_btn(), 0);
                    lv_obj_set_style_border_color(b, theme::col_border(), 0);
                } else {
                    sel.push_back(c->name);
                    lv_obj_set_style_bg_color(b, theme::col_btn_active(), 0);
                    lv_obj_set_style_border_color(b, theme::col_primary(), 0);
                }
            }, LV_EVENT_CLICKED, ctx);
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                delete static_cast<RoomSelCtx*>(lv_event_get_user_data(e));
            }, LV_EVENT_DELETE, ctx);
        }

        lv_obj_t* go_btn = theme::make_icon_button(
            body_, icons::kCheck, i18n::kVacCleanRoomsBtn, LV_PCT(100), 48, theme::col_green_dark());
        lv_obj_add_event_cb(go_btn, [](lv_event_t* e) {
            auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
            if (!self->selected_rooms_.empty()) {
                self->state_.clean_vacuum_rooms(self->entity_id_, self->selected_rooms_);
                self->close();
            }
        }, LV_EVENT_CLICKED, this);
    }

    sync();
}

void DeviceDetailModal::sync() {
    if (!is_open()) return;

    if (mode_ == Mode::Light) {
        for (const auto& l : state_.lights()) {
            if (l.entity_id == entity_id_) {
                lv_obj_set_style_text_color(icon_lbl_, l.is_on ? theme::col_amber() : theme::col_text_muted(), 0);
                if (toggle_btn_ && toggle_lbl_) {
                    lv_obj_set_style_bg_color(toggle_btn_, l.is_on ? theme::col_amber_dark() : theme::col_btn(), 0);
                    lv_obj_set_style_text_color(toggle_lbl_, l.is_on ? theme::col_amber() : theme::col_text(), 0);
                    lv_label_set_text(toggle_lbl_, l.is_on ? i18n::kLightModalOn : i18n::kLightModalOff);
                }
                if (slider_ && primary_val_lbl_ && !slider_dragging_) {
                    int pct = l.is_on ? l.brightness_pct : 0;
                    lv_slider_set_value(slider_, pct, LV_ANIM_OFF);
                    char buf[16];
                    std::snprintf(buf, sizeof(buf), "%d%%", pct);
                    lv_label_set_text(primary_val_lbl_, buf);
                }
                return;
            }
        }
    } else if (mode_ == Mode::Cover) {
        for (const auto& c : state_.covers()) {
            if (c.entity_id == entity_id_) {
                if (slider_ && primary_val_lbl_ && !slider_dragging_) {
                    lv_slider_set_value(slider_, c.position, LV_ANIM_OFF);
                    char buf[16];
                    std::snprintf(buf, sizeof(buf), "%d%%", c.position);
                    lv_label_set_text(primary_val_lbl_, buf);
                }
                return;
            }
        }
    } else if (mode_ == Mode::Climate) {
        for (const auto& cl : state_.climates()) {
            if (cl.entity_id == entity_id_) {
                if (secondary_val_lbl_) {
                    char buf[32];
                    std::snprintf(buf, sizeof(buf), i18n::kCurrentTempFmt, cl.current_temp);
                    lv_label_set_text(secondary_val_lbl_, buf);
                }
                if (slider_ && primary_val_lbl_ && !slider_dragging_) {
                    int half = static_cast<int>(std::round(cl.target_temp * 2.0f));
                    lv_slider_set_value(slider_, half, LV_ANIM_OFF);
                    char buf[24];
                    std::snprintf(buf, sizeof(buf), "%.1f°C", cl.target_temp);
                    lv_label_set_text(primary_val_lbl_, buf);
                }
                for (const auto& [m, btn] : climate_hvac_btns_) {
                    const bool active = (m == cl.hvac_mode);
                    const bool is_heat = (m == "heat");
                    const bool is_cool = (m == "cool");
                    lv_color_t bg = active ? (is_heat ? theme::col_amber_dark() : theme::col_btn_active()) : theme::col_btn();
                    lv_color_t bd = active ? (is_heat ? theme::col_amber() : (is_cool ? theme::col_primary() : theme::col_text_muted())) : theme::col_border();
                    lv_color_t fg = active ? (is_heat ? theme::col_amber() : (is_cool ? theme::col_primary() : theme::col_text())) : theme::col_text_muted();
                    lv_obj_set_style_bg_color(btn, bg, 0);
                    lv_obj_set_style_border_color(btn, bd, 0);
                    if (auto* l = lv_obj_get_child(btn, 0)) lv_obj_set_style_text_color(l, fg, 0);
                }
                for (const auto& [p, btn] : climate_preset_btns_) {
                    const bool active = (p == cl.preset_mode);
                    lv_obj_set_style_bg_color(btn, active ? theme::col_btn_active() : theme::col_btn(), 0);
                    lv_obj_set_style_border_color(btn, active ? theme::col_primary() : theme::col_border(), 0);
                    if (auto* l = lv_obj_get_child(btn, 0)) {
                        lv_obj_set_style_text_color(l, active ? theme::col_primary() : theme::col_text_muted(), 0);
                    }
                }
                return;
            }
        }
    } else if (mode_ == Mode::Vacuum) {
        for (const auto& v : state_.vacuums()) {
            if (v.entity_id == entity_id_) {
                if (secondary_val_lbl_) {
                    const char* st = i18n::kVacIdle;
                    if (v.state == "cleaning") st = i18n::kVacCleaningFull;
                    else if (v.state == "docked") st = i18n::kVacDockedFull;
                    else if (v.state == "paused") st = i18n::kVacPaused;
                    else if (v.state == "returning") st = i18n::kVacReturningFull;
                    else if (v.state == "error") st = i18n::kVacError;
                    char buf[64];
                    if (v.battery_level >= 0) {
                        std::snprintf(buf, sizeof(buf), i18n::kVacStateBatFmt, st, v.battery_level);
                    } else {
                        std::snprintf(buf, sizeof(buf), i18n::kVacStateFmt, st);
                    }
                    lv_label_set_text(secondary_val_lbl_, buf);
                }
                return;
            }
        }
    }
}

} // namespace ui
