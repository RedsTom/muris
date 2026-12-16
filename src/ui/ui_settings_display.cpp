#include "ui_settings_display.hpp"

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

constexpr int kTimeoutValues[] = {0, 30, 60, 300};
constexpr int kNightPctValues[] = {10, 20, 30, 50};

struct AmbianceCtx {
    app::AppState* state;
    LockScreenView* lock;
    std::array<lv_obj_t*, 3>* btns;
    AmbianceMode mode;
    std::size_t idx;
    std::function<void()>* sync_cb;
};

struct TimeoutCtx {
    app::AppState* state;
    std::array<lv_obj_t*, 4>* btns;
    int seconds;
    std::size_t idx;
};

const char* widget_type_label(const std::string& type) {
    if (type == "clock") return i18n::kWidgetClock;
    if (type == "weather") return i18n::kWidgetWeather;
    if (type == "scenes") return i18n::kWidgetScenes;
    if (type == "lights") return i18n::kWidgetLights;
    if (type == "sensors") return i18n::kWidgetSensors;
    if (type == "energy") return i18n::kWidgetEnergy;
    if (type == "alerts") return i18n::kWidgetAlerts;
    return type.c_str();
}

struct ThemeCtx { SettingsDisplayTab* tab; bool light; };
struct NavSwitchCtx { SettingsDisplayTab* tab; uint32_t bit; };
struct WidgetActionCtx { SettingsDisplayTab* tab; std::size_t idx; int action; };
struct TypeCtx { SettingsDisplayTab* tab; std::string type; };
struct EntityCtx { SettingsDisplayTab* tab; std::string type; std::string entity_id; };

const char* nav_label_for_bit(uint32_t bit) {
    switch (bit) {
        case 1: return i18n::kNavControlPanel;
        case 2: return i18n::kNavTemperatures;
        case 3: return i18n::kNavWeather;
        case 4: return i18n::kNavEnergy;
        case 5: return i18n::kNavSettings;
        default: return "";
    }
}

} // namespace

SettingsDisplayTab::SettingsDisplayTab(
    lv_obj_t* parent,
    app::AppState& state,
    platform::IBacklight& backlight,
    LockScreenView& lockscreen,
    std::function<void()> on_sync_ui
) : state_(state),
    backlight_(backlight),
    lockscreen_(lockscreen),
    on_sync_ui_(std::move(on_sync_ui)) {
    root_ = settings::make_page_root(parent, 28);
    lv_obj_set_style_pad_column(root_, 20, 0);

    build_ambiance_card();
    build_brightness_card();
    build_theme_card();
}

void SettingsDisplayTab::build_ambiance_card() {
    lv_obj_t* card = settings::make_card(root_, 16);

    theme::make_card_header(card, icons::kSun, i18n::kAmbianceCard, theme::col_amber());

    lv_obj_t* row = theme::make_row(card, 52, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 12, 0);
    struct AmbDef { const char* icon; const char* label; AmbianceMode mode; };
    const AmbDef defs[] = {
        {icons::kClock, i18n::kAmbAuto,  AmbianceMode::Auto},
        {icons::kSun,   i18n::kAmbDay,   AmbianceMode::Day},
        {icons::kMoon,  i18n::kAmbNight, AmbianceMode::Night},
    };
    for (std::size_t i = 0; i < ambiance_btns_.size(); ++i) {
        const auto& d = defs[i];
        const bool active = (state_.ambiance_mode() == static_cast<int>(d.mode));
        lv_obj_t* b = theme::make_icon_button(
            row, d.icon, d.label, 0, 48,
            active ? theme::col_btn_active() : theme::col_btn()
        );
        lv_obj_set_flex_grow(b, 1);
        ambiance_btns_[i] = b;
        auto* ctx = theme::attach_ctx(
            b, AmbianceCtx{&state_, &lockscreen_, &ambiance_btns_, d.mode, i, &on_sync_ui_}
        );
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<AmbianceCtx*>(lv_event_get_user_data(e));
            c->lock->set_ambiance(c->mode);
            c->state->set_ambiance_mode(static_cast<int>(c->mode));
            settings::set_selected(c->btns->data(), c->btns->size(), c->idx);
            if (*c->sync_cb) (*c->sync_cb)();
        }, LV_EVENT_CLICKED, ctx);
    }
}

void SettingsDisplayTab::build_brightness_card() {
    lv_obj_t* card = settings::make_card(root_, 16);

    lv_obj_t* hdr = theme::make_row(card, 32, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t* title_row = theme::make_card_header(hdr, icons::kSun, i18n::kBrightnessCard);
    lv_obj_set_width(title_row, LV_SIZE_CONTENT);

    lbl_brightness_ = lv_label_create(hdr);
    char b_buf[16];
    std::snprintf(b_buf, sizeof(b_buf), "%d%%", state_.brightness());
    lv_label_set_text(lbl_brightness_, b_buf);
    lv_obj_set_style_text_font(lbl_brightness_, &font_inter_24, 0);
    lv_obj_set_style_text_color(lbl_brightness_, theme::col_primary(), 0);

    slider_ = lv_slider_create(card);
    lv_obj_set_width(slider_, LV_PCT(100));
    lv_obj_set_height(slider_, 18);
    lv_slider_set_range(slider_, 10, 100);
    lv_slider_set_value(slider_, state_.brightness(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider_, theme::col_surface_alt(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider_, theme::col_primary(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider_, theme::col_text(), LV_PART_KNOB);
    lv_obj_add_event_cb(slider_, [](lv_event_t* e) {
        auto* self = static_cast<SettingsDisplayTab*>(lv_event_get_user_data(e));
        auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
        const int val = lv_slider_get_value(s);
        self->backlight_.set_brightness(static_cast<uint8_t>(val));
        self->state_.set_brightness(val);
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d%%", val);
        lv_label_set_text(self->lbl_brightness_, buf);
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* row_to = theme::make_row(card, 46, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row_to, 10, 0);
    struct TimeoutDef { const char* label; int seconds; };
    const TimeoutDef to_defs[] = {
        {i18n::kNever,    kTimeoutValues[0]},
        {i18n::kSleep30s, kTimeoutValues[1]},
        {i18n::kSleep1m,  kTimeoutValues[2]},
        {i18n::kSleep5m,  kTimeoutValues[3]},
    };
    for (std::size_t i = 0; i < timeout_btns_.size(); ++i) {
        const bool active = (state_.sleep_timeout_sec() == to_defs[i].seconds);
        lv_obj_t* b = theme::make_button(
            row_to, to_defs[i].label, 0, 42,
            active ? theme::col_btn_active() : theme::col_btn()
        );
        lv_obj_set_flex_grow(b, 1);
        timeout_btns_[i] = b;
        auto* ctx = theme::attach_ctx(b, TimeoutCtx{&state_, &timeout_btns_, to_defs[i].seconds, i});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<TimeoutCtx*>(lv_event_get_user_data(e));
            c->state->set_sleep_timeout_sec(c->seconds);
            settings::set_selected(c->btns->data(), c->btns->size(), c->idx);
        }, LV_EVENT_CLICKED, ctx);
    }

    // Auto night mode brightness row (22h-7h)
    lv_obj_t* night_row = theme::make_row(card, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(night_row, 14, 0);

    lv_obj_t* night_left = theme::make_row(night_row, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_width(night_left, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(night_left, 12, 0);

    sw_night_ = lv_switch_create(night_left);
    theme::style_switch(sw_night_);
    if (state_.night_mode_enabled()) lv_obj_add_state(sw_night_, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw_night_, [](lv_event_t* e) {
        auto* self = static_cast<SettingsDisplayTab*>(lv_event_get_user_data(e));
        auto* s = static_cast<lv_obj_t*>(lv_event_get_target(e));
        self->state_.set_night_mode(lv_obj_has_state(s, LV_STATE_CHECKED), self->state_.night_brightness());
        self->update_night_label();
    }, LV_EVENT_VALUE_CHANGED, this);

    lbl_night_mode_ = lv_label_create(night_left);
    lv_obj_set_style_text_font(lbl_night_mode_, &font_inter_18, 0);
    lv_obj_set_style_text_color(lbl_night_mode_, theme::col_text(), 0);
    update_night_label();

    lv_obj_t* night_pcts = theme::make_row(night_row, 38, LV_FLEX_ALIGN_START);
    lv_obj_set_width(night_pcts, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(night_pcts, 8, 0);

    struct NightPctCtx { SettingsDisplayTab* tab; int pct; std::size_t idx; };
    for (std::size_t i = 0; i < night_pct_btns_.size(); ++i) {
        char pbuf[8];
        std::snprintf(pbuf, sizeof(pbuf), "%d%%", kNightPctValues[i]);
        const bool active = (state_.night_brightness() == kNightPctValues[i]);
        lv_obj_t* nb = theme::make_button(
            night_pcts, pbuf, 68, 36, active ? theme::col_btn_active() : theme::col_btn(), &font_inter_18);
        night_pct_btns_[i] = nb;
        auto* nctx = theme::attach_ctx(nb, NightPctCtx{this, kNightPctValues[i], i});
        lv_obj_add_event_cb(nb, [](lv_event_t* e) {
            auto* c = static_cast<NightPctCtx*>(lv_event_get_user_data(e));
            c->tab->state_.set_night_mode(c->tab->state_.night_mode_enabled(), c->pct);
            c->tab->update_night_label();
            settings::set_selected(c->tab->night_pct_btns_.data(), c->tab->night_pct_btns_.size(), c->idx);
        }, LV_EVENT_CLICKED, nctx);
    }
}

void SettingsDisplayTab::build_theme_card() {
    lv_obj_t* card = settings::make_card(root_, 16);
    theme::make_card_header(card, icons::kPalette, i18n::kThemeCard, theme::col_primary());

    lv_obj_t* row = theme::make_row(card, 46, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 10, 0);
    const char* labels[2] = {i18n::kThemeDark, i18n::kThemeLight};
    for (int i = 0; i < 2; ++i) {
        lv_obj_t* b = theme::make_button(row, labels[i], 0, 42,
            (state_.light_theme() == (i == 1)) ? theme::col_btn_active() : theme::col_btn());
        lv_obj_set_flex_grow(b, 1);
        theme_btns_[static_cast<std::size_t>(i)] = b;
        auto* ctx = theme::attach_ctx(b, ThemeCtx{this, i == 1});
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* c = static_cast<ThemeCtx*>(lv_event_get_user_data(e));
            c->tab->state_.set_light_theme(c->light);
        }, LV_EVENT_CLICKED, ctx);
    }
}

void SettingsDisplayTab::update_night_label() {
    if (!lbl_night_mode_) return;
    char buf[64];
    std::snprintf(buf, sizeof(buf), i18n::kNightModeLabel, state_.night_brightness());
    lv_label_set_text(lbl_night_mode_, buf);
}

void SettingsDisplayTab::refresh() {
    for (int i = 0; i < 2; ++i) {
        if (theme_btns_[static_cast<std::size_t>(i)]) {
            lv_obj_set_style_bg_color(theme_btns_[static_cast<std::size_t>(i)],
                (state_.light_theme() == (i == 1)) ? theme::col_btn_active() : theme::col_btn(), 0);
        }
    }
    if (lbl_brightness_) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d%%", state_.brightness());
        lv_label_set_text(lbl_brightness_, buf);
    }
    if (slider_) {
        lv_slider_set_value(slider_, state_.brightness(), LV_ANIM_OFF);
    }
    settings::set_selected(
        ambiance_btns_.data(), ambiance_btns_.size(),
        static_cast<std::size_t>(state_.ambiance_mode() < 0 ? 0 : (state_.ambiance_mode() > 2 ? 2 : state_.ambiance_mode()))
    );
    for (std::size_t i = 0; i < timeout_btns_.size(); ++i) {
        if (state_.sleep_timeout_sec() == kTimeoutValues[i]) {
            settings::set_selected(timeout_btns_.data(), timeout_btns_.size(), i);
            break;
        }
    }
    if (sw_night_) {
        if (state_.night_mode_enabled()) lv_obj_add_state(sw_night_, LV_STATE_CHECKED);
        else lv_obj_remove_state(sw_night_, LV_STATE_CHECKED);
    }
    for (std::size_t i = 0; i < night_pct_btns_.size(); ++i) {
        if (state_.night_brightness() == kNightPctValues[i]) {
            settings::set_selected(night_pct_btns_.data(), night_pct_btns_.size(), i);
            break;
        }
    }
    update_night_label();
}

} // namespace ui
