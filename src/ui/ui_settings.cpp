#include "ui_settings.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

namespace ui {
namespace {

struct TabCtx {
    SettingsView* view;
    SettingsTab tab;
};

} // namespace

SettingsView::SettingsView(
    lv_obj_t* parent,
    app::AppState& state,
    platform::IWifiManager& wifi_mgr,
    platform::IBacklight& backlight,
    LockScreenView& lockscreen,
    DeviceDetailModal* modal,
    std::function<void()> on_sync_ui
) : state_(state) {
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, theme::kScreenWidth, theme::kPanelHeight);
    lv_obj_set_pos(root_, 0, theme::kTopbarHeight);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_set_style_pad_column(root_, 0, 0);
    lv_obj_set_flex_flow(root_, LV_FLEX_FLOW_ROW);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    build_drawer();

    content_ = lv_obj_create(root_);
    lv_obj_set_size(content_, theme::kScreenWidth - theme::kDrawerWidth, theme::kPanelHeight);
    lv_obj_set_style_bg_opa(content_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content_, 0, 0);
    lv_obj_set_style_pad_all(content_, 0, 0);
    lv_obj_remove_flag(content_, LV_OBJ_FLAG_SCROLLABLE);

    status_tab_   = std::make_unique<SettingsGeneralTab>(content_, state);
    devices_tab_  = std::make_unique<SettingsDevicesTab>(content_, state, on_sync_ui);
    wifi_tab_     = std::make_unique<SettingsWifiTab>(content_, state, wifi_mgr);
    display_tab_  = std::make_unique<SettingsDisplayTab>(content_, state, backlight, lockscreen, on_sync_ui);
    personalization_tab_ = std::make_unique<SettingsPersonalizationTab>(content_, state, on_sync_ui);
    security_tab_ = std::make_unique<SettingsSecurityTab>(content_, state, modal);
    advanced_tab_ = std::make_unique<SettingsAdvancedTab>(content_, state, [this] { refresh_all(); });

    pages_[static_cast<std::size_t>(SettingsTab::Status)]   = status_tab_->root();
    pages_[static_cast<std::size_t>(SettingsTab::Devices)]  = devices_tab_->root();
    pages_[static_cast<std::size_t>(SettingsTab::Wifi)]     = wifi_tab_->root();
    pages_[static_cast<std::size_t>(SettingsTab::Display)]  = display_tab_->root();
    pages_[static_cast<std::size_t>(SettingsTab::Personalization)] = personalization_tab_->root();
    pages_[static_cast<std::size_t>(SettingsTab::Security)] = security_tab_->root();
    pages_[static_cast<std::size_t>(SettingsTab::Advanced)] = advanced_tab_->root();

    select_tab(SettingsTab::Status);
    sync(state);
}

void SettingsView::build_drawer() {
    drawer_ = lv_obj_create(root_);
    lv_obj_set_size(drawer_, theme::kDrawerWidth, theme::kPanelHeight);
    lv_obj_set_style_bg_color(drawer_, theme::col_bar(), 0);
    lv_obj_set_style_bg_opa(drawer_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(drawer_, 0, 0);
    lv_obj_set_style_radius(drawer_, 0, 0);
    lv_obj_set_style_pad_all(drawer_, 0, 0);
    lv_obj_set_style_pad_ver(drawer_, 12, 0);
    lv_obj_set_style_pad_row(drawer_, 0, 0);
    lv_obj_set_flex_flow(drawer_, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(drawer_, LV_OBJ_FLAG_SCROLLABLE);

    static constexpr const char* kIcons[] = {
        icons::kHome, icons::kPlug, icons::kWifi, icons::kMonitor, icons::kPaintbrush, icons::kLock, icons::kSliders
    };
    static constexpr const char* kLabels[] = {
        i18n::kTabGeneral, i18n::kTabDevices, i18n::kTabWifi, i18n::kTabDisplay,
        i18n::kPersonalizationCard, i18n::kTabSecurity, i18n::kTabAdvanced
    };

    for (std::size_t i = 0; i < static_cast<std::size_t>(SettingsTab::Count); ++i) {
        lv_obj_t* b = lv_button_create(drawer_);
        theme::style_button_no_press_morph(b);
        lv_obj_set_size(b, LV_PCT(100), 58);
        lv_obj_set_style_bg_color(b, theme::col_bar(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(b, 0, 0);
        lv_obj_set_style_border_width(b, 0, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_hor(b, 22, 0);
        lv_obj_set_style_pad_column(b, 12, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* ico = lv_label_create(b);
        lv_label_set_text(ico, kIcons[i]);
        lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
        lv_obj_set_style_text_color(ico, theme::col_text(), 0);

        lv_obj_t* lbl = lv_label_create(b);
        lv_label_set_text(lbl, kLabels[i]);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);

        auto* ctx = theme::attach_ctx(b, TabCtx{this, static_cast<SettingsTab>(i)});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<TabCtx*>(lv_event_get_user_data(e));
            c->view->select_tab(c->tab);
        }, LV_EVENT_CLICKED, ctx);

        nav_btns_[i] = b;
    }
}

void SettingsView::select_tab(SettingsTab tab) {
    active_tab_ = tab;
    if (wifi_tab_ && tab != SettingsTab::Wifi) wifi_tab_->hide_keyboard();
    for (std::size_t i = 0; i < static_cast<std::size_t>(SettingsTab::Count); ++i) {
        const bool active = (i == static_cast<std::size_t>(tab));
        lv_obj_t* ico = lv_obj_get_child(nav_btns_[i], 0);
        lv_obj_t* lbl = lv_obj_get_child(nav_btns_[i], 1);
        lv_obj_set_style_bg_color(nav_btns_[i], active ? theme::col_btn_active() : theme::col_bar(), 0);
        if (ico) lv_obj_set_style_text_color(ico, active ? theme::col_primary() : theme::col_text_muted(), 0);
        if (lbl) lv_obj_set_style_text_color(lbl, active ? theme::col_text() : theme::col_text_muted(), 0);

        if (active) lv_obj_remove_flag(pages_[i], LV_OBJ_FLAG_HIDDEN);
        else        lv_obj_add_flag(pages_[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (tab == SettingsTab::Status && status_tab_) {
        status_tab_->sync(state_);
    } else if (tab == SettingsTab::Wifi && wifi_tab_) {
        wifi_tab_->request_auto_scan();
    } else if (tab == SettingsTab::Advanced && advanced_tab_) {
        advanced_tab_->refresh();
    }
    if (on_tab_changed_) on_tab_changed_();
}

void SettingsView::sync(const app::AppState& state) {
    if (status_tab_) status_tab_->sync(state);
}

void SettingsView::refresh_display() {
    if (display_tab_) display_tab_->refresh();
}

void SettingsView::rebuild_devices_list() {
    if (devices_tab_) devices_tab_->rebuild();
}

void SettingsView::refresh_all() {
    if (status_tab_) status_tab_->sync(state_);
    if (display_tab_) display_tab_->refresh();
    if (personalization_tab_) personalization_tab_->refresh();
    if (advanced_tab_) advanced_tab_->refresh();
    if (security_tab_) security_tab_->refresh();
    if (wifi_tab_) wifi_tab_->refresh();
    if (devices_tab_) devices_tab_->rebuild();
}

} // namespace ui
