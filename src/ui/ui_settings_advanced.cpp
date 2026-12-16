#include "ui_settings_advanced.hpp"

#include "ui_settings_helpers.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cstdio>

namespace ui {

SettingsAdvancedTab::SettingsAdvancedTab(
    lv_obj_t* parent,
    app::AppState& state,
    std::function<void()> on_settings_imported
) : state_(state), on_settings_imported_(std::move(on_settings_imported)) {
    root_ = settings::make_page_root(parent, 28);

    build_backup_card();
    build_update_card();
    ota_timer_ = lv_timer_create([](lv_timer_t* t) {
        static_cast<SettingsAdvancedTab*>(lv_timer_get_user_data(t))->update_ota_ui();
    }, 300, this);
}

SettingsAdvancedTab::~SettingsAdvancedTab() {
    if (ota_timer_) {
        lv_timer_delete(ota_timer_);
        ota_timer_ = nullptr;
    }
    if (backup_overlay_) {
        lv_obj_delete(backup_overlay_);
        backup_overlay_ = nullptr;
    }
}

void SettingsAdvancedTab::refresh() {
    if (ota_url_) {
        const std::string& url = state_.ota_manifest_url();
        if (url != lv_textarea_get_text(ota_url_)) lv_textarea_set_text(ota_url_, url.c_str());
    }
    update_ota_ui();
}

void SettingsAdvancedTab::build_backup_card() {
    lv_obj_t* card = settings::make_card(root_, 12);

    lv_obj_t* row = theme::make_row(card, 40, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* hdr = theme::make_card_header(row, icons::kCheck, i18n::kBackupCard, theme::col_primary());
    lv_obj_set_width(hdr, LV_SIZE_CONTENT);

    lv_obj_t* actions = theme::make_row(row, 40, LV_FLEX_ALIGN_START);
    lv_obj_set_width(actions, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(actions, 10, 0);

    lv_obj_t* btn_export = theme::make_icon_button(
        actions, icons::kArrowUp, i18n::kBackupExport, 0, 38, theme::col_btn(), 14, 8);
    lv_obj_add_event_cb(btn_export, [](lv_event_t* e) {
        static_cast<SettingsAdvancedTab*>(lv_event_get_user_data(e))->open_backup_confirm(false);
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* btn_import = theme::make_icon_button(
        actions, icons::kArrowDown, i18n::kBackupImport, 0, 38, theme::col_btn(), 14, 8);
    lv_obj_add_event_cb(btn_import, [](lv_event_t* e) {
        static_cast<SettingsAdvancedTab*>(lv_event_get_user_data(e))->open_backup_confirm(true);
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* hint = lv_label_create(card);
    char buf[160];
    std::snprintf(buf, sizeof(buf), i18n::kBackupHintFmt, state_.settings_backup_path().c_str());
    lv_label_set_text(hint, buf);
    lv_obj_set_width(hint, LV_PCT(100));
    lv_label_set_long_mode(hint, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(hint, &font_inter_18, 0);
    lv_obj_set_style_text_color(hint, theme::col_text_muted(), 0);

    lbl_backup_result_ = lv_label_create(card);
    lv_obj_set_width(lbl_backup_result_, LV_PCT(100));
    lv_label_set_long_mode(lbl_backup_result_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(lbl_backup_result_, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_backup_result_, theme::col_green(), 0);
    lv_label_set_text(lbl_backup_result_, "");
    lv_obj_add_flag(lbl_backup_result_, LV_OBJ_FLAG_HIDDEN);
}

void SettingsAdvancedTab::build_update_card() {
    lv_obj_t* card = settings::make_card(root_, 12);
    theme::make_card_header(card, icons::kBolt, i18n::kUpdateCard, theme::col_primary());

    char ver_buf[96];
    std::snprintf(ver_buf, sizeof(ver_buf), i18n::kUpdateCurrentFmt, state_.firmware_version().c_str());
    lv_obj_t* ver = lv_label_create(card);
    lv_label_set_text(ver, ver_buf);
    lv_obj_set_style_text_font(ver, &font_inter_18, 0);
    lv_obj_set_style_text_color(ver, theme::col_text_muted(), 0);

    ota_url_ = settings::make_textfield(card, "https://.../manifest.json", false, &font_inter_18, 512);
    lv_textarea_set_text(ota_url_, state_.ota_manifest_url().c_str());

    lv_obj_t* row = theme::make_row(card, 44, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 10, 0);
    lv_obj_t* check = theme::make_icon_button(row, icons::kRefresh, i18n::kUpdateCheck, 0, 42, theme::col_btn());
    lv_obj_set_flex_grow(check, 1);
    lv_obj_add_event_cb(check, [](lv_event_t* e) {
        auto* self = static_cast<SettingsAdvancedTab*>(lv_event_get_user_data(e));
        if (self->ota_url_) self->state_.set_ota_manifest_url(lv_textarea_get_text(self->ota_url_));
        self->state_.ota_check();
        self->update_ota_ui();
    }, LV_EVENT_CLICKED, this);

    btn_ota_install_ = theme::make_icon_button(row, icons::kArrowDown, i18n::kUpdateInstall, 0, 42, theme::col_green_dark());
    lv_obj_set_flex_grow(btn_ota_install_, 1);
    lv_obj_add_event_cb(btn_ota_install_, [](lv_event_t* e) {
        auto* self = static_cast<SettingsAdvancedTab*>(lv_event_get_user_data(e));
        self->state_.ota_install();
        self->update_ota_ui();
    }, LV_EVENT_CLICKED, this);

    lbl_ota_status_ = lv_label_create(card);
    lv_obj_set_width(lbl_ota_status_, LV_PCT(100));
    lv_label_set_long_mode(lbl_ota_status_, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(lbl_ota_status_, &font_inter_18, 0);
    lv_label_set_text(lbl_ota_status_, "");
    update_ota_ui();
}

void SettingsAdvancedTab::update_ota_ui() {
    if (!lbl_ota_status_) return;
    const auto& ota = state_.ota();
    char buf[160];
    bool show_install = false;
    switch (ota.state()) {
        case app::OtaState::Idle:
            lv_label_set_text(lbl_ota_status_, "");
            break;
        case app::OtaState::Checking:
            lv_label_set_text(lbl_ota_status_, i18n::kUpdateChecking);
            lv_obj_set_style_text_color(lbl_ota_status_, theme::col_amber(), 0);
            break;
        case app::OtaState::UpToDate:
            lv_label_set_text(lbl_ota_status_, i18n::kUpdateUpToDate);
            lv_obj_set_style_text_color(lbl_ota_status_, theme::col_green(), 0);
            break;
        case app::OtaState::Available:
            std::snprintf(buf, sizeof(buf), i18n::kUpdateAvailableFmt, ota.manifest().version.c_str());
            lv_label_set_text(lbl_ota_status_, buf);
            lv_obj_set_style_text_color(lbl_ota_status_, theme::col_amber(), 0);
            show_install = true;
            break;
        case app::OtaState::Downloading:
            std::snprintf(buf, sizeof(buf), i18n::kUpdateDownloadingFmt, ota.progress());
            lv_label_set_text(lbl_ota_status_, buf);
            lv_obj_set_style_text_color(lbl_ota_status_, theme::col_primary(), 0);
            break;
        case app::OtaState::Installed:
            lv_label_set_text(lbl_ota_status_, i18n::kUpdateRestarting);
            lv_obj_set_style_text_color(lbl_ota_status_, theme::col_green(), 0);
            break;
        case app::OtaState::Failed: {
            const std::string msg = ota.message().empty() ? i18n::kUpdateFailed : (std::string(i18n::kUpdateFailed) + " (" + ota.message() + ")");
            lv_label_set_text(lbl_ota_status_, msg.c_str());
            lv_obj_set_style_text_color(lbl_ota_status_, theme::col_red(), 0);
            break;
        }
    }
    if (btn_ota_install_) {
        if (show_install) lv_obj_remove_flag(btn_ota_install_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(btn_ota_install_, LV_OBJ_FLAG_HIDDEN);
    }
}

void SettingsAdvancedTab::show_backup_result(const char* text, lv_color_t color) {
    if (!lbl_backup_result_) return;
    lv_label_set_text(lbl_backup_result_, text ? text : "");
    lv_obj_set_style_text_color(lbl_backup_result_, color, 0);
    if (text && text[0]) lv_obj_remove_flag(lbl_backup_result_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(lbl_backup_result_, LV_OBJ_FLAG_HIDDEN);
}

void SettingsAdvancedTab::open_backup_confirm(bool import) {
    backup_confirm_import_ = import;
    if (!backup_overlay_) {
        backup_overlay_ = theme::make_backdrop(lv_screen_active());
        lv_obj_t* dlg = settings::make_dialog(backup_overlay_, 560, 0, 24, 16);
        lv_obj_center(dlg);

        lv_obj_t* title = theme::make_card_header(dlg, icons::kCheck, i18n::kBackupCard, theme::col_primary());
        lv_obj_set_width(title, LV_SIZE_CONTENT);

        backup_msg_ = lv_label_create(dlg);
        lv_obj_set_width(backup_msg_, LV_PCT(100));
        lv_obj_set_style_text_font(backup_msg_, &font_inter_18, 0);
        lv_obj_set_style_text_color(backup_msg_, theme::col_text_muted(), 0);

        lv_obj_t* row = settings::make_dialog_actions(dlg, 46);

        lv_obj_t* btn_cancel = theme::make_button(row, i18n::kCancel, 0, 44, theme::col_btn(), &font_inter_18);
        lv_obj_set_flex_grow(btn_cancel, 1);
        lv_obj_add_event_cb(btn_cancel, [](lv_event_t* e) {
            auto* self = static_cast<SettingsAdvancedTab*>(lv_event_get_user_data(e));
            lv_obj_add_flag(self->backup_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* btn_ok = theme::make_icon_button(row, icons::kCheck, i18n::kBackupConfirm, 0, 44, theme::col_green_dark());
        lv_obj_set_flex_grow(btn_ok, 1);
        lv_obj_add_event_cb(btn_ok, [](lv_event_t* e) {
            auto* self = static_cast<SettingsAdvancedTab*>(lv_event_get_user_data(e));
            lv_obj_add_flag(self->backup_overlay_, LV_OBJ_FLAG_HIDDEN);
            const bool import = self->backup_confirm_import_;
            const auto res = import ? self->state_.import_settings_backup()
                                    : self->state_.export_settings_backup();
            if (res == app::AppState::BackupResult::Ok) {
                self->show_backup_result(import ? i18n::kBackupImportOk : i18n::kBackupExportOk,
                                         theme::col_green());
                if (import && self->on_settings_imported_) self->on_settings_imported_();
            } else if (res == app::AppState::BackupResult::InvalidFormat) {
                self->show_backup_result(i18n::kBackupImportInvalid, theme::col_amber());
            } else {
                self->show_backup_result(import ? i18n::kBackupImportFail : i18n::kBackupExportFail,
                                         theme::col_amber());
            }
        }, LV_EVENT_CLICKED, this);
    }

    lv_label_set_text(backup_msg_, backup_confirm_import_ ? i18n::kBackupImportConfirm : i18n::kBackupExportConfirm);
    lv_obj_remove_flag(backup_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(backup_overlay_);
}

} // namespace ui
