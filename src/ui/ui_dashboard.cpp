#include "ui_dashboard.hpp"

#include "../app/i18n.hpp"
#include "../app/json_helpers.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace ui {
namespace {

constexpr uint32_t kPollIntervalMs = 250;
constexpr lv_coord_t kNavRadius = 10;

const PageDef kPageDefs[] = {
    {PageId::LockScreen,   icons::kHome,        ""},
    {PageId::ControlPanel, icons::kPlug,        i18n::kNavControlPanel},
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
    lv_obj_set_style_radius(topbar_, 0, 0);
    lv_obj_set_style_pad_hor(topbar_, 24, 0);
    lv_obj_set_style_pad_ver(topbar_, 4, 0);
    lv_obj_set_style_border_side(topbar_, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(topbar_, 1, 0);
    lv_obj_set_style_border_color(topbar_, theme::col_border(), 0);
    lv_obj_set_flex_flow(topbar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(topbar_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(topbar_, LV_OBJ_FLAG_SCROLLABLE);

    left_ = theme::make_row(topbar_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(left_, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(left_, 10, 0);
    lv_obj_t* left = left_;

    ico_ = lv_label_create(left_);
    lv_label_set_text(ico_, icons::kPlug);
    lv_obj_set_style_text_font(ico_, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ico_, theme::col_text(), 0);

    title_ = lv_label_create(left);
    lv_label_set_text(title_, i18n::kNavControlPanel);
    lv_obj_set_style_text_font(title_, &font_inter_18, 0);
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
    lv_obj_set_style_text_font(ha_ico_, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ha_ico_, theme::col_red(), 0);

    wifi_ico_ = lv_label_create(dt_row);
    lv_label_set_text(wifi_ico_, icons::kWifi);
    lv_obj_set_style_text_font(wifi_ico_, &font_lucide_22, 0);
    lv_obj_set_style_text_color(wifi_ico_, theme::col_text_muted(), 0);

    datetime_ = lv_label_create(dt_row);
    lv_obj_set_style_text_font(datetime_, &font_inter_18, 0);
    lv_obj_set_style_text_color(datetime_, theme::col_text(), 0);
}

void TopBarView::set_visible(bool visible) {
    if (!topbar_) return;
    if (visible) lv_obj_remove_flag(topbar_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(topbar_, LV_OBJ_FLAG_HIDDEN);
}

void TopBarView::set_home_mode(bool home) {
    home_mode_ = home;
    if (!title_ || !ico_ || !datetime_) return;
    if (home) {
        lv_obj_set_style_bg_color(topbar_, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(topbar_, LV_OPA_20, 0);
        lv_obj_set_style_border_width(topbar_, 0, 0);
        if (ha_ico_ && last_ha_icon_state_ == 0) {
            lv_obj_set_style_text_color(ha_ico_, theme::col_on_sky(), 0);
        }
        if (wifi_ico_) lv_obj_set_style_text_color(wifi_ico_, theme::col_on_sky(), 0);
        if (sync_) lv_obj_set_style_text_color(sync_, theme::col_on_sky(), 0);
        last_ha_icon_state_ = -1;
        last_wifi_icon_state_ = -1;
        last_alerts_tone_ = -1;
        last_alerts_text_.clear();
        lv_obj_add_flag(ico_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(title_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(datetime_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_set_style_bg_color(topbar_, theme::col_bar(), 0);
        lv_obj_set_style_bg_opa(topbar_, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(topbar_, 1, 0);
        lv_obj_set_style_border_color(topbar_, theme::col_border(), 0);
        if (sync_) lv_obj_set_style_text_color(sync_, theme::col_text_muted(), 0);
        if (ha_ico_) lv_obj_set_style_text_color(ha_ico_, theme::col_text_muted(), 0);
        if (wifi_ico_) lv_obj_set_style_text_color(wifi_ico_, theme::col_text_muted(), 0);
        last_ha_icon_state_ = -1;
        last_wifi_icon_state_ = -1;
        last_alerts_tone_ = 0;
        last_alerts_text_.clear();
        lv_obj_remove_flag(ico_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(title_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(datetime_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(alerts_, LV_OBJ_FLAG_HIDDEN);
    }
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

    if (home_mode_) {
        const int ha_key = (ha_state == 0) ? 10 : ha_state;
        if (ha_ico_ && ha_key != last_ha_icon_state_) {
            const lv_color_t col = (ha_state == 0) ? theme::col_on_sky()
                                  : (ha_state == 1 ? theme::col_amber() : theme::col_red());
            lv_obj_set_style_text_color(ha_ico_, col, 0);
            last_ha_icon_state_ = ha_key;
        }
        if (wifi_ico_ && last_wifi_icon_state_ != 10) {
            lv_obj_set_style_text_color(wifi_ico_, theme::col_on_sky(), 0);
            last_wifi_icon_state_ = 10;
        }
        return;
    }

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
    if (!datetime_ || home_mode_) return;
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
    char abuf[96];
    std::string line;
    int tone = 0; // 0 = hidden, 1 = amber, 2 = red

    if (home_mode_) {
        const auto summary = state.alerts_summary();
        const int critical = summary.hazards + summary.triggered_alarms + summary.jammed_locks;
        if (critical > 0) {
            std::snprintf(abuf, sizeof(abuf), i18n::kTopbarAlertFmt, critical);
            line = abuf;
            tone = 2;
        } else if (summary.openings > 0) {
            std::snprintf(abuf, sizeof(abuf), i18n::kTopbarOpenFmt, summary.openings);
            line = abuf;
            tone = 1;
        } else if (summary.low_batteries > 0) {
            std::snprintf(abuf, sizeof(abuf), "%s %d", i18n::kWidgetAlerts, summary.low_batteries);
            line = abuf;
            tone = 1;
        } else if (summary.unavailable > 0) {
            std::snprintf(abuf, sizeof(abuf), "%s : %d", i18n::kOfflineTitle, summary.unavailable);
            line = abuf;
            tone = 1;
        }
    } else {
        const std::size_t alerts = state.alert_binary_sensor_count();
        const std::size_t opens  = state.open_binary_sensor_count();
        if (alerts > 0) {
            std::snprintf(abuf, sizeof(abuf), i18n::kTopbarAlertFmt, static_cast<int>(alerts));
            line = abuf;
            tone = 2;
        } else if (opens > 0) {
            std::snprintf(abuf, sizeof(abuf), i18n::kTopbarOpenFmt, static_cast<int>(opens));
            line = abuf;
            tone = 1;
        }
    }

    if (tone == 0) {
        if (last_alerts_tone_ != 0) {
            lv_obj_add_flag(alerts_, LV_OBJ_FLAG_HIDDEN);
            last_alerts_tone_ = 0;
            last_alerts_text_.clear();
        }
        return;
    }

    if (last_alerts_text_ != line) {
        lv_label_set_text(alerts_, line.c_str());
        last_alerts_text_ = std::move(line);
    }
    if (last_alerts_tone_ != tone) {
        const bool red = (tone == 2);
        lv_obj_set_style_bg_color(alerts_, red ? theme::col_red_dark() : theme::col_amber_dark(), 0);
        lv_obj_set_style_text_color(alerts_, red ? theme::col_red() : theme::col_amber(), 0);
        if (last_alerts_tone_ <= 0) {
            lv_obj_remove_flag(alerts_, LV_OBJ_FLAG_HIDDEN);
        }
        last_alerts_tone_ = tone;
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

void BottomNavView::build(lv_obj_t* scr, NavFn on_select, std::function<void()> on_sleep, std::function<void()> on_overflow) {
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
    const PageDef fallback{PageId::ControlPanel, icons::kPlug, i18n::kNavControlPanel};

    btn_panel_    = make_group_btn(nav_group, panel_def ? *panel_def : fallback, true);
    btn_temps_    = make_group_btn(nav_group, temps_def ? *temps_def : fallback, true);
    btn_weather_  = make_group_btn(nav_group, weather_def ? *weather_def : fallback, true);
    btn_energy_   = make_group_btn(nav_group, energy_def ? *energy_def : fallback, true);

    bind_nav(btn_panel_,   PageId::ControlPanel, on_select);
    bind_nav(btn_temps_,   PageId::Temperatures, on_select);
    bind_nav(btn_weather_, PageId::Weather, on_select);
    bind_nav(btn_energy_,  PageId::Energy, on_select);

    btn_overflow_ = lv_button_create(nav_left);
    lv_obj_set_size(btn_overflow_, 48, 48);
    lv_obj_set_style_radius(btn_overflow_, kNavRadius, 0);
    lv_obj_set_style_bg_color(btn_overflow_, theme::col_btn(), 0);
    lv_obj_set_style_bg_opa(btn_overflow_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btn_overflow_, 1, 0);
    lv_obj_set_style_border_color(btn_overflow_, theme::col_border(), 0);
    lv_obj_set_style_shadow_width(btn_overflow_, 0, 0);
    lv_obj_set_style_pad_all(btn_overflow_, 0, 0);
    lv_obj_set_flex_flow(btn_overflow_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_overflow_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* dots = lv_label_create(btn_overflow_);
    lv_label_set_text(dots, "...");
    lv_obj_set_style_text_font(dots, &font_inter_24, 0);
    lv_obj_set_style_text_color(dots, theme::col_text(), 0);
    lv_obj_add_flag(btn_overflow_, LV_OBJ_FLAG_HIDDEN);
    theme::on_click(btn_overflow_, std::move(on_overflow));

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
    bool temps, bool weather, bool energy, uint32_t hidden_mask, PageId active, const NavFn& on_select
) {
    auto set_vis = [&](lv_obj_t* btn, bool visible, bool redirect_if_hidden, PageId page) {
        if (!btn) return;
        if (visible) {
            lv_obj_remove_flag(btn, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
            if (redirect_if_hidden && active == page && on_select) on_select(PageId::LockScreen);
        }
    };

    const bool show_panel = (hidden_mask & (1u << 1)) == 0;
    set_vis(btn_panel_, show_panel, false, PageId::ControlPanel);
    set_vis(btn_temps_,   temps && (hidden_mask & (1u << 2)) == 0, temps, PageId::Temperatures);
    set_vis(btn_weather_, weather && (hidden_mask & (1u << 3)) == 0, weather, PageId::Weather);
    set_vis(btn_energy_,  energy && (hidden_mask & (1u << 4)) == 0, energy, PageId::Energy);
    set_vis(btn_settings_, true, false, PageId::Settings);

    if (btn_overflow_) {
        const bool any_control_hidden = !show_panel ||
            (hidden_mask & (1u << 2)) != 0 || (hidden_mask & (1u << 3)) != 0 ||
            (hidden_mask & (1u << 4)) != 0;
        if (any_control_hidden) lv_obj_remove_flag(btn_overflow_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(btn_overflow_, LV_OBJ_FLAG_HIDDEN);
    }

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
) : state_(state), wifi_mgr_(wifi_mgr), backlight_(backlight), quick_panel_(state, backlight) {
    theme::apply_scroll_feel_all();
    applied_light_ = state_.light_theme();
    theme::set_theme(applied_light_);
    backlight_.set_brightness(static_cast<uint8_t>(state_.brightness()));
    last_brightness_ = state_.brightness();

    build_ui();
    sync();
    select_page(PageId::LockScreen);
    update_clock();

    poll_timer_ = lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<UiDashboard*>(lv_timer_get_user_data(t));
        if (self) self->on_tick();
    }, kPollIntervalMs, this);
}

void UiDashboard::build_ui() {
    lv_obj_t* scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, theme::col_bg(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lockscreen_ = std::make_unique<LockScreenView>(scr, state_);
    lockscreen_->set_ambiance(static_cast<AmbianceMode>(state_.ambiance_mode()));

    topbar_.build(scr);
    quick_panel_.build(
        scr,
        [this]() { state_.reboot_device(); },
        [this]() { state_.reconnect_ha(); },
        [this]() {
            if (settings_) settings_->refresh_display();
            last_brightness_ = -1;
            update_clock();
        }
    );
    device_modal_  = std::make_unique<DeviceDetailModal>(scr, state_);
    control_panel_ = std::make_unique<ControlPanelView>(scr, state_, device_modal_.get());
    temps_view_    = std::make_unique<TemperaturesView>(scr, state_, device_modal_.get());
    weather_view_  = std::make_unique<WeatherView>(scr);
    energy_view_   = std::make_unique<EnergyView>(scr);
    settings_      = std::make_unique<SettingsView>(
        scr, state_, wifi_mgr_, backlight_, *lockscreen_, device_modal_.get(), [this]() { sync_values(); });
    settings_->set_tab_changed_callback([this]() { rebuild_visible_page(); });

    nav_.build(scr, [this](PageId p) { navigate(p); }, [this]() { enter_sleep(); },
               [this]() { open_overflow_dialog(); });

    // Bottom-bar update button, shown only when a firmware update is available.
    ota_btn_ = lv_button_create(nav_.root());
    theme::style_button_base(ota_btn_, theme::col_green_dark());
    lv_obj_set_height(ota_btn_, 46);
    lv_obj_set_style_pad_hor(ota_btn_, 18, 0);
    lv_obj_set_style_pad_column(ota_btn_, 8, 0);
    lv_obj_set_style_border_color(ota_btn_, theme::col_green(), 0);
    lv_obj_set_flex_flow(ota_btn_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ota_btn_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* ota_ico = lv_label_create(ota_btn_);
    lv_label_set_text(ota_ico, icons::kArrowDown);
    lv_obj_set_style_text_font(ota_ico, &font_lucide_22, 0);
    lv_obj_set_style_text_color(ota_ico, theme::col_text(), 0);
    ota_btn_lbl_ = lv_label_create(ota_btn_);
    lv_label_set_text(ota_btn_lbl_, i18n::kUpdateButton);
    lv_obj_set_style_text_font(ota_btn_lbl_, &font_inter_18, 0);
    lv_obj_set_style_text_color(ota_btn_lbl_, theme::col_text(), 0);
    lv_obj_move_to_index(ota_btn_, 1);
    theme::on_click(ota_btn_, [this]() {
        if (state_.ota().state() != app::OtaState::Available) return;
        state_.ota_install();
        update_ota_button();
    });
    lv_obj_add_flag(ota_btn_, LV_OBJ_FLAG_HIDDEN);

    banner_ = lv_obj_create(scr);
    lv_obj_set_size(banner_, theme::kScreenWidth, 34);
    lv_obj_set_pos(banner_, 0, theme::kTopbarHeight);
    lv_obj_set_style_bg_color(banner_, theme::col_amber_dark(), 0);
    lv_obj_set_style_bg_opa(banner_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(banner_, 0, 0);
    lv_obj_set_style_radius(banner_, 0, 0);
    lv_obj_set_style_pad_hor(banner_, 16, 0);
    lv_obj_set_style_pad_ver(banner_, 2, 0);
    lv_obj_set_flex_flow(banner_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(banner_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(banner_, LV_OBJ_FLAG_SCROLLABLE);
    banner_lbl_ = lv_label_create(banner_);
    lv_obj_set_style_text_font(banner_lbl_, &font_inter_18, 0);
    lv_obj_set_style_text_color(banner_lbl_, theme::col_amber(), 0);
    lv_label_set_text(banner_lbl_, i18n::kOfflineReconnecting);
    banner_retry_ = lv_button_create(banner_);
    lv_obj_set_size(banner_retry_, 104, 26);
    lv_obj_set_style_radius(banner_retry_, 6, 0);
    lv_obj_set_style_bg_color(banner_retry_, theme::col_amber(), 0);
    lv_obj_set_style_shadow_width(banner_retry_, 0, 0);
    lv_obj_t* retry_lbl = lv_label_create(banner_retry_);
    lv_label_set_text(retry_lbl, i18n::kOfflineRetry);
    lv_obj_set_style_text_font(retry_lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(retry_lbl, theme::col_backdrop(), 0);
    lv_obj_center(retry_lbl);
    theme::on_click(banner_retry_, [this]() { state_.reconnect_ha(); });
    lv_obj_add_flag(banner_, LV_OBJ_FLAG_HIDDEN);

    toast_ = lv_obj_create(scr);
    lv_obj_set_size(toast_, LV_SIZE_CONTENT, 40);
    lv_obj_align(toast_, LV_ALIGN_BOTTOM_MID, 0, -76);
    lv_obj_set_style_bg_color(toast_, theme::col_surface_alt(), 0);
    lv_obj_set_style_bg_opa(toast_, LV_OPA_90, 0);
    lv_obj_set_style_border_color(toast_, theme::col_border(), 0);
    lv_obj_set_style_border_width(toast_, 1, 0);
    lv_obj_set_style_radius(toast_, 12, 0);
    lv_obj_set_style_pad_hor(toast_, 18, 0);
    lv_obj_set_style_pad_ver(toast_, 6, 0);
    lv_obj_remove_flag(toast_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(toast_, LV_OBJ_FLAG_CLICKABLE);
    toast_lbl_ = lv_label_create(toast_);
    lv_obj_set_style_text_font(toast_lbl_, &font_inter_18, 0);
    lv_obj_set_style_text_color(toast_lbl_, theme::col_text(), 0);
    lv_obj_add_flag(toast_, LV_OBJ_FLAG_HIDDEN);

    sleep_.build(scr, [this]() { wake_up(); });
}

void UiDashboard::destroy_ui() {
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
    lv_obj_t* banner = banner_;
    lv_obj_t* toast = toast_;
    lv_obj_t* overflow = overflow_overlay_;

    quick_panel_.destroy();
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
    if (banner) lv_obj_delete(banner);
    if (toast) lv_obj_delete(toast);
    if (overflow) lv_obj_delete(overflow);
    topbar_ = TopBarView{};
    nav_ = BottomNavView{};
    sleep_ = SleepController{};
    banner_ = nullptr;
    banner_lbl_ = nullptr;
    banner_retry_ = nullptr;
    banner_text_.clear();
    toast_ = nullptr;
    toast_lbl_ = nullptr;
    ota_btn_ = nullptr;
    ota_btn_lbl_ = nullptr;
    ota_btn_text_.clear();
    overflow_overlay_ = nullptr;
    overflow_list_ = nullptr;
    control_pending_ = true;
    temps_pending_ = true;
    weather_pending_ = true;
    energy_pending_ = true;
    devices_pending_ = true;
}

UiDashboard::~UiDashboard() {
    if (poll_timer_) {
        lv_timer_delete(poll_timer_);
        poll_timer_ = nullptr;
    }
    destroy_ui();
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
    if (state_.light_theme() != applied_light_) {
        rebuild_for_theme();
        return;
    }
    update_clock();
    update_feedback();
    if (toast_ && toast_until_ms_ != 0 && static_cast<int32_t>(lv_tick_get() - toast_until_ms_) >= 0) {
        toast_until_ms_ = 0;
        lv_obj_add_flag(toast_, LV_OBJ_FLAG_HIDDEN);
    }
    update_banner();
    update_ota_button();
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
    quick_panel_.close();
    select_page(PageId::LockScreen);
    if (lockscreen_) lockscreen_->set_fx_paused(true);
    backlight_.set_awake(false);
    sleep_.show();
}

void UiDashboard::wake_up() {
    backlight_.set_awake(true);
    sleep_.hide();
    if (lockscreen_) lockscreen_->set_fx_paused(active_page_ != PageId::LockScreen);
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
    if (lockscreen_) lockscreen_->set_fx_paused(!is_lock);
    topbar_.set_visible(true);
    topbar_.set_home_mode(is_lock);
    quick_panel_.set_home_mode(is_lock);
    nav_.set_lock_screen_mode(is_lock);

    if (const PageDef* def = find_page_def(page)) {
        topbar_.set_page(*def);
    }
    topbar_.update_alerts(state_);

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
    update_banner();
}

void UiDashboard::update_optional_tabs() {
    nav_.update_visible(
        temps_view_->has_visible_entities(),
        state_.weather().has_extended_data(),
        state_.energy().available,
        state_.bottom_nav_hidden_mask(),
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
        update_banner();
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
    update_banner();

    // Skip views with a pending rebuild: their cached widget/index state may be stale.
    if (!control_pending_) control_panel_->sync_values();
    if (!temps_pending_) temps_view_->sync_values();
}

void UiDashboard::update_banner() {
    if (!banner_ || !banner_lbl_) return;
    const bool offline = state_.conn_state() != ha::HaConnState::Connected;
    const bool loading = state_.is_loading_devices();
    if (loading || active_page_ == PageId::LockScreen || (!offline && !loading)) {
        if (!lv_obj_has_flag(banner_, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_add_flag(banner_, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }
    std::string text;
    if (state_.conn_state() == ha::HaConnState::Connecting ||
        state_.conn_state() == ha::HaConnState::Authenticating) {
        text = i18n::kOfflineReconnecting;
    } else if (state_.using_cached_data()) {
        text = std::string(i18n::kOfflineTitle) + " - " + i18n::kOfflineCached;
    } else {
        text = std::string(i18n::kOfflineTitle) + " - " + i18n::kOfflineNoCache;
    }
    if (banner_text_ != text) {
        lv_label_set_text(banner_lbl_, text.c_str());
        banner_text_ = std::move(text);
    }
    if (lv_obj_has_flag(banner_, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(banner_, LV_OBJ_FLAG_HIDDEN);
    }
    if (banner_retry_) {
        const bool want_retry = !loading && offline;
        const bool is_hidden = lv_obj_has_flag(banner_retry_, LV_OBJ_FLAG_HIDDEN);
        if (want_retry && is_hidden) lv_obj_remove_flag(banner_retry_, LV_OBJ_FLAG_HIDDEN);
        else if (!want_retry && !is_hidden) lv_obj_add_flag(banner_retry_, LV_OBJ_FLAG_HIDDEN);
    }
}

void UiDashboard::update_ota_button() {
    if (!ota_btn_ || !ota_btn_lbl_) return;
    const auto& ota = state_.ota();
    const app::OtaState st = ota.state();
    char buf[96];
    std::string text;
    switch (st) {
        case app::OtaState::Available:
            text = i18n::kUpdateButton;
            break;
        case app::OtaState::Downloading:
            std::snprintf(buf, sizeof(buf), i18n::kUpdateDownloadingFmt, ota.progress());
            text = buf;
            break;
        case app::OtaState::Installed:
            text = i18n::kUpdateRestarting;
            break;
        default:
            break;
    }
    if (text.empty()) {
        if (!lv_obj_has_flag(ota_btn_, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_add_flag(ota_btn_, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }
    if (ota_btn_text_ != text) {
        lv_label_set_text(ota_btn_lbl_, text.c_str());
        ota_btn_text_ = text;
    }
    if (lv_obj_has_flag(ota_btn_, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(ota_btn_, LV_OBJ_FLAG_HIDDEN);
    }
}

void UiDashboard::update_feedback() {
    auto feedback = state_.take_feedback();
    if (feedback.empty() || !toast_ || !toast_lbl_) return;
    const auto& fb = feedback.back();
    std::string text = fb.name.empty() ? fb.entity_id : fb.name;
    text += " : ";
    if (fb.ok) text += i18n::kActionSent;
    else {
        text += i18n::kActionFailed;
        if (!fb.detail.empty()) text += " (" + fb.detail + ")";
    }
    lv_label_set_text(toast_lbl_, text.c_str());
    lv_obj_set_style_border_color(toast_, fb.ok ? theme::col_green() : theme::col_red(), 0);
    lv_obj_remove_flag(toast_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(toast_);
    toast_until_ms_ = lv_tick_get() + 3000;
}

void UiDashboard::open_overflow_dialog() {
    if (!overflow_overlay_) {
        overflow_overlay_ = lv_obj_create(lv_screen_active());
        lv_obj_set_size(overflow_overlay_, theme::kScreenWidth, theme::kScreenHeight);
        lv_obj_set_pos(overflow_overlay_, 0, 0);
        lv_obj_set_style_bg_color(overflow_overlay_, theme::col_backdrop(), 0);
        lv_obj_set_style_bg_opa(overflow_overlay_, LV_OPA_60, 0);
        lv_obj_set_style_border_width(overflow_overlay_, 0, 0);
        lv_obj_set_style_radius(overflow_overlay_, 0, 0);
        lv_obj_set_flex_flow(overflow_overlay_, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(overflow_overlay_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(overflow_overlay_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(overflow_overlay_, [](lv_event_t* e) {
            auto* self = static_cast<UiDashboard*>(lv_event_get_user_data(e));
            if (self && lv_event_get_target(e) == self->overflow_overlay_) {
                self->close_overflow_dialog();
            }
        }, LV_EVENT_CLICKED, this);


        lv_obj_t* card = lv_obj_create(overflow_overlay_);
        lv_obj_set_size(card, 520, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(card, theme::col_surface(), 0);
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(card, theme::col_border(), 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_radius(card, 16, 0);
        lv_obj_set_style_pad_all(card, 20, 0);
        lv_obj_set_style_pad_row(card, 12, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* hdr = lv_obj_create(card);
        lv_obj_set_size(hdr, LV_PCT(100), 40);
        lv_obj_set_style_bg_opa(hdr, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(hdr, 0, 0);
        lv_obj_set_style_pad_all(hdr, 0, 0);
        lv_obj_set_flex_flow(hdr, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t* title = lv_label_create(hdr);
        lv_label_set_text(title, i18n::kHiddenTabsTitle);
        lv_obj_set_style_text_font(title, &font_inter_24, 0);
        lv_obj_set_style_text_color(title, theme::col_text(), 0);
        lv_obj_t* close = theme::make_square_icon_button(hdr, icons::kX);
        theme::on_click(close, [this]() { close_overflow_dialog(); });

        overflow_list_ = lv_obj_create(card);
        lv_obj_set_width(overflow_list_, LV_PCT(100));
        lv_obj_set_height(overflow_list_, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(overflow_list_, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(overflow_list_, 0, 0);
        lv_obj_set_style_pad_all(overflow_list_, 0, 0);
        lv_obj_set_style_pad_row(overflow_list_, 8, 0);
        lv_obj_set_flex_flow(overflow_list_, LV_FLEX_FLOW_COLUMN);
        lv_obj_remove_flag(overflow_list_, LV_OBJ_FLAG_SCROLLABLE);
    }

    lv_obj_clean(overflow_list_);
    const PageId hidden_pages[] = {
        PageId::ControlPanel, PageId::Temperatures, PageId::Weather, PageId::Energy
    };
    uint32_t mask = state_.bottom_nav_hidden_mask();
    int count = 0;
    for (PageId p : hidden_pages) {
        const uint32_t bit = static_cast<uint32_t>(p);
        if ((mask & (1u << bit)) == 0) continue;
        const PageDef* def = find_page_def(p);
        if (!def) continue;
        ++count;
        lv_obj_t* b = lv_button_create(overflow_list_);
        lv_obj_set_size(b, LV_PCT(100), 52);
        lv_obj_set_style_bg_color(b, theme::col_btn(), 0);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, theme::col_border(), 0);
        lv_obj_t* row = lv_obj_create(b);
        lv_obj_set_size(row, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_pad_column(row, 14, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t* icon = lv_label_create(row);
        lv_label_set_text(icon, def->icon);
        lv_obj_set_style_text_font(icon, &font_lucide_22, 0);
        lv_obj_set_style_text_color(icon, theme::col_text(), 0);
        lv_obj_t* lbl = lv_label_create(row);
        lv_label_set_text(lbl, def->title);
        lv_obj_set_style_text_font(lbl, &font_inter_24, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);
        theme::on_click(b, [this, p]() {
            close_overflow_dialog();
            navigate(p);
        });
    }
    if (count == 0) {
        lv_obj_t* empty = lv_label_create(overflow_list_);
        lv_label_set_text(empty, i18n::kHiddenTabsEmpty);
        lv_obj_set_style_text_font(empty, &font_inter_18, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
    }
    lv_obj_t* custom = lv_button_create(overflow_list_);
    lv_obj_set_size(custom, LV_PCT(100), 46);
    lv_obj_set_style_bg_color(custom, theme::col_btn_active(), 0);
    lv_obj_set_style_radius(custom, 10, 0);
    lv_obj_set_style_shadow_width(custom, 0, 0);
    lv_obj_t* clbl = lv_label_create(custom);
    lv_label_set_text(clbl, i18n::kHiddenTabsCustomize);
    lv_obj_set_style_text_font(clbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(clbl, theme::col_text(), 0);
    lv_obj_center(clbl);
    theme::on_click(custom, [this]() {
        close_overflow_dialog();
        if (!state_.has_settings_pin()) {
            select_page(PageId::Settings);
            if (settings_) settings_->select_tab(SettingsTab::Personalization);
        } else {
            navigate(PageId::Settings);
        }
    });

    theme::backdrop_fade_in(overflow_overlay_);
}

void UiDashboard::close_overflow_dialog() {
    if (overflow_overlay_) theme::backdrop_fade_out(overflow_overlay_);
}

void UiDashboard::rebuild_for_theme() {
    const PageId page = active_page_;
    const SettingsTab tab = settings_ ? settings_->active_tab() : SettingsTab::Status;
    destroy_ui();
    applied_light_ = state_.light_theme();
    theme::set_theme(applied_light_);
    build_ui();
    state_.consume_dirty();
    sync();
    select_page(page);
    if (page == PageId::Settings && settings_) settings_->select_tab(tab);
    update_clock();
}

} // namespace ui
