#include "ui_settings.hpp"
#include "ui_theme.hpp"
#include "assets/ui_fonts.h"

#include <cstdio>

namespace ui {
namespace {

inline constexpr lv_coord_t kDrawerWidth = 220;

struct TabCtx {
    SettingsView* view;
    SettingsTab tab;
};

struct AmbianceCtx {
    app::AppState* state;
    LockScreenView* lock;
    AmbianceMode mode;
    std::function<void()>* sync_cb;
};

struct HideCtx {
    app::AppState* state;
    std::string entity_id;
};

struct RenameCtx {
    SettingsView* view;
    std::string entity_id;
    std::string name;
};

struct TimeoutCtx {
    app::AppState* state;
    SettingsView* view;
    int seconds;
    std::size_t idx;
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

SettingsView::SettingsView(
    lv_obj_t* parent,
    app::AppState& state,
    platform::IWifiManager& wifi_mgr,
    platform::IBacklight& backlight,
    LockScreenView& lockscreen,
    std::function<void()> on_sync_ui
)
    : state_(state),
      wifi_mgr_(wifi_mgr),
      backlight_(backlight),
      lockscreen_(lockscreen),
      on_sync_ui_(std::move(on_sync_ui)) {
    const lv_coord_t panel_h = theme::kBottomBarY - theme::kTopbarHeight;

    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, theme::kScreenWidth, panel_h);
    lv_obj_set_pos(root_, 0, theme::kTopbarHeight);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_set_style_pad_column(root_, 0, 0);
    lv_obj_set_flex_flow(root_, LV_FLEX_FLOW_ROW);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    /* Apply persisted ambiance mode and brightness */
    lockscreen_.set_ambiance(static_cast<AmbianceMode>(state_.ambiance_mode()));
    backlight_.set_brightness(static_cast<uint8_t>(state_.brightness()));

    build_drawer(panel_h);

    content_ = lv_obj_create(root_);
    lv_obj_set_size(content_, theme::kScreenWidth - kDrawerWidth, panel_h);
    lv_obj_set_style_bg_opa(content_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content_, 0, 0);
    lv_obj_set_style_pad_all(content_, 0, 0);
    lv_obj_remove_flag(content_, LV_OBJ_FLAG_SCROLLABLE);

    build_general_page();
    build_devices_page();
    build_wifi_page();

    select_tab(SettingsTab::General);
    rebuild_devices_list();
    sync(state_);
}

void SettingsView::build_drawer(lv_coord_t panel_h) {
    drawer_ = lv_obj_create(root_);
    lv_obj_set_size(drawer_, kDrawerWidth, panel_h);
    lv_obj_set_style_bg_color(drawer_, theme::col_bar(), 0);
    lv_obj_set_style_bg_opa(drawer_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(drawer_, 0, 0);
    lv_obj_set_style_radius(drawer_, 0, 0);
    lv_obj_set_style_pad_all(drawer_, 0, 0);
    lv_obj_set_style_pad_ver(drawer_, 12, 0);
    lv_obj_set_style_pad_row(drawer_, 0, 0);
    lv_obj_set_flex_flow(drawer_, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(drawer_, LV_OBJ_FLAG_SCROLLABLE);

    static constexpr const char* kIcons[]  = {icons::kSliders, icons::kMenu, icons::kWifi};
    static constexpr const char* kLabels[] = {"Général", "Appareils", "Wi-Fi"};
    for (std::size_t i = 0; i < static_cast<std::size_t>(SettingsTab::Count); ++i) {
        lv_obj_t* b = lv_button_create(drawer_);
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
        lv_obj_set_style_text_font(ico, &font_feather_22, 0);
        lv_obj_set_style_text_color(ico, theme::col_text(), 0);

        lv_obj_t* lbl = lv_label_create(b);
        lv_label_set_text(lbl, kLabels[i]);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);

        auto* ctx = attach_ctx(b, TabCtx{this, static_cast<SettingsTab>(i)});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<TabCtx*>(lv_event_get_user_data(e));
            c->view->select_tab(c->tab);
        }, LV_EVENT_CLICKED, ctx);

        nav_btns_[i] = b;
    }
}

void SettingsView::build_general_page() {
    lv_obj_t* page = lv_obj_create(content_);
    lv_obj_set_size(page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_pad_all(page, 28, 0);
    lv_obj_set_style_pad_row(page, 20, 0);
    lv_obj_set_style_pad_column(page, 20, 0);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(page, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_AUTO);
    pages_[static_cast<std::size_t>(SettingsTab::General)] = page;

    /* Card 1: Maison connectée */
    lv_obj_t* c_ha = lv_obj_create(page);
    lv_obj_set_size(c_ha, 480, 170);
    theme::style_card(c_ha);
    lv_obj_set_flex_flow(c_ha, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c_ha, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* hdr_ha = theme::make_row(c_ha, 36, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* ha_title_row = theme::make_row(hdr_ha, 32, LV_FLEX_ALIGN_START);
    lv_obj_set_width(ha_title_row, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(ha_title_row, 12, 0);
    lv_obj_t* ico_ha = lv_label_create(ha_title_row);
    lv_label_set_text(ico_ha, icons::kHome);
    lv_obj_set_style_text_font(ico_ha, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico_ha, theme::col_primary(), 0);
    lv_obj_t* t_ha = lv_label_create(ha_title_row);
    lv_label_set_text(t_ha, "Maison connectée");
    lv_obj_set_style_text_font(t_ha, &font_inter_24, 0);
    lv_obj_set_style_text_color(t_ha, theme::col_text(), 0);

    lv_obj_t* btn_retry = theme::make_icon_button(hdr_ha, icons::kRefresh, "Réessayer", LV_SIZE_CONTENT, 36, theme::col_btn());
    lv_obj_set_style_pad_hor(btn_retry, 12, 0);
    lv_obj_add_event_cb(btn_retry, [](lv_event_t* e) {
        static_cast<SettingsView*>(lv_event_get_user_data(e))->state_.reconnect_ha();
    }, LV_EVENT_CLICKED, this);

    lbl_ha_status_ = lv_label_create(c_ha);
    lv_obj_set_style_text_font(lbl_ha_status_, &font_inter_18, 0);

    lbl_devices_summary_ = lv_label_create(c_ha);
    lv_obj_set_width(lbl_devices_summary_, LV_PCT(100));
    lv_obj_set_style_text_font(lbl_devices_summary_, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_devices_summary_, theme::col_text_muted(), 0);

    /* Card 2: Ambiance Écran d'accueil */
    lv_obj_t* c_amb = lv_obj_create(page);
    lv_obj_set_size(c_amb, 480, 170);
    theme::style_card(c_amb);
    lv_obj_set_flex_flow(c_amb, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c_amb, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* hdr_amb = theme::make_row(c_amb, 32, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(hdr_amb, 12, 0);
    lv_obj_t* ico_amb = lv_label_create(hdr_amb);
    lv_label_set_text(ico_amb, icons::kSun);
    lv_obj_set_style_text_font(ico_amb, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico_amb, theme::col_amber(), 0);
    lv_obj_t* t_amb = lv_label_create(hdr_amb);
    lv_label_set_text(t_amb, "Ambiance de l'écran d'accueil");
    lv_obj_set_style_text_font(t_amb, &font_inter_24, 0);
    lv_obj_set_style_text_color(t_amb, theme::col_text(), 0);

    lv_obj_t* row_amb = theme::make_row(c_amb, 52, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row_amb, 10, 0);
    struct AmbDef { const char* icon; const char* label; AmbianceMode mode; };
    const AmbDef amb_defs[] = {
        {icons::kClock, "Auto", AmbianceMode::Auto},
        {icons::kSun,   "Jour", AmbianceMode::Day},
        {icons::kMoon,  "Nuit", AmbianceMode::Night},
    };
    for (const auto& d : amb_defs) {
        lv_obj_t* b = theme::make_icon_button(row_amb, d.icon, d.label, 0, 44, theme::col_btn());
        lv_obj_set_flex_grow(b, 1);
        auto* ctx = attach_ctx(b, AmbianceCtx{&state_, &lockscreen_, d.mode, &on_sync_ui_});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<AmbianceCtx*>(lv_event_get_user_data(e));
            c->lock->set_ambiance(c->mode);
            c->state->set_ambiance_mode(static_cast<int>(c->mode));
            if (*c->sync_cb) (*c->sync_cb)();
        }, LV_EVENT_CLICKED, ctx);
    }

    /* Card 3: Luminosité & Mise en veille */
    lv_obj_t* c_bri = lv_obj_create(page);
    lv_obj_set_size(c_bri, 980, 196);
    theme::style_card(c_bri);
    lv_obj_set_flex_flow(c_bri, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c_bri, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* hdr_bri = theme::make_row(c_bri, 32, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* bri_title_row = theme::make_row(hdr_bri, 32, LV_FLEX_ALIGN_START);
    lv_obj_set_width(bri_title_row, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(bri_title_row, 12, 0);
    lv_obj_t* ico_bri = lv_label_create(bri_title_row);
    lv_label_set_text(ico_bri, icons::kSun);
    lv_obj_set_style_text_font(ico_bri, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico_bri, theme::col_primary(), 0);
    lv_obj_t* t_bri = lv_label_create(bri_title_row);
    lv_label_set_text(t_bri, "Luminosité & Veille automatique");
    lv_obj_set_style_text_font(t_bri, &font_inter_24, 0);
    lv_obj_set_style_text_color(t_bri, theme::col_text(), 0);

    lbl_brightness_ = lv_label_create(hdr_bri);
    char b_buf[16];
    std::snprintf(b_buf, sizeof(b_buf), "%d%%", state_.brightness());
    lv_label_set_text(lbl_brightness_, b_buf);
    lv_obj_set_style_text_font(lbl_brightness_, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl_brightness_, theme::col_primary(), 0);

    lv_obj_t* slider = lv_slider_create(c_bri);
    lv_obj_set_width(slider, LV_PCT(100));
    lv_obj_set_height(slider, 18);
    lv_slider_set_range(slider, 10, 100);
    lv_slider_set_value(slider, state_.brightness(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider, theme::col_surface_alt(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, theme::col_primary(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, theme::col_text(), LV_PART_KNOB);
    lv_obj_add_event_cb(slider, [](lv_event_t* e) {
        auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
        auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
        const int val = lv_slider_get_value(s);
        self->backlight_.set_brightness(static_cast<uint8_t>(val));
        self->state_.set_brightness(val);
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d%%", val);
        lv_label_set_text(self->lbl_brightness_, buf);
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* row_to = theme::make_row(c_bri, 46, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row_to, 10, 0);
    struct TimeoutDef { const char* label; int seconds; };
    const TimeoutDef to_defs[] = {
        {"Jamais", 0},
        {"30 s",   30},
        {"1 min",  60},
        {"5 min",  300},
    };
    for (std::size_t i = 0; i < 4; ++i) {
        const bool active = (state_.sleep_timeout_sec() == to_defs[i].seconds);
        lv_obj_t* b = theme::make_button(
            row_to,
            to_defs[i].label,
            0,
            42,
            active ? theme::col_btn_active() : theme::col_btn()
        );
        lv_obj_set_flex_grow(b, 1);
        timeout_btns_[i] = b;
        auto* ctx = attach_ctx(b, TimeoutCtx{&state_, this, to_defs[i].seconds, i});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<TimeoutCtx*>(lv_event_get_user_data(e));
            c->state->set_sleep_timeout_sec(c->seconds);
            for (std::size_t j = 0; j < c->view->timeout_btns_.size(); ++j) {
                lv_obj_set_style_bg_color(
                    c->view->timeout_btns_[j],
                    (j == c->idx) ? theme::col_btn_active() : theme::col_btn(),
                    0
                );
            }
        }, LV_EVENT_CLICKED, ctx);
    }

    /* Card 4: Capteur de température intérieure (pour l'en-tête) */
    lv_obj_t* c_ind = lv_obj_create(page);
    lv_obj_set_width(c_ind, 980);
    lv_obj_set_height(c_ind, LV_SIZE_CONTENT);
    theme::style_card(c_ind);
    lv_obj_set_flex_flow(c_ind, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(c_ind, 12, 0);

    lv_obj_t* hdr_ind = theme::make_row(c_ind, 32, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(hdr_ind, 12, 0);
    lv_obj_t* ico_ind = lv_label_create(hdr_ind);
    lv_label_set_text(ico_ind, icons::kThermometer);
    lv_obj_set_style_text_font(ico_ind, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico_ind, theme::col_primary(), 0);
    lv_obj_t* t_ind = lv_label_create(hdr_ind);
    lv_label_set_text(t_ind, "Capteur de température intérieure (en-tête)");
    lv_obj_set_style_text_font(t_ind, &font_inter_24, 0);
    lv_obj_set_style_text_color(t_ind, theme::col_text(), 0);

    indoor_temp_wrap_ = lv_obj_create(c_ind);
    lv_obj_set_width(indoor_temp_wrap_, LV_PCT(100));
    lv_obj_set_height(indoor_temp_wrap_, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(indoor_temp_wrap_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(indoor_temp_wrap_, 0, 0);
    lv_obj_set_style_pad_all(indoor_temp_wrap_, 0, 0);
    lv_obj_set_style_pad_row(indoor_temp_wrap_, 8, 0);
    lv_obj_set_style_pad_column(indoor_temp_wrap_, 8, 0);
    lv_obj_set_flex_flow(indoor_temp_wrap_, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_remove_flag(indoor_temp_wrap_, LV_OBJ_FLAG_SCROLLABLE);
}

void SettingsView::build_devices_page() {
    const lv_coord_t panel_h = theme::kBottomBarY - theme::kTopbarHeight;
    lv_obj_t* page = lv_obj_create(content_);
    lv_obj_set_size(page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_pad_all(page, 0, 0);
    lv_obj_set_style_pad_row(page, 0, 0);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    pages_[static_cast<std::size_t>(SettingsTab::Devices)] = page;

    lv_obj_t* hdr = lv_obj_create(page);
    lv_obj_set_size(hdr, LV_PCT(100), 66);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_pad_hor(hdr, 28, 0);
    lv_obj_set_style_pad_top(hdr, 24, 0);
    lv_obj_set_style_pad_bottom(hdr, 10, 0);
    lv_obj_remove_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, "Afficher ou masquer des appareils");
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    devices_list_ = lv_obj_create(page);
    lv_obj_set_size(devices_list_, LV_PCT(100), panel_h - 66);
    lv_obj_set_style_bg_opa(devices_list_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(devices_list_, 0, 0);
    lv_obj_set_style_pad_hor(devices_list_, 28, 0);
    lv_obj_set_style_pad_top(devices_list_, 8, 0);
    lv_obj_set_style_pad_bottom(devices_list_, 24, 0);
    lv_obj_set_style_pad_row(devices_list_, 10, 0);
    lv_obj_set_flex_flow(devices_list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(devices_list_, LV_SCROLLBAR_MODE_AUTO);
}

void SettingsView::build_wifi_page() {
    lv_obj_t* page = lv_obj_create(content_);
    lv_obj_set_size(page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_pad_all(page, 28, 0);
    lv_obj_set_style_pad_row(page, 16, 0);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    pages_[static_cast<std::size_t>(SettingsTab::Wifi)] = page;

    lv_obj_t* card = lv_obj_create(page);
    lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
    theme::style_card(card);
    lv_obj_set_style_pad_row(card, 14, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);

    lv_obj_t* hdr_w = theme::make_row(card, 42, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* title_row = theme::make_row(hdr_w, 32, LV_FLEX_ALIGN_START);
    lv_obj_set_width(title_row, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(title_row, 12, 0);
    lv_obj_t* ico_w = lv_label_create(title_row);
    lv_label_set_text(ico_w, icons::kWifi);
    lv_obj_set_style_text_font(ico_w, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico_w, theme::col_primary(), 0);
    lv_obj_t* title = lv_label_create(title_row);
    lv_label_set_text(title, "Configuration Wi-Fi");
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    lv_obj_t* btn_scan = theme::make_icon_button(hdr_w, icons::kRefresh, "Scanner", 140, 38, theme::col_surface_alt());
    lv_obj_add_event_cb(btn_scan, [](lv_event_t* e) {
        auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
        lv_label_set_text(self->lbl_wifi_status_, "Recherche des réseaux en cours...");
        lv_obj_set_style_text_color(self->lbl_wifi_status_, theme::col_amber(), 0);
        self->wifi_mgr_.start_scan();
    }, LV_EVENT_CLICKED, this);

    ta_ssid_ = lv_textarea_create(card);
    lv_obj_set_width(ta_ssid_, LV_PCT(100));
    lv_textarea_set_one_line(ta_ssid_, true);
    lv_textarea_set_placeholder_text(ta_ssid_, "Nom du réseau (SSID)");
    lv_textarea_set_text(ta_ssid_, state_.wifi_ssid().c_str());
    lv_obj_set_style_text_font(ta_ssid_, &font_inter_18, 0);

    lv_obj_t* pass_row = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(pass_row, 10, 0);

    ta_pass_ = lv_textarea_create(pass_row);
    lv_obj_set_flex_grow(ta_pass_, 1);
    lv_textarea_set_one_line(ta_pass_, true);
    lv_textarea_set_password_mode(ta_pass_, true);
    lv_textarea_set_placeholder_text(ta_pass_, "Mot de passe Wi-Fi");
    lv_textarea_set_text(ta_pass_, state_.wifi_password().c_str());
    lv_obj_set_style_text_font(ta_pass_, &font_inter_18, 0);

    lv_obj_t* btn_eye = theme::make_button(pass_row, icons::kEye, 48, 44, theme::col_surface_alt(), &font_feather_22);
    lv_obj_add_event_cb(btn_eye, [](lv_event_t* e) {
        auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
        auto* btn  = static_cast<lv_obj_t*>(lv_event_get_target(e));
        const bool next_pwd_mode = !lv_textarea_get_password_mode(self->ta_pass_);
        lv_textarea_set_password_mode(self->ta_pass_, next_pwd_mode);
        lv_obj_t* ico = lv_obj_get_child(btn, 0);
        if (ico) lv_label_set_text(ico, next_pwd_mode ? icons::kEye : icons::kEyeOff);
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* row = theme::make_row(card, 46, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* btn_save = theme::make_icon_button(row, icons::kCheck, "Enregistrer", 180, 44, theme::col_green_dark());
    lbl_wifi_status_ = lv_label_create(row);
    lv_label_set_text(lbl_wifi_status_, state_.wifi_ssid().empty() ? "Aucun réseau enregistré" : "Réseau enregistré");
    lv_obj_set_style_text_font(lbl_wifi_status_, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_wifi_status_, theme::col_text_muted(), 0);

    lv_obj_add_event_cb(btn_save, [](lv_event_t* e) {
        auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
        const char* ssid = lv_textarea_get_text(self->ta_ssid_);
        const char* pass = lv_textarea_get_text(self->ta_pass_);
        self->state_.set_wifi_credentials(ssid ? ssid : "", pass ? pass : "");
        self->wifi_mgr_.connect(ssid ? ssid : "", pass ? pass : "");
        if (self->keyboard_) lv_obj_add_flag(self->keyboard_, LV_OBJ_FLAG_HIDDEN);
    }, LV_EVENT_CLICKED, this);

    /* Nearby networks list */
    wifi_list_ = lv_obj_create(page);
    lv_obj_set_size(wifi_list_, LV_PCT(100), (theme::kBottomBarY - theme::kTopbarHeight) - 315);
    lv_obj_set_style_bg_opa(wifi_list_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wifi_list_, 0, 0);
    lv_obj_set_style_pad_all(wifi_list_, 0, 0);
    lv_obj_set_style_pad_row(wifi_list_, 8, 0);
    lv_obj_set_flex_flow(wifi_list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(wifi_list_, LV_SCROLLBAR_MODE_AUTO);

    wifi_mgr_.set_callbacks(
        [this](const std::vector<platform::WifiNetwork>& nets, const std::string& status) {
            on_wifi_scan_result(nets, status);
        },
        [this](bool ok, const std::string& msg) {
            lv_label_set_text(lbl_wifi_status_, msg.c_str());
            lv_obj_set_style_text_color(lbl_wifi_status_, ok ? theme::col_green() : theme::col_amber(), 0);
        }
    );

    /* On-screen AZERTY keyboard anchored cleanly at the bottom */
    static const char* const azerty_lower_map[] = {
        "1#", "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", LV_SYMBOL_BACKSPACE, "\n",
        "ABC", "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", LV_SYMBOL_NEW_LINE, "\n",
        "_", "-", "w", "x", "c", "v", "b", "n", ".", ",", ":", "@", "\n",
        LV_SYMBOL_KEYBOARD, LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""
    };
    constexpr auto C = [](int v) -> lv_buttonmatrix_ctrl_t {
        return static_cast<lv_buttonmatrix_ctrl_t>(v);
    };
    static const lv_buttonmatrix_ctrl_t azerty_lower_ctrl[] = {
        C(LV_KEYBOARD_CTRL_BUTTON_FLAGS | 5), C(4), C(4), C(4), C(4), C(4), C(4), C(4), C(4), C(4), C(4), C(LV_BUTTONMATRIX_CTRL_CHECKED | 7),
        C(LV_KEYBOARD_CTRL_BUTTON_FLAGS | 6), C(3), C(3), C(3), C(3), C(3), C(3), C(3), C(3), C(3), C(3), C(LV_BUTTONMATRIX_CTRL_CHECKED | 7),
        C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(1), C(1), C(1), C(1), C(1), C(1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1),
        C(LV_KEYBOARD_CTRL_BUTTON_FLAGS | 2), C(LV_BUTTONMATRIX_CTRL_CHECKED | 2), C(6), C(LV_BUTTONMATRIX_CTRL_CHECKED | 2), C(LV_KEYBOARD_CTRL_BUTTON_FLAGS | 2)
    };
    static const char* const azerty_upper_map[] = {
        "1#", "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", LV_SYMBOL_BACKSPACE, "\n",
        "abc", "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", LV_SYMBOL_NEW_LINE, "\n",
        "_", "-", "W", "X", "C", "V", "B", "N", ".", ",", "!", "?", "\n",
        LV_SYMBOL_KEYBOARD, LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""
    };

    keyboard_ = lv_keyboard_create(lv_screen_active());
    lv_obj_add_flag(keyboard_, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_size(keyboard_, theme::kScreenWidth, 310);
    lv_obj_align(keyboard_, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_map(keyboard_, LV_KEYBOARD_MODE_TEXT_LOWER, azerty_lower_map, azerty_lower_ctrl);
    lv_keyboard_set_map(keyboard_, LV_KEYBOARD_MODE_TEXT_UPPER, azerty_upper_map, azerty_lower_ctrl);
    lv_obj_add_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);

    auto bind_kb = [this](lv_obj_t* ta) {
        lv_obj_add_event_cb(ta, [](lv_event_t* e) {
            auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
            lv_keyboard_set_textarea(self->keyboard_, static_cast<lv_obj_t*>(lv_event_get_target(e)));
            lv_obj_remove_flag(self->keyboard_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(self->keyboard_);
        }, LV_EVENT_FOCUSED, this);
    };
    bind_kb(ta_ssid_);
    bind_kb(ta_pass_);

    lv_obj_add_event_cb(keyboard_, [](lv_event_t* e) {
        auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
        lv_obj_add_flag(self->keyboard_, LV_OBJ_FLAG_HIDDEN);
    }, LV_EVENT_READY, this);
    lv_obj_add_event_cb(keyboard_, [](lv_event_t* e) {
        auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
        lv_obj_add_flag(self->keyboard_, LV_OBJ_FLAG_HIDDEN);
    }, LV_EVENT_CANCEL, this);
}

void SettingsView::on_wifi_scan_result(
    const std::vector<platform::WifiNetwork>& networks,
    const std::string& status
) {
    lv_label_set_text(lbl_wifi_status_, status.c_str());
    lv_obj_set_style_text_color(lbl_wifi_status_, networks.empty() ? theme::col_amber() : theme::col_primary(), 0);

    lv_obj_clean(wifi_list_);
    struct NetCtx { SettingsView* view; std::string ssid; bool secured; };

    for (const auto& net : networks) {
        lv_obj_t* b = lv_button_create(wifi_list_);
        lv_obj_set_size(b, LV_PCT(100), 48);
        theme::style_card(b);
        lv_obj_set_style_pad_hor(b, 16, 0);
        lv_obj_set_style_pad_ver(b, 8, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* left = theme::make_row(b, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
        lv_obj_set_width(left, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_column(left, 10, 0);
        lv_obj_t* ico = lv_label_create(left);
        lv_label_set_text(ico, icons::kWifi);
        lv_obj_set_style_text_font(ico, &font_feather_22, 0);
        lv_obj_set_style_text_color(ico, theme::col_primary(), 0);

        lv_obj_t* lbl = lv_label_create(left);
        lv_label_set_text(lbl, net.ssid.c_str());
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);

        lv_obj_t* right = theme::make_row(b, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
        lv_obj_set_width(right, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_column(right, 8, 0);

        char sig[16];
        std::snprintf(sig, sizeof(sig), "%d%%", net.signal_percent);
        lv_obj_t* sig_lbl = lv_label_create(right);
        lv_label_set_text(sig_lbl, sig);
        lv_obj_set_style_text_font(sig_lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(sig_lbl, theme::col_text_muted(), 0);

        if (net.secured) {
            lv_obj_t* lock_ico = lv_label_create(right);
            lv_label_set_text(lock_ico, icons::kLock);
            lv_obj_set_style_text_font(lock_ico, &font_feather_22, 0);
            lv_obj_set_style_text_color(lock_ico, theme::col_text_muted(), 0);
        }

        auto* ctx = attach_ctx(b, NetCtx{this, net.ssid, net.secured});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<NetCtx*>(lv_event_get_user_data(e));
            lv_textarea_set_text(c->view->ta_ssid_, c->ssid.c_str());
            if (c->secured) {
                lv_obj_add_state(c->view->ta_pass_, LV_STATE_FOCUSED);
                lv_keyboard_set_textarea(c->view->keyboard_, c->view->ta_pass_);
                lv_obj_remove_flag(c->view->keyboard_, LV_OBJ_FLAG_HIDDEN);
                lv_obj_move_foreground(c->view->keyboard_);
            } else {
                lv_textarea_set_text(c->view->ta_pass_, "");
                lv_obj_add_flag(c->view->keyboard_, LV_OBJ_FLAG_HIDDEN);
                c->view->state_.set_wifi_credentials(c->ssid, "");
                c->view->wifi_mgr_.connect(c->ssid, "");
            }
        }, LV_EVENT_CLICKED, ctx);
    }
}

void SettingsView::rebuild_devices_list() {
    if (!devices_list_) return;
    lv_obj_clean(devices_list_);

    auto add_item = [&](const std::string& entity_id, const std::string& name, const char* kind) {
        lv_obj_t* row = lv_obj_create(devices_list_);
        lv_obj_set_size(row, LV_PCT(100), 58);
        theme::style_card(row);
        lv_obj_set_style_pad_hor(row, 18, 0);
        lv_obj_set_style_pad_ver(row, 10, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        char buf[128];
        std::snprintf(buf, sizeof(buf), "%s  (%s)", name.c_str(), kind);
        lv_obj_t* lbl = lv_label_create(row);
        lv_label_set_text(lbl, buf);
        lv_obj_set_flex_grow(lbl, 1);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);

        lv_obj_t* right_acts = theme::make_row(row, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
        lv_obj_set_width(right_acts, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_column(right_acts, 12, 0);

        lv_obj_t* ren_btn = theme::make_button(right_acts, "Renommer", 110, 36, theme::col_btn(), &font_inter_18);
        auto* r_ctx = attach_ctx(ren_btn, RenameCtx{this, entity_id, name});
        lv_obj_add_event_cb(ren_btn, [](lv_event_t* e) {
            auto* c = static_cast<RenameCtx*>(lv_event_get_user_data(e));
            c->view->open_rename_modal(c->entity_id, c->name);
        }, LV_EVENT_CLICKED, r_ctx);

        lv_obj_t* sw = lv_switch_create(right_acts);
        if (!state_.is_entity_hidden(entity_id)) {
            lv_obj_add_state(sw, LV_STATE_CHECKED);
        }
        auto* ctx = attach_ctx(sw, HideCtx{&state_, entity_id});
        lv_obj_add_event_cb(sw, [](lv_event_t* e) {
            auto* c = static_cast<HideCtx*>(lv_event_get_user_data(e));
            auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
            const bool visible = lv_obj_has_state(s, LV_STATE_CHECKED);
            c->state->set_entity_hidden(c->entity_id, !visible);
        }, LV_EVENT_VALUE_CHANGED, ctx);
    };

    for (const auto& l : state_.lights())       add_item(l.entity_id, l.name, "Lumière / Prise");
    for (const auto& c : state_.covers())       add_item(c.entity_id, c.name, "Volet");
    for (const auto& c : state_.climates())     add_item(c.entity_id, c.name, "Thermostat");
    for (const auto& a : state_.alarms())       add_item(a.entity_id, a.name, "Alarme");
    for (const auto& v : state_.vacuums())          add_item(v.entity_id, v.name, "Aspirateur");
    for (const auto& s : state_.temp_sensors())     add_item(s.entity_id, s.name, "Température");
    for (const auto& h : state_.humidity_sensors()) add_item(h.entity_id, h.name, "Humidité");

    if (lv_obj_get_child_count(devices_list_) == 0) {
        lv_obj_t* empty = lv_label_create(devices_list_);
        lv_label_set_text(empty,
            state_.is_loading_devices()
                ? "Chargement des appareils depuis Home Assistant..."
                : "Aucun appareil détecté pour le moment.");
        lv_obj_set_style_text_font(empty, &font_inter_18, 0);
        lv_obj_set_style_text_color(empty,
            state_.is_loading_devices() ? theme::col_amber() : theme::col_text_muted(), 0);
    }

    if (indoor_temp_wrap_) {
        lv_obj_clean(indoor_temp_wrap_);
        struct IndoorCtx { SettingsView* view; std::string entity_id; };
        auto add_choice = [&](const std::string& eid, const std::string& label) {
            const bool active = (state_.indoor_temp_entity() == eid);
            lv_obj_t* btn = theme::make_button(
                indoor_temp_wrap_,
                label.c_str(),
                LV_SIZE_CONTENT,
                40,
                active ? theme::col_btn_active() : theme::col_btn(),
                &font_inter_18
            );
            lv_obj_set_style_pad_hor(btn, 14, 0);
            lv_obj_set_style_border_color(btn, active ? theme::col_primary() : theme::col_border(), 0);
            if (auto* l = lv_obj_get_child(btn, 0)) {
                lv_obj_set_style_text_color(l, active ? theme::col_primary() : theme::col_text(), 0);
            }
            auto* ctx = attach_ctx(btn, IndoorCtx{this, eid});
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* c = static_cast<IndoorCtx*>(lv_event_get_user_data(e));
                c->view->state_.set_indoor_temp_entity(c->entity_id);
                if (c->view->on_sync_ui_) c->view->on_sync_ui_();
            }, LV_EVENT_CLICKED, ctx);
        };

        add_choice("", "Automatique (moyenne)");
        for (const auto& c : state_.climates()) {
            add_choice(c.entity_id, c.name);
        }
        for (const auto& s : state_.temp_sensors()) {
            add_choice(s.entity_id, s.name);
        }
    }
}

void SettingsView::open_rename_modal(const std::string& entity_id, const std::string& current_name) {
    rename_entity_id_ = entity_id;
    if (!rename_overlay_) {
        rename_overlay_ = lv_obj_create(lv_screen_active());
        lv_obj_set_size(rename_overlay_, theme::kScreenWidth, theme::kScreenHeight);
        lv_obj_set_pos(rename_overlay_, 0, 0);
        lv_obj_set_style_bg_color(rename_overlay_, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(rename_overlay_, LV_OPA_70, 0);
        lv_obj_set_style_border_width(rename_overlay_, 0, 0);
        lv_obj_set_style_radius(rename_overlay_, 0, 0);
        lv_obj_set_style_pad_all(rename_overlay_, 0, 0);
        lv_obj_add_flag(rename_overlay_, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(rename_overlay_, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* dlg = lv_obj_create(rename_overlay_);
        theme::style_card(dlg);
        lv_obj_set_width(dlg, 580);
        lv_obj_set_height(dlg, LV_SIZE_CONTENT);
        lv_obj_align(dlg, LV_ALIGN_TOP_MID, 0, 80);
        lv_obj_set_style_pad_all(dlg, 24, 0);
        lv_obj_set_flex_flow(dlg, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(dlg, 14, 0);

        lv_obj_t* title = lv_label_create(dlg);
        lv_label_set_text(title, "Renommer l'appareil");
        lv_obj_set_style_text_font(title, &font_inter_24, 0);
        lv_obj_set_style_text_color(title, theme::col_text(), 0);

        rename_ta_ = lv_textarea_create(dlg);
        lv_obj_set_width(rename_ta_, LV_PCT(100));
        lv_textarea_set_one_line(rename_ta_, true);
        lv_textarea_set_max_length(rename_ta_, 48);
        lv_obj_set_style_bg_color(rename_ta_, theme::col_surface_alt(), 0);
        lv_obj_set_style_text_color(rename_ta_, theme::col_text(), 0);
        lv_obj_set_style_text_font(rename_ta_, &font_inter_24, 0);
        lv_obj_set_style_border_color(rename_ta_, theme::col_border(), 0);

        lv_obj_t* row = theme::make_row(dlg, 48, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(row, 10, 0);

        lv_obj_t* btn_rst = theme::make_button(row, "Par défaut", 0, 46, theme::col_surface_alt(), &font_inter_18);
        lv_obj_set_flex_grow(btn_rst, 1);
        lv_obj_add_event_cb(btn_rst, [](lv_event_t* e) {
            auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
            self->state_.set_custom_name(self->rename_entity_id_, "");
            lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* btn_cancel = theme::make_button(row, "Annuler", 0, 46, theme::col_btn(), &font_inter_18);
        lv_obj_set_flex_grow(btn_cancel, 1);
        lv_obj_add_event_cb(btn_cancel, [](lv_event_t* e) {
            auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
            lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* btn_ok = theme::make_icon_button(row, icons::kCheck, "Enregistrer", 0, 46, theme::col_green_dark());
        lv_obj_set_flex_grow(btn_ok, 1);
        lv_obj_add_event_cb(btn_ok, [](lv_event_t* e) {
            auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
            self->state_.set_custom_name(self->rename_entity_id_, lv_textarea_get_text(self->rename_ta_));
            lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* kb = lv_keyboard_create(rename_overlay_);
        lv_obj_set_size(kb, theme::kScreenWidth, 290);
        lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_style_bg_color(kb, theme::col_bar(), 0);
        lv_obj_set_style_bg_color(kb, theme::col_btn(), LV_PART_ITEMS);
        lv_obj_set_style_text_color(kb, theme::col_text(), LV_PART_ITEMS);
        lv_keyboard_set_textarea(kb, rename_ta_);
        lv_obj_add_event_cb(kb, [](lv_event_t* e) {
            auto* self = static_cast<SettingsView*>(lv_event_get_user_data(e));
            lv_event_code_t code = lv_event_get_code(e);
            if (code == LV_EVENT_READY) {
                self->state_.set_custom_name(self->rename_entity_id_, lv_textarea_get_text(self->rename_ta_));
                lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
            } else if (code == LV_EVENT_CANCEL) {
                lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
            }
        }, LV_EVENT_ALL, this);
    }

    lv_textarea_set_text(rename_ta_, current_name.c_str());
    lv_obj_add_state(rename_ta_, LV_STATE_FOCUSED);
    lv_obj_remove_flag(rename_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(rename_overlay_);
}

void SettingsView::select_tab(SettingsTab tab) {
    active_tab_ = tab;
    if (keyboard_ && tab != SettingsTab::Wifi) lv_obj_add_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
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
}

void SettingsView::sync(const app::AppState& state) {
    const char* st = "Non connecté à votre maison";
    lv_color_t col = theme::col_amber();
    if (state.is_loading_devices()) {
        st = "Chargement des appareils en cours...";
        col = theme::col_amber();
    } else if (state.conn_state() == ha::HaConnState::Connected) {
        st = "Connecté à votre maison";
        col = theme::col_green();
    } else if (state.conn_state() == ha::HaConnState::Error) {
        st = "Impossible de joindre votre maison";
        col = theme::col_red();
    }

    lv_label_set_text(lbl_ha_status_, st);
    lv_obj_set_style_text_color(lbl_ha_status_, col, 0);

    char buf[192];
    std::snprintf(
        buf,
        sizeof(buf),
        "%zu lumières • %zu volets • %zu thermostats • %zu alarmes • %zu aspirateurs • %zu capteurs",
        state.lights().size(),
        state.covers().size(),
        state.climates().size(),
        state.alarms().size(),
        state.vacuums().size(),
        state.temp_sensors().size()
    );
    lv_label_set_text(lbl_devices_summary_, buf);
}

} // namespace ui
