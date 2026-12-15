#include "ui_settings_wifi.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_keyboard.hpp"
#include "ui_theme.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace ui {
namespace {

struct NetCtx {
    SettingsWifiTab* tab;
    std::string ssid;
    std::string preset_password;
};

struct SavedCtx {
    SettingsWifiTab* tab;
    std::string ssid;
    std::string password;
};

struct ModalCtx {
    SettingsWifiTab* tab;
    lv_obj_t* overlay;
    lv_obj_t* ta_ssid;
    lv_obj_t* ta_pass;
    lv_obj_t* lbl_error;
};

lv_obj_t* make_section_card(lv_obj_t* parent, lv_coord_t pad_row) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
    theme::style_card(card);
    lv_obj_set_style_pad_row(card, pad_row, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    return card;
}

lv_obj_t* make_column(lv_obj_t* parent, lv_coord_t width, lv_coord_t pad_row) {
    lv_obj_t* col = lv_obj_create(parent);
    if (width > 0) lv_obj_set_width(col, width);
    else lv_obj_set_flex_grow(col, 1);
    lv_obj_set_height(col, LV_PCT(100));
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, pad_row, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(col, LV_SCROLLBAR_MODE_AUTO);
    return col;
}

lv_obj_t* make_stack(lv_obj_t* parent, lv_coord_t pad_row) {
    lv_obj_t* col = lv_obj_create(parent);
    lv_obj_set_width(col, LV_PCT(100));
    lv_obj_set_height(col, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, pad_row, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(col, LV_OBJ_FLAG_SCROLLABLE);
    return col;
}

lv_obj_t* make_cluster(lv_obj_t* parent, lv_coord_t pad_col) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_column(row, pad_col, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    return row;
}

lv_obj_t* make_info_line(lv_obj_t* parent, const char* icon) {
    lv_obj_t* row = theme::make_row(parent, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_t* ico = lv_label_create(row);
    lv_label_set_text(ico, icon);
    lv_obj_set_style_text_font(ico, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico, theme::col_text_muted(), 0);
    lv_obj_t* lbl = lv_label_create(row);
    lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);
    return lbl;
}

lv_obj_t* make_net_button(lv_obj_t* parent, lv_flex_align_t main_align) {
    lv_obj_t* btn = lv_button_create(parent);
    theme::style_button_no_press_morph(btn);
    lv_obj_set_size(btn, LV_PCT(100), 52);
    theme::style_card(btn);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, theme::col_surface_alt(), 0);
    lv_obj_set_style_pad_hor(btn, 16, 0);
    lv_obj_set_style_pad_ver(btn, 8, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, main_align, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return btn;
}

lv_obj_t* make_modal_ta(lv_obj_t* parent, const char* placeholder) {
    lv_obj_t* ta = lv_textarea_create(parent);
    lv_obj_set_width(ta, LV_PCT(100));
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_placeholder_text(ta, placeholder);
    lv_obj_set_style_bg_color(ta, theme::col_surface_alt(), 0);
    lv_obj_set_style_text_color(ta, theme::col_text(), 0);
    lv_obj_set_style_text_font(ta, &font_inter_18, 0);
    lv_obj_set_style_border_color(ta, theme::col_border(), 0);
    return ta;
}

std::string textarea_text(lv_obj_t* ta) {
    const char* text = lv_textarea_get_text(ta);
    return text ? text : "";
}

std::string saved_password_for(app::AppState& state, const std::string& ssid) {
    for (const auto& profile : state.wifi_profiles()) {
        if (profile.ssid == ssid) return profile.password;
    }
    return {};
}

bool contains_ci(const std::string& text, const char* needle) {
    std::string low = text;
    for (char& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return low.find(needle) != std::string::npos;
}

} // namespace

SettingsWifiTab::SettingsWifiTab(lv_obj_t* parent, app::AppState& state, platform::IWifiManager& wifi_mgr)
    : state_(state), wifi_mgr_(wifi_mgr) {
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 24, 0);

    lv_obj_set_style_pad_row(root_, 16, 0);
    lv_obj_set_flex_flow(root_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(root_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    // Full-width connection status card at the top.
    connected_card_ = make_section_card(root_, 8);
    lv_obj_set_height(connected_card_, LV_SIZE_CONTENT);
    lv_obj_t* conn_hdr = theme::make_card_header(
        connected_card_, icons::kWifi, i18n::kWifiNotConnected, theme::col_text_muted());
    if (lv_obj_t* ico = lv_obj_get_child(conn_hdr, 0)) lbl_conn_icon_ = ico;
    if (lv_obj_t* title = lv_obj_get_child(conn_hdr, 1)) lbl_conn_title_ = title;
    lbl_conn_ssid_ = lv_label_create(connected_card_);
    lv_obj_set_width(lbl_conn_ssid_, LV_PCT(100));
    lv_label_set_long_mode(lbl_conn_ssid_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(lbl_conn_ssid_, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl_conn_ssid_, theme::col_text(), 0);
    lbl_conn_sig_ = make_info_line(connected_card_, icons::kWifi);
    lbl_conn_ip_ = make_info_line(connected_card_, icons::kGlobe);
    rebuild_connected_card();

    // Two columns below: saved networks (left) and available networks (right).
    lv_obj_t* cols = lv_obj_create(root_);
    lv_obj_set_width(cols, LV_PCT(100));
    lv_obj_set_height(cols, 0);
    lv_obj_set_flex_grow(cols, 1);
    lv_obj_set_style_bg_opa(cols, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cols, 0, 0);
    lv_obj_set_style_pad_all(cols, 0, 0);
    lv_obj_set_style_pad_column(cols, 20, 0);
    lv_obj_set_flex_flow(cols, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(cols, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(cols, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* left_col = make_column(cols, 400, 16);
    build_saved_section(left_col);

    lv_obj_t* right_col = make_column(cols, 0, 0);
    build_available_section(right_col);

    wifi_mgr_.set_callbacks(
        [this](const std::vector<platform::WifiNetwork>& nets, const std::string& status) {
            note_scan_signal(nets);
            on_scan_result(nets, status);
            rebuild_connected_card();
        },
        [this](bool ok, const std::string&) {
            set_conn_status(ok ? ConnConnected : ConnFailed);
            defer_saved_rebuild();
        }
    );
    wifi_mgr_.set_ip_callback([this](const std::string& ip) {
        last_ip_ = ip;
        rebuild_connected_card();
    });
    wifi_mgr_.set_link_callback([this](int signal_percent) {
        apply_link_signal(signal_percent);
    });

    keyboard_ = create_styled_keyboard(lv_screen_active(), 310, true);
    lv_obj_add_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
    auto hide_cb = [](lv_event_t* e) {
        static_cast<SettingsWifiTab*>(lv_event_get_user_data(e))->hide_keyboard();
    };
    lv_obj_add_event_cb(keyboard_, hide_cb, LV_EVENT_READY, this);
    lv_obj_add_event_cb(keyboard_, hide_cb, LV_EVENT_CANCEL, this);

    rebuild_saved_rows();
}

SettingsWifiTab::~SettingsWifiTab() {
    wifi_mgr_.set_callbacks(nullptr, nullptr);
    wifi_mgr_.set_ip_callback(nullptr);
    wifi_mgr_.set_link_callback(nullptr);
    saved_rebuild_.cancel();
    if (keyboard_) {
        lv_keyboard_set_textarea(keyboard_, nullptr);
        lv_obj_delete(keyboard_);
        keyboard_ = nullptr;
    }
}

void SettingsWifiTab::hide_keyboard() {
    if (!keyboard_) return;
    lv_keyboard_set_textarea(keyboard_, nullptr);
    lv_obj_add_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
}

void SettingsWifiTab::show_keyboard_for(lv_obj_t* ta) {
    if (!keyboard_ || !ta) return;
    lv_keyboard_set_textarea(keyboard_, ta);
    lv_obj_remove_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(keyboard_);
}

void SettingsWifiTab::set_status(const char* text, lv_color_t color) {
    if (!lbl_status_) return;
    lv_label_set_text(lbl_status_, text ? text : "");
    lv_obj_set_style_text_color(lbl_status_, color, 0);
}

void SettingsWifiTab::request_auto_scan() {
    if (!lbl_status_ || !wifi_list_) return;
    set_status(i18n::kWifiScanning, theme::col_amber());
    lv_obj_clean(wifi_list_);
    wifi_mgr_.start_scan();
}

void SettingsWifiTab::apply_link_signal(int signal_percent) {
    link_known_ = signal_percent >= 0;
    last_signal_ = signal_percent;
    rebuild_connected_card();
}

void SettingsWifiTab::note_scan_signal(const std::vector<platform::WifiNetwork>& networks) {
    if (link_known_ || state_.wifi_ssid().empty()) return;
    for (const auto& net : networks) {
        if (net.ssid == state_.wifi_ssid()) {
            last_signal_ = net.signal_percent;
            return;
        }
    }
}

void SettingsWifiTab::set_conn_status(int status) {
    conn_status_ = status;
    rebuild_connected_card();
}

void SettingsWifiTab::rebuild_connected_card() {
    if (!connected_card_) return;
    lv_obj_remove_flag(connected_card_, LV_OBJ_FLAG_HIDDEN);

    const bool has_ssid = !state_.wifi_ssid().empty();
    const char* title = i18n::kWifiNotConnected;
    lv_color_t color = theme::col_text_muted();
    if (conn_status_ == ConnConnecting) {
        title = i18n::kConnConnecting;
        color = theme::col_amber();
    } else if (conn_status_ == ConnFailed) {
        title = i18n::kWifiConnectFailed;
        color = theme::col_amber();
    } else if (has_ssid) {
        title = i18n::kWifiConnectedTitle;
        color = theme::col_green();
    }
    if (lbl_conn_title_) lv_label_set_text(lbl_conn_title_, title);
    if (lbl_conn_icon_) lv_obj_set_style_text_color(lbl_conn_icon_, color, 0);

    if (lbl_conn_ssid_) {
        lv_label_set_text(lbl_conn_ssid_, has_ssid ? state_.wifi_ssid().c_str() : "-");
    }
    if (lbl_conn_sig_) {
        if (last_signal_ >= 0) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), i18n::kWifiSignalFmt, last_signal_);
            lv_label_set_text(lbl_conn_sig_, buf);
        } else {
            lv_label_set_text(lbl_conn_sig_, i18n::kWifiSignalUnknown);
        }
    }
    if (lbl_conn_ip_) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), i18n::kWifiIpFmt, last_ip_.empty() ? "-" : last_ip_.c_str());
        lv_label_set_text(lbl_conn_ip_, buf);
    }
}

void SettingsWifiTab::build_saved_section(lv_obj_t* parent) {
    lv_obj_t* card = make_section_card(parent, 10);
    theme::make_card_header(card, icons::kCheck, i18n::kWifiSavedTitle);
    saved_wrap_ = make_stack(card, 8);
}

void SettingsWifiTab::build_available_section(lv_obj_t* parent) {
    lv_obj_t* avail_card = make_section_card(parent, 12);
    lv_obj_t* hdr = theme::make_row(avail_card, 42, LV_FLEX_ALIGN_SPACE_BETWEEN);
    theme::make_card_header(hdr, icons::kWifi, i18n::kWifiAvailable);
    lv_obj_t* btn_scan = theme::make_icon_button(hdr, icons::kRefresh, i18n::kScan, 140, 38, theme::col_surface_alt());
    lv_obj_add_event_cb(btn_scan, [](lv_event_t* e) {
        static_cast<SettingsWifiTab*>(lv_event_get_user_data(e))->request_auto_scan();
    }, LV_EVENT_CLICKED, this);

    lbl_status_ = lv_label_create(avail_card);
    lv_obj_set_width(lbl_status_, LV_PCT(100));
    lv_obj_set_style_text_font(lbl_status_, &font_inter_18, 0);
    lv_label_set_text(lbl_status_, "");
    lv_obj_set_style_text_color(lbl_status_, theme::col_text_muted(), 0);

    wifi_list_ = make_stack(avail_card, 8);

    lv_obj_t* btn_other = make_net_button(avail_card, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(btn_other, 10, 0);
    lv_obj_t* ico_other = lv_label_create(btn_other);
    lv_label_set_text(ico_other, icons::kPlus);
    lv_obj_set_style_text_font(ico_other, &font_feather_22, 0);
    lv_obj_set_style_text_color(ico_other, theme::col_primary(), 0);
    lv_obj_t* lbl_other = lv_label_create(btn_other);
    lv_label_set_text(lbl_other, i18n::kWifiOther);
    lv_obj_set_style_text_font(lbl_other, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_other, theme::col_text(), 0);
    lv_obj_add_event_cb(btn_other, [](lv_event_t* e) {
        static_cast<SettingsWifiTab*>(lv_event_get_user_data(e))->open_wifi_connect_modal("", false, "");
    }, LV_EVENT_CLICKED, this);
}

void SettingsWifiTab::defer_saved_rebuild() {
    saved_rebuild_.schedule([this] { rebuild_saved_rows(); });
}

void SettingsWifiTab::rebuild_saved_rows() {
    if (!saved_wrap_) return;
    lv_obj_clean(saved_wrap_);
    const auto& profiles = state_.wifi_profiles();
    if (profiles.empty()) {
        lv_obj_t* empty = lv_label_create(saved_wrap_);
        lv_label_set_text(empty, i18n::kWifiNoNet);
        lv_obj_set_style_text_font(empty, &font_inter_18, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
        return;
    }

    for (const auto& profile : profiles) {
        const bool active = (profile.ssid == state_.wifi_ssid());
        lv_obj_t* row = lv_obj_create(saved_wrap_);
        theme::style_card(row);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, 56);
        lv_obj_set_style_bg_color(row, theme::col_surface_alt(), 0);
        lv_obj_set_style_border_width(row, active ? 1 : 0, 0);
        lv_obj_set_style_border_color(row, theme::col_primary(), 0);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_pad_hor(row, 12, 0);
        lv_obj_set_style_pad_ver(row, 6, 0);
        lv_obj_set_style_pad_column(row, 8, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* name = lv_label_create(row);
        lv_label_set_text(name, profile.ssid.c_str());
        lv_obj_set_style_text_font(name, &font_inter_18, 0);
        lv_obj_set_style_text_color(name, theme::col_text(), 0);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_flex_grow(name, 1);

        lv_obj_t* actions = make_cluster(row, 8);
        lv_obj_t* btn_conn = theme::make_button(actions, i18n::kWifiConnect, 104, 36, theme::col_primary());
        auto* ctx_conn = theme::attach_ctx(btn_conn, SavedCtx{this, profile.ssid, profile.password});
        lv_obj_add_event_cb(btn_conn, [](lv_event_t* e) {
            auto* ctx = static_cast<SavedCtx*>(lv_event_get_user_data(e));
            ctx->tab->open_wifi_connect_modal(ctx->ssid, true, ctx->password);
        }, LV_EVENT_CLICKED, ctx_conn);

        lv_obj_t* btn_forget = theme::make_button(actions, i18n::kWifiForget, 96, 36, theme::col_red_dark());
        auto* ctx_forget = theme::attach_ctx(btn_forget, SavedCtx{this, profile.ssid, profile.password});
        lv_obj_add_event_cb(btn_forget, [](lv_event_t* e) {
            auto* ctx = static_cast<SavedCtx*>(lv_event_get_user_data(e));
            SettingsWifiTab* tab = ctx->tab;
            const std::string ssid = ctx->ssid;
            tab->state_.remove_wifi_profile(ssid);
            if (tab->state_.wifi_ssid().empty()) {
                tab->last_signal_ = -1;
                tab->link_known_ = false;
                tab->last_ip_.clear();
            }
            // Never delete the clicked row synchronously from its own event callback.
            tab->defer_saved_rebuild();
            tab->rebuild_connected_card();
        }, LV_EVENT_CLICKED, ctx_forget);
    }
}

bool SettingsWifiTab::connect_to(const std::string& ssid, const std::string& password) {
    if (ssid.empty()) {
        set_status(i18n::kWifiEnterSsid, theme::col_amber());
        return false;
    }
    hide_keyboard();
    last_ip_.clear();
    last_signal_ = -1;
    link_known_ = false;
    state_.set_wifi_credentials(ssid, password);
    wifi_mgr_.connect(ssid, password);
    defer_saved_rebuild();
    set_conn_status(ConnConnecting);
    return true;
}

void SettingsWifiTab::open_wifi_connect_modal(const std::string& ssid, bool ssid_locked, const std::string& preset_password) {
    hide_keyboard();

    lv_obj_t* overlay = theme::make_backdrop(lv_screen_active());
    lv_obj_t* dialog = lv_obj_create(overlay);
    theme::style_card(dialog);
    lv_obj_set_style_radius(dialog, 20, 0);
    lv_obj_set_width(dialog, 560);
    lv_obj_set_height(dialog, LV_SIZE_CONTENT);
    // Keep the dialog above the on-screen keyboard area.
    lv_obj_align(dialog, LV_ALIGN_TOP_MID, 0, 60);
    lv_obj_set_style_pad_all(dialog, 24, 0);
    lv_obj_set_flex_flow(dialog, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(dialog, 14, 0);
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(dialog, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* hdr = theme::make_row(dialog, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(hdr, 10, 0);
    // Top-align the header so the close button's top matches the title's top.
    lv_obj_set_flex_align(hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_t* title_wrap = theme::make_row(hdr, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(title_wrap, 10, 0);
    lv_obj_set_flex_grow(title_wrap, 1);
    lv_obj_t* title_ico = lv_label_create(title_wrap);
    lv_label_set_text(title_ico, icons::kWifi);
    lv_obj_set_style_text_font(title_ico, &font_feather_22, 0);
    lv_obj_set_style_text_color(title_ico, theme::col_primary(), 0);
    lv_obj_t* title = lv_label_create(title_wrap);
    lv_label_set_text(title, ssid_locked ? ssid.c_str() : i18n::kWifiNewNetwork);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);
    lv_obj_set_flex_grow(title, 1);

    auto* ctx = theme::attach_ctx(overlay, ModalCtx{this, overlay, nullptr, nullptr, nullptr});

    lv_obj_t* btn_close = theme::make_close_button(hdr);
    lv_obj_add_event_cb(btn_close, [](lv_event_t* e) {
        auto* modal = static_cast<ModalCtx*>(lv_event_get_user_data(e));
        modal->tab->hide_keyboard();
        lv_obj_delete_async(modal->overlay);
    }, LV_EVENT_CLICKED, ctx);

    lv_obj_t* ta_ssid = make_modal_ta(dialog, i18n::kWifiSsidHint);
    lv_textarea_set_text(ta_ssid, ssid.c_str());
    if (ssid_locked) lv_obj_add_state(ta_ssid, LV_STATE_DISABLED);

    lv_obj_t* pass_row = theme::make_row(dialog, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(pass_row, 10, 0);
    lv_obj_t* ta_pass = make_modal_ta(pass_row, i18n::kWifiPassHint);
    lv_obj_set_width(ta_pass, 0);
    lv_obj_set_flex_grow(ta_pass, 1);
    lv_textarea_set_password_mode(ta_pass, true);
    lv_textarea_set_text(ta_pass, preset_password.c_str());

    lv_obj_t* btn_eye = theme::make_button(pass_row, icons::kEye, 48, 44, theme::col_surface_alt(), &font_feather_22);
    lv_obj_add_event_cb(btn_eye, [](lv_event_t* e) {
        auto* ta = static_cast<lv_obj_t*>(lv_event_get_user_data(e));
        auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
        const bool hidden = !lv_textarea_get_password_mode(ta);
        lv_textarea_set_password_mode(ta, hidden);
        if (auto* ico = lv_obj_get_child(btn, 0)) lv_label_set_text(ico, hidden ? icons::kEye : icons::kEyeOff);
    }, LV_EVENT_CLICKED, ta_pass);

    lv_obj_t* lbl_error = lv_label_create(dialog);
    lv_obj_set_style_text_font(lbl_error, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_error, theme::col_amber(), 0);
    lv_label_set_text(lbl_error, "");
    lv_obj_add_flag(lbl_error, LV_OBJ_FLAG_HIDDEN);

    ctx->ta_ssid = ta_ssid;
    ctx->ta_pass = ta_pass;
    ctx->lbl_error = lbl_error;

    lv_obj_t* btn_save = theme::make_icon_button(dialog, icons::kCheck, i18n::kSave, LV_PCT(100), 46, theme::col_green_dark());
    lv_obj_add_event_cb(btn_save, [](lv_event_t* e) {
        auto* modal = static_cast<ModalCtx*>(lv_event_get_user_data(e));
        const std::string network = textarea_text(modal->ta_ssid);
        const std::string password = textarea_text(modal->ta_pass);
        if (network.empty()) {
            lv_label_set_text(modal->lbl_error, i18n::kWifiEnterSsid);
            lv_obj_remove_flag(modal->lbl_error, LV_OBJ_FLAG_HIDDEN);
            return;
        }
        lv_obj_add_flag(modal->lbl_error, LV_OBJ_FLAG_HIDDEN);
        SettingsWifiTab* tab = modal->tab;
        lv_obj_t* overlay = modal->overlay;
        if (tab->connect_to(network, password)) lv_obj_delete_async(overlay);
    }, LV_EVENT_CLICKED, ctx);

    auto bind_kb = [this](lv_obj_t* ta) {
        lv_obj_add_event_cb(ta, [](lv_event_t* e) {
            auto* self = static_cast<SettingsWifiTab*>(lv_event_get_user_data(e));
            self->show_keyboard_for(static_cast<lv_obj_t*>(lv_event_get_target(e)));
        }, LV_EVENT_FOCUSED, this);
    };
    bind_kb(ta_ssid);
    bind_kb(ta_pass);

    if (!ssid_locked) {
        lv_obj_add_state(ta_ssid, LV_STATE_FOCUSED);
        show_keyboard_for(ta_ssid);
    } else if (preset_password.empty()) {
        lv_obj_add_state(ta_pass, LV_STATE_FOCUSED);
        show_keyboard_for(ta_pass);
    }
}

void SettingsWifiTab::on_scan_result(
    const std::vector<platform::WifiNetwork>& networks,
    const std::string& status
) {
    if (networks.empty()) {
        const bool error = contains_ci(status, "fail") || contains_ci(status, "error");
        set_status(error ? i18n::kWifiScanError : i18n::kWifiScanEmpty, theme::col_amber());
    } else {
        char buf[64];
        std::snprintf(buf, sizeof(buf),
                      networks.size() > 1 ? i18n::kWifiScanManyFmt : i18n::kWifiScanOneFmt,
                      networks.size());
        set_status(buf, theme::col_text_muted());
    }
    if (!wifi_list_) return;
    lv_obj_clean(wifi_list_);

    for (const auto& net : networks) {
        lv_obj_t* btn = make_net_button(wifi_list_, LV_FLEX_ALIGN_SPACE_BETWEEN);

        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, net.ssid.c_str());
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);
        lv_obj_set_flex_grow(lbl, 1);

        lv_obj_t* right = make_cluster(btn, 8);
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

        auto* ctx = theme::attach_ctx(btn, NetCtx{
            this, net.ssid, saved_password_for(state_, net.ssid)
        });
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* row = static_cast<NetCtx*>(lv_event_get_user_data(e));
            row->tab->open_wifi_connect_modal(row->ssid, true, row->preset_password);
        }, LV_EVENT_CLICKED, ctx);
    }
}

} // namespace ui
