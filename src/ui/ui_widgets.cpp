#include "ui_widgets.hpp"
#include "../app/i18n.hpp"
#include "ui_device_modal.hpp"
#include "ui_theme.hpp"
#include "assets/ui_fonts.h"

#include <cstdio>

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

template <typename T>
T* attach_ctx(lv_obj_t* obj, T value) {
    auto* ptr = new T(std::move(value));
    lv_obj_add_event_cb(
        obj,
        [](lv_event_t* e) { delete static_cast<T*>(lv_event_get_user_data(e)); },
        LV_EVENT_DELETE,
        ptr
    );
    return ptr;
}

} // namespace

void LightCardView::sync(const app::LightEntity& entity) const {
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
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d%%", entity.position);
    lv_label_set_text(pos_lbl, buf);
    lv_slider_set_value(slider, entity.position, LV_ANIM_OFF);
}

void ThermostatCardView::sync(const app::ClimateEntity& entity) const {
    char buf[48];
    std::snprintf(buf, sizeof(buf), i18n::kCurrentTempFmt, entity.current_temp);
    lv_label_set_text(current_lbl, buf);

    std::snprintf(buf, sizeof(buf), "%.1f°C", entity.target_temp);
    lv_label_set_text(target_lbl, buf);

    const bool is_heat = (entity.hvac_mode == "heat");
    const bool is_cool = (entity.hvac_mode == "cool");
    const bool is_off  = (entity.hvac_mode == "off" || entity.hvac_mode.empty());

    const char* mode_txt = i18n::kModeOff;
    if (is_heat) mode_txt = i18n::kModeHeat;
    else if (is_cool) mode_txt = i18n::kModeCool;
    else if (entity.hvac_mode == "auto" || entity.hvac_mode == "heat_cool") mode_txt = i18n::kModeAuto;
    else if (!is_off) mode_txt = entity.hvac_mode.c_str();

    lv_color_t accent = is_heat ? theme::col_amber() : (is_cool ? theme::col_primary() : theme::col_text_muted());
    lv_color_t btn_bg = is_heat ? theme::col_amber_dark() : (is_off ? theme::col_surface_alt() : theme::col_btn_active());

    if (icon_lbl) lv_obj_set_style_text_color(icon_lbl, accent, 0);
    lv_obj_set_style_text_color(target_lbl, is_off ? theme::col_text_muted() : accent, 0);
    lv_label_set_text(mode_lbl, mode_txt);
    lv_obj_set_style_text_color(mode_lbl, is_off ? theme::col_text_muted() : accent, 0);
    lv_obj_set_style_bg_color(mode_btn, btn_bg, 0);
    lv_obj_set_style_border_color(mode_btn, is_off ? theme::col_border() : accent, 0);
}

void AlarmCardView::sync(const char* text, lv_color_t color) const {
    if (!status_lbl) return;
    lv_label_set_text(status_lbl, text);
    lv_obj_set_style_text_color(status_lbl, color, 0);
}

void TempSensorCardView::sync(const app::TempSensorEntity& entity) const {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f %s", entity.value, entity.unit.c_str());
    lv_label_set_text(value_lbl, buf);
}

void VacuumCardView::sync(const app::VacuumEntity& entity) const {
    const char* st = i18n::kVacIdle;
    lv_color_t col = theme::col_text_muted();
    if (entity.state == "cleaning")       { st = i18n::kVacCleaning;  col = theme::col_green(); }
    else if (entity.state == "docked")    { st = i18n::kVacDocked;    col = theme::col_primary(); }
    else if (entity.state == "paused")    { st = i18n::kVacPaused;    col = theme::col_amber(); }
    else if (entity.state == "returning") { st = i18n::kVacReturning; col = theme::col_amber(); }
    else if (entity.state == "error")     { st = i18n::kVacError;     col = theme::col_red(); }

    char buf[48];
    if (entity.battery_level >= 0) {
        std::snprintf(buf, sizeof(buf), "%s • %d%%", st, entity.battery_level);
    } else {
        std::snprintf(buf, sizeof(buf), "%s", st);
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
    lv_obj_set_size(btn, 310, 150);
    theme::style_card(btn);
    lv_obj_set_style_pad_all(btn, 20, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    auto* ctx = attach_ctx(btn, EntityCtx{&state, entity.entity_id, modal});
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
    lv_obj_set_style_text_font(icon_lbl, &font_feather_22, 0);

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
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, 440, 168);
    theme::style_card(card);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

    auto* card_ctx = attach_ctx(card, EntityCtx{&state, entity.entity_id, modal});
    lv_obj_add_event_cb(card, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        if (c->modal) {
            lv_indev_wait_release(lv_indev_active());
            c->modal->open_cover(c->entity_id);
        }
    }, LV_EVENT_LONG_PRESSED, card_ctx);

    lv_obj_t* hdr = theme::make_row(card, 34, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* name_lbl = lv_label_create(hdr);
    lv_label_set_text(name_lbl, entity.name.c_str());
    lv_obj_set_style_text_font(name_lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(name_lbl, theme::col_text(), 0);

    lv_obj_t* pos_lbl = lv_label_create(hdr);
    lv_obj_set_style_text_font(pos_lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(pos_lbl, theme::col_primary(), 0);

    lv_obj_t* slider = lv_slider_create(card);
    lv_obj_set_width(slider, LV_PCT(100));
    lv_obj_set_height(slider, 18);
    lv_slider_set_range(slider, 0, 100);
    lv_obj_set_style_bg_color(slider, theme::col_surface_alt(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, theme::col_primary(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, theme::col_text(), LV_PART_KNOB);

    auto* s_ctx = attach_ctx(slider, EntityCtx{&state, entity.entity_id});
    lv_obj_add_event_cb(slider, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
        c->state->send_cover_command(c->entity_id, app::CoverCommand::SetPosition, lv_slider_get_value(s));
    }, LV_EVENT_RELEASED, s_ctx);

    lv_obj_t* row = theme::make_row(card, 46, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 10, 0);
    struct BtnDef { const char* icon; const char* label; app::CoverCommand cmd; };
    const BtnDef defs[] = {
        {icons::kArrowUp,   i18n::kCoverOpen,  app::CoverCommand::Open},
        {icons::kStop,      i18n::kCoverStop,  app::CoverCommand::Stop},
        {icons::kArrowDown, i18n::kCoverClose, app::CoverCommand::Close},
    };
    for (const auto& d : defs) {
        lv_obj_t* b = theme::make_icon_button(row, d.icon, d.label, 0, 44, theme::col_surface_alt());
        lv_obj_set_flex_grow(b, 1);
        auto* b_ctx = attach_ctx(b, CoverCmdCtx{&state, entity.entity_id, d.cmd});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<CoverCmdCtx*>(lv_event_get_user_data(e));
            c->state->send_cover_command(c->entity_id, c->cmd);
        }, LV_EVENT_CLICKED, b_ctx);
    }

    CoverCardView view{entity.entity_id, pos_lbl, slider};
    view.sync(entity);
    return view;
}

ThermostatCardView create_thermostat_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::ClimateEntity& entity,
    DeviceDetailModal* modal
) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, 494, 176);
    theme::style_card(card);
    lv_obj_set_style_pad_all(card, 18, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

    auto* card_ctx = attach_ctx(card, EntityCtx{&state, entity.entity_id, modal});
    lv_obj_add_event_cb(card, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        if (c->modal) {
            lv_indev_wait_release(lv_indev_active());
            c->modal->open_climate(c->entity_id);
        }
    }, LV_EVENT_LONG_PRESSED, card_ctx);

    // Header: Icon + Title + Mode pill
    lv_obj_t* hdr = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(hdr, 10, 0);

    lv_obj_t* title_wrap = theme::make_row(hdr, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_flex_grow(title_wrap, 1);
    lv_obj_set_style_pad_column(title_wrap, 8, 0);
    lv_obj_add_flag(title_wrap, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_remove_flag(title_wrap, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* icon_lbl = lv_label_create(title_wrap);
    lv_label_set_text(icon_lbl, icons::kThermometer);
    lv_obj_set_style_text_font(icon_lbl, &font_feather_22, 0);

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
    auto* mode_ctx = attach_ctx(mode_btn, EntityCtx{&state, entity.entity_id});
    lv_obj_add_event_cb(mode_btn, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        c->state->toggle_climate_mode(c->entity_id);
    }, LV_EVENT_CLICKED, mode_ctx);

    // Bottom: Temps (left) + +/- buttons (right)
    lv_obj_t* bottom = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);

    lv_obj_t* temps_col = lv_obj_create(bottom);
    lv_obj_set_size(temps_col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(temps_col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(temps_col, 0, 0);
    lv_obj_set_style_pad_all(temps_col, 0, 0);
    lv_obj_set_flex_flow(temps_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(temps_col, 2, 0);
    lv_obj_add_flag(temps_col, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_remove_flag(temps_col, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(temps_col, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* current_lbl = lv_label_create(temps_col);
    lv_obj_set_style_text_font(current_lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(current_lbl, theme::col_text_muted(), 0);

    lv_obj_t* target_lbl = lv_label_create(temps_col);
    lv_obj_set_style_text_font(target_lbl, &font_inter_32, 0);

    lv_obj_t* step_row = theme::make_row(bottom, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(step_row, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(step_row, 8, 0);

    lv_obj_t* b_minus = theme::make_button(step_row, "-", 50, 48, theme::col_surface_alt(), &font_inter_24);
    lv_obj_set_style_radius(b_minus, 10, 0);
    auto* m_ctx = attach_ctx(b_minus, ClimateDeltaCtx{&state, entity.entity_id, -0.5f});
    lv_obj_add_event_cb(b_minus, [](lv_event_t* e) {
        auto* c = static_cast<ClimateDeltaCtx*>(lv_event_get_user_data(e));
        c->state->adjust_climate_temp(c->entity_id, c->delta);
    }, LV_EVENT_CLICKED, m_ctx);

    lv_obj_t* b_plus = theme::make_button(step_row, "+", 50, 48, theme::col_surface_alt(), &font_inter_24);
    lv_obj_set_style_radius(b_plus, 10, 0);
    auto* p_ctx = attach_ctx(b_plus, ClimateDeltaCtx{&state, entity.entity_id, 0.5f});
    lv_obj_add_event_cb(b_plus, [](lv_event_t* e) {
        auto* c = static_cast<ClimateDeltaCtx*>(lv_event_get_user_data(e));
        c->state->adjust_climate_temp(c->entity_id, c->delta);
    }, LV_EVENT_CLICKED, p_ctx);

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
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, 520, 140);
    theme::style_card(card);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

    auto* card_ctx = attach_ctx(card, EntityCtx{&state, entity.entity_id, modal});
    lv_obj_add_event_cb(card, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        if (c->modal) {
            lv_indev_wait_release(lv_indev_active());
            c->modal->open_alarm_pin(c->entity_id);
        }
    }, LV_EVENT_LONG_PRESSED, card_ctx);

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
        auto* ctx = attach_ctx(b, AlarmCmdCtx{&state, entity.entity_id, d.service, modal});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<AlarmCmdCtx*>(lv_event_get_user_data(e));
            if (std::string(c->service) == "alarm_disarm" && c->modal) {
                c->modal->open_alarm_pin(c->entity_id);
                return;
            }
            c->state->send_alarm_command(c->entity_id, c->service);
        }, LV_EVENT_CLICKED, ctx);
    }

    return AlarmCardView{entity.entity_id, status_lbl};
}

TempSensorCardView create_temp_sensor_card(
    lv_obj_t* parent,
    const app::TempSensorEntity& entity,
    const std::string& area_name
) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, 324, 146);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* hdr = theme::make_row(card, 24, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(hdr, 8, 0);

    lv_obj_t* ico = lv_label_create(hdr);
    lv_label_set_text(ico, entity.kind == app::SensorKind::Humidity ? icons::kDroplet : icons::kThermometer);
    lv_obj_set_style_text_font(ico, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico, theme::col_primary(), 0);

    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, entity.name.c_str());
    lv_obj_set_flex_grow(title, 1);
    lv_obj_set_height(title, 24);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, &font_inter_18, 0);
    lv_obj_set_style_text_color(title, theme::col_text_muted(), 0);

    if (!area_name.empty()) {
        lv_obj_t* area_lbl = lv_label_create(card);
        lv_label_set_text(area_lbl, area_name.c_str());
        lv_obj_set_style_text_font(area_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(area_lbl, theme::col_text_muted(), 0);
    }

    lv_obj_t* val = lv_label_create(card);
    lv_obj_set_style_text_font(val, &font_inter_32, 0);
    lv_obj_set_style_text_color(val, theme::col_primary(), 0);

    TempSensorCardView view{entity.entity_id, val};
    view.sync(entity);
    return view;
}

VacuumCardView create_vacuum_card(
    lv_obj_t* parent,
    app::AppState& state,
    const app::VacuumEntity& entity,
    DeviceDetailModal* modal
) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, 440, 140);
    theme::style_card(card);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

    auto* card_ctx = attach_ctx(card, EntityCtx{&state, entity.entity_id, modal});
    lv_obj_add_event_cb(card, [](lv_event_t* e) {
        auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
        if (c->modal) {
            lv_indev_wait_release(lv_indev_active());
            c->modal->open_vacuum(c->entity_id);
        }
    }, LV_EVENT_LONG_PRESSED, card_ctx);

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
        {icons::kBolt, i18n::kVacStart, "start"},
        {icons::kStop, i18n::kVacPause, "pause"},
        {icons::kHome, i18n::kVacDock,  "return_to_base"},
    };
    for (const auto& d : defs) {
        lv_obj_t* b = theme::make_icon_button(row, d.icon, d.label, 0, 44, theme::col_surface_alt());
        lv_obj_set_flex_grow(b, 1);
        auto* ctx = attach_ctx(b, VacuumCmdCtx{&state, entity.entity_id, d.service});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<VacuumCmdCtx*>(lv_event_get_user_data(e));
            c->state->send_vacuum_command(c->entity_id, c->service);
        }, LV_EVENT_CLICKED, ctx);
    }

    VacuumCardView view{entity.entity_id, status_lbl};
    view.sync(entity);
    return view;
}

} // namespace ui
