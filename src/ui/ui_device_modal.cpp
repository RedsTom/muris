#include "ui_device_modal.hpp"

#include "../app/i18n.hpp"
#include "assets/ui_fonts.h"
#include "ui_theme.hpp"

namespace ui {

DeviceDetailModal::DeviceDetailModal(lv_obj_t* parent, app::AppState& state) : state_(state) {
    overlay_ = theme::make_backdrop(parent);
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(overlay_, [](lv_event_t* e) {
        auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
        if (self) self->overlay_ = nullptr;
    }, LV_EVENT_DELETE, this);
    lv_obj_add_event_cb(overlay_, [](lv_event_t* e) {
        auto* self = static_cast<DeviceDetailModal*>(lv_event_get_user_data(e));
        if (lv_event_get_target(e) == self->overlay_) {
            self->close();
        }
    }, LV_EVENT_CLICKED, this);

    dialog_ = lv_obj_create(overlay_);
    theme::style_card(dialog_);
    lv_obj_set_style_radius(dialog_, 20, 0);
    lv_obj_set_width(dialog_, 560);
    lv_obj_set_height(dialog_, LV_SIZE_CONTENT);
    lv_obj_center(dialog_);
    lv_obj_set_style_pad_all(dialog_, 24, 0);
    lv_obj_set_flex_flow(dialog_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(dialog_, 18, 0);
    lv_obj_add_flag(dialog_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(dialog_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* header = theme::make_row(dialog_, LV_SIZE_CONTENT, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(header, 12, 0);
    // Top-align the header so the close button's top matches the title's top.
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* title_wrap = theme::make_row(header, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(title_wrap, 12, 0);
    lv_obj_set_flex_grow(title_wrap, 1);

    icon_lbl_ = lv_label_create(title_wrap);
    lv_obj_set_style_text_font(icon_lbl_, &font_lucide_22, 0);
    lv_obj_set_style_text_color(icon_lbl_, theme::col_primary(), 0);

    lv_obj_t* text_col = theme::make_col(title_wrap, 2, LV_FLEX_ALIGN_START);
    lv_obj_set_flex_grow(text_col, 1);

    title_lbl_ = lv_label_create(text_col);
    lv_obj_set_style_text_font(title_lbl_, &font_inter_24, 0);
    lv_obj_set_style_text_color(title_lbl_, theme::col_text(), 0);
    lv_label_set_long_mode(title_lbl_, LV_LABEL_LONG_DOT);
    lv_obj_set_width(title_lbl_, LV_PCT(100));

    subtitle_lbl_ = lv_label_create(text_col);
    lv_obj_set_style_text_font(subtitle_lbl_, &font_inter_18, 0);
    lv_obj_set_style_text_color(subtitle_lbl_, theme::col_text_muted(), 0);

    lv_obj_t* close_btn = theme::make_close_button(header);
    lv_obj_add_event_cb(close_btn, [](lv_event_t* e) {
        static_cast<DeviceDetailModal*>(lv_event_get_user_data(e))->close();
    }, LV_EVENT_CLICKED, this);

    body_ = lv_obj_create(dialog_);
    lv_obj_set_width(body_, LV_PCT(100));
    lv_obj_set_height(body_, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(body_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(body_, 0, 0);
    lv_obj_set_style_pad_all(body_, 0, 0);
    lv_obj_set_flex_flow(body_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body_, 14, 0);
    lv_obj_remove_flag(body_, LV_OBJ_FLAG_SCROLLABLE);
}

DeviceDetailModal::~DeviceDetailModal() {
    close_deferred_.cancel();
    active_body_.reset();
    if (overlay_) {
        lv_obj_delete(overlay_);
        overlay_ = nullptr;
    }
}

bool DeviceDetailModal::is_open() const {
    return overlay_ && !lv_obj_has_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
}

void DeviceDetailModal::close() {
    if (!overlay_ || lv_obj_has_flag(overlay_, LV_OBJ_FLAG_HIDDEN)) return;
    theme::backdrop_fade_out(overlay_);
    close_deferred_.schedule([this] {
        active_body_.reset();
        if (body_) lv_obj_clean(body_);
    }, theme::kBackdropFadeMs + 40);
}

void DeviceDetailModal::begin_open(
    const char* icon,
    lv_color_t icon_color,
    const std::string& title,
    const std::string& subtitle
) {
    ++body_generation_;
    close_deferred_.cancel();
    active_body_.reset();
    lv_obj_clean(body_);

    lv_label_set_text(icon_lbl_, icon);
    lv_obj_set_style_text_color(icon_lbl_, icon_color, 0);
    lv_label_set_text(title_lbl_, title.c_str());
    lv_label_set_text(subtitle_lbl_, subtitle.c_str());

    theme::backdrop_fade_in(overlay_);
}

void DeviceDetailModal::open_light(const std::string& entity_id) {
    const auto* l = state_.find_light(entity_id);
    if (!l) return;
    const char* ico = (l->domain == "light") ? icons::kSun : icons::kBolt;
    begin_open(ico, l->is_on ? theme::col_amber() : theme::col_text_muted(), l->name, state_.area_name(l->area_id));
    active_body_ = make_light_modal_body(body_, state_, entity_id);
    sync();
}

void DeviceDetailModal::open_cover(const std::string& entity_id) {
    const auto* c = state_.find_cover(entity_id);
    if (!c) return;
    begin_open(icons::kBlinds, theme::col_primary(), c->name, state_.area_name(c->area_id));
    active_body_ = make_cover_modal_body(body_, state_, entity_id);
    sync();
}

void DeviceDetailModal::open_climate(const std::string& entity_id) {
    const auto* cl = state_.find_climate(entity_id);
    if (!cl) return;
    begin_open(icons::kThermometer, theme::col_amber(), cl->name, state_.area_name(cl->area_id));
    active_body_ = make_climate_modal_body(body_, state_, entity_id);
    sync();
}

void DeviceDetailModal::open_alarm_pin(const std::string& entity_id) {
    const auto* a = state_.find_alarm(entity_id);
    if (!a) return;
    begin_open(icons::kShield, theme::col_green(), a->name, i18n::kAlarmEnterPin);
    active_body_ = make_alarm_modal_body(body_, state_, entity_id, [this]() { close(); });
}

void DeviceDetailModal::open_pin_prompt(
    const char* icon,
    lv_color_t icon_color,
    const std::string& title,
    const std::string& subtitle,
    std::function<bool(const std::string&)> on_submit,
    const char* confirm_subtitle,
    const char* error_text
) {
    begin_open(icon, icon_color, title, subtitle);
    const uint32_t gen = body_generation_;
    active_body_ = make_pin_prompt_modal_body(
        body_,
        std::move(on_submit),
        // Close only if no newer prompt replaced this one (e.g. verify PIN then new PIN).
        [this, gen]() { if (body_generation_ == gen) close(); },
        [this](const char* text) { if (subtitle_lbl_) lv_label_set_text(subtitle_lbl_, text); },
        subtitle.c_str(),
        confirm_subtitle,
        error_text
    );
}

void DeviceDetailModal::open_vacuum(const std::string& entity_id) {
    const auto* v = state_.find_vacuum(entity_id);
    if (!v) return;
    begin_open(icons::kBot, theme::col_primary(), v->name, state_.area_name(v->area_id));
    active_body_ = make_vacuum_modal_body(body_, state_, entity_id, [this]() { close(); });
    sync();
}

void DeviceDetailModal::open_history(const std::string& entity_id) {
    const auto* s = state_.find_temp_or_humidity_sensor(entity_id);
    if (!s) return;
    const bool is_hum = (s->kind == app::SensorKind::Humidity);
    const char* ico = is_hum ? icons::kDroplet : icons::kThermometer;
    const lv_color_t col = is_hum ? theme::col_primary() : theme::col_amber();
    state_.request_sensor_history(entity_id);
    begin_open(ico, col, s->name, i18n::kHistoryTitle);
    active_body_ = make_history_modal_body(body_, state_, entity_id);
    sync();
}

void DeviceDetailModal::sync() {
    if (!is_open() || !active_body_) return;
    active_body_->sync(icon_lbl_);
}

} // namespace ui
