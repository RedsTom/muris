#include "ui_drawer_layout.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>

namespace ui {

DrawerLayout create_drawer_layout(lv_obj_t* parent) {
    DrawerLayout l{};

    l.root = lv_obj_create(parent);
    lv_obj_set_size(l.root, theme::kScreenWidth, theme::kPanelHeight);
    lv_obj_set_pos(l.root, 0, theme::kTopbarHeight);
    lv_obj_set_style_bg_opa(l.root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(l.root, 0, 0);
    lv_obj_set_style_pad_all(l.root, 0, 0);
    lv_obj_set_style_pad_column(l.root, 0, 0);
    lv_obj_set_flex_flow(l.root, LV_FLEX_FLOW_ROW);
    lv_obj_remove_flag(l.root, LV_OBJ_FLAG_SCROLLABLE);

    l.drawer = lv_obj_create(l.root);
    lv_obj_set_size(l.drawer, theme::kDrawerWidth, theme::kPanelHeight);
    lv_obj_set_style_bg_color(l.drawer, theme::col_bar(), 0);
    lv_obj_set_style_bg_opa(l.drawer, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(l.drawer, 0, 0);
    lv_obj_set_style_radius(l.drawer, 0, 0);
    lv_obj_set_style_pad_all(l.drawer, 0, 0);
    lv_obj_set_style_pad_ver(l.drawer, 12, 0);
    lv_obj_set_style_pad_row(l.drawer, 0, 0);
    lv_obj_set_flex_flow(l.drawer, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(l.drawer, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(l.drawer, LV_SCROLLBAR_MODE_AUTO);

    lv_obj_t* right_area = lv_obj_create(l.root);
    lv_obj_set_size(right_area, theme::kScreenWidth - theme::kDrawerWidth, theme::kPanelHeight);
    lv_obj_set_style_bg_opa(right_area, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right_area, 0, 0);
    lv_obj_set_style_pad_all(right_area, 0, 0);
    lv_obj_set_style_pad_row(right_area, 0, 0);
    lv_obj_set_flex_flow(right_area, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(right_area, LV_OBJ_FLAG_SCROLLABLE);

    l.pills_bar = lv_obj_create(right_area);
    lv_obj_set_size(l.pills_bar, LV_PCT(100), theme::kPillsBarH);
    lv_obj_set_style_bg_opa(l.pills_bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(l.pills_bar, 0, 0);
    lv_obj_set_style_pad_hor(l.pills_bar, theme::kGridPadHor, 0);
    lv_obj_set_style_pad_top(l.pills_bar, 18, 0);
    lv_obj_set_style_pad_bottom(l.pills_bar, 10, 0);
    lv_obj_set_style_pad_column(l.pills_bar, 12, 0);
    lv_obj_set_flex_flow(l.pills_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_scroll_dir(l.pills_bar, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(l.pills_bar, LV_SCROLLBAR_MODE_AUTO);

    l.grid = lv_obj_create(right_area);
    lv_obj_set_size(l.grid, LV_PCT(100), theme::kPanelHeight - theme::kPillsBarH);
    lv_obj_set_style_bg_opa(l.grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(l.grid, 0, 0);
    lv_obj_set_style_pad_hor(l.grid, theme::kGridPadHor, 0);
    lv_obj_set_style_pad_top(l.grid, theme::kGridPadTop, 0);
    lv_obj_set_style_pad_bottom(l.grid, theme::kGridPadBottom, 0);
    lv_obj_set_style_pad_row(l.grid, theme::kGridGap, 0);
    lv_obj_set_style_pad_column(l.grid, theme::kGridGap, 0);
    lv_obj_set_flex_flow(l.grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(l.grid, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scroll_dir(l.grid, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(l.grid, LV_SCROLLBAR_MODE_AUTO);

    return l;
}

void rebuild_room_nav(
    lv_obj_t* drawer,
    const std::vector<app::AreaInfo>& all_areas,
    const std::unordered_set<std::string>& used_areas,
    std::string& active_area_id,
    std::vector<RoomNavItem>& out_items,
    std::function<void(const std::string&)> on_select
) {
    std::vector<std::pair<std::string, std::string>> rooms;
    rooms.emplace_back(kAllAreasId, i18n::kAllRooms);
    for (const auto& area : all_areas) {
        if (used_areas.count(area.area_id) > 0) {
            rooms.emplace_back(area.area_id, area.name);
        }
    }

    bool same = (rooms.size() == out_items.size());
    if (same) {
        for (std::size_t i = 0; i < rooms.size(); ++i) {
            if (out_items[i].area_id != rooms[i].first || out_items[i].name != rooms[i].second) {
                same = false;
                break;
            }
        }
    }
    if (same) {
        const bool still_exists = std::any_of(out_items.begin(), out_items.end(),
            [&](const RoomNavItem& item) { return item.area_id == active_area_id; });
        if (!still_exists) active_area_id = kAllAreasId;
        highlight_room_nav(out_items, active_area_id);
        return;
    }

    lv_obj_clean(drawer);
    out_items.clear();

    struct RoomCtx {
        std::string area_id;
        std::function<void(const std::string&)> cb;
    };

    for (const auto& [aid, label] : rooms) {
        lv_obj_t* b = lv_button_create(drawer);
        theme::style_button_no_press_morph(b);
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

        auto* ctx = theme::attach_ctx(b, RoomCtx{aid, on_select});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<RoomCtx*>(lv_event_get_user_data(e));
            if (c->cb) c->cb(c->area_id);
        }, LV_EVENT_CLICKED, ctx);

        out_items.push_back(RoomNavItem{aid, label, b, lbl});
    }

    const bool still_exists = std::any_of(out_items.begin(), out_items.end(),
        [&](const RoomNavItem& item) { return item.area_id == active_area_id; });
    if (!still_exists) active_area_id = kAllAreasId;

    highlight_room_nav(out_items, active_area_id);
}

void highlight_room_nav(const std::vector<RoomNavItem>& items, const std::string& active_area_id) {
    for (const auto& item : items) {
        const bool active = (item.area_id == active_area_id);
        lv_obj_set_style_bg_color(item.btn, active ? theme::col_btn_active() : theme::col_bar(), 0);
        if (item.lbl) {
            lv_obj_set_style_text_color(item.lbl, active ? theme::col_text() : theme::col_text_muted(), 0);
        }
    }
}

void add_grid_section_header(lv_obj_t* grid, const char* title) {
    lv_obj_t* lbl = theme::make_section_title(grid, title);
    lv_obj_set_style_pad_top(lbl, 6, 0);
    lv_obj_set_style_pad_left(lbl, 2, 0);
}

void add_pills_spacer(lv_obj_t* pills_bar) {
    lv_obj_t* spacer = lv_obj_create(pills_bar);
    lv_obj_set_size(spacer, 1, 1);
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_set_style_bg_opa(spacer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer, 0, 0);
}

} // namespace ui
