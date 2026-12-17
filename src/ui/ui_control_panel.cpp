#include "ui_control_panel.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <unordered_set>

namespace ui {

ControlPanelView::ControlPanelView(lv_obj_t* parent, app::AppState& state, DeviceDetailModal* modal)
    : state_(state), modal_(modal) {
    layout_ = create_drawer_layout(parent);
    rebuild_type_pills();
}

void ControlPanelView::rebuild() {
    rebuild_room_menu();
    rebuild_type_pills();
    rebuild_grid();
}

void ControlPanelView::rebuild_room_menu() {
    std::unordered_set<std::string> used_areas;
    for (const auto& l : state_.lights())         if (!state_.is_entity_hidden(l.entity_id)) used_areas.insert(l.area_id);
    for (const auto& c : state_.covers())         if (!state_.is_entity_hidden(c.entity_id)) used_areas.insert(c.area_id);
    for (const auto& k : state_.locks())          if (!state_.is_entity_hidden(k.entity_id)) used_areas.insert(k.area_id);
    for (const auto& b : state_.binary_sensors()) if (!state_.is_entity_hidden(b.entity_id)) used_areas.insert(b.area_id);
    for (const auto& a : state_.alarms())         if (!state_.is_entity_hidden(a.entity_id)) used_areas.insert(a.area_id);
    for (const auto& v : state_.vacuums())        if (!state_.is_entity_hidden(v.entity_id)) used_areas.insert(v.area_id);
    for (const auto& a : state_.actions())        if (!state_.is_entity_hidden(a.entity_id)) used_areas.insert(a.area_id);

    rebuild_room_nav(layout_.drawer, state_.areas(), used_areas, active_area_id_, room_nav_items_,
        [this](const std::string& aid) { select_room(aid); });
}

void ControlPanelView::rebuild_type_pills() {
    lv_obj_clean(layout_.pills_bar);
    type_pills_.clear();

    const auto has_any_in = [&](const auto& vec) {
        return std::any_of(vec.begin(), vec.end(), [&](const auto& e) {
            return !state_.is_entity_hidden(e.entity_id) &&
                   (active_area_id_ == kAllAreasId || e.area_id == active_area_id_);
        });
    };
    const bool has_lights  = has_any_in(state_.lights());
    const bool has_covers  = has_any_in(state_.covers());
    const bool has_locks   = has_any_in(state_.locks());
    const bool has_sensors = has_any_in(state_.binary_sensors());
    const bool has_alarms  = has_any_in(state_.alarms());
    const bool has_vacuums = has_any_in(state_.vacuums());
    const bool has_scenes  = has_any_in(state_.actions());

    if ((active_type_ == DeviceTypeFilter::Lights && !has_lights) ||
        (active_type_ == DeviceTypeFilter::Covers && !has_covers) ||
        (active_type_ == DeviceTypeFilter::Locks && !has_locks) ||
        (active_type_ == DeviceTypeFilter::Sensors && !has_sensors) ||
        (active_type_ == DeviceTypeFilter::Alarms && !has_alarms) ||
        (active_type_ == DeviceTypeFilter::Vacuums && !has_vacuums) ||
        (active_type_ == DeviceTypeFilter::Scenes && !has_scenes)) {
        active_type_ = DeviceTypeFilter::All;
    }

    struct TypeDef { DeviceTypeFilter filter; const char* icon; const char* label; bool visible; };
    const TypeDef defs[] = {
        {DeviceTypeFilter::All,       icons::kLayoutGrid, i18n::kFilterAll,       true},
        {DeviceTypeFilter::Lights,    icons::kSun,     i18n::kFilterLights,    has_lights},
        {DeviceTypeFilter::Covers,    icons::kBlinds,  i18n::kFilterCovers,    has_covers},
        {DeviceTypeFilter::Locks,     icons::kLock,    i18n::kFilterLocks,     has_locks},
        {DeviceTypeFilter::Sensors,   icons::kEye,     i18n::kFilterSensors,   has_sensors},
        {DeviceTypeFilter::Alarms,    icons::kShield,  i18n::kFilterAlarms,    has_alarms},
        {DeviceTypeFilter::Vacuums,   icons::kBot,     i18n::kFilterVacuums,   has_vacuums},
        {DeviceTypeFilter::Scenes,    icons::kClapperboard, i18n::kFilterScenes, has_scenes},
    };

    for (const auto& d : defs) {
        if (!d.visible) continue;
        lv_obj_t* b = theme::make_filter_pill(layout_.pills_bar, d.icon, d.label);
        theme::on_click(b, [this, filter = d.filter]() { select_type(filter); });
        type_pills_.push_back(TypePillItem{d.filter, b});
    }

    add_pills_spacer(layout_.pills_bar);

    if (has_lights) {
        lv_obj_t* all_off = theme::make_icon_button(
            layout_.pills_bar, icons::kPower, i18n::kTurnOffAll, 0, 40, theme::col_red_dark());
        theme::on_click(all_off, [this]() { state_.turn_off_all_lights(); });
    }
}

void ControlPanelView::rebuild_grid() {
    lbl_loading_status_ = nullptr;
    last_loading_status_.clear();
    lv_obj_clean(layout_.grid);
    light_views_.clear();
    cover_views_.clear();
    lock_views_.clear();
    sensor_views_.clear();
    alarm_views_.clear();
    vacuum_views_.clear();
    action_views_.clear();

    const auto matches = [&](const std::string& entity_id, const std::string& area_id) {
        if (state_.is_entity_hidden(entity_id)) return false;
        return active_area_id_ == kAllAreasId || area_id == active_area_id_;
    };
    const auto matches_type = [&](DeviceTypeFilter t) {
        return active_type_ == DeviceTypeFilter::All || active_type_ == t;
    };

    auto append_group = [&](DeviceTypeFilter t, const char* title, const auto& vec, auto&& builder) {
        if (!matches_type(t)) return;
        const bool has_any = std::any_of(vec.begin(), vec.end(),
            [&](const auto& e) { return matches(e.entity_id, e.area_id); });
        if (!has_any) return;
        if (active_type_ == DeviceTypeFilter::All) add_grid_section_header(layout_.grid, title);
        for (const auto& entity : vec) {
            if (matches(entity.entity_id, entity.area_id)) builder(entity);
        }
    };

    append_group(DeviceTypeFilter::Lights, i18n::kSecLights, state_.lights(),
        [&](const auto& l) { light_views_.push_back(create_light_card(layout_.grid, state_, l, modal_)); });
    append_group(DeviceTypeFilter::Covers, i18n::kSecCovers, state_.covers(),
        [&](const auto& c) { cover_views_.push_back(create_cover_card(layout_.grid, state_, c, modal_)); });
    append_group(DeviceTypeFilter::Locks, i18n::kSecLocks, state_.locks(),
        [&](const auto& k) { lock_views_.push_back(create_lock_card(layout_.grid, state_, k, modal_)); });
    append_group(DeviceTypeFilter::Sensors, i18n::kSecSensors, state_.binary_sensors(),
        [&](const auto& b) { sensor_views_.push_back(create_binary_sensor_card(layout_.grid, b, state_.area_name(b.area_id))); });
    append_group(DeviceTypeFilter::Alarms, i18n::kSecAlarms, state_.alarms(),
        [&](const auto& a) { alarm_views_.push_back(create_alarm_card(layout_.grid, state_, a, modal_)); });
    append_group(DeviceTypeFilter::Vacuums, i18n::kSecVacuums, state_.vacuums(),
        [&](const auto& v) { vacuum_views_.push_back(create_vacuum_card(layout_.grid, state_, v, modal_)); });
    append_group(DeviceTypeFilter::Scenes, i18n::kSecScenes, state_.actions(),
        [&](const auto& a) { action_views_.push_back(create_action_card(layout_.grid, state_, a)); });

    if (light_views_.empty() && cover_views_.empty() && lock_views_.empty() &&
        sensor_views_.empty() && alarm_views_.empty() && vacuum_views_.empty() && action_views_.empty()) {
        if (state_.is_loading_devices()) {
            lv_obj_t* wrap = lv_obj_create(layout_.grid);
            lv_obj_set_size(wrap, LV_PCT(100), LV_PCT(100));
            lv_obj_set_style_bg_opa(wrap, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(wrap, 0, 0);
            lv_obj_set_style_pad_row(wrap, 18, 0);
            lv_obj_set_flex_flow(wrap, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(wrap, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_remove_flag(wrap, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t* sp = lv_spinner_create(wrap);
            lv_obj_set_size(sp, 64, 64);
            lv_spinner_set_anim_params(sp, 1000, 270);
            lv_obj_set_style_arc_color(sp, theme::col_surface_alt(), LV_PART_MAIN);
            lv_obj_set_style_arc_width(sp, 6, LV_PART_MAIN);
            lv_obj_set_style_arc_color(sp, theme::col_primary(), LV_PART_INDICATOR);
            lv_obj_set_style_arc_width(sp, 6, LV_PART_INDICATOR);

            lbl_loading_status_ = lv_label_create(wrap);
            last_loading_status_ = state_.loading_status().label;
            lv_label_set_text(lbl_loading_status_, last_loading_status_.c_str());
            lv_obj_set_style_text_font(lbl_loading_status_, &font_inter_18, 0);
            lv_obj_set_style_text_color(lbl_loading_status_, theme::col_text_muted(), 0);
        } else {
            lv_obj_t* empty_lbl = lv_label_create(layout_.grid);
            lv_label_set_text(empty_lbl, i18n::kEmptyRoom);
            lv_obj_set_style_text_font(empty_lbl, &font_inter_24, 0);
            lv_obj_set_style_text_color(empty_lbl, theme::col_text_muted(), 0);
        }
    }

    highlight_room_nav(room_nav_items_, active_area_id_);
    for (const auto& p : type_pills_) {
        theme::style_filter_pill(p.btn, p.filter == active_type_);
    }
}

void ControlPanelView::sync_values() {
    if (lbl_loading_status_ && state_.is_loading_devices()) {
        const std::string label = state_.loading_status().label;
        if (label != last_loading_status_) {
            last_loading_status_ = label;
            lv_label_set_text(lbl_loading_status_, last_loading_status_.c_str());
        }
    }
    for (const auto& v : light_views_)  if (const auto* e = state_.find_light(v.entity_id))         v.sync(*e);
    for (const auto& v : cover_views_)  if (const auto* e = state_.find_cover(v.entity_id))         v.sync(*e);
    for (const auto& v : lock_views_)   if (const auto* e = state_.find_lock(v.entity_id))          v.sync(*e);
    for (const auto& v : sensor_views_) if (const auto* e = state_.find_binary_sensor(v.entity_id)) v.sync(*e);
    for (const auto& v : alarm_views_)  if (const auto* e = state_.find_alarm(v.entity_id))         v.sync(*e);
    for (const auto& v : vacuum_views_) if (const auto* e = state_.find_vacuum(v.entity_id))        v.sync(*e);
    for (const auto& v : action_views_) if (const auto* e = state_.find_action(v.entity_id))        v.sync(*e);
}

void ControlPanelView::defer_refresh(bool rooms, bool pills, bool grid) {
    pending_rooms_ = pending_rooms_ || rooms;
    pending_pills_ = pending_pills_ || pills;
    pending_grid_ = pending_grid_ || grid;
    refresh_deferred_.schedule([this] {
        if (pending_rooms_) { pending_rooms_ = false; rebuild_room_menu(); }
        if (pending_pills_) { pending_pills_ = false; rebuild_type_pills(); }
        if (pending_grid_)  { pending_grid_ = false;  rebuild_grid(); }
        sync_values();
    });
}

void ControlPanelView::select_room(const std::string& area_id) {
    if (active_area_id_ == area_id) return;
    active_area_id_ = area_id;
    highlight_room_nav(room_nav_items_, active_area_id_);
    defer_refresh(false, false, true);
}

void ControlPanelView::select_type(DeviceTypeFilter filter) {
    active_type_ = filter;
    defer_refresh(false, false, true);
}

} // namespace ui
