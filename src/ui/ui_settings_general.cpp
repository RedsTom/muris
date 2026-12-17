#include "ui_settings_general.hpp"

#include "ui_settings_helpers.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_keyboard.hpp"
#include "ui_theme.hpp"

#include <cstdio>
#include <string>

namespace ui {
namespace {

std::string indoor_temp_unit(const app::AppState& state) {
    const std::string& eid = state.indoor_temp_entity();
    if (!eid.empty()) {
        if (const auto* s = state.find_temp_or_humidity_sensor(eid)) {
            if (!s->unit.empty()) return s->unit;
        }
    }
    for (const auto& s : state.temp_sensors()) {
        if (!s.unit.empty()) return s.unit;
    }
    return "°C";
}

} // namespace

SettingsGeneralTab::SettingsGeneralTab(lv_obj_t* parent, app::AppState& state)
    : state_(state) {
    root_ = settings::make_page_root(parent, 28);

    build_status_card();
    build_stats_grid();
    if (!state_.is_ha_config_locked()) {
        build_ha_config_card();
    }
}

SettingsGeneralTab::~SettingsGeneralTab() {
    if (ha_cfg_overlay_) {
        lv_obj_delete(ha_cfg_overlay_);
        ha_cfg_overlay_ = nullptr;
    }
}

void SettingsGeneralTab::build_status_card() {
    lv_obj_t* card = settings::make_card(root_, 14);

    lv_obj_t* hdr = theme::make_row(card, 40, LV_FLEX_ALIGN_SPACE_BETWEEN);

    lv_obj_t* left = theme::make_row(hdr, 40, LV_FLEX_ALIGN_START);
    lv_obj_set_width(left, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(left, 14, 0);

    lv_obj_t* title_row = theme::make_card_header(left, icons::kHome, i18n::kConnectedHomeCard);
    lv_obj_set_width(title_row, LV_SIZE_CONTENT);

    badge_box_ = lv_obj_create(left);
    lv_obj_set_size(badge_box_, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_bg_color(badge_box_, theme::col_surface_alt(), 0);
    lv_obj_set_style_bg_opa(badge_box_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(badge_box_, theme::col_border(), 0);
    lv_obj_set_style_border_width(badge_box_, 1, 0);
    lv_obj_set_style_radius(badge_box_, 16, 0);
    lv_obj_set_style_pad_hor(badge_box_, 12, 0);
    lv_obj_set_style_pad_ver(badge_box_, 0, 0);
    lv_obj_set_style_pad_column(badge_box_, 8, 0);
    lv_obj_set_flex_flow(badge_box_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(badge_box_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(badge_box_, LV_OBJ_FLAG_SCROLLABLE);

    badge_dot_ = lv_obj_create(badge_box_);
    lv_obj_set_size(badge_dot_, 10, 10);
    lv_obj_set_style_radius(badge_dot_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(badge_dot_, theme::col_amber(), 0);
    lv_obj_set_style_bg_opa(badge_dot_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(badge_dot_, 0, 0);

    badge_lbl_ = lv_label_create(badge_box_);
    lv_label_set_text(badge_lbl_, i18n::kStatusBadgeOffline);
    lv_obj_set_style_text_font(badge_lbl_, &font_inter_18, 0);
    lv_obj_set_style_text_color(badge_lbl_, theme::col_amber(), 0);

    lv_obj_t* btn_retry = theme::make_icon_button(hdr, icons::kRefresh, i18n::kRetry, 0, 38, theme::col_btn(), 14, 8);
    lv_obj_add_event_cb(btn_retry, [](lv_event_t* e) {
        static_cast<SettingsGeneralTab*>(lv_event_get_user_data(e))->state_.reconnect_ha();
    }, LV_EVENT_CLICKED, this);

    bar_ha_progress_ = lv_bar_create(card);
    lv_obj_set_size(bar_ha_progress_, LV_PCT(100), 10);
    lv_bar_set_range(bar_ha_progress_, 0, 100);
    lv_bar_set_value(bar_ha_progress_, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar_ha_progress_, theme::col_surface_alt(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar_ha_progress_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar_ha_progress_, 5, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar_ha_progress_, theme::col_primary(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar_ha_progress_, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar_ha_progress_, 5, LV_PART_INDICATOR);
    lv_obj_add_flag(bar_ha_progress_, LV_OBJ_FLAG_HIDDEN);

    lbl_ha_detail_ = lv_label_create(card);
    lv_obj_set_width(lbl_ha_detail_, LV_PCT(100));
    lv_label_set_long_mode(lbl_ha_detail_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(lbl_ha_detail_, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_ha_detail_, theme::col_text(), 0);

    lbl_ha_sub_ = lv_label_create(card);
    lv_obj_set_width(lbl_ha_sub_, LV_PCT(100));
    lv_label_set_long_mode(lbl_ha_sub_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(lbl_ha_sub_, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_ha_sub_, theme::col_text_muted(), 0);
    lv_obj_add_flag(lbl_ha_sub_, LV_OBJ_FLAG_HIDDEN);
}

lv_obj_t* SettingsGeneralTab::make_stat_tile(
    lv_obj_t* parent, const char* icon, lv_color_t accent, const char* label
) {
    lv_obj_t* tile = lv_obj_create(parent);
    lv_obj_set_size(tile, 233, 112);
    theme::style_card(tile);
    lv_obj_set_style_pad_all(tile, 16, 0);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* top = theme::make_row(tile, 26, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(top, 8, 0);

    lv_obj_t* ico = lv_label_create(top);
    lv_label_set_text(ico, icon);
    lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico, accent, 0);

    lv_obj_t* lbl = lv_label_create(top);
    lv_label_set_text(lbl, label);
    lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);

    lv_obj_t* val = lv_label_create(tile);
    lv_label_set_text(val, i18n::kNoData);
    lv_obj_set_style_text_font(val, &font_inter_32, 0);
    lv_obj_set_style_text_color(val, theme::col_text(), 0);
    return val;
}

void SettingsGeneralTab::build_stats_grid() {
    lv_obj_t* grid = lv_obj_create(root_);
    lv_obj_set_width(grid, settings::kCardWidth);
    lv_obj_set_height(grid, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(grid, 0, 0);
    lv_obj_set_style_pad_all(grid, 0, 0);
    lv_obj_set_style_pad_row(grid, 16, 0);
    lv_obj_set_style_pad_column(grid, 16, 0);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(grid, LV_OBJ_FLAG_SCROLLABLE);

    val_areas_       = make_stat_tile(grid, icons::kHome,        theme::col_primary(), i18n::kStatAreas);
    val_devices_     = make_stat_tile(grid, icons::kPlug,          theme::col_primary(), i18n::kStatDevices);
    val_lights_      = make_stat_tile(grid, icons::kSun,         theme::col_amber(),   i18n::kStatLightsOn);
    val_indoor_temp_ = make_stat_tile(grid, icons::kThermometer, theme::col_green(),   i18n::kStatIndoorTemp);
    val_covers_      = make_stat_tile(grid, icons::kBlinds,     theme::col_primary(), i18n::kStatCovers);
    val_climates_    = make_stat_tile(grid, icons::kThermometer, theme::col_amber(),   i18n::kStatClimates);
    val_sensors_     = make_stat_tile(grid, icons::kEye,         theme::col_primary(), i18n::kStatSensors);
    val_security_    = make_stat_tile(grid, icons::kShield,      theme::col_green(),   i18n::kStatAlarmsVacuums);
}

void SettingsGeneralTab::build_ha_config_card() {
    lv_obj_t* card = settings::make_card(root_, 12);

    lv_obj_t* row = theme::make_row(card, 44, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* hdr = theme::make_card_header(row, icons::kGlobe, i18n::kHaConfigCard, theme::col_primary());
    lv_obj_set_width(hdr, LV_SIZE_CONTENT);

    lv_obj_t* btn = theme::make_icon_button(row, icons::kSliders, i18n::kHaConfigBtn, 0, 40, theme::col_btn(), 14, 8);
    lv_obj_add_event_cb(btn, [](lv_event_t* e) {
        static_cast<SettingsGeneralTab*>(lv_event_get_user_data(e))->open_ha_config_modal();
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* hint = lv_label_create(card);
    const std::string& cur_url = state_.ha_url();
    lv_label_set_text(hint, cur_url.empty() ? i18n::kHaUrlHint : cur_url.c_str());
    lv_obj_set_width(hint, LV_PCT(100));
    lv_label_set_long_mode(hint, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(hint, &font_inter_18, 0);
    lv_obj_set_style_text_color(hint, theme::col_text_muted(), 0);
}

void SettingsGeneralTab::open_ha_config_modal() {
    if (!ha_cfg_overlay_) {
        ha_cfg_overlay_ = theme::make_backdrop(lv_screen_active());
        lv_obj_t* dlg = settings::make_dialog(ha_cfg_overlay_, 720, 28, 22, 10);

        lv_obj_t* title = theme::make_card_header(dlg, icons::kGlobe, i18n::kHaConfigCard, theme::col_primary());
        lv_obj_set_width(title, LV_SIZE_CONTENT);

        auto attach_focus_kb = [this](lv_obj_t* ta) {
            lv_obj_add_event_cb(ta, [](lv_event_t* e) {
                auto* self = static_cast<SettingsGeneralTab*>(lv_event_get_user_data(e));
                auto* t = static_cast<lv_obj_t*>(lv_event_get_target(e));
                if (self->ha_cfg_kb_) lv_keyboard_set_textarea(self->ha_cfg_kb_, t);
            }, LV_EVENT_FOCUSED, this);
        };

        ha_cfg_ta_url_     = settings::make_textfield(dlg, i18n::kHaUrlHint, false);
        ha_cfg_ta_token_   = settings::make_textfield(dlg, i18n::kHaTokenHint, true);
        ha_cfg_ta_weather_ = settings::make_textfield(dlg, i18n::kHaWeatherHint, false);
        attach_focus_kb(ha_cfg_ta_url_);
        attach_focus_kb(ha_cfg_ta_token_);
        attach_focus_kb(ha_cfg_ta_weather_);

        lv_obj_t* row = settings::make_dialog_actions(dlg, 46);

        lv_obj_t* btn_cancel = theme::make_button(row, i18n::kCancel, 0, 44, theme::col_btn(), &font_inter_18);
        lv_obj_set_flex_grow(btn_cancel, 1);
        lv_obj_add_event_cb(btn_cancel, [](lv_event_t* e) {
            auto* self = static_cast<SettingsGeneralTab*>(lv_event_get_user_data(e));
            theme::backdrop_fade_out(self->ha_cfg_overlay_);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* btn_save = theme::make_icon_button(row, icons::kCheck, i18n::kHaConnectBtn, 0, 44, theme::col_green_dark());
        lv_obj_set_flex_grow(btn_save, 2);
        lv_obj_add_event_cb(btn_save, [](lv_event_t* e) {
            auto* self = static_cast<SettingsGeneralTab*>(lv_event_get_user_data(e));
            self->state_.set_ha_config(
                lv_textarea_get_text(self->ha_cfg_ta_url_),
                lv_textarea_get_text(self->ha_cfg_ta_token_),
                lv_textarea_get_text(self->ha_cfg_ta_weather_)
            );
            theme::backdrop_fade_out(self->ha_cfg_overlay_);
        }, LV_EVENT_CLICKED, this);

        ha_cfg_kb_ = create_styled_keyboard(ha_cfg_overlay_, 280, false);
        lv_keyboard_set_textarea(ha_cfg_kb_, ha_cfg_ta_url_);
        lv_obj_add_event_cb(ha_cfg_kb_, [](lv_event_t* e) {
            auto* self = static_cast<SettingsGeneralTab*>(lv_event_get_user_data(e));
            theme::backdrop_fade_out(self->ha_cfg_overlay_);
        }, LV_EVENT_CANCEL, this);
    }

    lv_textarea_set_text(ha_cfg_ta_url_, state_.ha_url().c_str());
    lv_textarea_set_text(ha_cfg_ta_token_, state_.ha_token().c_str());
    lv_textarea_set_text(ha_cfg_ta_weather_, state_.ha_weather_entity().c_str());
    lv_obj_add_state(ha_cfg_ta_url_, LV_STATE_FOCUSED);
    lv_keyboard_set_textarea(ha_cfg_kb_, ha_cfg_ta_url_);
    theme::backdrop_fade_in(ha_cfg_overlay_);
}

void SettingsGeneralTab::sync(const app::AppState& state) {
    if (!root_ || !lv_obj_is_visible(root_)) return;

    const bool loading = state.is_loading_devices();
    const std::size_t total_devices =
        state.lights().size() + state.covers().size() + state.locks().size() +
        state.binary_sensors().size() + state.climates().size() + state.alarms().size() +
        state.vacuums().size() + state.temp_sensors().size() + state.humidity_sensors().size();

    lv_color_t badge_col = theme::col_amber();
    const char* badge_text = i18n::kStatusBadgeOffline;
    std::string detail_str = i18n::kDisconnectedHome;
    std::string sub_str;
    int progress = -1;

    if (loading) {
        const auto ls = state.loading_status();
        badge_col = theme::col_amber();
        badge_text = i18n::kStatusBadgeSyncing;
        detail_str = ls.label;
        progress = ls.percent;
        if (total_devices > 0) {
            sub_str = i18n::kStatusCacheHint;
        }
    } else {
        if (state.conn_state() == ha::HaConnState::Connected) {
            badge_col = theme::col_green();
            badge_text = i18n::kStatusBadgeConnected;
            detail_str = i18n::kStatusLiveSync;
        } else if (state.conn_state() == ha::HaConnState::Error) {
            badge_col = theme::col_red();
            badge_text = i18n::kStatusBadgeError;
            detail_str = state.conn_detail().empty() ? i18n::kUnreachableHome : state.conn_detail();
        } else {
            badge_col = theme::col_amber();
            badge_text = i18n::kStatusBadgeOffline;
            detail_str = state.conn_detail().empty() ? i18n::kDisconnectedHome : state.conn_detail();
        }
    }

    auto& c = sync_cache_;
    const bool valid = c.valid;

    if (bar_ha_progress_) {
        if (!valid || c.loading != loading) {
            if (loading) lv_obj_remove_flag(bar_ha_progress_, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(bar_ha_progress_, LV_OBJ_FLAG_HIDDEN);
        }
        if (loading && (!valid || c.progress != progress)) {
            lv_bar_set_value(bar_ha_progress_, progress, LV_ANIM_OFF);
        }
    }
    c.loading = loading;
    c.progress = progress;

    const bool col_changed = !valid || !lv_color_eq(c.badge_col, badge_col);
    if (col_changed) {
        if (badge_dot_) lv_obj_set_style_bg_color(badge_dot_, badge_col, 0);
        if (badge_lbl_) lv_obj_set_style_text_color(badge_lbl_, badge_col, 0);
        if (badge_box_) lv_obj_set_style_border_color(badge_box_, badge_col, 0);
        c.badge_col = badge_col;
    }

    auto sync_lbl = [valid](lv_obj_t* lbl, std::string& cached, const std::string& next) {
        if (!lbl) return;
        if (!valid || cached != next) {
            cached = next;
            lv_label_set_text(lbl, cached.c_str());
        }
    };

    sync_lbl(badge_lbl_, c.badge_text, badge_text);
    sync_lbl(lbl_ha_detail_, c.detail, detail_str);

    if (lbl_ha_sub_) {
        const bool was_empty = c.sub.empty();
        const bool is_empty = sub_str.empty();
        if (!valid || was_empty != is_empty) {
            if (is_empty) lv_obj_add_flag(lbl_ha_sub_, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_remove_flag(lbl_ha_sub_, LV_OBJ_FLAG_HIDDEN);
        }
        if (!is_empty && (!valid || c.sub != sub_str)) {
            lv_label_set_text(lbl_ha_sub_, sub_str.c_str());
        }
        c.sub = std::move(sub_str);
    }

    char buf[32];
    if (val_areas_) {
        std::snprintf(buf, sizeof(buf), "%zu", state.areas().size());
        sync_lbl(val_areas_, c.areas, buf);
    }
    if (val_devices_) {
        std::snprintf(buf, sizeof(buf), "%zu", total_devices);
        sync_lbl(val_devices_, c.devices, buf);
    }
    if (val_lights_) {
        std::snprintf(buf, sizeof(buf), "%d / %zu", state.active_light_count(), state.lights().size());
        sync_lbl(val_lights_, c.lights, buf);
    }
    if (val_indoor_temp_) {
        if (const auto t = state.resolve_indoor_temp(); t.has_value()) {
            const std::string unit = indoor_temp_unit(state);
            std::snprintf(buf, sizeof(buf), i18n::kSensorValueUnitFmt, static_cast<double>(*t), unit.c_str());
            sync_lbl(val_indoor_temp_, c.indoor_temp, buf);
        } else {
            sync_lbl(val_indoor_temp_, c.indoor_temp, i18n::kNoData);
        }
    }
    if (val_covers_) {
        std::snprintf(buf, sizeof(buf), "%zu", state.covers().size());
        sync_lbl(val_covers_, c.covers, buf);
    }
    if (val_climates_) {
        std::snprintf(buf, sizeof(buf), "%zu", state.climates().size());
        sync_lbl(val_climates_, c.climates, buf);
    }
    if (val_sensors_) {
        const std::size_t sensors_cnt =
            state.binary_sensors().size() + state.temp_sensors().size() + state.humidity_sensors().size();
        std::snprintf(buf, sizeof(buf), "%zu", sensors_cnt);
        sync_lbl(val_sensors_, c.sensors, buf);
    }
    if (val_security_) {
        const std::size_t sec_cnt = state.locks().size() + state.alarms().size() + state.vacuums().size();
        std::snprintf(buf, sizeof(buf), "%zu", sec_cnt);
        sync_lbl(val_security_, c.security, buf);
    }
    c.valid = true;
}

} // namespace ui
