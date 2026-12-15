#include "ui_settings_devices.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_keyboard.hpp"
#include "ui_theme.hpp"

#include <cstdio>

namespace ui {
namespace {

constexpr lv_coord_t kHeaderH = 56;
constexpr lv_coord_t kFilterBarH = 62;

struct HideCtx {
    app::AppState* state;
    std::string entity_id;
};

struct RenameCtx {
    SettingsDevicesTab* tab;
    std::string entity_id;
    std::string name;
};

struct FilterCtx {
    SettingsDevicesTab* tab;
    SettingsDeviceFilter filter;
};

} // namespace

SettingsDevicesTab::SettingsDevicesTab(lv_obj_t* parent, app::AppState& state, std::function<void()> on_sync_ui)
    : state_(state), on_sync_ui_(std::move(on_sync_ui)) {
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_set_style_pad_row(root_, 0, 0);
    lv_obj_set_flex_flow(root_, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* hdr = lv_obj_create(root_);
    lv_obj_set_size(hdr, LV_PCT(100), kHeaderH);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_pad_hor(hdr, 28, 0);
    lv_obj_set_style_pad_top(hdr, 14, 0);
    lv_obj_set_style_pad_bottom(hdr, 4, 0);
    lv_obj_set_flex_flow(hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* title = lv_label_create(hdr);
    lv_label_set_text(title, i18n::kDevicesVisTitle);
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    lv_obj_t* btn_indoor = theme::make_icon_button(hdr, icons::kThermometer, "", 0, 38, theme::col_btn(), 14, 8);
    if (auto* ico = lv_obj_get_child(btn_indoor, 0)) {
        lv_obj_set_style_text_color(ico, theme::col_primary(), 0);
    }
    lbl_indoor_btn_ = lv_obj_get_child(btn_indoor, 1);
    lv_obj_add_event_cb(btn_indoor, [](lv_event_t* e) {
        static_cast<SettingsDevicesTab*>(lv_event_get_user_data(e))->open_indoor_sensor_modal();
    }, LV_EVENT_CLICKED, this);
    update_indoor_btn_label();

    filters_bar_ = lv_obj_create(root_);
    lv_obj_set_size(filters_bar_, LV_PCT(100), kFilterBarH);
    lv_obj_set_style_bg_opa(filters_bar_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(filters_bar_, 0, 0);
    lv_obj_set_style_pad_hor(filters_bar_, 28, 0);
    lv_obj_set_style_pad_top(filters_bar_, 10, 0);
    lv_obj_set_style_pad_bottom(filters_bar_, 10, 0);
    lv_obj_set_style_pad_column(filters_bar_, 12, 0);
    lv_obj_set_flex_flow(filters_bar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(filters_bar_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollbar_mode(filters_bar_, LV_SCROLLBAR_MODE_OFF);

    devices_list_ = lv_obj_create(root_);
    lv_obj_set_size(devices_list_, LV_PCT(100), theme::kPanelHeight - kHeaderH - kFilterBarH);
    lv_obj_set_style_bg_opa(devices_list_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(devices_list_, 0, 0);
    lv_obj_set_style_pad_hor(devices_list_, 28, 0);
    lv_obj_set_style_pad_top(devices_list_, 8, 0);
    lv_obj_set_style_pad_bottom(devices_list_, 24, 0);
    lv_obj_set_style_pad_row(devices_list_, 10, 0);
    lv_obj_set_flex_flow(devices_list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(devices_list_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(devices_list_, LV_SCROLLBAR_MODE_AUTO);
}

SettingsDevicesTab::~SettingsDevicesTab() {
    if (indoor_overlay_) {
        lv_obj_delete(indoor_overlay_);
        indoor_overlay_ = nullptr;
    }
    if (rename_overlay_) {
        lv_obj_delete(rename_overlay_);
        rename_overlay_ = nullptr;
    }
}

void SettingsDevicesTab::rebuild() {
    update_indoor_btn_label();
    if (indoor_overlay_ && !lv_obj_has_flag(indoor_overlay_, LV_OBJ_FLAG_HIDDEN)) {
        rebuild_indoor_choices();
    }
    rebuild_filters();
    rebuild_list();
}

void SettingsDevicesTab::update_indoor_btn_label() {
    if (!lbl_indoor_btn_) return;
    const std::string& eid = state_.indoor_temp_entity();
    std::string label = i18n::kAutoAverage;
    if (!eid.empty()) {
        if (const auto* c = state_.find_climate(eid)) {
            label = c->name;
        } else if (const auto* s = state_.find_temp_or_humidity_sensor(eid)) {
            label = s->name;
        } else {
            label = eid;
        }
    }
    if (label.size() > 26) {
        // UTF-8 safe truncation
        std::size_t cut = 24;
        while (cut > 0 && (static_cast<unsigned char>(label[cut]) & 0xC0) == 0x80) {
            --cut;
        }
        label.resize(cut);
        label += "...";
    }
    char buf[96];
    std::snprintf(buf, sizeof(buf), i18n::kIndoorSensorBtnFmt, label.c_str());
    lv_label_set_text(lbl_indoor_btn_, buf);
}

void SettingsDevicesTab::open_indoor_sensor_modal() {
    if (!indoor_overlay_) {
        indoor_overlay_ = theme::make_backdrop(lv_screen_active());

        lv_obj_t* dlg = lv_obj_create(indoor_overlay_);
        theme::style_card(dlg);
        lv_obj_set_size(dlg, 780, 520);
        lv_obj_center(dlg);
        lv_obj_set_style_pad_all(dlg, 24, 0);
        lv_obj_set_flex_flow(dlg, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(dlg, 14, 0);

        lv_obj_t* top = theme::make_row(dlg, 40, LV_FLEX_ALIGN_SPACE_BETWEEN);
        // Top-align the header so the close button's top matches the title's top.
        lv_obj_set_flex_align(top, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_t* hdr = theme::make_card_header(top, icons::kThermometer, i18n::kIndoorSensorCard, theme::col_primary());
        lv_obj_set_width(hdr, LV_SIZE_CONTENT);

        lv_obj_t* btn_close = theme::make_close_button(top, 38);
        lv_obj_add_event_cb(btn_close, [](lv_event_t* e) {
            auto* self = static_cast<SettingsDevicesTab*>(lv_event_get_user_data(e));
            lv_obj_add_flag(self->indoor_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CLICKED, this);

        indoor_wrap_ = lv_obj_create(dlg);
        lv_obj_set_width(indoor_wrap_, LV_PCT(100));
        lv_obj_set_flex_grow(indoor_wrap_, 1);
        lv_obj_set_style_bg_opa(indoor_wrap_, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(indoor_wrap_, 0, 0);
        lv_obj_set_style_pad_all(indoor_wrap_, 2, 0);
        lv_obj_set_style_pad_row(indoor_wrap_, 10, 0);
        lv_obj_set_style_pad_column(indoor_wrap_, 10, 0);
        lv_obj_set_flex_flow(indoor_wrap_, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(indoor_wrap_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_scroll_dir(indoor_wrap_, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(indoor_wrap_, LV_SCROLLBAR_MODE_AUTO);
    }

    rebuild_indoor_choices();
    lv_obj_remove_flag(indoor_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(indoor_overlay_);
}

void SettingsDevicesTab::rebuild_indoor_choices() {
    if (!indoor_wrap_) return;
    lv_obj_clean(indoor_wrap_);

    struct IndoorCtx { SettingsDevicesTab* tab; std::string entity_id; };
    auto add_choice = [&](const std::string& eid, const std::string& label) {
        const bool active = (state_.indoor_temp_entity() == eid);
        lv_obj_t* btn = theme::make_button(
            indoor_wrap_, label.c_str(), LV_SIZE_CONTENT, 42,
            active ? theme::col_btn_active() : theme::col_btn(), &font_inter_18
        );
        lv_obj_set_style_pad_hor(btn, 16, 0);
        lv_obj_set_style_border_color(btn, active ? theme::col_primary() : theme::col_border(), 0);
        if (auto* l = lv_obj_get_child(btn, 0)) {
            lv_obj_set_style_text_color(l, active ? theme::col_primary() : theme::col_text(), 0);
        }
        auto* ctx = theme::attach_ctx(btn, IndoorCtx{this, eid});
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* c = static_cast<IndoorCtx*>(lv_event_get_user_data(e));
            c->tab->state_.set_indoor_temp_entity(c->entity_id);
            c->tab->update_indoor_btn_label();
            lv_obj_add_flag(c->tab->indoor_overlay_, LV_OBJ_FLAG_HIDDEN);
            if (c->tab->on_sync_ui_) c->tab->on_sync_ui_();
        }, LV_EVENT_CLICKED, ctx);
    };

    add_choice("", i18n::kAutoAverage);
    for (const auto& c : state_.climates())     if (!state_.is_ha_hidden(c.entity_id)) add_choice(c.entity_id, c.name);
    for (const auto& s : state_.temp_sensors()) if (!state_.is_ha_hidden(s.entity_id)) add_choice(s.entity_id, s.name);
}

void SettingsDevicesTab::rebuild_filters() {
    if (!filters_bar_) return;
    lv_obj_clean(filters_bar_);
    filter_pills_.clear();

    auto has_visible = [&](const auto& vec) {
        for (const auto& item : vec) {
            if (!state_.is_ha_hidden(item.entity_id)) return true;
        }
        return false;
    };

    struct FilterDef {
        SettingsDeviceFilter filter;
        const char* icon;
        const char* label;
        bool visible;
    };

    const FilterDef defs[] = {
        {SettingsDeviceFilter::All,          icons::kMenu,        i18n::kFilterAll,          true},
        {SettingsDeviceFilter::Lights,       icons::kSun,         i18n::kFilterLights,       has_visible(state_.lights())},
        {SettingsDeviceFilter::Covers,       icons::kArrowUp,     i18n::kFilterCovers,       has_visible(state_.covers())},
        {SettingsDeviceFilter::Locks,        icons::kLock,        i18n::kFilterLocks,        has_visible(state_.locks())},
        {SettingsDeviceFilter::Sensors,      icons::kEye,         i18n::kFilterSensors,      has_visible(state_.binary_sensors())},
        {SettingsDeviceFilter::Climates,     icons::kThermometer, i18n::kFilterThermostats,  has_visible(state_.climates())},
        {SettingsDeviceFilter::Alarms,       icons::kShield,      i18n::kFilterAlarms,       has_visible(state_.alarms())},
        {SettingsDeviceFilter::Vacuums,      icons::kBolt,        i18n::kFilterVacuums,      has_visible(state_.vacuums())},
        {SettingsDeviceFilter::Temperatures, icons::kThermometer, i18n::kFilterTemperatures, has_visible(state_.temp_sensors())},
        {SettingsDeviceFilter::Humidity,     icons::kDroplet,     i18n::kFilterHumidity,     has_visible(state_.humidity_sensors())},
    };

    bool active_still_visible = false;
    for (const auto& d : defs) {
        if (d.filter == active_filter_ && d.visible) {
            active_still_visible = true;
            break;
        }
    }
    if (!active_still_visible) {
        active_filter_ = SettingsDeviceFilter::All;
    }

    for (const auto& d : defs) {
        if (!d.visible) continue;
        lv_obj_t* pill = theme::make_icon_button(
            filters_bar_, d.icon, d.label, 0, 40, theme::col_btn()
        );
        auto* ctx = theme::attach_ctx(pill, FilterCtx{this, d.filter});
        lv_obj_add_event_cb(pill, [](lv_event_t* e) {
            auto* c = static_cast<FilterCtx*>(lv_event_get_user_data(e));
            SettingsDevicesTab* tab = c->tab;
            const SettingsDeviceFilter filter = c->filter;
            if (tab->active_filter_ == filter) return;
            tab->active_filter_ = filter;
            tab->update_filter_styles();
            tab->pending_reset_scroll_ = true;
            tab->filter_rebuild_.schedule([tab] { tab->rebuild_list(tab->pending_reset_scroll_); });
        }, LV_EVENT_CLICKED, ctx);
        filter_pills_.emplace_back(d.filter, pill);
    }
    update_filter_styles();
}

void SettingsDevicesTab::update_filter_styles() {
    for (const auto& [filter, pill] : filter_pills_) {
        const bool active = (filter == active_filter_);
        lv_obj_set_style_bg_color(pill, active ? theme::col_btn_active() : theme::col_btn(), 0);
        lv_obj_set_style_border_color(pill, active ? theme::col_primary() : theme::col_border(), 0);
    }
}

void SettingsDevicesTab::rebuild_list(bool reset_scroll) {
    if (!devices_list_) return;
    const lv_coord_t prev_scroll_y = reset_scroll ? 0 : lv_obj_get_scroll_y(devices_list_);
    lv_obj_clean(devices_list_);

    auto matches = [&](SettingsDeviceFilter f) {
        return active_filter_ == SettingsDeviceFilter::All || active_filter_ == f;
    };

    // Flat row layout (zero nested flex containers) for smooth scrolling on large lists.
    constexpr lv_coord_t kTextMaxW = 700;

    auto add_item = [&](const std::string& entity_id,
                        const std::string& name,
                        const char* icon_utf8,
                        lv_color_t icon_col) {
        if (state_.is_ha_hidden(entity_id)) return;
        lv_obj_t* row = lv_obj_create(devices_list_);
        lv_obj_set_size(row, LV_PCT(100), 68);
        lv_obj_set_style_bg_color(row, theme::col_surface(), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(row, theme::col_border(), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_pad_hor(row, 18, 0);
        lv_obj_set_style_pad_ver(row, 8, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* ico = lv_label_create(row);
        lv_label_set_text(ico, icon_utf8);
        lv_obj_set_style_text_font(ico, &font_feather_22, 0);
        lv_obj_set_style_text_color(ico, icon_col, 0);
        lv_obj_align(ico, LV_ALIGN_LEFT_MID, 0, 0);

        lv_obj_t* lbl_name = lv_label_create(row);
        lv_label_set_text(lbl_name, name.c_str());
        lv_obj_set_width(lbl_name, kTextMaxW);
        lv_label_set_long_mode(lbl_name, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl_name, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl_name, theme::col_text(), 0);
        lv_obj_align(lbl_name, LV_ALIGN_TOP_LEFT, 36, 2);

        lv_obj_t* lbl_id = lv_label_create(row);
        lv_label_set_text(lbl_id, entity_id.c_str());
        lv_obj_set_width(lbl_id, kTextMaxW);
        lv_label_set_long_mode(lbl_id, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl_id, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl_id, theme::col_text_muted(), 0);
        lv_obj_align(lbl_id, LV_ALIGN_BOTTOM_LEFT, 36, -2);

        lv_obj_t* sw = lv_switch_create(row);
        theme::style_switch(sw);
        lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
        if (!state_.is_entity_hidden(entity_id)) {
            lv_obj_add_state(sw, LV_STATE_CHECKED);
        }
        auto* ctx = theme::attach_ctx(sw, HideCtx{&state_, entity_id});
        lv_obj_add_event_cb(sw, [](lv_event_t* e) {
            auto* c = static_cast<HideCtx*>(lv_event_get_user_data(e));
            auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
            c->state->set_entity_hidden(c->entity_id, !lv_obj_has_state(s, LV_STATE_CHECKED));
        }, LV_EVENT_VALUE_CHANGED, ctx);

        lv_obj_t* ren_btn = theme::make_button(row, i18n::kRename, 120, 42, theme::col_btn(), &font_inter_18);
        lv_obj_align(ren_btn, LV_ALIGN_RIGHT_MID, -78, 0);
        auto* r_ctx = theme::attach_ctx(ren_btn, RenameCtx{this, entity_id, name});
        lv_obj_add_event_cb(ren_btn, [](lv_event_t* e) {
            auto* c = static_cast<RenameCtx*>(lv_event_get_user_data(e));
            c->tab->open_rename_modal(c->entity_id, c->name);
        }, LV_EVENT_CLICKED, r_ctx);
    };

    if (matches(SettingsDeviceFilter::Lights)) {
        for (const auto& l : state_.lights())           add_item(l.entity_id, l.name, icons::kSun,         theme::col_amber());
    }
    if (matches(SettingsDeviceFilter::Covers)) {
        for (const auto& c : state_.covers())           add_item(c.entity_id, c.name, icons::kArrowUp,     theme::col_primary());
    }
    if (matches(SettingsDeviceFilter::Locks)) {
        for (const auto& k : state_.locks())            add_item(k.entity_id, k.name, icons::kLock,        theme::col_amber());
    }
    if (matches(SettingsDeviceFilter::Sensors)) {
        for (const auto& b : state_.binary_sensors())   add_item(b.entity_id, b.name, icons::kEye,         theme::col_primary());
    }
    if (matches(SettingsDeviceFilter::Climates)) {
        for (const auto& c : state_.climates())         add_item(c.entity_id, c.name, icons::kThermometer, theme::col_amber());
    }
    if (matches(SettingsDeviceFilter::Alarms)) {
        for (const auto& a : state_.alarms())           add_item(a.entity_id, a.name, icons::kShield,      theme::col_red());
    }
    if (matches(SettingsDeviceFilter::Vacuums)) {
        for (const auto& v : state_.vacuums())          add_item(v.entity_id, v.name, icons::kPower,       theme::col_green());
    }
    if (matches(SettingsDeviceFilter::Temperatures)) {
        for (const auto& s : state_.temp_sensors())     add_item(s.entity_id, s.name, icons::kThermometer, theme::col_primary());
    }
    if (matches(SettingsDeviceFilter::Humidity)) {
        for (const auto& h : state_.humidity_sensors()) add_item(h.entity_id, h.name, icons::kDroplet,     theme::col_primary());
    }

    if (lv_obj_get_child_count(devices_list_) == 0) {
        if (state_.is_loading_devices()) {
            const auto ls = state_.loading_status();
            lv_obj_t* box = lv_obj_create(devices_list_);
            lv_obj_set_size(box, LV_PCT(100), LV_PCT(100));
            lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(box, 0, 0);
            lv_obj_set_style_pad_row(box, 14, 0);
            lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t* bar = lv_bar_create(box);
            lv_obj_set_size(bar, 380, 10);
            lv_bar_set_range(bar, 0, 100);
            lv_bar_set_value(bar, ls.percent, LV_ANIM_OFF);
            lv_obj_set_style_bg_color(bar, theme::col_surface_alt(), LV_PART_MAIN);
            lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
            lv_obj_set_style_radius(bar, 5, LV_PART_MAIN);
            lv_obj_set_style_bg_color(bar, theme::col_primary(), LV_PART_INDICATOR);
            lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
            lv_obj_set_style_radius(bar, 5, LV_PART_INDICATOR);

            lv_obj_t* lbl = lv_label_create(box);
            lv_label_set_text(lbl, ls.label.c_str());
            lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
            lv_obj_set_style_text_color(lbl, theme::col_text_muted(), 0);
        } else {
            lv_obj_t* empty = lv_label_create(devices_list_);
            lv_label_set_text(empty, i18n::kNoDevicesDetected);
            lv_obj_set_style_text_font(empty, &font_inter_18, 0);
            lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
        }
    }

    if (prev_scroll_y > 0) {
        lv_obj_scroll_to_y(devices_list_, prev_scroll_y, LV_ANIM_OFF);
    } else if (reset_scroll) {
        lv_obj_scroll_to_y(devices_list_, 0, LV_ANIM_OFF);
    }
}

void SettingsDevicesTab::open_rename_modal(const std::string& entity_id, const std::string& current_name) {
    rename_entity_id_ = entity_id;
    if (!rename_overlay_) {
        rename_overlay_ = theme::make_backdrop(lv_screen_active());

        lv_obj_t* dlg = lv_obj_create(rename_overlay_);
        theme::style_card(dlg);
        lv_obj_set_width(dlg, 580);
        lv_obj_set_height(dlg, LV_SIZE_CONTENT);
        lv_obj_align(dlg, LV_ALIGN_TOP_MID, 0, 80);
        lv_obj_set_style_pad_all(dlg, 24, 0);
        lv_obj_set_flex_flow(dlg, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(dlg, 14, 0);

        lv_obj_t* title = theme::make_card_header(dlg, icons::kSliders, i18n::kRenameTitle, theme::col_primary());
        lv_obj_set_width(title, LV_SIZE_CONTENT);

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

        lv_obj_t* btn_rst = theme::make_icon_button(row, icons::kRefresh, i18n::kDefault, 0, 46, theme::col_surface_alt());
        lv_obj_set_flex_grow(btn_rst, 1);
        lv_obj_add_event_cb(btn_rst, [](lv_event_t* e) {
            auto* self = static_cast<SettingsDevicesTab*>(lv_event_get_user_data(e));
            self->state_.set_custom_name(self->rename_entity_id_, "");
            lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* btn_cancel = theme::make_button(row, i18n::kCancel, 0, 46, theme::col_btn(), &font_inter_18);
        lv_obj_set_flex_grow(btn_cancel, 1);
        lv_obj_add_event_cb(btn_cancel, [](lv_event_t* e) {
            auto* self = static_cast<SettingsDevicesTab*>(lv_event_get_user_data(e));
            lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* btn_ok = theme::make_icon_button(row, icons::kCheck, i18n::kSave, 0, 46, theme::col_green_dark());
        lv_obj_set_flex_grow(btn_ok, 1);
        lv_obj_add_event_cb(btn_ok, [](lv_event_t* e) {
            auto* self = static_cast<SettingsDevicesTab*>(lv_event_get_user_data(e));
            self->state_.set_custom_name(self->rename_entity_id_, lv_textarea_get_text(self->rename_ta_));
            lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* kb = create_styled_keyboard(rename_overlay_, 290, false);
        lv_keyboard_set_textarea(kb, rename_ta_);
        lv_obj_add_event_cb(kb, [](lv_event_t* e) {
            auto* self = static_cast<SettingsDevicesTab*>(lv_event_get_user_data(e));
            self->state_.set_custom_name(self->rename_entity_id_, lv_textarea_get_text(self->rename_ta_));
            lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_READY, this);
        lv_obj_add_event_cb(kb, [](lv_event_t* e) {
            auto* self = static_cast<SettingsDevicesTab*>(lv_event_get_user_data(e));
            lv_obj_add_flag(self->rename_overlay_, LV_OBJ_FLAG_HIDDEN);
        }, LV_EVENT_CANCEL, this);
    }

    lv_textarea_set_text(rename_ta_, current_name.c_str());
    lv_obj_add_state(rename_ta_, LV_STATE_FOCUSED);
    lv_obj_remove_flag(rename_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(rename_overlay_);
}

} // namespace ui
