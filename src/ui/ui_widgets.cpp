#include "ui_widgets.hpp"

#include "../app/entity_labels.hpp"
#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_device_modal.hpp"
#include "ui_theme.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>

namespace ui {
namespace {

struct EntityCtx {
    app::AppState* state;
    std::string entity_id;
    DeviceDetailModal* modal = nullptr;
};

struct CoverCmdCtx {
    app::AppState* state;
    std::string entity_id;
    app::CoverCommand cmd;
};

struct ClimateDeltaCtx {
    app::AppState* state;
    std::string entity_id;
    float delta;
};

struct AlarmCmdCtx {
    app::AppState* state;
    std::string entity_id;
    const char* service;
    DeviceDetailModal* modal = nullptr;
};

struct VacuumCmdCtx {
    app::AppState* state;
    std::string entity_id;
    const char* service;
};

/** @brief Let touches on non-button parts of a card fall through to the card itself.
 *
 * LVGL makes every plain container clickable by default, so it captures the press
 * before the card. Removing CLICKABLE on plain containers (and below) makes the
 * card the hit target everywhere except on its buttons, so long-press opens the
 * detail dialog from any non-button area of the card. */
void passthrough_card_touches(lv_obj_t* parent) {
    const uint32_t count = lv_obj_get_child_count(parent);
    for (uint32_t i = 0; i < count; ++i) {
        lv_obj_t* child = lv_obj_get_child(parent, i);
        if (lv_obj_check_type(child, &lv_button_class)) continue;
        if (lv_obj_check_type(child, &lv_obj_class)) {
            lv_obj_remove_flag(child, LV_OBJ_FLAG_CLICKABLE);
        }
        passthrough_card_touches(child);
    }
}

/** @brief Create a styled card container wired with a long-press modal opener. */
lv_obj_t* make_modal_card(
    lv_obj_t* parent,
    lv_coord_t w,
    lv_coord_t h,
    lv_coord_t pad,
    std::function<void()> on_long_press
) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, w, h);
    theme::style_card(card);
    lv_obj_set_style_pad_all(card, pad, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

    if (on_long_press) {
        theme::on_long_press(card, std::move(on_long_press));
    }
    return card;
}

std::pair<const char*, lv_color_t> format_alarm_state(const std::string& st) {
    if (st == "armed_night") return {i18n::kAlarmArmedNight, theme::col_amber()};
    if (st == "armed_away")  return {i18n::kAlarmArmedAway, theme::col_red()};
    if (st == "arming" || st == "pending") return {i18n::kAlarmPending, theme::col_amber()};
    if (st == "triggered")   return {i18n::kAlarmTriggered, theme::col_red()};
    return {i18n::kAlarmDisarmed, theme::col_green()};
}

} // namespace

void LightCardView::sync(const app::LightEntity& entity) const {
    if (!btn || !state_lbl) return;
    if (cache_.valid &&
        cache_.is_on == entity.is_on &&
        cache_.supports_brightness == entity.supports_brightness &&
        cache_.brightness_pct == entity.brightness_pct) {
        return;
    }
    cache_.valid = true;
    cache_.is_on = entity.is_on;
    cache_.supports_brightness = entity.supports_brightness;
    cache_.brightness_pct = entity.brightness_pct;

    lv_obj_set_style_bg_color(btn, entity.is_on ? theme::col_amber_dark() : theme::col_surface(), 0);
    lv_obj_set_style_border_color(btn, entity.is_on ? theme::col_amber() : theme::col_border(), 0);
    if (icon_lbl) {
        lv_obj_set_style_text_color(icon_lbl, entity.is_on ? theme::col_amber() : theme::col_text_muted(), 0);
    }
    if (entity.is_on && entity.supports_brightness) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), i18n::kLightOnPctFmt, entity.brightness_pct);
        lv_label_set_text(state_lbl, buf);
    } else {
        lv_label_set_text(state_lbl, entity.is_on ? i18n::kLightOn : i18n::kLightOff);
    }
    lv_obj_set_style_text_color(state_lbl, entity.is_on ? theme::col_amber() : theme::col_text_muted(), 0);
}

void CoverCardView::sync(const app::CoverEntity& entity) const {
    if (!pos_lbl || !shutter_fill) return;
    const int pos = std::clamp(entity.position, 0, 100);
    if (cache_.valid && cache_.position == pos) return;
    cache_.valid = true;
    cache_.position = pos;

    if (pos >= 98) {
        lv_label_set_text(pos_lbl, i18n::kCoverStateOpen);
        lv_obj_set_style_text_color(pos_lbl, theme::col_primary(), 0);
    } else if (pos <= 2) {
        lv_label_set_text(pos_lbl, i18n::kCoverStateClosed);
        lv_obj_set_style_text_color(pos_lbl, theme::col_text_muted(), 0);
    } else {
        char buf[32];
        std::snprintf(buf, sizeof(buf), i18n::kCoverStateOpenPctFmt, pos);
        lv_label_set_text(pos_lbl, buf);
        lv_obj_set_style_text_color(pos_lbl, theme::col_primary(), 0);
    }
    // Shutter descends from top: 100% open => 0% covered, 0% closed => 100% covered.
    lv_obj_set_height(shutter_fill, LV_PCT(100 - pos));
}

void ThermostatCardView::sync(const app::ClimateEntity& entity) const {
    if (!current_lbl || !target_lbl || !mode_btn || !mode_lbl) return;
    if (cache_.valid &&
        cache_.current_temp == entity.current_temp &&
        cache_.target_temp == entity.target_temp &&
        cache_.hvac_mode == entity.hvac_mode) {
        return;
    }
    cache_.valid = true;
    cache_.current_temp = entity.current_temp;
    cache_.target_temp = entity.target_temp;
    cache_.hvac_mode = entity.hvac_mode;

    char buf[48];
    std::snprintf(buf, sizeof(buf), i18n::kCurrentTempUnitFmt, entity.current_temp, "°C");
    lv_label_set_text(current_lbl, buf);

    std::snprintf(buf, sizeof(buf), i18n::kSensorValueUnitFmt, entity.target_temp, "°C");
    lv_label_set_text(target_lbl, buf);

    const bool is_heat = (entity.hvac_mode == "heat");
    const bool is_cool = (entity.hvac_mode == "cool");
    const bool is_off  = (entity.hvac_mode == "off" || entity.hvac_mode.empty());

    const std::string mode_txt = app::hvac_mode_label(entity.hvac_mode);

    lv_color_t accent = is_heat ? theme::col_amber() : (is_cool ? theme::col_primary() : theme::col_text_muted());
    lv_color_t btn_bg = is_heat ? theme::col_amber_dark() : (is_off ? theme::col_surface_alt() : theme::col_btn_active());

    if (icon_lbl) lv_obj_set_style_text_color(icon_lbl, accent, 0);
    lv_obj_set_style_text_color(target_lbl, is_off ? theme::col_text_muted() : accent, 0);
    lv_label_set_text(mode_lbl, mode_txt.c_str());
    lv_obj_set_style_text_color(mode_lbl, is_off ? theme::col_text_muted() : accent, 0);
    lv_obj_set_style_bg_color(mode_btn, btn_bg, 0);
    lv_obj_set_style_border_color(mode_btn, is_off ? theme::col_border() : accent, 0);
}

void AlarmCardView::sync(const app::AlarmEntity& entity) const {
    if (!status_lbl) return;
    if (cache_.valid && cache_.state == entity.state) return;
    cache_.valid = true;
    cache_.state = entity.state;

    auto [txt, col] = format_alarm_state(entity.state);
    lv_label_set_text(status_lbl, txt);
    lv_obj_set_style_text_color(status_lbl, col, 0);
}

void ActionCardView::sync(const app::ActionEntity& entity) const {
    if (!status_lbl) return;
    if (cache_.valid &&
        cache_.available == entity.available &&
        cache_.running == entity.running &&
        cache_.is_script == entity.is_script) {
        return;
    }
    cache_.valid = true;
    cache_.available = entity.available;
    cache_.running = entity.running;
    cache_.is_script = entity.is_script;

    if (!entity.available) {
        lv_label_set_text(status_lbl, i18n::kSceneUnavailable);
        lv_obj_set_style_text_color(status_lbl, theme::col_text_muted(), 0);
    } else if (entity.running) {
        lv_label_set_text(status_lbl, i18n::kScriptRunning);
        lv_obj_set_style_text_color(status_lbl, theme::col_amber(), 0);
    } else {
        lv_label_set_text(status_lbl, entity.is_script ? i18n::kSecScenes : i18n::kFilterScenes);
        lv_obj_set_style_text_color(status_lbl, theme::col_primary(), 0);
    }
}

void TempSensorCardView::sync(const app::TempSensorEntity& entity) const {
    if (!value_lbl) return;
    if (cache_.valid &&
        cache_.value == entity.value &&
        cache_.unit == entity.unit) {
        return;
    }
    cache_.valid = true;
    cache_.value = entity.value;
    cache_.unit = entity.unit;

    char buf[32];
    std::snprintf(buf, sizeof(buf), i18n::kSensorValueUnitFmt, entity.value, entity.unit.c_str());
    lv_label_set_text(value_lbl, buf);
}

void VacuumCardView::sync(const app::VacuumEntity& entity) const {
    if (!status_lbl) return;
    if (cache_.valid &&
        cache_.state == entity.state &&
        cache_.battery_level == entity.battery_level) {
        return;
    }
    cache_.valid = true;
    cache_.state = entity.state;
    cache_.battery_level = entity.battery_level;

    const std::string st = app::vacuum_state_label(entity.state);
    lv_color_t col = theme::col_text_muted();
    if (entity.state == "cleaning")       col = theme::col_green();
    else if (entity.state == "docked")    col = theme::col_primary();
    else if (entity.state == "paused")    col = theme::col_amber();
    else if (entity.state == "returning") col = theme::col_amber();
    else if (entity.state == "error")     col = theme::col_red();

    char buf[64];
    if (entity.battery_level >= 0) {
        std::snprintf(buf, sizeof(buf), i18n::kValuePctFmt, st.c_str(), entity.battery_level);
    } else {
        std::snprintf(buf, sizeof(buf), "%s", st.c_str());
    }
    lv_label_set_text(status_lbl, buf);
    lv_obj_set_style_text_color(status_lbl, col, 0);
}

LightCardView create_light_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::LightEntity& entity,
    DeviceDetailModal* modal
) {
    lv_obj_t* btn = lv_button_create(parent);
    theme::style_button_no_press_morph(btn);
    lv_obj_set_size(btn, theme::kLightCardW, theme::kLightCardH);
    theme::style_card(btn);
    lv_obj_set_style_pad_all(btn, 20, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    auto* ctx = theme::attach_ctx(btn, EntityCtx{&state, entity.entity_id, modal});
    lv_obj_add_event_cb(btn, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        c->state->toggle_light(c->entity_id);
    }, LV_EVENT_CLICKED, ctx);
    lv_obj_add_event_cb(btn, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        if (c->modal) {
            lv_indev_wait_release(lv_indev_active());
            c->modal->open_light(c->entity_id);
        }
    }, LV_EVENT_LONG_PRESSED, ctx);

    lv_obj_t* hdr = theme::make_row(btn, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(hdr, 10, 0);
    lv_obj_add_flag(hdr, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_remove_flag(hdr, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* icon_lbl = lv_label_create(hdr);
    lv_label_set_text(icon_lbl, (entity.domain == "light") ? icons::kSun : icons::kBolt);
    lv_obj_set_style_text_font(icon_lbl, &font_lucide_22, 0);

    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, entity.name.c_str());
    lv_obj_set_flex_grow(title, 1);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    lv_obj_t* state_lbl = lv_label_create(btn);
    lv_label_set_text(state_lbl, i18n::kLightOff);
    lv_obj_set_style_text_font(state_lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(state_lbl, theme::col_text_muted(), 0);

    passthrough_card_touches(btn);
    LightCardView view{entity.entity_id, btn, icon_lbl, state_lbl};
    view.sync(entity);
    return view;
}

CoverCardView create_cover_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::CoverEntity& entity,
    DeviceDetailModal* modal
) {
    lv_obj_t* card = make_modal_card(parent, theme::kCoverCardW, theme::kCoverCardH, theme::kCardPad,
        modal ? std::function<void()>([modal, id = entity.entity_id]() { modal->open_cover(id); }) : nullptr);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(card, 16, 0);

    // Visual mini-window on the left: tap to open the interactive vertical shutter modal.
    lv_obj_t* win = lv_obj_create(card);
    lv_obj_set_size(win, 54, 112);
    lv_obj_set_style_bg_color(win, theme::col_primary(), 0);
    lv_obj_set_style_bg_opa(win, LV_OPA_20, 0);
    lv_obj_set_style_border_color(win, theme::col_border(), 0);
    lv_obj_set_style_border_width(win, 2, 0);
    lv_obj_set_style_radius(win, 10, 0);
    lv_obj_set_style_pad_all(win, 0, 0);
    lv_obj_set_style_clip_corner(win, true, 0);
    lv_obj_remove_flag(win, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(win, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* shutter_fill = lv_obj_create(win);
    lv_obj_set_width(shutter_fill, LV_PCT(100));
    lv_obj_set_height(shutter_fill, LV_PCT(0));
    lv_obj_align(shutter_fill, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(shutter_fill, theme::col_surface_alt(), 0);
    lv_obj_set_style_bg_opa(shutter_fill, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(shutter_fill, 2, 0);
    lv_obj_set_style_border_side(shutter_fill, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(shutter_fill, theme::col_text_muted(), 0);
    lv_obj_set_style_radius(shutter_fill, 0, 0);
    lv_obj_remove_flag(shutter_fill, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));

    if (modal) {
        auto* w_ctx = theme::attach_ctx(win, EntityCtx{&state, entity.entity_id, modal});
        lv_obj_add_event_cb(win, [](lv_event_t* e) {
            auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
            if (c->modal) c->modal->open_cover(c->entity_id);
        }, LV_EVENT_CLICKED, w_ctx);
    }

    // Right column: title + semantic status + Open/Stop/Close buttons.
    lv_obj_t* right = lv_obj_create(card);
    lv_obj_set_flex_grow(right, 1);
    lv_obj_set_height(right, LV_PCT(100));
    lv_obj_set_style_bg_opa(right, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right, 0, 0);
    lv_obj_set_style_pad_all(right, 0, 0);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(right, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(right, LV_OBJ_FLAG_EVENT_BUBBLE);

    lv_obj_t* top_col = theme::make_col(right, 2, LV_FLEX_ALIGN_START);
    lv_obj_set_width(top_col, LV_PCT(100));
    lv_obj_add_flag(top_col, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_remove_flag(top_col, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* name_lbl = lv_label_create(top_col);
    lv_label_set_text(name_lbl, entity.name.c_str());
    lv_obj_set_width(name_lbl, LV_PCT(100));
    lv_label_set_long_mode(name_lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(name_lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(name_lbl, theme::col_text(), 0);

    lv_obj_t* pos_lbl = lv_label_create(top_col);
    lv_obj_set_style_text_font(pos_lbl, &font_inter_18, 0);

    lv_obj_t* row = theme::make_row(right, 48, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 8, 0);
    struct BtnDef { const char* icon; const char* label; app::CoverCommand cmd; };
    const BtnDef defs[] = {
        {icons::kArrowUp,   i18n::kCoverOpen,  app::CoverCommand::Open},
        {icons::kStop,      i18n::kCoverStop,  app::CoverCommand::Stop},
        {icons::kArrowDown, i18n::kCoverClose, app::CoverCommand::Close},
    };
    for (const auto& d : defs) {
        lv_obj_t* b = theme::make_icon_button(row, d.icon, d.label, 0, 44, theme::col_surface_alt(), 10, 6);
        lv_obj_set_flex_grow(b, 1);
        auto* b_ctx = theme::attach_ctx(b, CoverCmdCtx{&state, entity.entity_id, d.cmd});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<CoverCmdCtx*>(lv_event_get_user_data(e));
            c->state->send_cover_command(c->entity_id, c->cmd);
        }, LV_EVENT_CLICKED, b_ctx);
    }

    passthrough_card_touches(card);
    // The mini-window stays tappable and lets long-press bubble to the card.
    lv_obj_add_flag(win, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE));
    CoverCardView view{entity.entity_id, pos_lbl, shutter_fill};
    view.sync(entity);
    return view;
}

ThermostatCardView create_thermostat_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::ClimateEntity& entity,
    DeviceDetailModal* modal
) {
    lv_obj_t* card = make_modal_card(parent, theme::kClimateCardW, theme::kClimateCardH, 18,
        modal ? std::function<void()>([modal, id = entity.entity_id]() { modal->open_climate(id); }) : nullptr);

    lv_obj_t* hdr = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(hdr, 10, 0);

    lv_obj_t* title_wrap = theme::make_row(hdr, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_flex_grow(title_wrap, 1);
    lv_obj_set_style_pad_column(title_wrap, 8, 0);
    lv_obj_add_flag(title_wrap, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_remove_flag(title_wrap, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* icon_lbl = lv_label_create(title_wrap);
    lv_label_set_text(icon_lbl, icons::kThermometer);
    lv_obj_set_style_text_font(icon_lbl, &font_lucide_22, 0);

    lv_obj_t* title = lv_label_create(title_wrap);
    lv_label_set_text(title, entity.name.c_str());
    lv_obj_set_flex_grow(title, 1);
    lv_obj_set_height(title, 30);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    lv_obj_t* mode_btn = theme::make_button(hdr, i18n::kModeOff, LV_SIZE_CONTENT, 34, theme::col_surface_alt(), &font_inter_18);
    lv_obj_set_style_pad_hor(mode_btn, 12, 0);
    lv_obj_set_style_radius(mode_btn, 10, 0);
    auto* mode_ctx = theme::attach_ctx(mode_btn, EntityCtx{&state, entity.entity_id});
    lv_obj_add_event_cb(mode_btn, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        c->state->toggle_climate_mode(c->entity_id);
    }, LV_EVENT_CLICKED, mode_ctx);

    lv_obj_t* bottom = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* temps_col = theme::make_col(bottom, 2, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(temps_col, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_remove_flag(temps_col, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* current_lbl = lv_label_create(temps_col);
    lv_obj_set_style_text_font(current_lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(current_lbl, theme::col_text_muted(), 0);

    lv_obj_t* target_lbl = lv_label_create(temps_col);
    lv_obj_set_style_text_font(target_lbl, &font_inter_32, 0);

    lv_obj_t* step_row = theme::make_row(bottom, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(step_row, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(step_row, 8, 0);

    auto add_stepper = [&](const char* sym, float delta) {
        lv_obj_t* b = theme::make_button(step_row, sym, 50, 48, theme::col_surface_alt(), &font_inter_24);
        lv_obj_set_style_radius(b, 10, 0);
        auto* ctx = theme::attach_ctx(b, ClimateDeltaCtx{&state, entity.entity_id, delta});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<ClimateDeltaCtx*>(lv_event_get_user_data(e));
            c->state->adjust_climate_temp(c->entity_id, c->delta);
        }, LV_EVENT_CLICKED, ctx);
    };
    add_stepper("-", -0.5f);
    add_stepper("+", +0.5f);

    passthrough_card_touches(card);
    ThermostatCardView view{entity.entity_id, icon_lbl, current_lbl, target_lbl, mode_btn, lv_obj_get_child(mode_btn, 0)};
    view.sync(entity);
    return view;
}

AlarmCardView create_alarm_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::AlarmEntity& entity,
    DeviceDetailModal* modal
) {
    lv_obj_t* card = make_modal_card(parent, theme::kAlarmCardW, theme::kAlarmCardH, theme::kCardPad,
        modal ? std::function<void()>([modal, id = entity.entity_id]() { modal->open_alarm_pin(id); }) : nullptr);

    lv_obj_t* hdr = theme::make_row(card, 34, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, entity.name.c_str());
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    lv_obj_t* status_lbl = lv_label_create(hdr);
    lv_obj_set_style_text_font(status_lbl, &font_inter_24, 0);

    lv_obj_t* row = theme::make_row(card, 46, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 10, 0);
    struct AlarmBtnDef { const char* icon; const char* label; lv_color_t bg; const char* service; };
    const AlarmBtnDef defs[] = {
        {icons::kUnlock, i18n::kAlarmDisarm, theme::col_green_dark(), "alarm_disarm"},
        {icons::kMoon,   i18n::kAlarmNight,  theme::col_amber_dark(), "alarm_arm_night"},
        {icons::kLock,   i18n::kAlarmAway,   theme::col_red_dark(),   "alarm_arm_away"},
    };
    for (const auto& d : defs) {
        lv_obj_t* b = theme::make_icon_button(row, d.icon, d.label, 0, 44, d.bg);
        lv_obj_set_flex_grow(b, 1);
        auto* ctx = theme::attach_ctx(b, AlarmCmdCtx{&state, entity.entity_id, d.service, modal});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<AlarmCmdCtx*>(lv_event_get_user_data(e));
            if (std::strcmp(c->service, "alarm_disarm") == 0 && c->modal) {
                c->modal->open_alarm_pin(c->entity_id);
                return;
            }
            c->state->send_alarm_command(c->entity_id, c->service);
        }, LV_EVENT_CLICKED, ctx);
    }

    passthrough_card_touches(card);
    AlarmCardView view{entity.entity_id, status_lbl};
    view.sync(entity);
    return view;
}

TempSensorCardView create_temp_sensor_card(
    lv_obj_t* parent,
    const app::TempSensorEntity& entity,
    const std::string& area_name,
    bool show_sensor_name,
    DeviceDetailModal* modal,
    app::AppState* state
) {
    (void)state;
    lv_obj_t* card = make_modal_card(parent, theme::kSensorCardW, theme::kSensorCardH, theme::kCardPad,
        modal ? std::function<void()>([modal, id = entity.entity_id]() { modal->open_history(id); }) : nullptr);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    const bool has_room = !area_name.empty();

    lv_obj_t* top = theme::make_col(card, 2, LV_FLEX_ALIGN_START);
    lv_obj_set_width(top, LV_PCT(100));

    lv_obj_t* hdr = theme::make_row(top, 30, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(hdr, 8, 0);

    lv_obj_t* ico = lv_label_create(hdr);
    lv_label_set_text(ico, entity.kind == app::SensorKind::Humidity ? icons::kDroplet : icons::kThermometer);
    lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico, theme::col_primary(), 0);

    // Room name is the primary title; falls back to the sensor name when the room is unknown.
    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, has_room ? area_name.c_str() : entity.name.c_str());
    lv_obj_set_flex_grow(title, 1);
    lv_obj_set_height(title, 28);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    if (has_room && show_sensor_name) {
        lv_obj_t* sensor_lbl = lv_label_create(top);
        lv_label_set_text(sensor_lbl, entity.name.c_str());
        lv_obj_set_width(sensor_lbl, LV_PCT(100));
        lv_label_set_long_mode(sensor_lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(sensor_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(sensor_lbl, theme::col_text_muted(), 0);
    }

    lv_obj_t* val = lv_label_create(card);
    lv_obj_set_style_text_font(val, &font_inter_32, 0);
    lv_obj_set_style_text_color(val, theme::col_primary(), 0);

    lv_obj_t* chart = lv_chart_create(card);
    lv_obj_set_width(chart, LV_PCT(100));
    lv_obj_set_height(chart, 26);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, 32);
    lv_chart_set_div_line_count(chart, 0, 0);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    lv_obj_set_style_bg_opa(chart, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_set_style_pad_all(chart, 0, 0);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
    lv_chart_add_series(chart, theme::col_primary(), LV_CHART_AXIS_PRIMARY_Y);
    lv_obj_add_flag(chart, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(chart, LV_OBJ_FLAG_CLICKABLE);

    passthrough_card_touches(card);
    TempSensorCardView view{entity.entity_id, val, chart};
    view.sync(entity);
    return view;
}

void sync_sensor_sparkline(TempSensorCardView& view, const app::SensorHistory* history) {
    if (!view.chart) return;
    auto& sc = view.sparkline_cache;
    if (!history || history->points.size() < 2) {
        if (!sc.valid || sc.visible) {
            lv_obj_add_flag(view.chart, LV_OBJ_FLAG_HIDDEN);
            sc = TempSensorCardView::SparklineCache{};
            sc.valid = true;
            sc.visible = false;
        }
        return;
    }

    const std::size_t n = history->points.size();
    const auto& front = history->points.front();
    const auto& back = history->points.back();
    if (sc.valid && sc.visible &&
        sc.point_count == n &&
        sc.first_timestamp == front.timestamp &&
        sc.first_value == front.value &&
        sc.last_timestamp == back.timestamp &&
        sc.last_value == back.value) {
        return;
    }

    if (!sc.valid || !sc.visible) {
        lv_obj_remove_flag(view.chart, LV_OBJ_FLAG_HIDDEN);
    }
    sc.valid = true;
    sc.visible = true;
    sc.point_count = n;
    sc.first_timestamp = front.timestamp;
    sc.first_value = front.value;
    sc.last_timestamp = back.timestamp;
    sc.last_value = back.value;

    float mn = front.value;
    float mx = front.value;
    for (const auto& p : history->points) {
        mn = std::min(mn, p.value);
        mx = std::max(mx, p.value);
    }
    const float span = (mx - mn) > 0.001f ? (mx - mn) : 1.0f;
    lv_chart_series_t* ser = lv_chart_get_series_next(view.chart, nullptr);
    if (!ser) return;
    constexpr int kSlots = 32;
    for (int i = 0; i < kSlots; ++i) {
        const std::size_t idx = static_cast<std::size_t>((i * (n - 1)) / (kSlots - 1));
        const float norm = (history->points[idx].value - mn) / span;
        lv_chart_set_value_by_id(view.chart, ser, static_cast<uint32_t>(i), static_cast<int32_t>(norm * 100.0f));
    }
    lv_chart_refresh(view.chart);
}

ActionCardView create_action_card(lv_obj_t* parent, app::AppState& state, const app::ActionEntity& entity) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, theme::kSensorCardW, theme::kSensorCardH);
    theme::style_card(card);
    lv_obj_set_style_pad_all(card, theme::kCardPad, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* hdr = theme::make_row(card, 30, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(hdr, 8, 0);
    lv_obj_t* ico = lv_label_create(hdr);
    lv_label_set_text(ico, entity.is_script ? icons::kRefresh : icons::kPlay);
    lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico, theme::col_primary(), 0);
    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, entity.name.c_str());
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);
    lv_obj_set_flex_grow(title, 1);

    lv_obj_t* status_lbl = lv_label_create(card);
    lv_obj_set_style_text_font(status_lbl, &font_inter_18, 0);

    const std::string id = entity.entity_id;
    const bool is_script = entity.is_script;
    theme::on_click(card, [&state, id, is_script]() {
        if (is_script) state.run_script(id); else state.run_scene(id);
    });

    passthrough_card_touches(card);
    ActionCardView view{entity.entity_id, status_lbl};
    view.sync(entity);
    return view;
}

VacuumCardView create_vacuum_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::VacuumEntity& entity,
    DeviceDetailModal* modal
) {
    lv_obj_t* card = make_modal_card(parent, theme::kVacuumCardW, theme::kVacuumCardH, theme::kCardPad,
        modal ? std::function<void()>([modal, id = entity.entity_id]() { modal->open_vacuum(id); }) : nullptr);

    lv_obj_t* hdr = theme::make_row(card, 34, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, entity.name.c_str());
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    lv_obj_t* status_lbl = lv_label_create(hdr);
    lv_obj_set_style_text_font(status_lbl, &font_inter_18, 0);

    lv_obj_t* row = theme::make_row(card, 46, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 10, 0);
    struct VacBtnDef { const char* icon; const char* label; const char* service; };
    const VacBtnDef defs[] = {
        {icons::kPlay, i18n::kVacStart, "start"},
        {icons::kPause, i18n::kVacPause, "pause"},
        {icons::kHome, i18n::kVacDock,  "return_to_base"},
    };
    for (const auto& d : defs) {
        lv_obj_t* b = theme::make_icon_button(row, d.icon, d.label, 0, 44, theme::col_surface_alt());
        lv_obj_set_flex_grow(b, 1);
        auto* ctx = theme::attach_ctx(b, VacuumCmdCtx{&state, entity.entity_id, d.service});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<VacuumCmdCtx*>(lv_event_get_user_data(e));
            c->state->send_vacuum_command(c->entity_id, c->service);
        }, LV_EVENT_CLICKED, ctx);
    }

    passthrough_card_touches(card);
    VacuumCardView view{entity.entity_id, status_lbl};
    view.sync(entity);
    return view;
}

void LockCardView::sync(const app::LockEntity& entity) const {
    if (!status_lbl || !icon_lbl) return;
    if (cache_.valid && cache_.state == entity.state) return;
    cache_.valid = true;
    cache_.state = entity.state;

    const bool locked = (entity.state == "locked");
    const bool jammed = (entity.state == "jammed");
    lv_label_set_text(icon_lbl, locked ? icons::kLock : icons::kUnlock);
    const lv_color_t col = jammed ? theme::col_red() : (locked ? theme::col_green() : theme::col_amber());
    lv_obj_set_style_text_color(icon_lbl, col, 0);
    lv_label_set_text(status_lbl, locked ? i18n::kLockLocked : i18n::kLockUnlocked);
    lv_obj_set_style_text_color(status_lbl, col, 0);
}

LockCardView create_lock_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::LockEntity& entity,
    DeviceDetailModal* modal
) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, theme::kLockCardW, theme::kLockCardH);
    theme::style_card(card);
    lv_obj_set_style_pad_all(card, theme::kCardPad, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* hdr = theme::make_row(card, 32, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* title_wrap = theme::make_row(hdr, 30, LV_FLEX_ALIGN_START);
    lv_obj_set_flex_grow(title_wrap, 1);
    lv_obj_set_style_pad_column(title_wrap, 8, 0);

    lv_obj_t* icon_lbl = lv_label_create(title_wrap);
    lv_obj_set_style_text_font(icon_lbl, &font_lucide_22, 0);

    lv_obj_t* title = lv_label_create(title_wrap);
    lv_label_set_text(title, entity.name.c_str());
    lv_obj_set_flex_grow(title, 1);
    lv_obj_set_height(title, 28);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    lv_obj_t* status_lbl = lv_label_create(hdr);
    lv_obj_set_style_text_font(status_lbl, &font_inter_18, 0);

    lv_obj_t* row = theme::make_row(card, 46, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 10, 0);

    struct LockBtnCtx {
        app::AppState* state;
        std::string entity_id;
        std::string name;
        bool lock_action;
        DeviceDetailModal* modal;
    };

    auto add_btn = [&](const char* ico, const char* txt, lv_color_t bg, bool do_lock) {
        lv_obj_t* b = theme::make_icon_button(row, ico, txt, 0, 44, bg);
        lv_obj_set_flex_grow(b, 1);
        auto* ctx = theme::attach_ctx(b, LockBtnCtx{&state, entity.entity_id, entity.name, do_lock, modal});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<LockBtnCtx*>(lv_event_get_user_data(e));
            if (!c->lock_action && c->state->has_settings_pin() && c->modal) {
                auto* st = c->state;
                const std::string eid = c->entity_id;
                c->modal->open_pin_prompt(
                    icons::kUnlock, theme::col_amber(), c->name, i18n::kPinUnlockDoor,
                    [st, eid](const std::string& pin) {
                        if (!st->verify_settings_pin(pin)) return false;
                        st->send_lock_command(eid, false);
                        return true;
                    }
                );
                return;
            }
            c->state->send_lock_command(c->entity_id, c->lock_action);
        }, LV_EVENT_CLICKED, ctx);
    };
    add_btn(icons::kLock,   i18n::kLockActionLock,   theme::col_green_dark(), true);
    add_btn(icons::kUnlock, i18n::kLockActionUnlock, theme::col_amber_dark(), false);

    LockCardView view{entity.entity_id, icon_lbl, status_lbl};
    view.sync(entity);
    return view;
}

void BinarySensorCardView::sync(const app::BinarySensorEntity& entity) const {
    if (!state_lbl || !icon_lbl || !card) return;
    if (cache_.valid &&
        cache_.device_class == entity.device_class &&
        cache_.is_on == entity.is_on) {
        return;
    }
    cache_.valid = true;
    cache_.device_class = entity.device_class;
    cache_.is_on = entity.is_on;

    const auto& dc = entity.device_class;
    const bool is_safety = (dc == "smoke" || dc == "moisture" || dc == "gas");
    const bool is_motion = (dc == "motion" || dc == "occupancy" || dc == "vibration");

    const char* txt = i18n::kSensorClosed;
    if (is_safety) {
        txt = entity.is_on ? i18n::kSensorAlert : i18n::kSensorClear;
    } else if (is_motion) {
        txt = entity.is_on ? i18n::kSensorDetected : i18n::kSensorClear;
    } else {
        txt = entity.is_on ? i18n::kSensorOpen : i18n::kSensorClosed;
    }

    const lv_color_t col = !entity.is_on
        ? theme::col_green()
        : (is_safety ? theme::col_red() : theme::col_amber());
    const lv_color_t border = !entity.is_on
        ? theme::col_border()
        : (is_safety ? theme::col_red() : theme::col_amber());

    lv_label_set_text(state_lbl, txt);
    lv_obj_set_style_text_color(state_lbl, col, 0);
    lv_obj_set_style_text_color(icon_lbl, col, 0);
    lv_obj_set_style_border_color(card, border, 0);
}

BinarySensorCardView create_binary_sensor_card(
    lv_obj_t* parent,
    const app::BinarySensorEntity& entity,
    const std::string& area_name
) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, theme::kBinarySensorCardW, theme::kBinarySensorCardH);
    theme::style_card(card);
    lv_obj_set_style_pad_all(card, theme::kCardPad, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* hdr = theme::make_row(card, 28, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(hdr, 8, 0);

    const auto& dc = entity.device_class;
    const char* ico = icons::kTriangleAlert;
    if (dc == "moisture") ico = icons::kDroplet;
    else if (dc == "motion" || dc == "occupancy") ico = icons::kEye;
    else if (dc == "door" || dc == "window" || dc == "garage_door" || dc == "opening") ico = icons::kDoorOpen;

    lv_obj_t* icon_lbl = lv_label_create(hdr);
    lv_label_set_text(icon_lbl, ico);
    lv_obj_set_style_text_font(icon_lbl, &font_lucide_22, 0);

    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, entity.name.c_str());
    lv_obj_set_flex_grow(title, 1);
    lv_obj_set_height(title, 26);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, &font_inter_18, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    if (!area_name.empty()) {
        lv_obj_t* area_lbl = lv_label_create(card);
        lv_label_set_text(area_lbl, area_name.c_str());
        lv_obj_set_style_text_font(area_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(area_lbl, theme::col_text_muted(), 0);
    }

    lv_obj_t* state_lbl = lv_label_create(card);
    lv_obj_set_style_text_font(state_lbl, &font_inter_24, 0);

    BinarySensorCardView view{entity.entity_id, card, icon_lbl, state_lbl};
    view.sync(entity);
    return view;
}

} // namespace ui
