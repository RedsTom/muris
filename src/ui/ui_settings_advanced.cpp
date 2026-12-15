#include "ui_settings_advanced.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <cstdio>

namespace ui {

SettingsAdvancedTab::SettingsAdvancedTab(lv_obj_t* parent, app::AppState& state)
    : state_(state) {
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 28, 0);
    lv_obj_set_style_pad_row(root_, 20, 0);
    lv_obj_set_flex_flow(root_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(root_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scrollbar_mode(root_, LV_SCROLLBAR_MODE_AUTO);

    build_backup_card();
}

SettingsAdvancedTab::~SettingsAdvancedTab() {
    if (backup_overlay_) {
        lv_obj_delete(backup_overlay_);
        backup_overlay_ = nullptr;
    }
}

void SettingsAdvancedTab::build_backup_card() {
    lv_obj_t* card = lv_obj_create(root_);
    lv_obj_set_width(card, 980);
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    theme::style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 12, 0);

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

        lv_obj_t* dlg = lv_obj_create(backup_overlay_);
        theme::style_card(dlg);
        lv_obj_set_width(dlg, 560);
        lv_obj_set_height(dlg, LV_SIZE_CONTENT);
        lv_obj_center(dlg);
        lv_obj_set_style_pad_all(dlg, 24, 0);
        lv_obj_set_flex_flow(dlg, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(dlg, 16, 0);
        lv_obj_remove_flag(dlg, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* title = theme::make_card_header(dlg, icons::kCheck, i18n::kBackupCard, theme::col_primary());
        lv_obj_set_width(title, LV_SIZE_CONTENT);

        backup_msg_ = lv_label_create(dlg);
        lv_obj_set_width(backup_msg_, LV_PCT(100));
        lv_obj_set_style_text_font(backup_msg_, &font_inter_18, 0);
        lv_obj_set_style_text_color(backup_msg_, theme::col_text_muted(), 0);

        lv_obj_t* row = theme::make_row(dlg, 46, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(row, 10, 0);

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
