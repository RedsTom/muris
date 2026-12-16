#include "ui_dashboard.hpp"

#include "../app/i18n.hpp"
#include "../app/json_helpers.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cstdio>

namespace ui {
namespace {

constexpr uint32_t kPollIntervalMs = 250;
constexpr lv_coord_t kNavRadius = 10;

const PageDef kPageDefs[] = {
    {PageId::LockScreen,   icons::kHome,        ""},
    {PageId::ControlPanel, icons::kSliders,     i18n::kNavControlPanel},
    {PageId::Temperatures, icons::kThermometer, i18n::kNavTemperatures},
    {PageId::Weather,      icons::kSun,         i18n::kNavWeather},
    {PageId::Energy,       icons::kBolt,        i18n::kNavEnergy},
    {PageId::Settings,     icons::kGear,        i18n::kNavSettings},
};

} // namespace

const PageDef* find_page_def(PageId page) {
    for (const auto& def : kPageDefs) {
        if (def.id == page) return &def;
    }
    return nullptr;
}

/* ------------------------------- TopBarView ------------------------------- */

void TopBarView::build(lv_obj_t* scr) {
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

    ico_ = lv_label_create(left);
    lv_label_set_text(ico_, icons::kSliders);
    lv_obj_set_style_text_font(ico_, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico_, theme::col_text(), 0);

    title_ = lv_label_create(left);
    lv_label_set_text(title_, i18n::kNavControlPanel);
    lv_obj_set_style_text_font(title_, &font_inter_24, 0);
    lv_obj_set_style_text_color(title_, theme::col_text(), 0);

    alerts_ = lv_label_create(left);
    lv_obj_set_style_text_font(alerts_, &font_inter_18, 0);
    lv_obj_set_style_bg_opa(alerts_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(alerts_, 10, 0);
    lv_obj_set_style_pad_hor(alerts_, 12, 0);
    lv_obj_set_style_pad_ver(alerts_, 6, 0);
    lv_obj_add_flag(alerts_, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t* dt_row = theme::make_row(topbar_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(dt_row, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(dt_row, 12, 0);

    sync_ = lv_label_create(dt_row);
    lv_obj_set_style_text_font(sync_, &font_inter_18, 0);
    lv_obj_set_style_text_color(sync_, theme::col_text_muted(), 0);
    lv_obj_add_flag(sync_, LV_OBJ_FLAG_HIDDEN);

    ha_ico_ = lv_label_create(dt_row);
    lv_label_set_text(ha_ico_, icons::kHome);
    lv_obj_set_style_text_font(ha_ico_, &font_feather_22, 0);
    lv_obj_set_style_text_color(ha_ico_, theme::col_red(), 0);

    wifi_ico_ = lv_label_create(dt_row);
    lv_label_set_text(wifi_ico_, icons::kWifi);
    lv_obj_set_style_text_font(wifi_ico_, &font_feather_22, 0);
    lv_obj_set_style_text_color(wifi_ico_, theme::col_text_muted(), 0);

    datetime_ = lv_label_create(dt_row);
    lv_obj_set_style_text_font(datetime_, &font_inter_24, 0);
    lv_obj_set_style_text_color(datetime_, theme::col_text(), 0);
}

void TopBarView::set_visible(bool visible) {
    if (!topbar_) return;
    if (visible) lv_obj_remove_flag(topbar_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(topbar_, LV_OBJ_FLAG_HIDDEN);
}

void TopBarView::set_page(const PageDef& def) {
    if (!ico_ || !title_) return;
    lv_label_set_text(ico_, def.icon);
    lv_label_set_text(title_, def.title);
}

void TopBarView::update_status(const app::AppState& state, const platform::IWifiManager& wifi_mgr) {
    int ha_state = 2; // offline/error
    if (state.is_loading_devices()) ha_state = 1; // loading
    else if (state.conn_state() == ha::HaConnState::Connected) ha_state = 0; // connected
    if (ha_ico_ && ha_state != last_ha_icon_state_) {
        const lv_color_t col = (ha_state == 0) ? theme::col_green()
                              : (ha_state == 1 ? theme::col_amber() : theme::col_red());
        lv_obj_set_style_text_color(ha_ico_, col, 0);
        last_ha_icon_state_ = ha_state;
    }

    const int wifi_state = wifi_mgr.is_connected() ? 0 : 1;
    if (wifi_ico_ && wifi_state != last_wifi_icon_state_) {
        lv_obj_set_style_text_color(wifi_ico_,
            wifi_state == 0 ? theme::col_green() : theme::col_text_muted(), 0);
        last_wifi_icon_state_ = wifi_state;
    }
}

void TopBarView::update_clock_text() {
    if (!datetime_) return;
    const std::tm tm_now = app::util::local_time_now();
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s %d %s  %02d:%02d",
                  i18n::kDaysShort[tm_now.tm_wday % 7],
                  tm_now.tm_mday,
                  i18n::kMonthsShort[tm_now.tm_mon % 12],
                  tm_now.tm_hour,
                  tm_now.tm_min);
    // Only touch the label when the text changed (avoids a redundant invalidation every 250 ms).
    if (last_datetime_ != buf) {
        lv_label_set_text(datetime_, buf);
        last_datetime_ = buf;
    }
}

void TopBarView::update_sync_indicator(const app::AppState& state) {
    if (!sync_) return;
    if (state.is_loading_devices()) {
        const std::string text = state.loading_status().label;
        if (text != last_sync_text_) {
            lv_label_set_text(sync_, text.c_str());
            last_sync_text_ = text;
        }
        lv_obj_remove_flag(sync_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(sync_, LV_OBJ_FLAG_HIDDEN);
    }
}

void TopBarView::update_alerts(const app::AppState& state) {
    if (!alerts_) return;
    const std::size_t alerts = state.alert_binary_sensor_count();
    const std::size_t opens  = state.open_binary_sensor_count();
    char abuf[48];
    if (alerts > 0) {
        std::snprintf(abuf, sizeof(abuf), i18n::kTopbarAlertFmt, static_cast<int>(alerts));
        lv_label_set_text(alerts_, abuf);
        lv_obj_set_style_bg_color(alerts_, theme::col_red_dark(), 0);
        lv_obj_set_style_text_color(alerts_, theme::col_red(), 0);
        lv_obj_remove_flag(alerts_, LV_OBJ_FLAG_HIDDEN);
    } else if (opens > 0) {
        std::snprintf(abuf, sizeof(abuf), i18n::kTopbarOpenFmt, static_cast<int>(opens));
        lv_label_set_text(alerts_, abuf);
        lv_obj_set_style_bg_color(alerts_, theme::col_amber_dark(), 0);
        lv_obj_set_style_text_color(alerts_, theme::col_amber(), 0);
        lv_obj_remove_flag(alerts_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(alerts_, LV_OBJ_FLAG_HIDDEN);
    }
}

/* ------------------------------ BottomNavView ----------------------------- */

lv_obj_t* BottomNavView::make_group_btn(lv_obj_t* group, const PageDef& def, bool has_divider) {
    lv_obj_t* b = theme::make_nav_button(group, def.icon, def.title);
    lv_obj_set_height(b, 46);
    lv_obj_set_style_radius(b, 0, 0);
    lv_obj_set_style_border_width(b, has_divider ? 1 : 0, 0);
    lv_obj_set_style_border_side(b, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_border_color(b, theme::col_border(), 0);
    return b;
}

void BottomNavView::bind_nav(lv_obj_t* btn, PageId page, const NavFn& on_select) {
    theme::on_click(btn, [on_select, page]() {
        if (on_select) on_select(page);
    });
}

void BottomNavView::build(lv_obj_t* scr, NavFn on_select, std::function<void()> on_sleep) {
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

    const PageDef* home_def = find_page_def(PageId::LockScreen);
    btn_home_ = theme::make_square_icon_button(nav_left, home_def ? home_def->icon : icons::kHome);
    lv_obj_set_style_radius(btn_home_, kNavRadius, 0);
    bind_nav(btn_home_, PageId::LockScreen, on_select);

    lv_obj_t* nav_group = lv_obj_create(nav_left);
    lv_obj_set_size(nav_group, LV_SIZE_CONTENT, 48);
    lv_obj_set_style_bg_color(nav_group, theme::col_btn(), 0);
    lv_obj_set_style_bg_opa(nav_group, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(nav_group, kNavRadius, 0);
    lv_obj_set_style_border_width(nav_group, 1, 0);
    lv_obj_set_style_border_color(nav_group, theme::col_border(), 0);
    lv_obj_set_style_pad_all(nav_group, 0, 0);
    lv_obj_set_style_pad_column(nav_group, 0, 0);
    lv_obj_set_style_clip_corner(nav_group, true, 0);
    lv_obj_set_flex_flow(nav_group, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav_group, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(nav_group, LV_OBJ_FLAG_SCROLLABLE);

    const PageDef* panel_def   = find_page_def(PageId::ControlPanel);
    const PageDef* temps_def   = find_page_def(PageId::Temperatures);
    const PageDef* weather_def = find_page_def(PageId::Weather);
    const PageDef* energy_def  = find_page_def(PageId::Energy);
    const PageDef* settings_def = find_page_def(PageId::Settings);
    const PageDef fallback{PageId::ControlPanel, icons::kSliders, i18n::kNavControlPanel};

    btn_panel_    = make_group_btn(nav_group, panel_def ? *panel_def : fallback, true);
    btn_temps_    = make_group_btn(nav_group, temps_def ? *temps_def : fallback, true);
    btn_weather_  = make_group_btn(nav_group, weather_def ? *weather_def : fallback, true);
    btn_energy_   = make_group_btn(nav_group, energy_def ? *energy_def : fallback, true);

    bind_nav(btn_panel_,   PageId::ControlPanel, on_select);
    bind_nav(btn_temps_,   PageId::Temperatures, on_select);
    bind_nav(btn_weather_, PageId::Weather, on_select);
    bind_nav(btn_energy_,  PageId::Energy, on_select);

    lv_obj_t* nav_right = theme::make_row(bottom_bar_, 48, LV_FLEX_ALIGN_START);
    lv_obj_set_width(nav_right, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(nav_right, 12, 0);

    lv_obj_t* btn_sleep = theme::make_nav_button(nav_right, icons::kMoon, i18n::kNavSleep);
    lv_obj_set_style_radius(btn_sleep, kNavRadius, 0);
    theme::on_click(btn_sleep, std::move(on_sleep));

    btn_settings_ = theme::make_square_icon_button(nav_right, settings_def ? settings_def->icon : icons::kGear);
    lv_obj_set_style_radius(btn_settings_, kNavRadius, 0);
    bind_nav(btn_settings_, PageId::Settings, on_select);
}

void BottomNavView::set_lock_screen_mode(bool lock_screen) {
    if (!bottom_bar_) return;
    lv_obj_set_style_bg_opa(bottom_bar_, lock_screen ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
}

void BottomNavView::highlight(PageId active) {
    const lv_color_t on = theme::col_btn_active();
    const lv_color_t off = theme::col_btn();
    lv_obj_t* btns[] = {btn_home_, btn_panel_, btn_temps_, btn_weather_, btn_energy_, btn_settings_};
    const PageId ids[] = {
        PageId::LockScreen, PageId::ControlPanel, PageId::Temperatures,
        PageId::Weather, PageId::Energy, PageId::Settings
    };
    for (std::size_t i = 0; i < 6; ++i) {
        if (btns[i]) lv_obj_set_style_bg_color(btns[i], ids[i] == active ? on : off, 0);
    }
}

void BottomNavView::update_visible(
    bool temps, bool weather, bool energy, PageId active, const NavFn& on_select
) {
    auto set_vis = [&](lv_obj_t* btn, bool visible, PageId page) {
        if (!btn) return;
        if (visible) {
            lv_obj_remove_flag(btn, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
            if (active == page && on_select) on_select(PageId::LockScreen);
        }
    };

    set_vis(btn_temps_,   temps,   PageId::Temperatures);
    set_vis(btn_weather_, weather, PageId::Weather);
    set_vis(btn_energy_,  energy,  PageId::Energy);

    // Keep right divider on every visible group button except the last visible one.
    lv_obj_t* group_btns[] = {btn_panel_, btn_temps_, btn_weather_, btn_energy_};
    lv_obj_t* last_vis = nullptr;
    for (lv_obj_t* b : group_btns) {
        if (b && !lv_obj_has_flag(b, LV_OBJ_FLAG_HIDDEN)) last_vis = b;
    }
    for (lv_obj_t* b : group_btns) {
        if (b) lv_obj_set_style_border_width(b, (b == last_vis) ? 0 : 1, 0);
    }
}

/* ----------------------------- SleepController ---------------------------- */

void SleepController::build(lv_obj_t* scr, std::function<void()> on_wake) {
    overlay_ = lv_obj_create(scr);
    lv_obj_set_size(overlay_, theme::kScreenWidth, theme::kScreenHeight);
    lv_obj_set_pos(overlay_, 0, 0);
    lv_obj_set_style_bg_opa(overlay_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(overlay_, 0, 0);
    lv_obj_set_style_radius(overlay_, 0, 0);
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(overlay_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);

    // Absorb the first tap on wake so underlying widgets are never triggered.
    theme::on_click(overlay_, std::move(on_wake));
}

void SleepController::show() {
    if (!overlay_) return;
    lv_obj_remove_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(overlay_);
}

void SleepController::hide() {
    if (!overlay_) return;
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
}

/* -------------------------------- UiDashboard ------------------------------ */

UiDashboard::UiDashboard(
    app::AppState& state,
    platform::IWifiManager& wifi_mgr,
    platform::IBacklight& backlight
) : state_(state), wifi_mgr_(wifi_mgr), backlight_(backlight) {
    theme::apply_scroll_feel_all();
    lv_obj_t* scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, theme::col_bg(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lockscreen_ = std::make_unique<LockScreenView>(scr, state_);
    lockscreen_->set_ambiance(static_cast<AmbianceMode>(state_.ambiance_mode()));
    backlight_.set_brightness(static_cast<uint8_t>(state_.brightness()));
    last_brightness_ = state_.brightness();

    topbar_.build(scr);
    device_modal_  = std::make_unique<DeviceDetailModal>(scr, state_);
    control_panel_ = std::make_unique<ControlPanelView>(scr, state_, device_modal_.get());
    temps_view_    = std::make_unique<TemperaturesView>(scr, state_, device_modal_.get());
    weather_view_  = std::make_unique<WeatherView>(scr);
    energy_view_   = std::make_unique<EnergyView>(scr);
    settings_      = std::make_unique<SettingsView>(
        scr, state_, wifi_mgr, backlight_, *lockscreen_, device_modal_.get(), [this]() { sync_values(); });
    settings_->set_tab_changed_callback([this]() { rebuild_visible_page(); });

    nav_.build(scr, [this](PageId p) { navigate(p); }, [this]() { enter_sleep(); });
    sleep_.build(scr, [this]() { wake_up(); });

    sync();
    select_page(PageId::LockScreen);
    update_clock();

    poll_timer_ = lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<UiDashboard*>(lv_timer_get_user_data(t));
        if (self) self->on_tick();
    }, kPollIntervalMs, this);
}

UiDashboard::~UiDashboard() {
    if (poll_timer_) {
        lv_timer_delete(poll_timer_);
        poll_timer_ = nullptr;
    }
    lv_obj_t* roots[] = {
        lockscreen_ ? lockscreen_->root() : nullptr,
        control_panel_ ? control_panel_->root() : nullptr,
        temps_view_ ? temps_view_->root() : nullptr,
        weather_view_ ? weather_view_->root() : nullptr,
        energy_view_ ? energy_view_->root() : nullptr,
        settings_ ? settings_->root() : nullptr,
    };
    lv_obj_t* topbar_root = topbar_.root();
    lv_obj_t* nav_root = nav_.root();
    lv_obj_t* overlay = sleep_.overlay();

    lockscreen_.reset();
    control_panel_.reset();
    temps_view_.reset();
    weather_view_.reset();
    energy_view_.reset();
    settings_.reset();
    device_modal_.reset();

    for (lv_obj_t* r : roots) {
        if (r) lv_obj_delete(r);
    }
    if (topbar_root) lv_obj_delete(topbar_root);
    if (nav_root) lv_obj_delete(nav_root);
    if (overlay) lv_obj_delete(overlay);
    topbar_ = TopBarView{};
    nav_ = BottomNavView{};
    sleep_ = SleepController{};
}

void UiDashboard::navigate(PageId page) {
    if (page == PageId::Settings && active_page_ != PageId::Settings &&
        state_.has_settings_pin() && device_modal_) {
        device_modal_->open_pin_prompt(
            icons::kLock, theme::col_amber(), i18n::kNavSettings, i18n::kPinEnterSettings,
            [this](const std::string& pin) {
                if (!state_.verify_settings_pin(pin)) return false;
                select_page(PageId::Settings);
                return true;
            }
        );
        return;
    }
    select_page(page);
}

void UiDashboard::on_tick() {
    state_.tick(static_cast<uint32_t>(lv_tick_get()));
    update_clock();
    if (state_.ha_load_progress().active) {
        // Loading: only refresh lightweight progress labels, keep dirty flags for later.
        settings_->sync(state_);
        control_panel_->sync_values();
        topbar_.update_sync_indicator(state_);
    } else if (has_pending_updates()) {
        sync();
    } else if (state_.is_loading_devices()) {
        settings_->sync(state_);
        control_panel_->sync_values();
        topbar_.update_sync_indicator(state_);
    }
    const int timeout_s = state_.sleep_timeout_sec();
    if (timeout_s > 0 && backlight_.is_awake() &&
        lv_display_get_inactive_time(nullptr) >= static_cast<uint32_t>(timeout_s) * 1000U) {
        enter_sleep();
    }
}

bool UiDashboard::has_pending_updates() const {
    return state_.is_structure_dirty() || state_.is_devices_list_dirty() ||
           state_.is_weather_dirty() || state_.is_energy_dirty() ||
           state_.is_history_dirty() || state_.is_values_dirty();
}

void UiDashboard::enter_sleep() {
    select_page(PageId::LockScreen);
    backlight_.set_awake(false);
    sleep_.show();
}

void UiDashboard::wake_up() {
    backlight_.set_awake(true);
    sleep_.hide();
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
    topbar_.set_visible(!is_lock);
    nav_.set_lock_screen_mode(is_lock);

    if (const PageDef* def = find_page_def(page)) {
        topbar_.set_page(*def);
    }

    switch (page) {
        case PageId::LockScreen:
            lv_obj_remove_flag(lockscreen_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::ControlPanel:
            lv_obj_remove_flag(control_panel_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::Temperatures:
            lv_obj_remove_flag(temps_view_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::Weather:
            lv_obj_remove_flag(weather_view_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::Energy:
            lv_obj_remove_flag(energy_view_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
        case PageId::Settings:
            lv_obj_remove_flag(settings_->root(), LV_OBJ_FLAG_HIDDEN);
            break;
    }

    nav_.highlight(page);
    rebuild_visible_page();
}

void UiDashboard::update_optional_tabs() {
    nav_.update_visible(
        temps_view_->has_visible_entities(),
        state_.weather().has_extended_data(),
        state_.energy().available,
        active_page_,
        [this](PageId page) { navigate(page); }
    );
}

void UiDashboard::update_clock() {
    topbar_.update_status(state_, wifi_mgr_);
    topbar_.update_clock_text();
    if (active_page_ == PageId::LockScreen) {
        lockscreen_->sync(state_);
    }

    if (backlight_.is_awake()) {
        const std::tm tm_now = app::util::local_time_now();
        const uint8_t target = state_.effective_target_brightness(tm_now.tm_hour);
        // Only write PWM when the target brightness actually changed.
        if (static_cast<int>(target) != last_brightness_) {
            backlight_.set_brightness(target);
            last_brightness_ = target;
        }
    }
}

void UiDashboard::sync() {
    if (state_.ha_load_progress().active) {
        // Defer expensive full widget-tree rebuilds until the initial snapshot finishes;
        // only update lightweight status/progress labels so loading stays fast and fluid.
        settings_->sync(state_);
        control_panel_->sync_values();
        topbar_.update_sync_indicator(state_);
        return;
    }

    const app::AppState::DirtyFlags flags = state_.consume_dirty();
    bool optional_tabs_changed = false;

    // Only the visible page is rebuilt here; hidden pages stay pending and are
    // rebuilt lazily when the user navigates to them. This keeps the UI responsive
    // when a large HA instance finishes loading.
    if (flags.devices_list) {
        devices_pending_ = true;
    }
    if (flags.structure) {
        control_pending_ = true;
        temps_pending_ = true;
        optional_tabs_changed = true;
    }
    if (flags.weather) {
        weather_pending_ = true;
        optional_tabs_changed = true;
    }
    if (flags.energy) {
        energy_pending_ = true;
        optional_tabs_changed = true;
    }
    if (optional_tabs_changed) {
        update_optional_tabs();
    }
    rebuild_visible_page();
    state_.save_cache_if_ready();
    sync_values();
}

void UiDashboard::rebuild_visible_page() {
    if (state_.ha_load_progress().active) return;
    switch (active_page_) {
        case PageId::ControlPanel:
            if (control_pending_) {
                control_pending_ = false;
                control_panel_->rebuild();
            }
            break;
        case PageId::Temperatures:
            if (temps_pending_) {
                temps_pending_ = false;
                temps_view_->rebuild();
            }
            break;
        case PageId::Weather:
            if (weather_pending_) {
                weather_pending_ = false;
                weather_view_->rebuild(state_);
            }
            break;
        case PageId::Energy:
            if (energy_pending_) {
                energy_pending_ = false;
                energy_view_->rebuild(state_);
            }
            break;
        case PageId::Settings:
            if (devices_pending_ && settings_->active_tab() == SettingsTab::Devices) {
                devices_pending_ = false;
                settings_->rebuild_devices_list();
            }
            break;
        case PageId::LockScreen:
            break;
    }
}

void UiDashboard::sync_values() {
    lockscreen_->sync(state_);
    settings_->sync(state_);
    if (device_modal_) device_modal_->sync();

    topbar_.update_sync_indicator(state_);
    topbar_.update_status(state_, wifi_mgr_);
    topbar_.update_alerts(state_);

    // Skip views with a pending rebuild: their cached widget/index state may be stale.
    if (!control_pending_) control_panel_->sync_values();
    if (!temps_pending_) temps_view_->sync_values();
}

} // namespace ui
