#include "ui_temperatures.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <unordered_map>
#include <unordered_set>

namespace ui {
namespace {

bool ci_less(const std::string& a, const std::string& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        const auto ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[i])));
        const auto cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[i])));
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

template <typename T, typename ValFn>
void sort_items(std::vector<T>& items, TempsSortMode mode, ValFn&& get_val) {
    switch (mode) {
        case TempsSortMode::NameAsc:
            std::sort(items.begin(), items.end(), [](const T& a, const T& b) { return ci_less(a.name, b.name); });
            break;
        case TempsSortMode::ValueAsc:
            std::sort(items.begin(), items.end(), [&](const T& a, const T& b) { return get_val(a) < get_val(b); });
            break;
        case TempsSortMode::ValueDesc:
            std::sort(items.begin(), items.end(), [&](const T& a, const T& b) { return get_val(a) > get_val(b); });
            break;
        default:
            break;
    }
}

const char* sort_mode_label(TempsSortMode mode) {
    switch (mode) {
        case TempsSortMode::NameAsc:   return i18n::kSortName;
        case TempsSortMode::ValueAsc:  return i18n::kSortValAsc;
        case TempsSortMode::ValueDesc: return i18n::kSortValDesc;
        default:                       return i18n::kSortDefault;
    }
}

} // namespace

TemperaturesView::TemperaturesView(lv_obj_t* parent, app::AppState& state, DeviceDetailModal* modal)
    : state_(state), modal_(modal) {
    layout_ = create_drawer_layout(parent);
    rebuild_pills();
}

bool TemperaturesView::has_visible_entities() const {
    auto any_visible = [&](const auto& vec) {
        return std::any_of(vec.begin(), vec.end(),
            [&](const auto& e) { return !state_.is_entity_hidden(e.entity_id); });
    };
    return any_visible(state_.climates()) ||
           any_visible(state_.temp_sensors()) ||
           any_visible(state_.humidity_sensors());
}

void TemperaturesView::rebuild() {
    rebuild_room_menu();
    rebuild_pills();
    rebuild_grid();
}

void TemperaturesView::rebuild_room_menu() {
    std::unordered_set<std::string> used_areas;
    for (const auto& c : state_.climates())         if (!state_.is_entity_hidden(c.entity_id)) used_areas.insert(c.area_id);
    for (const auto& s : state_.temp_sensors())     if (!state_.is_entity_hidden(s.entity_id)) used_areas.insert(s.area_id);
    for (const auto& h : state_.humidity_sensors()) if (!state_.is_entity_hidden(h.entity_id)) used_areas.insert(h.area_id);

    rebuild_room_nav(layout_.drawer, state_.areas(), used_areas, active_area_id_, room_nav_items_,
        [this](const std::string& aid) { select_room(aid); });
}

void TemperaturesView::rebuild_pills() {
    lv_obj_clean(layout_.pills_bar);
    pills_.clear();

    const auto has_any_in = [&](const auto& vec) {
        return std::any_of(vec.begin(), vec.end(), [&](const auto& e) {
            return !state_.is_entity_hidden(e.entity_id) &&
                   (active_area_id_ == kAllAreasId || e.area_id == active_area_id_);
        });
    };

    const bool has_climates = has_any_in(state_.climates());
    const bool has_temps    = has_any_in(state_.temp_sensors());
    const bool has_hum      = has_any_in(state_.humidity_sensors());

    if ((active_type_ == TempsTypeFilter::Thermostats && !has_climates) ||
        (active_type_ == TempsTypeFilter::Temperatures && !has_temps) ||
        (active_type_ == TempsTypeFilter::Humidity && !has_hum)) {
        active_type_ = TempsTypeFilter::All;
    }

    struct PillDef { TempsTypeFilter filter; const char* icon; const char* label; bool visible; };
    const PillDef defs[] = {
        {TempsTypeFilter::All,          icons::kLayoutGrid,  i18n::kFilterAll,          true},
        {TempsTypeFilter::Thermostats,  icons::kSliders,     i18n::kFilterThermostats,  has_climates},
        {TempsTypeFilter::Temperatures, icons::kThermometer, i18n::kFilterTemperatures, has_temps},
        {TempsTypeFilter::Humidity,     icons::kDroplet,     i18n::kFilterHumidity,     has_hum},
    };

    struct PillCtx { TemperaturesView* view; TempsTypeFilter filter; };
    for (const auto& d : defs) {
        if (!d.visible) continue;
        lv_obj_t* b = theme::make_filter_pill(layout_.pills_bar, d.icon, d.label);
        auto* ctx = theme::attach_ctx(b, PillCtx{this, d.filter});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<PillCtx*>(lv_event_get_user_data(e));
            c->view->select_type(c->filter);
        }, LV_EVENT_CLICKED, ctx);
        pills_.push_back(TempsPillItem{d.filter, b});
    }

    add_pills_spacer(layout_.pills_bar);

    lv_obj_t* sort_btn = theme::make_filter_pill(
        layout_.pills_bar, icons::kSliders, sort_mode_label(sort_mode_));
    lv_obj_add_event_cb(sort_btn, [](lv_event_t* e) {
        static_cast<TemperaturesView*>(lv_event_get_user_data(e))->cycle_sort();
    }, LV_EVENT_CLICKED, this);
}

void TemperaturesView::rebuild_grid() {
    lv_obj_clean(layout_.grid);
    climate_views_.clear();
    sensor_views_.clear();

    const auto matches = [&](const std::string& entity_id, const std::string& area_id) {
        if (state_.is_entity_hidden(entity_id)) return false;
        return active_area_id_ == kAllAreasId || area_id == active_area_id_;
    };
    const auto matches_type = [&](TempsTypeFilter t) {
        return active_type_ == TempsTypeFilter::All || active_type_ == t;
    };

    if (matches_type(TempsTypeFilter::Thermostats)) {
        std::vector<app::ClimateEntity> items;
        for (const auto& c : state_.climates()) {
            if (matches(c.entity_id, c.area_id)) items.push_back(c);
        }
        sort_items(items, sort_mode_, [](const app::ClimateEntity& c) { return c.current_temp; });
        if (!items.empty()) {
            if (active_type_ == TempsTypeFilter::All) add_grid_section_header(layout_.grid, i18n::kSecThermostats);
            for (const auto& c : items) {
                climate_views_.push_back(create_thermostat_card(layout_.grid, state_, c, modal_));
            }
        }
    }

    auto append_sensors = [&](TempsTypeFilter filter, const char* title,
                              const std::vector<app::TempSensorEntity>& src,
                              const std::unordered_map<std::string, int>& counts) {
        if (!matches_type(filter)) return;
        std::vector<app::TempSensorEntity> items;
        for (const auto& s : src) {
            if (matches(s.entity_id, s.area_id)) items.push_back(s);
        }
        sort_items(items, sort_mode_, [](const app::TempSensorEntity& s) { return s.value; });
        if (!items.empty()) {
            if (active_type_ == TempsTypeFilter::All) add_grid_section_header(layout_.grid, title);
            for (const auto& s : items) {
                auto it = counts.find(s.area_id);
                const bool multiple_in_room = (it != counts.end() && it->second > 1);
                sensor_views_.push_back(create_temp_sensor_card(
                    layout_.grid, s, state_.area_name(s.area_id), multiple_in_room, modal_, &state_));
            }
        }
    };

    // Count visible sensors per room and per kind so single-sensor rooms can hide the sensor name.
    std::unordered_map<std::string, int> temp_counts;
    std::unordered_map<std::string, int> hum_counts;
    for (const auto& s : state_.temp_sensors()) {
        if (!state_.is_entity_hidden(s.entity_id)) ++temp_counts[s.area_id];
    }
    for (const auto& h : state_.humidity_sensors()) {
        if (!state_.is_entity_hidden(h.entity_id)) ++hum_counts[h.area_id];
    }

    append_sensors(TempsTypeFilter::Temperatures, i18n::kSecTemperatures, state_.temp_sensors(), temp_counts);
    append_sensors(TempsTypeFilter::Humidity,     i18n::kSecHumidity,     state_.humidity_sensors(), hum_counts);

    if (climate_views_.empty() && sensor_views_.empty()) {
        lv_obj_t* empty_lbl = lv_label_create(layout_.grid);
        lv_label_set_text(empty_lbl, state_.is_loading_devices() ? i18n::kLoadingDevices : i18n::kEmptyTemps);
        lv_obj_set_style_text_font(empty_lbl, &font_inter_24, 0);
        lv_obj_set_style_text_color(empty_lbl,
            state_.is_loading_devices() ? theme::col_amber() : theme::col_text_muted(), 0);
    }

    highlight_room_nav(room_nav_items_, active_area_id_);
    for (const auto& p : pills_) {
        theme::style_filter_pill(p.btn, p.filter == active_type_);
    }

    if (state_.conn_state() == ha::HaConnState::Connected && !sensor_views_.empty()) {
        std::vector<std::string> ids;
        ids.reserve(sensor_views_.size());
        for (const auto& v : sensor_views_) ids.push_back(v.entity_id);
        state_.request_sensor_histories(ids);
    }
}

void TemperaturesView::sync_values() {
    for (const auto& v : climate_views_) {
        if (const auto* c = state_.find_climate(v.entity_id)) v.sync(*c);
    }
    const bool connected = (state_.conn_state() == ha::HaConnState::Connected);
    const int64_t now = connected ? static_cast<int64_t>(std::time(nullptr)) : 0;
    std::vector<std::string> stale_ids;
    for (auto& v : sensor_views_) {
        if (const auto* s = state_.find_temp_or_humidity_sensor(v.entity_id)) {
            v.sync(*s);
        }
        const auto* hist = state_.history_for(v.entity_id);
        sync_sensor_sparkline(v, hist);
        if (connected && (!hist || (!hist->loading && (hist->fetched_at == 0 || (now - hist->fetched_at) >= 600)))) {
            stale_ids.push_back(v.entity_id);
        }
    }
    if (!stale_ids.empty()) {
        state_.request_sensor_histories(stale_ids);
    }
}

void TemperaturesView::defer_refresh(bool rooms, bool pills, bool grid) {
    pending_rooms_ = pending_rooms_ || rooms;
    pending_pills_ = pending_pills_ || pills;
    pending_grid_ = pending_grid_ || grid;
    refresh_deferred_.schedule([this] {
        if (pending_rooms_) { pending_rooms_ = false; rebuild_room_menu(); }
        if (pending_pills_) { pending_pills_ = false; rebuild_pills(); }
        if (pending_grid_)  { pending_grid_ = false;  rebuild_grid(); }
        sync_values();
    });
}

void TemperaturesView::select_room(const std::string& area_id) {
    if (active_area_id_ == area_id) return;
    active_area_id_ = area_id;
    highlight_room_nav(room_nav_items_, active_area_id_);
    defer_refresh(false, false, true);
}

void TemperaturesView::select_type(TempsTypeFilter filter) {
    active_type_ = filter;
    defer_refresh(false, false, true);
}

void TemperaturesView::cycle_sort() {
    const int next = (static_cast<int>(sort_mode_) + 1) % static_cast<int>(TempsSortMode::Count);
    sort_mode_ = static_cast<TempsSortMode>(next);
    defer_refresh(false, true, true);
}

} // namespace ui
