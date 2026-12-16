#include "ui_settings_personalization.hpp"

#include "ui_settings_helpers.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>

namespace ui {
namespace {

struct NavCtx {
    SettingsPersonalizationTab* tab;
    uint32_t bit;
};
struct WidgetTypeCtx {
    SettingsPersonalizationTab* tab;
    std::string type;
};
struct EntityCtx {
    SettingsPersonalizationTab* tab;
    std::string type;
    std::string entity_id;
};

const char* nav_label(uint32_t bit) {
    switch (bit) {
        case 1: return i18n::kNavControlPanel;
        case 2: return i18n::kNavTemperatures;
        case 3: return i18n::kNavWeather;
        case 4: return i18n::kNavEnergy;
        default: return "";
    }
}

const char* widget_label(const std::string& type) {
    if (type == "weather") return i18n::kWidgetWeather;
    if (type == "scenes") return i18n::kWidgetScenes;
    if (type == "lights") return i18n::kWidgetLights;
    if (type == "sensors") return i18n::kWidgetSensors;
    if (type == "energy") return i18n::kWidgetEnergy;
    if (type == "alerts") return i18n::kWidgetAlerts;
    return "";
}

const char* widget_icon(const std::string& type) {
    if (type == "weather") return icons::kSun;
    if (type == "scenes") return icons::kClapperboard;
    if (type == "lights") return icons::kSun;
    if (type == "sensors") return icons::kThermometer;
    if (type == "energy") return icons::kZap;
    if (type == "alerts") return icons::kTriangleAlert;
    return icons::kSquare;
}

} // namespace

SettingsPersonalizationTab::SettingsPersonalizationTab(
    lv_obj_t* parent,
    app::AppState& state,
    std::function<void()> on_sync_ui
) : state_(state), on_sync_ui_(std::move(on_sync_ui)) {
    root_ = settings::make_page_root(parent, 28);
    lv_obj_set_style_pad_row(root_, 16, 0);

    lv_obj_t* card = settings::make_card(root_, 16);
    lv_obj_set_style_pad_row(card, 14, 0);
    theme::make_card_header(card, icons::kPaintbrush, i18n::kPersonalizationCard, theme::col_primary());

    lv_obj_t* tabs = theme::make_row(card, 46, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(tabs, 10, 0);
    nav_tab_btn_ = theme::make_button(tabs, i18n::kNavBarCard, 0, 42, theme::col_btn_active());
    lv_obj_set_flex_grow(nav_tab_btn_, 1);
    lv_obj_add_event_cb(nav_tab_btn_, [](lv_event_t* e) {
        static_cast<SettingsPersonalizationTab*>(lv_event_get_user_data(e))->select_sub(0);
    }, LV_EVENT_CLICKED, this);
    widgets_tab_btn_ = theme::make_button(tabs, i18n::kHomeWidgetsCard, 0, 42, theme::col_btn());
    lv_obj_set_flex_grow(widgets_tab_btn_, 1);
    lv_obj_add_event_cb(widgets_tab_btn_, [](lv_event_t* e) {
        static_cast<SettingsPersonalizationTab*>(lv_event_get_user_data(e))->select_sub(1);
    }, LV_EVENT_CLICKED, this);

    nav_page_ = lv_obj_create(card);
    lv_obj_set_width(nav_page_, LV_PCT(100));
    lv_obj_set_height(nav_page_, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(nav_page_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(nav_page_, 0, 0);
    lv_obj_set_style_pad_all(nav_page_, 0, 0);
    lv_obj_set_style_pad_row(nav_page_, 8, 0);
    lv_obj_set_flex_flow(nav_page_, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(nav_page_, LV_OBJ_FLAG_SCROLLABLE);
    build_nav_page(nav_page_);

    widgets_page_ = lv_obj_create(card);
    lv_obj_set_width(widgets_page_, LV_PCT(100));
    lv_obj_set_height(widgets_page_, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(widgets_page_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(widgets_page_, 0, 0);
    lv_obj_set_style_pad_all(widgets_page_, 0, 0);
    lv_obj_set_style_pad_row(widgets_page_, 8, 0);
    lv_obj_set_flex_flow(widgets_page_, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(widgets_page_, LV_OBJ_FLAG_SCROLLABLE);
    build_widgets_page(widgets_page_);

    select_sub(0);
}

void SettingsPersonalizationTab::select_sub(int index) {
    active_sub_ = index;
    lv_obj_set_style_bg_color(nav_tab_btn_, index == 0 ? theme::col_btn_active() : theme::col_btn(), 0);
    lv_obj_set_style_bg_color(widgets_tab_btn_, index == 1 ? theme::col_btn_active() : theme::col_btn(), 0);
    if (nav_page_) {
        if (index == 0) lv_obj_remove_flag(nav_page_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(nav_page_, LV_OBJ_FLAG_HIDDEN);
    }
    if (widgets_page_) {
        if (index == 1) lv_obj_remove_flag(widgets_page_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(widgets_page_, LV_OBJ_FLAG_HIDDEN);
    }
    if (index == 1) rebuild_widget_choices();
}

void SettingsPersonalizationTab::build_nav_page(lv_obj_t* page) {
    lv_obj_t* home_row = theme::make_row(page, 40, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* home_lbl = lv_label_create(home_row);
    lv_label_set_text(home_lbl, i18n::kNavAlwaysVisible);
    lv_obj_set_style_text_font(home_lbl, &font_inter_18, 0);
    lv_obj_set_style_text_color(home_lbl, theme::col_text_muted(), 0);

    for (uint32_t bit = 1; bit <= 4; ++bit) {
        lv_obj_t* row = theme::make_row(page, 42, LV_FLEX_ALIGN_SPACE_BETWEEN);
        lv_obj_t* lbl = lv_label_create(row);
        lv_label_set_text(lbl, nav_label(bit));
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);
        lv_obj_t* sw = lv_switch_create(row);
        theme::style_switch(sw);
        if ((state_.bottom_nav_hidden_mask() & (1u << bit)) == 0) lv_obj_add_state(sw, LV_STATE_CHECKED);
        nav_switches_[bit - 1] = sw;
        auto* ctx = theme::attach_ctx(sw, NavCtx{this, bit});
        lv_obj_add_event_cb(sw, [](lv_event_t* e) {
            auto* c = static_cast<NavCtx*>(lv_event_get_user_data(e));
            auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
            c->tab->state_.set_bottom_nav_page_hidden(c->bit, !lv_obj_has_state(s, LV_STATE_CHECKED));
        }, LV_EVENT_VALUE_CHANGED, ctx);
    }

    lv_obj_t* reset = theme::make_button(page, i18n::kNavResetBar, LV_PCT(100), 40, theme::col_btn(), &font_inter_18);
    lv_obj_add_event_cb(reset, [](lv_event_t* e) {
        auto* self = static_cast<SettingsPersonalizationTab*>(lv_event_get_user_data(e));
        self->state_.set_bottom_nav_hidden_mask(0);
        self->refresh();
    }, LV_EVENT_CLICKED, this);
}

void SettingsPersonalizationTab::build_widgets_page(lv_obj_t* page) {
    lv_obj_t* hint = lv_label_create(page);
    lv_label_set_text(hint, i18n::kPersonalizationHint);
    lv_obj_set_style_text_font(hint, &font_inter_18, 0);
    lv_obj_set_style_text_color(hint, theme::col_text_muted(), 0);

    widget_choices_ = lv_obj_create(page);
    lv_obj_set_width(widget_choices_, LV_PCT(100));
    lv_obj_set_height(widget_choices_, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(widget_choices_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(widget_choices_, 0, 0);
    lv_obj_set_style_pad_all(widget_choices_, 0, 0);
    lv_obj_set_style_pad_row(widget_choices_, 8, 0);
    lv_obj_set_flex_flow(widget_choices_, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(widget_choices_, LV_OBJ_FLAG_SCROLLABLE);
    rebuild_widget_choices();
}

void SettingsPersonalizationTab::rebuild_widget_choices() {
    if (!widget_choices_) return;
    lv_obj_clean(widget_choices_);
    const auto layout = state_.home_layout();
    const std::string selected = app::selected_home_widget(layout);

    const char* types[] = {"", "weather", "scenes", "lights", "sensors", "energy", "alerts"};
    for (const char* type : types) {
        const bool active = selected == type;
        lv_obj_t* b = lv_button_create(widget_choices_);
        lv_obj_set_size(b, LV_PCT(100), 46);
        lv_obj_set_style_bg_color(b, active ? theme::col_btn_active() : theme::col_btn(), 0);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, active ? theme::col_primary() : theme::col_border(), 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_hor(b, 16, 0);
        lv_obj_set_style_pad_column(b, 12, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t* ico = lv_label_create(b);
        lv_label_set_text(ico, widget_icon(type));
        lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
        lv_obj_set_style_text_color(ico, active ? theme::col_primary() : theme::col_text_muted(), 0);
        lv_obj_t* lbl = lv_label_create(b);
        lv_label_set_text(lbl, type[0] ? widget_label(type) : i18n::kWidgetNoneSelected);
        lv_obj_set_flex_grow(lbl, 1);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);
        if (active) {
            lv_obj_t* chk = lv_label_create(b);
            lv_label_set_text(chk, icons::kCheck);
            lv_obj_set_style_text_font(chk, &font_lucide_22, 0);
            lv_obj_set_style_text_color(chk, theme::col_primary(), 0);
        }
        auto* ctx = theme::attach_ctx(b, WidgetTypeCtx{this, type});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<WidgetTypeCtx*>(lv_event_get_user_data(e));
            auto* tab = c->tab;
            const std::string type = c->type;
            auto l = tab->state_.home_layout();
            app::set_home_widget_type(l, type);
            tab->state_.set_home_layout(l);
            tab->defer([tab]() {
                if (tab->on_sync_ui_) tab->on_sync_ui_();
                tab->rebuild_widget_choices();
            });
        }, LV_EVENT_CLICKED, ctx);
    }

    if (selected == "scenes" || selected == "lights" || selected == "sensors") {
        lv_obj_t* cfg = theme::make_button(widget_choices_, i18n::kPersonalizationBtn, LV_PCT(100), 42,
            theme::col_btn_active(), &font_inter_18);
        auto* ctx = theme::attach_ctx(cfg, WidgetTypeCtx{this, selected});
        lv_obj_add_event_cb(cfg, [](lv_event_t* e) {
            auto* c = static_cast<WidgetTypeCtx*>(lv_event_get_user_data(e));
            auto* tab = c->tab;
            const std::string type = c->type;
            tab->defer([tab, type]() { tab->open_entity_picker(type); });
        }, LV_EVENT_CLICKED, ctx);
    }
}

void SettingsPersonalizationTab::open_entity_picker(const std::string& type) {
    close_modal();
    auto layout = state_.home_layout();
    const app::HomeWidgetConfig* cfg = nullptr;
    for (const auto& w : layout.widgets) {
        if (w.type == type) cfg = &w;
    }
    if (!cfg) return;

    lv_obj_t* parent = lv_obj_get_parent(root_);
    modal_ = lv_obj_create(parent);
    lv_obj_set_size(modal_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(modal_, theme::col_backdrop(), 0);
    lv_obj_set_style_bg_opa(modal_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(modal_, 0, 0);
    lv_obj_set_style_radius(modal_, 0, 0);
    lv_obj_set_flex_flow(modal_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(modal_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(modal_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(modal_, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t* card = lv_obj_create(modal_);
    lv_obj_set_size(card, 560, 520);
    lv_obj_set_style_bg_color(card, theme::col_surface(), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, theme::col_border(), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 16, 0);
    lv_obj_set_style_pad_all(card, 20, 0);
    lv_obj_set_style_pad_row(card, 8, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    char title_buf[96];
    std::snprintf(title_buf, sizeof(title_buf), i18n::kWidgetConfigTitle, widget_label(type));
    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, title_buf);
    lv_obj_set_style_text_font(title, &font_inter_24, 0);
    lv_obj_set_style_text_color(title, theme::col_text(), 0);

    std::vector<std::pair<std::string, std::string>> items;
    if (type == "scenes") {
        for (const auto& a : state_.actions()) {
            if (!state_.is_entity_hidden(a.entity_id)) items.emplace_back(a.entity_id, a.name);
        }
    } else if (type == "lights") {
        for (const auto& l : state_.lights()) {
            if (!state_.is_entity_hidden(l.entity_id)) items.emplace_back(l.entity_id, l.name);
        }
    } else if (type == "sensors") {
        for (const auto& s : state_.temp_sensors()) {
            if (!state_.is_entity_hidden(s.entity_id)) items.emplace_back(s.entity_id, s.name);
        }
        for (const auto& s : state_.humidity_sensors()) {
            if (!state_.is_entity_hidden(s.entity_id)) items.emplace_back(s.entity_id, s.name);
        }
    }

    lv_obj_t* list = lv_obj_create(card);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_set_flex_grow(list, 1);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    if (items.empty()) {
        lv_obj_t* empty = lv_label_create(list);
        lv_label_set_text(empty, i18n::kWidgetNoItems);
        lv_obj_set_style_text_font(empty, &font_inter_18, 0);
        lv_obj_set_style_text_color(empty, theme::col_text_muted(), 0);
    }
    for (const auto& [id, name] : items) {
        const bool selected = std::find(cfg->entities.begin(), cfg->entities.end(), id) != cfg->entities.end();
        lv_obj_t* b = lv_button_create(list);
        lv_obj_set_size(b, LV_PCT(100), 42);
        lv_obj_set_style_bg_color(b, selected ? theme::col_btn_active() : theme::col_btn(), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, selected ? theme::col_primary() : theme::col_border(), 0);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_hor(b, 12, 0);
        lv_obj_set_style_pad_column(b, 10, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t* chk = lv_label_create(b);
        lv_label_set_text(chk, selected ? icons::kCheck : "");
        lv_obj_set_width(chk, 22);
        lv_obj_set_style_text_font(chk, &font_lucide_22, 0);
        lv_obj_set_style_text_color(chk, selected ? theme::col_primary() : theme::col_text_muted(), 0);
        lv_obj_t* lbl = lv_label_create(b);
        lv_label_set_text(lbl, name.c_str());
        lv_obj_set_flex_grow(lbl, 1);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_text(), 0);
        auto* ctx = theme::attach_ctx(b, EntityCtx{this, type, id});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<EntityCtx*>(lv_event_get_user_data(e));
            auto* tab = c->tab;
            const std::string type = c->type;
            const std::string entity_id = c->entity_id;
            const std::size_t limit = (type == "sensors") ? 2 : app::kMaxWidgetEntities;
            auto l = tab->state_.home_layout();
            bool changed = false;
            bool now_selected = false;
            for (auto& w : l.widgets) {
                if (w.type != type) continue;
                auto it = std::find(w.entities.begin(), w.entities.end(), entity_id);
                if (it != w.entities.end()) {
                    w.entities.erase(it);
                    changed = true;
                    now_selected = false;
                } else if (w.entities.size() < limit) {
                    w.entities.push_back(entity_id);
                    changed = true;
                    now_selected = true;
                }
            }
            if (!changed) return;
            tab->state_.set_home_layout(l);
            lv_obj_t* btn = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
            lv_obj_t* chk = lv_obj_get_child(btn, 0);
            if (chk) {
                lv_label_set_text(chk, now_selected ? icons::kCheck : "");
                lv_obj_set_style_text_color(chk, now_selected ? theme::col_primary() : theme::col_text_muted(), 0);
            }
            lv_obj_set_style_bg_color(btn, now_selected ? theme::col_btn_active() : theme::col_btn(), 0);
            lv_obj_set_style_border_color(btn, now_selected ? theme::col_primary() : theme::col_border(), 0);
            tab->defer([tab]() { if (tab->on_sync_ui_) tab->on_sync_ui_(); });
        }, LV_EVENT_CLICKED, ctx);
    }

    lv_obj_t* actions = theme::make_row(card, 42, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(actions, 10, 0);
    lv_obj_t* auto_btn = theme::make_button(actions, i18n::kAmbAuto, 0, 40, theme::col_btn(), &font_inter_18);
    lv_obj_set_flex_grow(auto_btn, 1);
    auto* type_ctx = theme::attach_ctx(auto_btn, WidgetTypeCtx{this, type});
    lv_obj_add_event_cb(auto_btn, [](lv_event_t* e) {
        auto* c = static_cast<WidgetTypeCtx*>(lv_event_get_user_data(e));
        auto* tab = c->tab;
        const std::string type = c->type;
        auto l = tab->state_.home_layout();
        for (auto& w : l.widgets) {
            if (w.type == type) w.entities.clear();
        }
        tab->state_.set_home_layout(l);
        tab->defer([tab]() {
            tab->close_modal();
            tab->rebuild_widget_choices();
            if (tab->on_sync_ui_) tab->on_sync_ui_();
        });
    }, LV_EVENT_CLICKED, type_ctx);
    lv_obj_t* close = theme::make_button(actions, i18n::kBack, 0, 40, theme::col_btn_active(), &font_inter_18);
    lv_obj_set_flex_grow(close, 1);
    lv_obj_add_event_cb(close, [](lv_event_t* e) {
        auto* self = static_cast<SettingsPersonalizationTab*>(lv_event_get_user_data(e));
        self->defer([self]() {
            self->close_modal();
            self->rebuild_widget_choices();
        });
    }, LV_EVENT_CLICKED, this);

    theme::backdrop_fade_in(modal_, LV_OPA_60);
}

void SettingsPersonalizationTab::close_modal() {
    if (modal_) {
        theme::backdrop_fade_out_delete(modal_);
        modal_ = nullptr;
    }
}

void SettingsPersonalizationTab::defer(std::function<void()> fn) {
    struct Ctx { std::function<void()> fn; };
    auto* ctx = new Ctx{std::move(fn)};
    if (lv_async_call([](void* p) {
            auto* c = static_cast<Ctx*>(p);
            auto f = std::move(c->fn);
            delete c;
            f();
        }, ctx) != LV_RESULT_OK) {
        delete ctx;
    }
}

void SettingsPersonalizationTab::refresh() {
    const uint32_t mask = state_.bottom_nav_hidden_mask();
    for (uint32_t bit = 1; bit <= 4; ++bit) {
        lv_obj_t* sw = nav_switches_[bit - 1];
        if (!sw) continue;
        if ((mask & (1u << bit)) == 0) lv_obj_add_state(sw, LV_STATE_CHECKED);
        else lv_obj_remove_state(sw, LV_STATE_CHECKED);
    }
    rebuild_widget_choices();
}

} // namespace ui
