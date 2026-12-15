#include "ui_dashboard.hpp"

#include "../app/i18n.hpp"
#include "../app/json_helpers.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cstdio>
#include <cstring>

namespace ui {
namespace {

constexpr uint32_t kPollIntervalMs = 250;

lv_obj_t* make_square_icon_btn(lv_obj_t* parent, const char* icon_utf8) {
    lv_obj_t* btn = lv_button_create(parent);
    theme::style_button_no_press_morph(btn);
    lv_obj_set_size(btn, 48, 48);
    lv_obj_set_style_bg_color(btn, theme::col_btn(), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, theme::col_border(), 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);

    lv_obj_t* ico = lv_label_create(btn);
    lv_label_set_text(ico, icon_utf8);
    lv_obj_set_style_text_font(ico, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico, theme::col_text(), 0);
    lv_obj_center(ico);
    return btn;
}

} // namespace

UiDashboard::UiDashboard(
    app::AppState& state,
    platform::IWifiManager& wifi_mgr,
    platform::IBacklight& backlight
) : state_(state), wifi_mgr_(wifi_mgr), backlight_(backlight) {
    lv_obj_t* scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, theme::col_bg(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lockscreen_ = std::make_unique<LockScreenView>(scr, state_);
    lockscreen_->set_ambiance(static_cast<AmbianceMode>(state_.ambiance_mode()));
    backlight_.set_brightness(static_cast<uint8_t>(state_.brightness()));

    build_topbar(scr);
    device_modal_  = std::make_unique<DeviceDetailModal>(scr, state_);
    control_panel_ = std::make_unique<ControlPanelView>(scr, state_, device_modal_.get());
    temps_view_    = std::make_unique<TemperaturesView>(scr, state_, device_modal_.get());
    weather_view_  = std::make_unique<WeatherView>(scr);
    energy_view_   = std::make_unique<EnergyView>(scr);
    settings_      = std::make_unique<SettingsView>(
        scr, state_, wifi_mgr, backlight_, *lockscreen_, device_modal_.get(), [this]() { sync_values(); });

    build_bottom_bar(scr);
    build_sleep_overlay(scr);

    sync();
    select_page(PageId::LockScreen);
    update_clock();

    poll_timer_ = lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<UiDashboard*>(lv_timer_get_user_data(t));
        self->update_clock();
        if (self->state_.is_structure_dirty() || self->state_.is_weather_dirty() ||
            self->state_.is_energy_dirty() ||
            self->state_.is_history_dirty() || self->state_.is_values_dirty()) {
            self->sync();
        } else if (self->state_.is_loading_devices()) {
            self->settings_->sync(self->state_);
            self->control_panel_->sync_values();
            if (self->lbl_top_sync_) {
                lv_label_set_text(self->lbl_top_sync_, self->state_.loading_status().label.c_str());
                lv_obj_remove_flag(self->lbl_top_sync_, LV_OBJ_FLAG_HIDDEN);
            }
        }
        const int timeout_s = self->state_.sleep_timeout_sec();
        if (timeout_s > 0 && self->backlight_.is_awake()) {
            if (lv_display_get_inactive_time(nullptr) >= static_cast<uint32_t>(timeout_s) * 1000U) {
                self->enter_sleep();
            }
        }
    }, kPollIntervalMs, this);
}

UiDashboard::~UiDashboard() {
    if (poll_timer_) {
        lv_timer_delete(poll_timer_);
        poll_timer_ = nullptr;
    }
}

void UiDashboard::build_topbar(lv_obj_t* scr) {
    topbar_ = lv_obj_create(scr);
    lv_obj_set_size(topbar_, theme::kScreenWidth, theme::kTopbarHeight);
    lv_obj_set_pos(topbar_, 0, 0);
    lv_obj_set_style_bg_color(topbar_, theme::col_bar(), 0);
    lv_obj_set_style_bg_opa(topbar_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(topbar_, 0, 0);
    lv_obj_set_style_radius(topbar_, 0, 0);
    lv_obj_set_style_pad_hor(topbar_, 32, 0);
    lv_obj_set_style_pad_ver(topbar_, 16, 0);
    lv_obj_set_flex_flow(topbar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(topbar_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(topbar_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* left = theme::make_row(topbar_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(left, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(left, 14, 0);

    ico_top_ = lv_label_create(left);
    lv_label_set_text(ico_top_, icons::kSliders);
    lv_obj_set_style_text_font(ico_top_, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico_top_, theme::col_text(), 0);

    lbl_top_title_ = lv_label_create(left);
    lv_label_set_text(lbl_top_title_, i18n::kNavControlPanel);
    lv_obj_set_style_text_font(lbl_top_title_, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl_top_title_, theme::col_text(), 0);

    lbl_top_alerts_ = lv_label_create(left);
    lv_obj_set_style_text_font(lbl_top_alerts_, &font_inter_18, 0);
    lv_obj_set_style_bg_opa(lbl_top_alerts_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(lbl_top_alerts_, 10, 0);
    lv_obj_set_style_pad_hor(lbl_top_alerts_, 12, 0);
    lv_obj_set_style_pad_ver(lbl_top_alerts_, 6, 0);
    lv_obj_add_flag(lbl_top_alerts_, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t* dt_row = theme::make_row(topbar_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(dt_row, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(dt_row, 12, 0);

    lbl_top_sync_ = lv_label_create(dt_row);
    lv_obj_set_style_text_font(lbl_top_sync_, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_top_sync_, theme::col_text_muted(), 0);
    lv_obj_add_flag(lbl_top_sync_, LV_OBJ_FLAG_HIDDEN);

    ha_status_ico_ = lv_label_create(dt_row);
    lv_label_set_text(ha_status_ico_, icons::kHome);
    lv_obj_set_style_text_font(ha_status_ico_, &font_feather_22, 0);
    lv_obj_set_style_text_color(ha_status_ico_, theme::col_red(), 0);

    wifi_status_ico_ = lv_label_create(dt_row);
    lv_label_set_text(wifi_status_ico_, icons::kWifi);
    lv_obj_set_style_text_font(wifi_status_ico_, &font_feather_22, 0);
    lv_obj_set_style_text_color(wifi_status_ico_, theme::col_text_muted(), 0);

    lbl_top_datetime_ = lv_label_create(dt_row);
    lv_obj_set_style_text_font(lbl_top_datetime_, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl_top_datetime_, theme::col_text(), 0);
}

void UiDashboard::build_bottom_bar(lv_obj_t* scr) {
    bottom_bar_ = lv_obj_create(scr);
    lv_obj_set_size(bottom_bar_, theme::kScreenWidth, theme::kBottomBarH);
    lv_obj_set_pos(bottom_bar_, 0, theme::kBottomBarY);
    lv_obj_set_style_bg_color(bottom_bar_, theme::col_bar(), 0);
    lv_obj_set_style_border_width(bottom_bar_, 0, 0);
    lv_obj_set_style_radius(bottom_bar_, 0, 0);
    lv_obj_set_style_pad_hor(bottom_bar_, 32, 0);
    lv_obj_set_style_pad_ver(bottom_bar_, 16, 0);
    lv_obj_set_flex_flow(bottom_bar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bottom_bar_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(bottom_bar_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* nav_left = theme::make_row(bottom_bar_, 48, LV_FLEX_ALIGN_START);
    lv_obj_set_width(nav_left, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(nav_left, 12, 0);

    btn_nav_home_ = make_square_icon_btn(nav_left, icons::kHome);

    lv_obj_t* nav_group = lv_obj_create(nav_left);
    lv_obj_set_size(nav_group, LV_SIZE_CONTENT, 48);
    lv_obj_set_style_bg_color(nav_group, theme::col_btn(), 0);
    lv_obj_set_style_bg_opa(nav_group, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(nav_group, 10, 0);
    lv_obj_set_style_border_width(nav_group, 1, 0);
    lv_obj_set_style_border_color(nav_group, theme::col_border(), 0);
    lv_obj_set_style_pad_all(nav_group, 0, 0);
    lv_obj_set_style_pad_column(nav_group, 0, 0);
    lv_obj_set_style_clip_corner(nav_group, true, 0);
    lv_obj_set_flex_flow(nav_group, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav_group, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(nav_group, LV_OBJ_FLAG_SCROLLABLE);

    auto make_group_btn = [&](const char* icon_utf8, const char* text, bool has_divider) {
        lv_obj_t* b = theme::make_nav_button(nav_group, icon_utf8, text);
        lv_obj_set_height(b, 46);
        lv_obj_set_style_radius(b, 0, 0);
        lv_obj_set_style_border_width(b, has_divider ? 1 : 0, 0);
        lv_obj_set_style_border_side(b, LV_BORDER_SIDE_RIGHT, 0);
        lv_obj_set_style_border_color(b, theme::col_border(), 0);
        return b;
    };

    btn_nav_panel_    = make_group_btn(icons::kSliders,     i18n::kNavControlPanel, true);
    btn_nav_temps_    = make_group_btn(icons::kThermometer, i18n::kNavTemperatures, true);
    btn_nav_weather_  = make_group_btn(icons::kSun,         i18n::kNavWeather,      true);
    btn_nav_energy_   = make_group_btn(icons::kBolt,        i18n::kNavEnergy,       true);

    struct NavCtx { UiDashboard* dash; PageId page; };
    auto bind_nav = [&](lv_obj_t* btn, PageId page) {
        auto* ctx = theme::attach_ctx(btn, NavCtx{this, page});
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* c = static_cast<NavCtx*>(lv_event_get_user_data(e));
            if (c->page == PageId::Settings && c->dash->active_page_ != PageId::Settings &&
                c->dash->state_.has_settings_pin() && c->dash->device_modal_) {
                auto* dash = c->dash;
                dash->device_modal_->open_pin_prompt(
                    icons::kLock, theme::col_amber(), i18n::kNavSettings, i18n::kPinEnterSettings,
                    [dash](const std::string& pin) {
                        if (!dash->state_.verify_settings_pin(pin)) return false;
                        dash->select_page(PageId::Settings);
                        return true;
                    }
                );
                return;
            }
            c->dash->select_page(c->page);
        }, LV_EVENT_CLICKED, ctx);
    };

    bind_nav(btn_nav_home_,     PageId::LockScreen);
    bind_nav(btn_nav_panel_,    PageId::ControlPanel);
    bind_nav(btn_nav_temps_,    PageId::Temperatures);
    bind_nav(btn_nav_weather_,  PageId::Weather);
    bind_nav(btn_nav_energy_,   PageId::Energy);

    lv_obj_t* nav_right = theme::make_row(bottom_bar_, 48, LV_FLEX_ALIGN_START);
    lv_obj_set_width(nav_right, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(nav_right, 12, 0);

    lv_obj_t* btn_sleep = theme::make_nav_button(nav_right, icons::kMoon, i18n::kNavSleep);
    lv_obj_add_event_cb(btn_sleep, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->enter_sleep();
    }, LV_EVENT_CLICKED, this);

    btn_nav_settings_ = make_square_icon_btn(nav_right, icons::kGear);
    bind_nav(btn_nav_settings_, PageId::Settings);
}

void UiDashboard::build_sleep_overlay(lv_obj_t* scr) {
    sleep_overlay_ = lv_obj_create(scr);
    lv_obj_set_size(sleep_overlay_, theme::kScreenWidth, theme::kScreenHeight);
    lv_obj_set_pos(sleep_overlay_, 0, 0);
    lv_obj_set_style_bg_opa(sleep_overlay_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sleep_overlay_, 0, 0);
    lv_obj_set_style_radius(sleep_overlay_, 0, 0);
    lv_obj_add_flag(sleep_overlay_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(sleep_overlay_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(sleep_overlay_, LV_OBJ_FLAG_HIDDEN);

    // Absorb the first tap on wake so underlying widgets are never triggered.
    lv_obj_add_event_cb(sleep_overlay_, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->wake_up();
    }, LV_EVENT_CLICKED, this);
}

void UiDashboard::enter_sleep() {
    select_page(PageId::LockScreen);
    backlight_.set_awake(false);
    lv_obj_remove_flag(sleep_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(sleep_overlay_);
}

void UiDashboard::wake_up() {
    backlight_.set_awake(true);
    lv_obj_add_flag(sleep_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_display_trigger_activity(nullptr);
}

void UiDashboard::select_page(PageId page) {
    active_page_ = page;

    lv_obj_t* all_views[] = {
        lockscreen_->root(), control_panel_->root(), temps_view_->root(),
        weather_view_->root(), energy_view_->root(), settings_->root()
    };
    for (lv_obj_t* v : all_views) lv_obj_add_flag(v, LV_OBJ_FLAG_HIDDEN);

    const bool is_lock = (page == PageId::LockScreen);
    if (is_lock) {
        lv_obj_add_flag(topbar_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_opa(bottom_bar_, LV_OPA_TRANSP, 0);
    } else {
        lv_obj_remove_flag(topbar_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_opa(bottom_bar_, LV_OPA_COVER, 0);
    }

    switch (page) {
        case PageId::LockScreen:
            lv_obj_remove_flag(lockscreen_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::ControlPanel:
            lv_label_set_text(ico_top_, icons::kSliders);
            lv_label_set_text(lbl_top_title_, i18n::kNavControlPanel);
            lv_obj_remove_flag(control_panel_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::Temperatures:
            lv_label_set_text(ico_top_, icons::kThermometer);
            lv_label_set_text(lbl_top_title_, i18n::kNavTemperatures);
            lv_obj_remove_flag(temps_view_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::Weather:
            lv_label_set_text(ico_top_, icons::kSun);
            lv_label_set_text(lbl_top_title_, i18n::kNavWeather);
            lv_obj_remove_flag(weather_view_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::Energy:
            lv_label_set_text(ico_top_, icons::kBolt);
            lv_label_set_text(lbl_top_title_, i18n::kNavEnergy);
            lv_obj_remove_flag(energy_view_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::Settings:
            lv_label_set_text(ico_top_, icons::kGear);
            lv_label_set_text(lbl_top_title_, i18n::kNavSettings);
            lv_obj_remove_flag(settings_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
    }

    lv_obj_set_style_bg_color(btn_nav_home_,     page == PageId::LockScreen   ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_panel_,    page == PageId::ControlPanel ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_temps_,    page == PageId::Temperatures ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_weather_,  page == PageId::Weather      ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_energy_,   page == PageId::Energy       ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_settings_, page == PageId::Settings     ? theme::col_btn_active() : theme::col_btn(), 0);
}

void UiDashboard::update_optional_tabs() {
    auto set_vis = [&](lv_obj_t* btn, bool visible, PageId page) {
        if (!btn) return;
        if (visible) {
            lv_obj_remove_flag(btn, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
            if (active_page_ == page) select_page(PageId::LockScreen);
        }
    };

    set_vis(btn_nav_temps_,    temps_view_->has_visible_entities(),  PageId::Temperatures);
    set_vis(btn_nav_weather_,  state_.weather().has_extended_data(), PageId::Weather);
    set_vis(btn_nav_energy_,   state_.energy().available,            PageId::Energy);

    // Keep right divider on every visible group button except the last visible one.
    lv_obj_t* group_btns[] = {btn_nav_panel_, btn_nav_temps_, btn_nav_weather_, btn_nav_energy_};
    lv_obj_t* last_vis = nullptr;
    for (lv_obj_t* b : group_btns) {
        if (b && !lv_obj_has_flag(b, LV_OBJ_FLAG_HIDDEN)) last_vis = b;
    }
    for (lv_obj_t* b : group_btns) {
        if (b) lv_obj_set_style_border_width(b, (b == last_vis) ? 0 : 1, 0);
    }
}

void UiDashboard::update_topbar_status() {
    int ha_state = 2; // offline/error
    if (state_.is_loading_devices()) ha_state = 1; // loading
    else if (state_.conn_state() == ha::HaConnState::Connected) ha_state = 0; // connected
    if (ha_status_ico_ && ha_state != last_ha_icon_state_) {
        const lv_color_t col = (ha_state == 0) ? theme::col_green()
                              : (ha_state == 1 ? theme::col_amber() : theme::col_red());
        lv_obj_set_style_text_color(ha_status_ico_, col, 0);
        last_ha_icon_state_ = ha_state;
    }

    const int wifi_state = wifi_mgr_.is_connected() ? 0 : 1;
    if (wifi_status_ico_ && wifi_state != last_wifi_icon_state_) {
        lv_obj_set_style_text_color(wifi_status_ico_,
            wifi_state == 0 ? theme::col_green() : theme::col_text_muted(), 0);
        last_wifi_icon_state_ = wifi_state;
    }
}

void UiDashboard::update_clock() {
    update_topbar_status();
    const std::tm tm_now = app::util::local_time_now();
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s %d %s  %02d:%02d",
                  i18n::kDaysShort[tm_now.tm_wday % 7],
                  tm_now.tm_mday,
                  i18n::kMonthsShort[tm_now.tm_mon % 12],
                  tm_now.tm_hour,
                  tm_now.tm_min);
    // Only touch the label when the text changed (avoids a redundant invalidation every 250 ms).
    static char last_buf[64] = {0};
    if (std::strcmp(buf, last_buf) != 0) {
        lv_label_set_text(lbl_top_datetime_, buf);
        std::snprintf(last_buf, sizeof(last_buf), "%s", buf);
    }
    if (active_page_ == PageId::LockScreen) {
        lockscreen_->sync(state_);
    }

    if (backlight_.is_awake()) {
        backlight_.set_brightness(static_cast<uint8_t>(state_.effective_target_brightness(tm_now.tm_hour)));
    }
}

void UiDashboard::sync() {
    if (state_.ha_load_progress().active) {
        // Defer expensive full widget-tree rebuilds until the initial snapshot finishes;
        // only update lightweight status/progress labels so loading stays fast and fluid.
        settings_->sync(state_);
        control_panel_->sync_values();
        if (lbl_top_sync_) {
            lv_label_set_text(lbl_top_sync_, state_.loading_status().label.c_str());
            lv_obj_remove_flag(lbl_top_sync_, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

    if (state_.is_devices_list_dirty()) {
        settings_->rebuild_devices_list();
    }
    if (state_.is_structure_dirty()) {
        control_panel_->rebuild();
        temps_view_->rebuild();
        update_optional_tabs();
    }
    if (state_.is_weather_dirty()) {
        weather_view_->rebuild(state_);
        update_optional_tabs();
    }
    if (state_.is_energy_dirty()) {
        energy_view_->rebuild(state_);
        update_optional_tabs();
    }
    state_.clear_dirty();
    state_.save_cache_if_ready();
    sync_values();
}

void UiDashboard::sync_values() {
    lockscreen_->sync(state_);
    settings_->sync(state_);
    if (device_modal_) device_modal_->sync();

    if (lbl_top_sync_) {
        if (state_.is_loading_devices()) {
            lv_label_set_text(lbl_top_sync_, state_.loading_status().label.c_str());
            lv_obj_remove_flag(lbl_top_sync_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(lbl_top_sync_, LV_OBJ_FLAG_HIDDEN);
        }
    }

    update_topbar_status();

    if (lbl_top_alerts_) {
        const std::size_t alerts = state_.alert_binary_sensor_count();
        const std::size_t opens  = state_.open_binary_sensor_count();
        if (alerts > 0) {
            char abuf[48];
            std::snprintf(abuf, sizeof(abuf), i18n::kTopbarAlertFmt, static_cast<int>(alerts));
            lv_label_set_text(lbl_top_alerts_, abuf);
            lv_obj_set_style_bg_color(lbl_top_alerts_, theme::col_red_dark(), 0);
            lv_obj_set_style_text_color(lbl_top_alerts_, theme::col_red(), 0);
            lv_obj_remove_flag(lbl_top_alerts_, LV_OBJ_FLAG_HIDDEN);
        } else if (opens > 0) {
            char abuf[48];
            std::snprintf(abuf, sizeof(abuf), i18n::kTopbarOpenFmt, static_cast<int>(opens));
            lv_label_set_text(lbl_top_alerts_, abuf);
            lv_obj_set_style_bg_color(lbl_top_alerts_, theme::col_amber_dark(), 0);
            lv_obj_set_style_text_color(lbl_top_alerts_, theme::col_amber(), 0);
            lv_obj_remove_flag(lbl_top_alerts_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(lbl_top_alerts_, LV_OBJ_FLAG_HIDDEN);
        }
    }

    control_panel_->sync_values();
    temps_view_->sync_values();
}

} // namespace ui
