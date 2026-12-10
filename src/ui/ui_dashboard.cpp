#include "ui_dashboard.hpp"
#include "ui_theme.hpp"
#include "assets/ui_fonts.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <unordered_set>

namespace ui {
namespace {

inline constexpr const char* kAllAreasId = "__all__";
inline constexpr lv_coord_t kRoomNavWidth = 220;

constexpr const char* kDaysShortFr[] = {"Dim.", "Lun.", "Mar.", "Mer.", "Jeu.", "Ven.", "Sam."};
constexpr const char* kMonthsShortFr[] = {
    "janv.", "févr.", "mars", "avr.", "mai", "juin",
    "juil.", "août", "sept.", "oct.", "nov.", "déc."
};

const char* map_alarm_text(const std::string& s) {
    if (s == "armed_night") return "Armée Nuit";
    if (s == "armed_away")  return "Armée Absent";
    if (s == "arming" || s == "pending") return "Temporisation";
    if (s == "triggered")   return "DÉCLENCHÉE !";
    return "Désarmée";
}

lv_color_t map_alarm_color(const std::string& s) {
    if (s == "armed_night" || s == "arming" || s == "pending") return theme::col_amber();
    if (s == "armed_away" || s == "triggered") return theme::col_red();
    return theme::col_green();
}

void add_section_header(lv_obj_t* parent, const char* title) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_label_set_text(lbl, title);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_set_style_text_font(lbl, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);
    lv_obj_set_style_pad_top(lbl, 6, 0);
    lv_obj_set_style_pad_left(lbl, 2, 0);
}

} // namespace

UiDashboard::UiDashboard(
    app::AppState& state,
    platform::IWifiManager& wifi_mgr,
    platform::IBacklight& backlight
)
    : state_(state), backlight_(backlight) {
    lv_obj_t* scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, theme::col_bg(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lockscreen_ = std::make_unique<LockScreenView>(scr, state_);
    build_topbar(scr);
    build_control_panel(scr);
    build_temperatures_panel(scr);
    weather_view_ = std::make_unique<WeatherView>(scr);
    energy_view_ = std::make_unique<EnergyView>(scr);
    settings_ = std::make_unique<SettingsView>(scr, state_, wifi_mgr, backlight_, *lockscreen_, [this]() { sync_values(); });
    device_modal_ = std::make_unique<DeviceDetailModal>(scr, state_);
    build_bottom_bar(scr);
    build_sleep_overlay(scr);

    sync();
    select_page(PageId::LockScreen);
    update_clock();

    lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<UiDashboard*>(lv_timer_get_user_data(t));
        self->update_clock();
        if (self->state_.is_structure_dirty() || self->state_.is_weather_dirty() ||
            self->state_.is_energy_dirty() || self->state_.is_values_dirty()) {
            self->sync();
        }
        const int timeout_s = self->state_.sleep_timeout_sec();
        if (timeout_s > 0 && self->backlight_.is_awake()) {
            if (lv_display_get_inactive_time(nullptr) >= static_cast<uint32_t>(timeout_s) * 1000U) {
                self->enter_sleep();
            }
        }
    }, 250, this);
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
    lv_obj_set_style_pad_ver(topbar_, 20, 0);
    lv_obj_set_flex_flow(topbar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(topbar_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(topbar_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* left = theme::make_row(topbar_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(left, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(left, 24, 0);

    ico_top_ = lv_label_create(left);
    lv_label_set_text(ico_top_, icons::kSliders);
    lv_obj_set_style_text_font(ico_top_, &font_feather_44, 0);
    lv_obj_set_style_text_color(ico_top_, theme::col_text(), 0);

    lbl_top_title_ = lv_label_create(left);
    lv_label_set_text(lbl_top_title_, "Panneau de contrôle");
    lv_obj_set_style_text_font(lbl_top_title_, &font_inter_48, 0);
    lv_obj_set_style_text_color(lbl_top_title_, theme::col_text(), 0);

    lv_obj_t* right = lv_obj_create(topbar_);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(right, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right, 0, 0);
    lv_obj_set_style_pad_all(right, 0, 0);
    lv_obj_set_style_pad_row(right, 6, 0);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_remove_flag(right, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* dt_row = theme::make_row(right, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(dt_row, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(dt_row, 10, 0);

    ha_status_dot_ = lv_obj_create(dt_row);
    lv_obj_set_size(ha_status_dot_, 10, 10);
    lv_obj_set_style_radius(ha_status_dot_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ha_status_dot_, 0, 0);
    lv_obj_set_style_bg_color(ha_status_dot_, theme::col_red(), 0);
    lv_obj_set_style_bg_opa(ha_status_dot_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(ha_status_dot_, LV_OBJ_FLAG_SCROLLABLE);

    lbl_top_datetime_ = lv_label_create(dt_row);
    lv_obj_set_style_text_font(lbl_top_datetime_, &font_inter_32, 0);
    lv_obj_set_style_text_color(lbl_top_datetime_, theme::col_text(), 0);

    lbl_top_temps_ = lv_label_create(right);
    lv_obj_set_style_text_font(lbl_top_temps_, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl_top_temps_, theme::col_text_muted(), 0);
}

void UiDashboard::build_control_panel(lv_obj_t* scr) {
    const lv_coord_t panel_h = theme::kBottomBarY - theme::kTopbarHeight;

    control_panel_ = lv_obj_create(scr);
    lv_obj_set_size(control_panel_, theme::kScreenWidth, panel_h);
    lv_obj_set_pos(control_panel_, 0, theme::kTopbarHeight);
    lv_obj_set_style_bg_opa(control_panel_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(control_panel_, 0, 0);
    lv_obj_set_style_pad_all(control_panel_, 0, 0);
    lv_obj_set_style_pad_column(control_panel_, 0, 0);
    lv_obj_set_flex_flow(control_panel_, LV_FLEX_FLOW_ROW);
    lv_obj_remove_flag(control_panel_, LV_OBJ_FLAG_SCROLLABLE);

    /* Left menu: Rooms (Android drawer style: full-width, borderless, edge-to-edge) */
    room_nav_panel_ = lv_obj_create(control_panel_);
    lv_obj_set_size(room_nav_panel_, kRoomNavWidth, panel_h);
    lv_obj_set_style_bg_color(room_nav_panel_, theme::col_bar(), 0);
    lv_obj_set_style_bg_opa(room_nav_panel_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(room_nav_panel_, 0, 0);
    lv_obj_set_style_radius(room_nav_panel_, 0, 0);
    lv_obj_set_style_pad_all(room_nav_panel_, 0, 0);
    lv_obj_set_style_pad_ver(room_nav_panel_, 12, 0);
    lv_obj_set_style_pad_row(room_nav_panel_, 0, 0);
    lv_obj_set_flex_flow(room_nav_panel_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(room_nav_panel_, LV_SCROLLBAR_MODE_AUTO);

    /* Right area: edge-to-edge container with internal padding on children */
    lv_obj_t* right_area = lv_obj_create(control_panel_);
    lv_obj_set_size(right_area, theme::kScreenWidth - kRoomNavWidth, panel_h);
    lv_obj_set_style_bg_opa(right_area, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right_area, 0, 0);
    lv_obj_set_style_pad_all(right_area, 0, 0);
    lv_obj_set_style_pad_row(right_area, 0, 0);
    lv_obj_set_flex_flow(right_area, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(right_area, LV_OBJ_FLAG_SCROLLABLE);

    type_pills_bar_ = lv_obj_create(right_area);
    lv_obj_set_size(type_pills_bar_, LV_PCT(100), 74);
    lv_obj_set_style_bg_opa(type_pills_bar_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(type_pills_bar_, 0, 0);
    lv_obj_set_style_pad_hor(type_pills_bar_, 28, 0);
    lv_obj_set_style_pad_top(type_pills_bar_, 18, 0);
    lv_obj_set_style_pad_bottom(type_pills_bar_, 10, 0);
    lv_obj_set_style_pad_column(type_pills_bar_, 12, 0);
    lv_obj_set_flex_flow(type_pills_bar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_scrollbar_mode(type_pills_bar_, LV_SCROLLBAR_MODE_AUTO);

    entities_grid_ = lv_obj_create(right_area);
    lv_obj_set_size(entities_grid_, LV_PCT(100), panel_h - 74);
    lv_obj_set_style_bg_opa(entities_grid_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(entities_grid_, 0, 0);
    lv_obj_set_style_pad_hor(entities_grid_, 28, 0);
    lv_obj_set_style_pad_top(entities_grid_, 8, 0);
    lv_obj_set_style_pad_bottom(entities_grid_, 24, 0);
    lv_obj_set_style_pad_row(entities_grid_, 16, 0);
    lv_obj_set_style_pad_column(entities_grid_, 16, 0);
    lv_obj_set_flex_flow(entities_grid_, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(entities_grid_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scrollbar_mode(entities_grid_, LV_SCROLLBAR_MODE_AUTO);

    rebuild_type_pills();
}

void UiDashboard::build_temperatures_panel(lv_obj_t* scr) {
    const lv_coord_t panel_h = theme::kBottomBarY - theme::kTopbarHeight;
    temps_panel_ = lv_obj_create(scr);
    lv_obj_set_size(temps_panel_, theme::kScreenWidth, panel_h);
    lv_obj_set_pos(temps_panel_, 0, theme::kTopbarHeight);
    lv_obj_set_style_bg_opa(temps_panel_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(temps_panel_, 0, 0);
    lv_obj_set_style_pad_all(temps_panel_, 0, 0);
    lv_obj_set_style_pad_column(temps_panel_, 0, 0);
    lv_obj_set_flex_flow(temps_panel_, LV_FLEX_FLOW_ROW);
    lv_obj_remove_flag(temps_panel_, LV_OBJ_FLAG_SCROLLABLE);

    temps_room_nav_panel_ = lv_obj_create(temps_panel_);
    lv_obj_set_size(temps_room_nav_panel_, kRoomNavWidth, panel_h);
    lv_obj_set_style_bg_color(temps_room_nav_panel_, theme::col_bar(), 0);
    lv_obj_set_style_bg_opa(temps_room_nav_panel_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(temps_room_nav_panel_, 0, 0);
    lv_obj_set_style_radius(temps_room_nav_panel_, 0, 0);
    lv_obj_set_style_pad_all(temps_room_nav_panel_, 0, 0);
    lv_obj_set_style_pad_ver(temps_room_nav_panel_, 12, 0);
    lv_obj_set_style_pad_row(temps_room_nav_panel_, 0, 0);
    lv_obj_set_flex_flow(temps_room_nav_panel_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(temps_room_nav_panel_, LV_SCROLLBAR_MODE_AUTO);

    lv_obj_t* right_area = lv_obj_create(temps_panel_);
    lv_obj_set_size(right_area, theme::kScreenWidth - kRoomNavWidth, panel_h);
    lv_obj_set_style_bg_opa(right_area, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right_area, 0, 0);
    lv_obj_set_style_pad_all(right_area, 0, 0);
    lv_obj_set_style_pad_row(right_area, 0, 0);
    lv_obj_set_flex_flow(right_area, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(right_area, LV_OBJ_FLAG_SCROLLABLE);

    temps_pills_bar_ = lv_obj_create(right_area);
    lv_obj_set_size(temps_pills_bar_, LV_PCT(100), 74);
    lv_obj_set_style_bg_opa(temps_pills_bar_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(temps_pills_bar_, 0, 0);
    lv_obj_set_style_pad_hor(temps_pills_bar_, 28, 0);
    lv_obj_set_style_pad_top(temps_pills_bar_, 18, 0);
    lv_obj_set_style_pad_bottom(temps_pills_bar_, 10, 0);
    lv_obj_set_style_pad_column(temps_pills_bar_, 12, 0);
    lv_obj_set_flex_flow(temps_pills_bar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_scrollbar_mode(temps_pills_bar_, LV_SCROLLBAR_MODE_AUTO);

    temps_grid_ = lv_obj_create(right_area);
    lv_obj_set_size(temps_grid_, LV_PCT(100), panel_h - 74);
    lv_obj_set_style_bg_opa(temps_grid_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(temps_grid_, 0, 0);
    lv_obj_set_style_pad_hor(temps_grid_, 28, 0);
    lv_obj_set_style_pad_top(temps_grid_, 8, 0);
    lv_obj_set_style_pad_bottom(temps_grid_, 24, 0);
    lv_obj_set_style_pad_row(temps_grid_, 16, 0);
    lv_obj_set_style_pad_column(temps_grid_, 16, 0);
    lv_obj_set_flex_flow(temps_grid_, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(temps_grid_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scrollbar_mode(temps_grid_, LV_SCROLLBAR_MODE_AUTO);

    rebuild_temps_pills();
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

    /* Left navigation: standalone Home icon button + connected Button Group */
    lv_obj_t* nav_left = theme::make_row(bottom_bar_, 48, LV_FLEX_ALIGN_START);
    lv_obj_set_width(nav_left, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(nav_left, 12, 0);

    btn_nav_home_ = lv_button_create(nav_left);
    lv_obj_set_size(btn_nav_home_, 48, 48);
    lv_obj_set_style_bg_color(btn_nav_home_, theme::col_btn(), 0);
    lv_obj_set_style_bg_opa(btn_nav_home_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn_nav_home_, 10, 0);
    lv_obj_set_style_border_width(btn_nav_home_, 1, 0);
    lv_obj_set_style_border_color(btn_nav_home_, theme::col_border(), 0);
    lv_obj_set_style_shadow_width(btn_nav_home_, 0, 0);
    lv_obj_t* home_ico = lv_label_create(btn_nav_home_);
    lv_label_set_text(home_ico, icons::kHome);
    lv_obj_set_style_text_font(home_ico, &font_feather_22, 0);
    lv_obj_set_style_text_color(home_ico, theme::col_text(), 0);
    lv_obj_center(home_ico);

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

    btn_nav_panel_    = make_group_btn(icons::kSliders,     "Panneau de contrôle", true);
    btn_nav_temps_    = make_group_btn(icons::kThermometer, "Températures",        true);
    btn_nav_weather_  = make_group_btn(icons::kSun,         "Météo",               true);
    btn_nav_energy_   = make_group_btn(icons::kBolt,        "Énergie",             false);

    lv_obj_add_event_cb(btn_nav_home_, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->select_page(PageId::LockScreen);
    }, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(btn_nav_panel_, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->select_page(PageId::ControlPanel);
    }, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(btn_nav_temps_, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->select_page(PageId::Temperatures);
    }, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(btn_nav_weather_, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->select_page(PageId::Weather);
    }, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(btn_nav_energy_, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->select_page(PageId::Energy);
    }, LV_EVENT_CLICKED, this);

    /* Right navigation: Sleep button + icon-only Settings button */
    lv_obj_t* nav_right = theme::make_row(bottom_bar_, 48, LV_FLEX_ALIGN_START);
    lv_obj_set_width(nav_right, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(nav_right, 12, 0);

    lv_obj_t* btn_sleep = theme::make_nav_button(nav_right, icons::kMoon, "Mettre en veille");
    lv_obj_add_event_cb(btn_sleep, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->enter_sleep();
    }, LV_EVENT_CLICKED, this);

    btn_nav_settings_ = lv_button_create(nav_right);
    lv_obj_set_size(btn_nav_settings_, 48, 48);
    lv_obj_set_style_bg_color(btn_nav_settings_, theme::col_btn(), 0);
    lv_obj_set_style_bg_opa(btn_nav_settings_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn_nav_settings_, 10, 0);
    lv_obj_set_style_border_width(btn_nav_settings_, 1, 0);
    lv_obj_set_style_border_color(btn_nav_settings_, theme::col_border(), 0);
    lv_obj_set_style_shadow_width(btn_nav_settings_, 0, 0);
    lv_obj_t* gear_ico = lv_label_create(btn_nav_settings_);
    lv_label_set_text(gear_ico, icons::kGear);
    lv_obj_set_style_text_font(gear_ico, &font_feather_22, 0);
    lv_obj_set_style_text_color(gear_ico, theme::col_text(), 0);
    lv_obj_center(gear_ico);
    lv_obj_add_event_cb(btn_nav_settings_, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->select_page(PageId::Settings);
    }, LV_EVENT_CLICKED, this);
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

    /* Absorb the first tap on wake so underlying widgets are never triggered */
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

void UiDashboard::rebuild_room_menu() {
    lv_obj_clean(room_nav_panel_);
    room_nav_items_.clear();

    std::unordered_set<std::string> used_areas;
    for (const auto& l : state_.lights())  if (!state_.is_entity_hidden(l.entity_id)) used_areas.insert(l.area_id);
    for (const auto& c : state_.covers())  if (!state_.is_entity_hidden(c.entity_id)) used_areas.insert(c.area_id);
    for (const auto& a : state_.alarms())  if (!state_.is_entity_hidden(a.entity_id)) used_areas.insert(a.area_id);
    for (const auto& v : state_.vacuums()) if (!state_.is_entity_hidden(v.entity_id)) used_areas.insert(v.area_id);

    std::vector<std::pair<std::string, std::string>> rooms;
    rooms.emplace_back(kAllAreasId, "Toutes les pièces");
    for (const auto& area : state_.areas()) {
        if (used_areas.count(area.area_id) > 0) {
            rooms.emplace_back(area.area_id, area.name);
        }
    }

    struct RoomCtx { UiDashboard* dash; std::string area_id; };
    for (const auto& [aid, label] : rooms) {
        lv_obj_t* b = lv_button_create(room_nav_panel_);
        lv_obj_set_size(b, LV_PCT(100), 58);
        lv_obj_set_style_bg_color(b, theme::col_bar(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(b, 0, 0);
        lv_obj_set_style_border_width(b, 0, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_hor(b, 24, 0);

        lv_obj_t* lbl = lv_label_create(b);
        lv_label_set_text(lbl, label.c_str());
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);

        auto* ctx = new RoomCtx{this, aid};
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<RoomCtx*>(lv_event_get_user_data(e));
            c->dash->select_room(c->area_id);
        }, LV_EVENT_CLICKED, ctx);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            delete static_cast<RoomCtx*>(lv_event_get_user_data(e));
        }, LV_EVENT_DELETE, ctx);
        room_nav_items_.push_back(RoomNavItem{aid, b});
    }

    const bool still_exists = std::any_of(room_nav_items_.begin(), room_nav_items_.end(),
        [&](const RoomNavItem& item) { return item.area_id == active_area_id_; });
    if (!still_exists) active_area_id_ = kAllAreasId;

    for (const auto& item : room_nav_items_) {
        const bool active = (item.area_id == active_area_id_);
        lv_obj_set_style_bg_color(item.btn, active ? theme::col_btn_active() : theme::col_bar(), 0);
        lv_obj_t* lbl = lv_obj_get_child(item.btn, 0);
        if (lbl) lv_obj_set_style_text_color(lbl, active ? theme::col_text() : theme::col_text_muted(), 0);
    }
}

void UiDashboard::rebuild_temps_room_menu() {
    lv_obj_clean(temps_room_nav_panel_);
    temps_room_nav_items_.clear();

    std::unordered_set<std::string> used_areas;
    for (const auto& c : state_.climates())         if (!state_.is_entity_hidden(c.entity_id)) used_areas.insert(c.area_id);
    for (const auto& s : state_.temp_sensors())     if (!state_.is_entity_hidden(s.entity_id)) used_areas.insert(s.area_id);
    for (const auto& h : state_.humidity_sensors()) if (!state_.is_entity_hidden(h.entity_id)) used_areas.insert(h.area_id);

    std::vector<std::pair<std::string, std::string>> rooms;
    rooms.emplace_back(kAllAreasId, "Toutes les pièces");
    for (const auto& area : state_.areas()) {
        if (used_areas.count(area.area_id) > 0) {
            rooms.emplace_back(area.area_id, area.name);
        }
    }

    struct RoomCtx { UiDashboard* dash; std::string area_id; };
    for (const auto& [aid, label] : rooms) {
        lv_obj_t* b = lv_button_create(temps_room_nav_panel_);
        lv_obj_set_size(b, LV_PCT(100), 58);
        lv_obj_set_style_bg_color(b, theme::col_bar(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(b, 0, 0);
        lv_obj_set_style_border_width(b, 0, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_hor(b, 24, 0);

        lv_obj_t* lbl = lv_label_create(b);
        lv_label_set_text(lbl, label.c_str());
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);

        auto* ctx = new RoomCtx{this, aid};
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<RoomCtx*>(lv_event_get_user_data(e));
            c->dash->select_temps_room(c->area_id);
        }, LV_EVENT_CLICKED, ctx);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            delete static_cast<RoomCtx*>(lv_event_get_user_data(e));
        }, LV_EVENT_DELETE, ctx);
        temps_room_nav_items_.push_back(RoomNavItem{aid, b});
    }

    const bool still_exists = std::any_of(temps_room_nav_items_.begin(), temps_room_nav_items_.end(),
        [&](const RoomNavItem& item) { return item.area_id == active_temps_area_id_; });
    if (!still_exists) active_temps_area_id_ = kAllAreasId;

    for (const auto& item : temps_room_nav_items_) {
        const bool active = (item.area_id == active_temps_area_id_);
        lv_obj_set_style_bg_color(item.btn, active ? theme::col_btn_active() : theme::col_bar(), 0);
        lv_obj_t* lbl = lv_obj_get_child(item.btn, 0);
        if (lbl) lv_obj_set_style_text_color(lbl, active ? theme::col_text() : theme::col_text_muted(), 0);
    }
}

void UiDashboard::rebuild_temps_pills() {
    lv_obj_clean(temps_pills_bar_);
    temps_pills_.clear();

    const auto has_any_in = [&](const auto& vec) {
        return std::any_of(vec.begin(), vec.end(), [&](const auto& e) {
            return !state_.is_entity_hidden(e.entity_id) &&
                   (active_temps_area_id_ == kAllAreasId || e.area_id == active_temps_area_id_);
        });
    };

    const bool has_climates = has_any_in(state_.climates());
    const bool has_temps    = has_any_in(state_.temp_sensors());
    const bool has_hum      = has_any_in(state_.humidity_sensors());

    if ((active_temps_type_ == TempsTypeFilter::Thermostats && !has_climates) ||
        (active_temps_type_ == TempsTypeFilter::Temperatures && !has_temps) ||
        (active_temps_type_ == TempsTypeFilter::Humidity && !has_hum)) {
        active_temps_type_ = TempsTypeFilter::All;
    }

    struct PillDef { TempsTypeFilter filter; const char* icon; const char* label; bool visible; };
    const PillDef defs[] = {
        {TempsTypeFilter::All,          icons::kMenu,        "Tous",         true},
        {TempsTypeFilter::Thermostats,  icons::kSliders,     "Thermostats",  has_climates},
        {TempsTypeFilter::Temperatures, icons::kThermometer, "Températures", has_temps},
        {TempsTypeFilter::Humidity,     icons::kGlobe,       "Humidité",     has_hum},
    };

    struct PillCtx { UiDashboard* dash; TempsTypeFilter filter; };
    for (const auto& d : defs) {
        if (!d.visible) continue;
        lv_obj_t* b = theme::make_icon_button(temps_pills_bar_, d.icon, d.label, LV_SIZE_CONTENT, 40, theme::col_btn());
        lv_obj_set_style_pad_hor(b, 14, 0);
        auto* ctx = new PillCtx{this, d.filter};
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<PillCtx*>(lv_event_get_user_data(e));
            c->dash->select_temps_type(c->filter);
        }, LV_EVENT_CLICKED, ctx);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            delete static_cast<PillCtx*>(lv_event_get_user_data(e));
        }, LV_EVENT_DELETE, ctx);
        temps_pills_.push_back(TempsPillItem{d.filter, b});
    }

    lv_obj_t* spacer = lv_obj_create(temps_pills_bar_);
    lv_obj_set_size(spacer, 1, 1);
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_set_style_bg_opa(spacer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer, 0, 0);

    const char* sort_lbl = "Tri : Défaut";
    if (temps_sort_ == TempsSortMode::NameAsc)        sort_lbl = "Tri : Nom (A-Z)";
    else if (temps_sort_ == TempsSortMode::ValueAsc)  sort_lbl = "Tri : Valeur +";
    else if (temps_sort_ == TempsSortMode::ValueDesc) sort_lbl = "Tri : Valeur -";

    lv_obj_t* sort_btn = theme::make_icon_button(
        temps_pills_bar_, icons::kSliders, sort_lbl, LV_SIZE_CONTENT, 40, theme::col_btn());
    lv_obj_set_style_pad_hor(sort_btn, 14, 0);
    lv_obj_add_event_cb(sort_btn, [](lv_event_t* e) {
        static_cast<UiDashboard*>(lv_event_get_user_data(e))->cycle_temps_sort();
    }, LV_EVENT_CLICKED, this);
}

void UiDashboard::rebuild_type_pills() {
    lv_obj_clean(type_pills_bar_);
    type_pills_.clear();

    const auto has_any_in = [&](const auto& vec) {
        return std::any_of(vec.begin(), vec.end(), [&](const auto& e) {
            return !state_.is_entity_hidden(e.entity_id) &&
                   (active_area_id_ == kAllAreasId || e.area_id == active_area_id_);
        });
    };

    const bool has_lights  = has_any_in(state_.lights());
    const bool has_covers  = has_any_in(state_.covers());
    const bool has_alarms  = has_any_in(state_.alarms());
    const bool has_vacuums = has_any_in(state_.vacuums());

    if ((active_type_ == DeviceTypeFilter::Lights && !has_lights) ||
        (active_type_ == DeviceTypeFilter::Covers && !has_covers) ||
        (active_type_ == DeviceTypeFilter::Alarms && !has_alarms) ||
        (active_type_ == DeviceTypeFilter::Vacuums && !has_vacuums)) {
        active_type_ = DeviceTypeFilter::All;
    }

    struct TypeDef { DeviceTypeFilter filter; const char* icon; const char* label; bool visible; };
    const TypeDef defs[] = {
        {DeviceTypeFilter::All,     icons::kMenu,    "Tous",        true},
        {DeviceTypeFilter::Lights,  icons::kSun,     "Lumières",    has_lights},
        {DeviceTypeFilter::Covers,  icons::kArrowUp, "Volets",      has_covers},
        {DeviceTypeFilter::Alarms,  icons::kShield,  "Alarmes",     has_alarms},
        {DeviceTypeFilter::Vacuums, icons::kBolt,    "Aspirateurs", has_vacuums},
    };

    struct TypeCtx { UiDashboard* dash; DeviceTypeFilter filter; };
    for (const auto& d : defs) {
        if (!d.visible) continue;
        lv_obj_t* b = theme::make_icon_button(type_pills_bar_, d.icon, d.label, LV_SIZE_CONTENT, 40, theme::col_btn());
        lv_obj_set_style_pad_hor(b, 14, 0);
        auto* ctx = new TypeCtx{this, d.filter};
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<TypeCtx*>(lv_event_get_user_data(e));
            c->dash->select_type(c->filter);
        }, LV_EVENT_CLICKED, ctx);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            delete static_cast<TypeCtx*>(lv_event_get_user_data(e));
        }, LV_EVENT_DELETE, ctx);
        type_pills_.push_back(TypePillItem{d.filter, b});
    }

    lv_obj_t* spacer = lv_obj_create(type_pills_bar_);
    lv_obj_set_size(spacer, 1, 1);
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_set_style_bg_opa(spacer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer, 0, 0);

    if (has_lights) {
        lv_obj_t* all_off_btn = theme::make_icon_button(
            type_pills_bar_, icons::kPower, "Tout éteindre", LV_SIZE_CONTENT, 40, theme::col_red_dark());
        lv_obj_set_style_pad_hor(all_off_btn, 14, 0);
        lv_obj_add_event_cb(all_off_btn, [](lv_event_t* e) {
            static_cast<UiDashboard*>(lv_event_get_user_data(e))->state_.turn_off_all_lights();
        }, LV_EVENT_CLICKED, this);
    }
}

void UiDashboard::rebuild_entities_grid() {
    lv_obj_clean(entities_grid_);
    light_views_.clear();
    cover_views_.clear();
    alarm_views_.clear();
    vacuum_views_.clear();

    const auto matches = [&](const std::string& entity_id, const std::string& area_id) {
        if (state_.is_entity_hidden(entity_id)) return false;
        return active_area_id_ == kAllAreasId || area_id == active_area_id_;
    };
    const auto matches_type = [&](DeviceTypeFilter t) {
        return active_type_ == DeviceTypeFilter::All || active_type_ == t;
    };

    auto append_group = [&](DeviceTypeFilter t, const char* title, const auto& vec, auto&& builder) {
        if (!matches_type(t)) return;
        bool has_any = std::any_of(vec.begin(), vec.end(),
            [&](const auto& e) { return matches(e.entity_id, e.area_id); });
        if (!has_any) return;
        if (active_type_ == DeviceTypeFilter::All) {
            add_section_header(entities_grid_, title);
        }
        for (const auto& entity : vec) {
            if (matches(entity.entity_id, entity.area_id)) builder(entity);
        }
    };

    append_group(DeviceTypeFilter::Lights, "Lumières & Prises", state_.lights(),
        [&](const auto& l) { light_views_.push_back(create_light_card(entities_grid_, state_, l, device_modal_.get())); });
    append_group(DeviceTypeFilter::Covers, "Volets", state_.covers(),
        [&](const auto& c) { cover_views_.push_back(create_cover_card(entities_grid_, state_, c, device_modal_.get())); });
    append_group(DeviceTypeFilter::Alarms, "Alarmes", state_.alarms(),
        [&](const auto& a) { alarm_views_.push_back(create_alarm_card(entities_grid_, state_, a, device_modal_.get())); });
    append_group(DeviceTypeFilter::Vacuums, "Aspirateurs robots", state_.vacuums(),
        [&](const auto& v) { vacuum_views_.push_back(create_vacuum_card(entities_grid_, state_, v, device_modal_.get())); });

    if (light_views_.empty() && cover_views_.empty() && alarm_views_.empty() && vacuum_views_.empty()) {
        lv_obj_t* empty_lbl = lv_label_create(entities_grid_);
        lv_label_set_text(empty_lbl,
            state_.is_loading_devices()
                ? "Chargement des appareils depuis Home Assistant..."
                : "Aucun appareil disponible dans cette pièce pour le moment.");
        lv_obj_set_style_text_font(empty_lbl, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty_lbl,
            state_.is_loading_devices() ? theme::col_amber() : theme::col_text_muted(), 0);
    }

    for (const auto& item : room_nav_items_) {
        const bool active = (item.area_id == active_area_id_);
        lv_obj_set_style_bg_color(item.btn, active ? theme::col_btn_active() : theme::col_bar(), 0);
        lv_obj_t* lbl = lv_obj_get_child(item.btn, 0);
        if (lbl) lv_obj_set_style_text_color(lbl, active ? theme::col_text() : theme::col_text_muted(), 0);
    }
    for (const auto& p : type_pills_) {
        const bool active = (p.filter == active_type_);
        lv_obj_set_style_bg_color(p.btn, active ? theme::col_btn_active() : theme::col_btn(), 0);
    }
}

void UiDashboard::rebuild_temperatures_grid() {
    lv_obj_clean(temps_grid_);
    climate_views_.clear();
    sensor_views_.clear();

    const auto matches = [&](const std::string& entity_id, const std::string& area_id) {
        if (state_.is_entity_hidden(entity_id)) return false;
        return active_temps_area_id_ == kAllAreasId || area_id == active_temps_area_id_;
    };
    const auto matches_type = [&](TempsTypeFilter t) {
        return active_temps_type_ == TempsTypeFilter::All || active_temps_type_ == t;
    };
    const auto ci_less = [](const std::string& a, const std::string& b) {
        const size_t n = std::min(a.size(), b.size());
        for (size_t i = 0; i < n; ++i) {
            const unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[i])));
            const unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[i])));
            if (ca != cb) return ca < cb;
        }
        return a.size() < b.size();
    };

    if (matches_type(TempsTypeFilter::Thermostats)) {
        std::vector<app::ClimateEntity> items;
        for (const auto& c : state_.climates()) {
            if (matches(c.entity_id, c.area_id)) items.push_back(c);
        }
        if (temps_sort_ == TempsSortMode::NameAsc) {
            std::sort(items.begin(), items.end(), [&](const auto& a, const auto& b) { return ci_less(a.name, b.name); });
        } else if (temps_sort_ == TempsSortMode::ValueAsc) {
            std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.current_temp < b.current_temp; });
        } else if (temps_sort_ == TempsSortMode::ValueDesc) {
            std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.current_temp > b.current_temp; });
        }
        if (!items.empty()) {
            if (active_temps_type_ == TempsTypeFilter::All) add_section_header(temps_grid_, "Thermostats");
            for (const auto& c : items) {
                climate_views_.push_back(create_thermostat_card(temps_grid_, state_, c, device_modal_.get()));
            }
        }
    }

    auto append_sensors = [&](TempsTypeFilter filter, const char* title, const std::vector<app::TempSensorEntity>& src) {
        if (!matches_type(filter)) return;
        std::vector<app::TempSensorEntity> items;
        for (const auto& s : src) {
            if (matches(s.entity_id, s.area_id)) items.push_back(s);
        }
        if (temps_sort_ == TempsSortMode::NameAsc) {
            std::sort(items.begin(), items.end(), [&](const auto& a, const auto& b) { return ci_less(a.name, b.name); });
        } else if (temps_sort_ == TempsSortMode::ValueAsc) {
            std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.value < b.value; });
        } else if (temps_sort_ == TempsSortMode::ValueDesc) {
            std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.value > b.value; });
        }
        if (!items.empty()) {
            if (active_temps_type_ == TempsTypeFilter::All) add_section_header(temps_grid_, title);
            for (const auto& s : items) {
                sensor_views_.push_back(create_temp_sensor_card(temps_grid_, s, state_.area_name(s.area_id)));
            }
        }
    };

    append_sensors(TempsTypeFilter::Temperatures, "Températures", state_.temp_sensors());
    append_sensors(TempsTypeFilter::Humidity, "Humidité", state_.humidity_sensors());

    if (climate_views_.empty() && sensor_views_.empty()) {
        lv_obj_t* empty_lbl = lv_label_create(temps_grid_);
        lv_label_set_text(empty_lbl,
            state_.is_loading_devices()
                ? "Chargement des appareils depuis Home Assistant..."
                : "Aucun thermostat ou capteur disponible.");
        lv_obj_set_style_text_font(empty_lbl, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty_lbl,
            state_.is_loading_devices() ? theme::col_amber() : theme::col_text_muted(), 0);
    }

    for (const auto& item : temps_room_nav_items_) {
        const bool active = (item.area_id == active_temps_area_id_);
        lv_obj_set_style_bg_color(item.btn, active ? theme::col_btn_active() : theme::col_bar(), 0);
        lv_obj_t* lbl = lv_obj_get_child(item.btn, 0);
        if (lbl) lv_obj_set_style_text_color(lbl, active ? theme::col_text() : theme::col_text_muted(), 0);
    }
    for (const auto& p : temps_pills_) {
        const bool active = (p.filter == active_temps_type_);
        lv_obj_set_style_bg_color(p.btn, active ? theme::col_btn_active() : theme::col_btn(), 0);
    }
}

void UiDashboard::select_room(const std::string& area_id) {
    active_area_id_ = area_id;
    rebuild_type_pills();
    rebuild_entities_grid();
    sync_values();
}

void UiDashboard::select_temps_room(const std::string& area_id) {
    active_temps_area_id_ = area_id;
    rebuild_temps_pills();
    rebuild_temperatures_grid();
    sync_values();
}

void UiDashboard::select_temps_type(TempsTypeFilter filter) {
    active_temps_type_ = filter;
    rebuild_temperatures_grid();
    sync_values();
}

void UiDashboard::cycle_temps_sort() {
    const int next = (static_cast<int>(temps_sort_) + 1) % 4;
    temps_sort_ = static_cast<TempsSortMode>(next);
    rebuild_temps_pills();
    rebuild_temperatures_grid();
    sync_values();
}

void UiDashboard::select_type(DeviceTypeFilter filter) {
    active_type_ = filter;
    rebuild_entities_grid();
    sync_values();
}

void UiDashboard::select_page(PageId page) {
    active_page_ = page;
    const bool is_lock     = (page == PageId::LockScreen);
    const bool is_panel    = (page == PageId::ControlPanel);
    const bool is_temps    = (page == PageId::Temperatures);
    const bool is_weather  = (page == PageId::Weather);
    const bool is_energy   = (page == PageId::Energy);
    const bool is_settings = (page == PageId::Settings);

    if (is_lock) {
        lv_obj_remove_flag(lockscreen_->root(), LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(topbar_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(control_panel_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(temps_panel_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(weather_view_->root(), LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(energy_view_->root(), LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(settings_->root(), LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_opa(bottom_bar_, LV_OPA_TRANSP, 0);
    } else {
        lv_obj_add_flag(lockscreen_->root(), LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(topbar_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_opa(bottom_bar_, LV_OPA_COVER, 0);

        lv_obj_add_flag(control_panel_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(temps_panel_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(weather_view_->root(), LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(energy_view_->root(), LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(settings_->root(), LV_OBJ_FLAG_HIDDEN);

        if (is_panel) {
            lv_label_set_text(ico_top_, icons::kSliders);
            lv_label_set_text(lbl_top_title_, "Panneau de contrôle");
            lv_obj_remove_flag(control_panel_, LV_OBJ_FLAG_HIDDEN);
        } else if (is_temps) {
            lv_label_set_text(ico_top_, icons::kThermometer);
            lv_label_set_text(lbl_top_title_, "Températures");
            lv_obj_remove_flag(temps_panel_, LV_OBJ_FLAG_HIDDEN);
        } else if (is_weather) {
            lv_label_set_text(ico_top_, icons::kSun);
            lv_label_set_text(lbl_top_title_, "Météo");
            lv_obj_remove_flag(weather_view_->root(), LV_OBJ_FLAG_HIDDEN);
        } else if (is_energy) {
            lv_label_set_text(ico_top_, icons::kBolt);
            lv_label_set_text(lbl_top_title_, "Énergie");
            lv_obj_remove_flag(energy_view_->root(), LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_label_set_text(ico_top_, icons::kGear);
            lv_label_set_text(lbl_top_title_, "Paramètres");
            lv_obj_remove_flag(settings_->root(), LV_OBJ_FLAG_HIDDEN);
        }
    }

    lv_obj_set_style_bg_color(btn_nav_home_,     is_lock     ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_panel_,    is_panel    ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_temps_,    is_temps    ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_weather_,  is_weather  ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_energy_,   is_energy   ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(btn_nav_settings_, is_settings ? theme::col_btn_active() : theme::col_btn(), 0);
}

void UiDashboard::update_optional_tabs() {
    const bool has_temps = std::any_of(state_.climates().begin(), state_.climates().end(),
                               [&](const auto& c) { return !state_.is_entity_hidden(c.entity_id); }) ||
                           std::any_of(state_.temp_sensors().begin(), state_.temp_sensors().end(),
                               [&](const auto& s) { return !state_.is_entity_hidden(s.entity_id); }) ||
                           std::any_of(state_.humidity_sensors().begin(), state_.humidity_sensors().end(),
                               [&](const auto& h) { return !state_.is_entity_hidden(h.entity_id); });
    const bool has_weather = state_.weather().has_extended_data();
    const bool has_energy  = state_.energy().available;

    auto set_vis = [&](lv_obj_t* btn, bool visible, PageId page) {
        if (!btn) return;
        if (visible) {
            lv_obj_remove_flag(btn, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
            if (active_page_ == page) select_page(PageId::LockScreen);
        }
    };

    set_vis(btn_nav_temps_,   has_temps,   PageId::Temperatures);
    set_vis(btn_nav_weather_, has_weather, PageId::Weather);
    set_vis(btn_nav_energy_,  has_energy,  PageId::Energy);

    // Keep right divider on every visible group button except the last visible one
    lv_obj_t* group_btns[] = {btn_nav_panel_, btn_nav_temps_, btn_nav_weather_, btn_nav_energy_};
    lv_obj_t* last_vis = nullptr;
    for (lv_obj_t* b : group_btns) {
        if (b && !lv_obj_has_flag(b, LV_OBJ_FLAG_HIDDEN)) last_vis = b;
    }
    for (lv_obj_t* b : group_btns) {
        if (b) lv_obj_set_style_border_width(b, (b == last_vis) ? 0 : 1, 0);
    }
}

void UiDashboard::update_clock() {
    std::time_t now = std::time(nullptr);
    std::tm tm_now{};
#ifdef _WIN32
    localtime_s(&tm_now, &now);
#else
    localtime_r(&now, &tm_now);
#endif
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s %d %s  %02d:%02d",
                  kDaysShortFr[tm_now.tm_wday % 7],
                  tm_now.tm_mday,
                  kMonthsShortFr[tm_now.tm_mon % 12],
                  tm_now.tm_hour,
                  tm_now.tm_min);
    lv_label_set_text(lbl_top_datetime_, buf);
    lockscreen_->sync(state_);
}

void UiDashboard::sync() {
    if (state_.is_devices_list_dirty()) {
        settings_->rebuild_devices_list();
    }
    if (state_.is_structure_dirty()) {
        rebuild_room_menu();
        rebuild_temps_room_menu();
        rebuild_type_pills();
        rebuild_temps_pills();
        rebuild_entities_grid();
        rebuild_temperatures_grid();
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
    sync_values();
}

void UiDashboard::sync_values() {
    lockscreen_->sync(state_);
    settings_->sync(state_);
    if (device_modal_) {
        device_modal_->sync();
    }

    if (ha_status_dot_) {
        lv_color_t dot_col = theme::col_red();
        if (state_.conn_state() == ha::HaConnState::Connected) {
            dot_col = theme::col_green();
        } else if (state_.conn_state() == ha::HaConnState::Connecting ||
                   state_.conn_state() == ha::HaConnState::Authenticating) {
            dot_col = theme::col_amber();
        }
        lv_obj_set_style_bg_color(ha_status_dot_, dot_col, 0);
    }

    auto to_lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        return s;
    };
    auto is_outdoor_sensor = [&](const app::TempSensorEntity& s) {
        std::string id = to_lower(s.entity_id);
        std::string nm = to_lower(s.name);
        return id.find("ext") != std::string::npos || id.find("out") != std::string::npos ||
               nm.find("ext") != std::string::npos || nm.find("dehors") != std::string::npos;
    };

    bool has_out = state_.weather().available;
    float out_val = state_.weather().temp_current;
    float in_sum = 0.0f;
    int in_count = 0;
    for (const auto& s : state_.temp_sensors()) {
        if (is_outdoor_sensor(s)) {
            if (!has_out) {
                has_out = true;
                out_val = s.value;
            }
        } else {
            in_sum += s.value;
            ++in_count;
        }
    }
    bool has_in = false;
    float in_val = 0.0f;
    if (!state_.indoor_temp_entity().empty()) {
        for (const auto& s : state_.temp_sensors()) {
            if (s.entity_id == state_.indoor_temp_entity()) {
                has_in = true;
                in_val = s.value;
                break;
            }
        }
        if (!has_in) {
            for (const auto& c : state_.climates()) {
                if (c.entity_id == state_.indoor_temp_entity()) {
                    has_in = true;
                    in_val = c.current_temp;
                    break;
                }
            }
        }
    }
    if (!has_in) {
        has_in = (in_count > 0);
        in_val = has_in ? (in_sum / static_cast<float>(in_count)) : 0.0f;
        if (!has_in && !state_.climates().empty()) {
            has_in = true;
            in_val = state_.climates()[0].current_temp;
        }
    }

    char buf[96];
    if (has_out && has_in) {
        std::snprintf(buf, sizeof(buf), "%.0f°C dehors • %.0f°C dedans", out_val, in_val);
    } else if (has_out) {
        std::snprintf(buf, sizeof(buf), "%.0f°C dehors", out_val);
    } else if (has_in) {
        std::snprintf(buf, sizeof(buf), "%.0f°C dedans", in_val);
    } else {
        std::snprintf(buf, sizeof(buf), "Températures indisponibles");
    }
    lv_label_set_text(lbl_top_temps_, buf);

    for (const auto& v : light_views_) {
        for (const auto& l : state_.lights()) {
            if (l.entity_id == v.entity_id) { v.sync(l); break; }
        }
    }
    for (const auto& v : cover_views_) {
        for (const auto& c : state_.covers()) {
            if (c.entity_id == v.entity_id) { v.sync(c); break; }
        }
    }
    for (const auto& v : climate_views_) {
        for (const auto& c : state_.climates()) {
            if (c.entity_id == v.entity_id) { v.sync(c); break; }
        }
    }
    for (const auto& v : alarm_views_) {
        for (const auto& a : state_.alarms()) {
            if (a.entity_id == v.entity_id) {
                v.sync(map_alarm_text(a.state), map_alarm_color(a.state));
                break;
            }
        }
    }
    for (const auto& v : vacuum_views_) {
        for (const auto& vac : state_.vacuums()) {
            if (vac.entity_id == v.entity_id) { v.sync(vac); break; }
        }
    }
    for (const auto& v : sensor_views_) {
        bool found = false;
        for (const auto& s : state_.temp_sensors()) {
            if (s.entity_id == v.entity_id) { v.sync(s); found = true; break; }
        }
        if (!found) {
            for (const auto& h : state_.humidity_sensors()) {
                if (h.entity_id == v.entity_id) { v.sync(h); break; }
            }
        }
    }
}

} // namespace ui
