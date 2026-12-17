#include "ui_lockscreen.hpp"

#include "../app/i18n.hpp"
#include "../app/json_helpers.hpp"
#include "assets/ui_fonts.h"
#include "assets/ui_images.h"
#include "ui_theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace ui {
namespace {

constexpr lv_coord_t kMountainsY = 325;
constexpr lv_coord_t kMountainsPadTop = 32;
constexpr lv_coord_t kHeaderPadHor = 96;
constexpr lv_coord_t kHeaderPadTop = 120;
constexpr lv_coord_t kHeaderPadBottom = 36;
constexpr lv_coord_t kSnowLayerH = 560;
constexpr int16_t kSnowResetY = 545;
constexpr uint32_t kFxTickMs = 16;
constexpr int16_t kRainPad = 2;
constexpr double kTwoPi = 6.28318530717958647692;

lv_color_t star_color_for(uint8_t idx) {
    switch (idx) {
        case 1: return lv_color_hex(0xCFE4FF);  // cool blue-white
        case 2: return lv_color_hex(0xFFF3C4);  // pale gold
        default: return lv_color_hex(0xF8FAFC); // crisp white
    }
}

template <typename StarT>
lv_area_t star_area(int16_t ox, int16_t oy, const StarT& s) {
    if (s.sparkle) {
        const int16_t arm = static_cast<int16_t>(s.size);
        return {
            static_cast<int32_t>(ox + s.x - arm),
            static_cast<int32_t>(oy + s.y - arm),
            static_cast<int32_t>(ox + s.x + arm),
            static_cast<int32_t>(oy + s.y + arm),
        };
    }
    const int16_t r_lo = static_cast<int16_t>(s.size / 2);
    const int16_t r_hi = static_cast<int16_t>(s.size - 1 - r_lo);
    return {
        static_cast<int32_t>(ox + s.x - r_lo),
        static_cast<int32_t>(oy + s.y - r_lo),
        static_cast<int32_t>(ox + s.x + r_hi),
        static_cast<int32_t>(oy + s.y + r_hi),
    };
}

lv_area_t rain_drop_area(int16_t ox, int16_t oy, int16_t x, int16_t y, int16_t dx, int16_t len) {
    return {
        static_cast<int32_t>(ox + x - dx - kRainPad),
        static_cast<int32_t>(oy + y - kRainPad),
        static_cast<int32_t>(ox + x + kRainPad),
        static_cast<int32_t>(oy + y + len + kRainPad),
    };
}

bool is_stormy(app::WeatherCondition cond) {
    return cond == app::WeatherCondition::Rainy ||
           cond == app::WeatherCondition::RainThunder ||
           cond == app::WeatherCondition::Snowy;
}

lv_color_t sky_color_for(bool night, app::WeatherCondition cond) {
    const bool stormy = is_stormy(cond);
    if (night) return stormy ? theme::col_sky_night_storm() : theme::col_sky_night_sun();
    return stormy ? theme::col_sky_day_storm() : theme::col_sky_day_sun();
}

} // namespace

LockScreenView::LockScreenView(lv_obj_t* parent, app::AppState& state) : state_(&state) {
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, theme::kScreenWidth, theme::kScreenHeight);
    lv_obj_set_pos(root_, 0, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_radius(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    sky_color_ = theme::col_sky_night_sun();
    build_night_sky_layer();
    build_sun_layer();
    build_rain_layer();
    build_snow_layer();

    img_mountains_ = lv_image_create(root_);
    lv_image_set_src(img_mountains_, &img_mountains_day);
    lv_obj_set_pos(img_mountains_, 0, kMountainsY - kMountainsPadTop);

    // Clouds drift in front of the mountains, behind the header content.
    build_cloud_layer();

    build_header();

    fx_timer_ = lv_timer_create([](lv_timer_t* t) {
        static_cast<LockScreenView*>(lv_timer_get_user_data(t))->step_fx();
    }, kFxTickMs, this);
    lv_timer_pause(fx_timer_);

    sync(state);
}

LockScreenView::~LockScreenView() {
    if (fx_timer_) {
        lv_timer_delete(fx_timer_);
        fx_timer_ = nullptr;
    }
}

void LockScreenView::build_header() {
    header_ = lv_obj_create(root_);
    lv_obj_set_size(header_, theme::kScreenWidth, LV_SIZE_CONTENT);
    lv_obj_set_pos(header_, 0, 0);
    lv_obj_set_style_bg_opa(header_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header_, 0, 0);
    lv_obj_set_style_pad_hor(header_, kHeaderPadHor, 0);
    lv_obj_set_style_pad_top(header_, kHeaderPadTop, 0);
    lv_obj_set_style_pad_bottom(header_, kHeaderPadBottom, 0);
    lv_obj_set_flex_flow(header_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(header_, LV_OBJ_FLAG_SCROLLABLE);

    dt_col_ = theme::make_col(header_, 4, LV_FLEX_ALIGN_START);

    lbl_date_ = lv_label_create(dt_col_);
    lv_obj_set_style_text_font(lbl_date_, &font_inter_48, 0);
    lv_obj_set_style_text_color(lbl_date_, theme::col_on_sky(), 0);

    lbl_time_ = lv_label_create(dt_col_);
    lv_obj_set_style_text_font(lbl_time_, &font_inter_128, 0);
    lv_obj_set_style_text_color(lbl_time_, theme::col_on_sky(), 0);

    // Single translucent widget slot where the weather used to be.
    widget_slot_ = lv_obj_create(header_);
    lv_obj_set_size(widget_slot_, 430, 158);
    lv_obj_set_style_bg_opa(widget_slot_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(widget_slot_, 0, 0);
    lv_obj_set_style_radius(widget_slot_, 0, 0);
    lv_obj_set_style_pad_all(widget_slot_, 0, 0);
    lv_obj_set_style_pad_row(widget_slot_, 8, 0);
    lv_obj_set_style_pad_column(widget_slot_, 14, 0);
    lv_obj_set_flex_flow(widget_slot_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(widget_slot_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(widget_slot_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(widget_slot_, LV_OBJ_FLAG_HIDDEN);
}

void LockScreenView::build_night_sky_layer() {
    night_sky_layer_ = lv_obj_create(root_);
    lv_obj_set_size(night_sky_layer_, theme::kScreenWidth, kSnowLayerH);
    lv_obj_set_pos(night_sky_layer_, 0, 0);
    lv_obj_set_style_bg_opa(night_sky_layer_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(night_sky_layer_, 0, 0);
    lv_obj_set_style_pad_all(night_sky_layer_, 0, 0);
    lv_obj_remove_flag(night_sky_layer_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_add_flag(night_sky_layer_, LV_OBJ_FLAG_HIDDEN);

    star_count_ = 0;
    std::size_t twinkle_count = 0;

    auto add_star = [&](const Star& s) {
        if (star_count_ >= kMaxStars) return;
        stars_[star_count_++] = s;
        if (s.twinkles) ++twinkle_count;
    };

    // Two dedicated sparkle stars framing the crescent moon.
    const Star moon_star_1{
        static_cast<int16_t>(kMoonCx + 42),
        static_cast<int16_t>(kMoonCy - 26),
        5, 2, true, true, 200, 55, 200, 0, 16000
    };
    const Star moon_star_2{
        static_cast<int16_t>(kMoonCx - 44),
        static_cast<int16_t>(kMoonCy + 28),
        4, 0, true, true, 185, 65, 185, 24000, 19000
    };
    add_star(moon_star_1);
    add_star(moon_star_2);

    uint32_t seed = 20261217u;
    auto next_rand = [&seed]() -> uint32_t {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 16;
    };

    auto dist_sq = [](int32_t x1, int32_t y1, int32_t x2, int32_t y2) -> int32_t {
        const int32_t dx = x1 - x2;
        const int32_t dy = y1 - y2;
        return dx * dx + dy * dy;
    };

    static constexpr int kCols = 11;
    static constexpr int kRows = 5;
    static constexpr int16_t kGridX0 = 18;
    static constexpr int16_t kGridY0 = 56;
    static constexpr int16_t kCellW = 113;
    static constexpr int16_t kCellH = 88;
    static constexpr std::size_t kMaxTwinkles = 16;
    static constexpr int kMaxGridSparkles = 7;
    int grid_sparkles = 0;

    for (int r = 0; r < kRows && star_count_ < kMaxStars; ++r) {
        for (int c = 0; c < kCols && star_count_ < kMaxStars; ++c) {
            const int16_t x = static_cast<int16_t>(kGridX0 + c * kCellW + 10 + static_cast<int>(next_rand() % (kCellW - 20)));
            const int16_t y = static_cast<int16_t>(kGridY0 + r * kCellH + 8 + static_cast<int>(next_rand() % (kCellH - 16)));

            // Keep stars clear of the moon disc, cutout, and framing sparkles.
            if (dist_sq(x, y, kMoonCx, kMoonCy) < 62 * 62) continue;
            if (dist_sq(x, y, kMoonCx + kMoonCutoutDx, kMoonCy + kMoonCutoutDy) < 36 * 36) continue;
            if (dist_sq(x, y, moon_star_1.x, moon_star_1.y) < 20 * 20) continue;
            if (dist_sq(x, y, moon_star_2.x, moon_star_2.y) < 20 * 20) continue;

            const uint32_t color_roll = next_rand() % 100;
            const uint8_t color_idx = (color_roll < 65) ? 0 : (color_roll < 85 ? 1 : 2);

            const bool want_sparkle = (grid_sparkles < kMaxGridSparkles) && (((r * 3 + c) % 8) == 2);
            if (want_sparkle) ++grid_sparkles;

            const uint8_t size = want_sparkle
                ? static_cast<uint8_t>(4 + (next_rand() % 2))
                : static_cast<uint8_t>(2 + (next_rand() % 3));

            const bool want_twinkle = (twinkle_count < kMaxTwinkles) && (want_sparkle || (next_rand() % 5 == 0));
            const lv_opa_t base_opa = static_cast<lv_opa_t>(125 + (next_rand() % 91));
            const lv_opa_t amp_opa = want_twinkle ? static_cast<lv_opa_t>(45 + (next_rand() % 36)) : 0;
            const uint16_t phase = static_cast<uint16_t>(next_rand());
            const uint16_t speed = want_twinkle ? static_cast<uint16_t>(12000 + (next_rand() % 14001)) : 0;

            add_star(Star{
                x, y, size, color_idx, want_sparkle, want_twinkle,
                base_opa, amp_opa, base_opa, phase, speed
            });
        }
    }

    lv_obj_add_event_cb(night_sky_layer_, [](lv_event_t* e) {
        static_cast<LockScreenView*>(lv_event_get_user_data(e))->draw_night_sky_layer(e);
    }, LV_EVENT_DRAW_MAIN, this);
}

void LockScreenView::draw_night_sky_layer(lv_event_t* e) {
    if (!night_sky_active_) return;
    lv_layer_t* layer = lv_event_get_layer(e);
    if (!layer) return;

    lv_area_t coords;
    lv_obj_get_coords(night_sky_layer_, &coords);
    const int16_t ox = static_cast<int16_t>(coords.x1);
    const int16_t oy = static_cast<int16_t>(coords.y1);
    const lv_area_t& clip = layer->_clip_area;

    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.border_width = 0;

    // 1. Stars (drawn before the moon)
    for (std::size_t i = 0; i < star_count_; ++i) {
        const auto& s = stars_[i];
        const lv_area_t box = star_area(ox, oy, s);
        if (box.x2 < clip.x1 || box.x1 > clip.x2 || box.y2 < clip.y1 || box.y1 > clip.y2) {
            continue;
        }
        dsc.bg_color = star_color_for(s.color_idx);
        if (!s.sparkle) {
            dsc.radius = LV_RADIUS_CIRCLE;
            dsc.bg_opa = s.opa;
            lv_draw_rect(layer, &dsc, &box);
        } else {
            const int32_t cx = ox + s.x;
            const int32_t cy = oy + s.y;
            const int32_t arm = s.size;
            dsc.radius = 0;
            dsc.bg_opa = static_cast<lv_opa_t>((static_cast<int>(s.opa) * 3) / 4);
            const lv_area_t hbar{cx - arm, cy, cx + arm, cy};
            const lv_area_t vbar{cx, cy - arm, cx, cy + arm};
            lv_draw_rect(layer, &dsc, &hbar);
            lv_draw_rect(layer, &dsc, &vbar);

            dsc.radius = LV_RADIUS_CIRCLE;
            dsc.bg_opa = s.opa;
            const lv_area_t core{cx - 1, cy - 1, cx + 1, cy + 1};
            lv_draw_rect(layer, &dsc, &core);
        }
    }

    // 2. Crescent moon
    const lv_area_t moon_disc{
        static_cast<int32_t>(ox + kMoonCx - kMoonRadius),
        static_cast<int32_t>(oy + kMoonCy - kMoonRadius),
        static_cast<int32_t>(ox + kMoonCx + kMoonRadius - 1),
        static_cast<int32_t>(oy + kMoonCy + kMoonRadius - 1),
    };
    const lv_area_t moon_cutout{
        static_cast<int32_t>(ox + kMoonCx + kMoonCutoutDx - kMoonCutoutRadius),
        static_cast<int32_t>(oy + kMoonCy + kMoonCutoutDy - kMoonCutoutRadius),
        static_cast<int32_t>(ox + kMoonCx + kMoonCutoutDx + kMoonCutoutRadius - 1),
        static_cast<int32_t>(oy + kMoonCy + kMoonCutoutDy + kMoonCutoutRadius - 1),
    };
    const lv_area_t moon_union{
        std::min(moon_disc.x1, moon_cutout.x1),
        std::min(moon_disc.y1, moon_cutout.y1),
        std::max(moon_disc.x2, moon_cutout.x2),
        std::max(moon_disc.y2, moon_cutout.y2),
    };
    if (moon_union.x2 < clip.x1 || moon_union.x1 > clip.x2 ||
        moon_union.y2 < clip.y1 || moon_union.y1 > clip.y2) {
        return;
    }

    dsc.radius = LV_RADIUS_CIRCLE;
    dsc.bg_color = lv_color_hex(0xFFF3C4);
    dsc.bg_opa = LV_OPA_COVER;
    lv_draw_rect(layer, &dsc, &moon_disc);

    // Subtle craters inside the crescent belly
    struct Crater { int16_t dx; int16_t dy; int16_t size; };
    static constexpr Crater kCraters[] = {
        {-15,  6, 6},
        { -7, 17, 4},
        {-19, -5, 4},
    };
    dsc.bg_color = lv_color_hex(0xE8D494);
    dsc.bg_opa = 115;
    for (const auto& cr : kCraters) {
        const int16_t r_lo = static_cast<int16_t>(cr.size / 2);
        const int16_t r_hi = static_cast<int16_t>(cr.size - 1 - r_lo);
        const lv_area_t cbox{
            static_cast<int32_t>(ox + kMoonCx + cr.dx - r_lo),
            static_cast<int32_t>(oy + kMoonCy + cr.dy - r_lo),
            static_cast<int32_t>(ox + kMoonCx + cr.dx + r_hi),
            static_cast<int32_t>(oy + kMoonCy + cr.dy + r_hi),
        };
        lv_draw_rect(layer, &dsc, &cbox);
    }

    // Sky-colored cutout circle to carve the crescent
    dsc.bg_color = sky_color_;
    dsc.bg_opa = LV_OPA_COVER;
    lv_draw_rect(layer, &dsc, &moon_cutout);
}

void LockScreenView::build_sun_layer() {
    sun_layer_ = lv_obj_create(root_);
    lv_obj_set_size(sun_layer_, theme::kScreenWidth, kSnowLayerH);
    lv_obj_set_pos(sun_layer_, 0, 0);
    lv_obj_set_style_bg_opa(sun_layer_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sun_layer_, 0, 0);
    lv_obj_set_style_pad_all(sun_layer_, 0, 0);
    lv_obj_remove_flag(sun_layer_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_add_flag(sun_layer_, LV_OBJ_FLAG_HIDDEN);

    sun_disc_ = lv_obj_create(sun_layer_);
    lv_obj_set_size(sun_disc_, 48, 48);
    lv_obj_set_pos(sun_disc_, kSunCx - 24, kSunCy - 24);
    lv_obj_set_style_radius(sun_disc_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(sun_disc_, lv_color_hex(0xFFD95A), 0);
    lv_obj_set_style_bg_opa(sun_disc_, 235, 0);
    lv_obj_set_style_border_width(sun_disc_, 0, 0);
    lv_obj_remove_flag(sun_disc_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));

    lv_obj_add_event_cb(sun_layer_, [](lv_event_t* e) {
        static_cast<LockScreenView*>(lv_event_get_user_data(e))->draw_sun_layer(e);
    }, LV_EVENT_DRAW_MAIN, this);
}

void LockScreenView::draw_sun_layer(lv_event_t* e) {
    if (!sun_active_) return;
    lv_layer_t* layer = lv_event_get_layer(e);
    if (!layer) return;

    lv_area_t coords;
    lv_obj_get_coords(sun_layer_, &coords);
    const double ox = static_cast<double>(coords.x1 + kSunCx);
    const double oy = static_cast<double>(coords.y1 + kSunCy);

    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = lv_color_hex(0xFFE27A);
    dsc.opa = 220;
    dsc.width = 5;
    dsc.round_start = 1;
    dsc.round_end = 1;

    const double base_ang = sun_angle_ / 10.0 * 3.14159265358979323846 / 180.0;
    for (std::size_t i = 0; i < kSunRayCount; ++i) {
        const double a = base_ang + static_cast<double>(i) * (3.14159265358979323846 / 4.0);
        const double s = std::sin(a);
        const double c = std::cos(a);
        dsc.p1.x = static_cast<lv_value_precise_t>(ox + s * 37.0);
        dsc.p1.y = static_cast<lv_value_precise_t>(oy - c * 37.0);
        dsc.p2.x = static_cast<lv_value_precise_t>(ox + s * 55.0);
        dsc.p2.y = static_cast<lv_value_precise_t>(oy - c * 55.0);
        lv_draw_line(layer, &dsc);
    }
}

void LockScreenView::build_cloud_layer() {
    cloud_layer_ = lv_obj_create(root_);
    lv_obj_set_size(cloud_layer_, theme::kScreenWidth, kSnowLayerH);
    lv_obj_set_pos(cloud_layer_, 0, 0);
    lv_obj_set_style_bg_opa(cloud_layer_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cloud_layer_, 0, 0);
    lv_obj_set_style_pad_all(cloud_layer_, 0, 0);
    lv_obj_remove_flag(cloud_layer_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_add_flag(cloud_layer_, LV_OBJ_FLAG_HIDDEN);

    uint32_t seed = 1337u;
    auto next_rand = [&seed]() -> uint32_t {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 16;
    };

    static constexpr int16_t ys[kCloudCount] = {84, 154, 232, 329, 435};
    static constexpr int16_t scales[kCloudCount] = {82, 95, 118, 130, 105};
    const int16_t min_cloud_top = static_cast<int16_t>(theme::kTopbarHeight + 32);
    for (std::size_t i = 0; i < kCloudCount; ++i) {
        auto& c = clouds_[i];
        c.y = std::max(ys[i], min_cloud_top);
        c.w = static_cast<int16_t>((190 * scales[i]) / 100);
        c.h = static_cast<int16_t>((76 * scales[i]) / 100);
        const int32_t slot = static_cast<int32_t>(i) * (theme::kScreenWidth / kCloudCount);
        c.x_milli = (slot + static_cast<int32_t>(next_rand() % 170) - 40) * 1000;
        // 20..32 px/s so the slow drift advances about one pixel every one or two
        // 16 ms frames instead of jumping once every ~150 ms.
        c.speed_milli = 20000 + static_cast<int32_t>(next_rand() % 12000);
        c.last_x = static_cast<int16_t>(c.x_milli / 1000);
        c.root = lv_image_create(cloud_layer_);
        lv_image_set_src(c.root, &img_cloud);
        lv_obj_set_size(c.root, c.w, c.h);
        lv_image_set_inner_align(c.root, LV_IMAGE_ALIGN_STRETCH);
        lv_obj_set_pos(c.root, c.last_x, c.y);
        lv_obj_remove_flag(c.root, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_opa(c.root, static_cast<lv_opa_t>(112 + (next_rand() % 40)), 0);
    }
}

void LockScreenView::build_rain_layer() {
    rain_layer_ = lv_obj_create(root_);
    lv_obj_set_size(rain_layer_, theme::kScreenWidth, kSnowLayerH);
    lv_obj_set_pos(rain_layer_, 0, 0);
    lv_obj_set_style_bg_opa(rain_layer_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rain_layer_, 0, 0);
    lv_obj_set_style_pad_all(rain_layer_, 0, 0);
    lv_obj_remove_flag(rain_layer_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_add_flag(rain_layer_, LV_OBJ_FLAG_HIDDEN);

    uint32_t seed = 9001u;
    auto next_rand = [&seed]() -> uint32_t {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 16;
    };

    const int32_t slot_w = theme::kScreenWidth / static_cast<int32_t>(kRainDropCount);
    for (std::size_t i = 0; i < kRainDropCount; ++i) {
        auto& r = raindrops_[i];
        r.len = static_cast<int16_t>(16 + (next_rand() % 14));
        r.dx = static_cast<int16_t>((r.len + 2) / 5);
        r.opa = static_cast<lv_opa_t>(85 + (next_rand() % 90));
        const int32_t base_x = static_cast<int32_t>(i) * slot_w + static_cast<int32_t>(next_rand() % static_cast<uint32_t>(slot_w));
        r.x = static_cast<int16_t>(std::clamp<int32_t>(base_x, 12, theme::kScreenWidth - 12));
        r.y = static_cast<int16_t>(next_rand() % (kSnowResetY - 5));
        r.x_milli = static_cast<int32_t>(r.x) * 1000;
        r.y_milli = static_cast<int32_t>(r.y) * 1000;
        r.speed = static_cast<int16_t>((13 + (next_rand() % 10)) * 22);
        r.drift = static_cast<int16_t>(-(r.speed / 5));
    }

    lv_obj_add_event_cb(rain_layer_, [](lv_event_t* e) {
        static_cast<LockScreenView*>(lv_event_get_user_data(e))->draw_rain_layer(e);
    }, LV_EVENT_DRAW_MAIN, this);
}

void LockScreenView::draw_rain_layer(lv_event_t* e) {
    if (!rain_active_) return;
    lv_layer_t* layer = lv_event_get_layer(e);
    if (!layer) return;

    lv_area_t coords;
    lv_obj_get_coords(rain_layer_, &coords);
    const int16_t ox = static_cast<int16_t>(coords.x1);
    const int16_t oy = static_cast<int16_t>(coords.y1);
    const lv_area_t& clip = layer->_clip_area;

    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = theme::col_on_sky();
    dsc.width = 2;
    dsc.raw_end = 1;

    for (const auto& r : raindrops_) {
        const lv_area_t box = rain_drop_area(ox, oy, r.x, r.y, r.dx, r.len);
        if (box.x2 < clip.x1 || box.x1 > clip.x2 || box.y2 < clip.y1 || box.y1 > clip.y2) {
            continue;
        }
        dsc.opa = r.opa;
        dsc.p1.x = static_cast<lv_value_precise_t>(ox + r.x);
        dsc.p1.y = static_cast<lv_value_precise_t>(oy + r.y);
        dsc.p2.x = static_cast<lv_value_precise_t>(ox + r.x - r.dx);
        dsc.p2.y = static_cast<lv_value_precise_t>(oy + r.y + r.len);
        lv_draw_line(layer, &dsc);
    }
}

void LockScreenView::build_snow_layer() {
    snow_layer_ = lv_obj_create(root_);
    lv_obj_set_size(snow_layer_, theme::kScreenWidth, kSnowLayerH);
    lv_obj_set_pos(snow_layer_, 0, 0);
    lv_obj_set_style_bg_opa(snow_layer_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(snow_layer_, 0, 0);
    lv_obj_set_style_pad_all(snow_layer_, 0, 0);
    lv_obj_remove_flag(snow_layer_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_add_flag(snow_layer_, LV_OBJ_FLAG_HIDDEN);

    uint32_t seed = 42u;
    auto next_rand = [&seed]() -> uint32_t {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 16;
    };

    for (auto& sf : snowflakes_) {
        sf.size = static_cast<int16_t>(4 + (next_rand() % 7));
        sf.x = static_cast<int16_t>(next_rand() % (theme::kScreenWidth - 16));
        sf.y = static_cast<int16_t>(next_rand() % (kSnowResetY - 5));
        sf.y_milli = static_cast<int32_t>(sf.y) * 1000;
        sf.speed = static_cast<int16_t>((1 + (sf.size / 3)) * 20);
        sf.opa = static_cast<lv_opa_t>(110 + (next_rand() % 130));
    }

    lv_obj_add_event_cb(snow_layer_, [](lv_event_t* e) {
        static_cast<LockScreenView*>(lv_event_get_user_data(e))->draw_snow_layer(e);
    }, LV_EVENT_DRAW_MAIN, this);
}

void LockScreenView::draw_snow_layer(lv_event_t* e) {
    if (!snow_active_) return;
    lv_layer_t* layer = lv_event_get_layer(e);
    if (!layer) return;

    lv_area_t coords;
    lv_obj_get_coords(snow_layer_, &coords);
    const int16_t ox = static_cast<int16_t>(coords.x1);
    const int16_t oy = static_cast<int16_t>(coords.y1);
    const lv_area_t& clip = layer->_clip_area;

    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = theme::col_on_sky();
    dsc.radius = LV_RADIUS_CIRCLE;
    dsc.border_width = 0;

    for (const auto& sf : snowflakes_) {
        const lv_area_t box{
            static_cast<int32_t>(ox + sf.x),
            static_cast<int32_t>(oy + sf.y),
            static_cast<int32_t>(ox + sf.x + sf.size - 1),
            static_cast<int32_t>(oy + sf.y + sf.size - 1),
        };
        if (box.x2 < clip.x1 || box.x1 > clip.x2 || box.y2 < clip.y1 || box.y1 > clip.y2) {
            continue;
        }
        dsc.bg_opa = sf.opa;
        lv_draw_rect(layer, &dsc, &box);
    }
}

void LockScreenView::step_fx() {
    if (!root_ || lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) {
        last_fx_ms_ = 0;
        return;
    }

    const uint32_t now = lv_tick_get();
    uint32_t dt = last_fx_ms_ ? lv_tick_elaps(last_fx_ms_) : 0;
    last_fx_ms_ = now;
    if (dt == 0) return;
    if (dt > 80) dt = 80; // clamp after a sleep/resume or a long stall
    const int32_t dt_milli = static_cast<int32_t>(dt);

    if (snow_active_ && snow_layer_) {
        lv_area_t layer_coords;
        lv_obj_get_coords(snow_layer_, &layer_coords);
        const int16_t ox = static_cast<int16_t>(layer_coords.x1);
        const int16_t oy = static_cast<int16_t>(layer_coords.y1);

        // Batch dirty rects into at most 4 vertical strips so we stay well below LV_INV_BUF_SIZE (32).
        static constexpr int kStripCount = 4;
        static constexpr int32_t kStripW = theme::kScreenWidth / kStripCount;
        std::array<bool, kStripCount> strip_dirty{};
        std::array<lv_area_t, kStripCount> strip_box{};

        for (auto& sf : snowflakes_) {
            const int16_t old_y = sf.y;
            sf.y_milli += static_cast<int32_t>(sf.speed) * dt_milli;
            if (sf.y_milli > static_cast<int32_t>(kSnowResetY) * 1000) sf.y_milli = -10000;
            const int16_t ny = static_cast<int16_t>(sf.y_milli / 1000);
            if (ny == old_y) continue;
            sf.y = ny;

            const int idx = std::clamp<int>(sf.x / kStripW, 0, kStripCount - 1);
            const lv_area_t box{
                static_cast<int32_t>(ox + sf.x),
                static_cast<int32_t>(oy + std::min(old_y, ny)),
                static_cast<int32_t>(ox + sf.x + sf.size - 1),
                static_cast<int32_t>(oy + std::max(old_y, ny) + sf.size - 1),
            };
            if (!strip_dirty[idx]) {
                strip_dirty[idx] = true;
                strip_box[idx] = box;
            } else {
                strip_box[idx].x1 = std::min(strip_box[idx].x1, box.x1);
                strip_box[idx].y1 = std::min(strip_box[idx].y1, box.y1);
                strip_box[idx].x2 = std::max(strip_box[idx].x2, box.x2);
                strip_box[idx].y2 = std::max(strip_box[idx].y2, box.y2);
            }
        }
        for (int i = 0; i < kStripCount; ++i) {
            if (!strip_dirty[i]) continue;
            const lv_area_t clipped{
                std::max(strip_box[i].x1, layer_coords.x1),
                std::max(strip_box[i].y1, layer_coords.y1),
                std::min(strip_box[i].x2, layer_coords.x2),
                std::min(strip_box[i].y2, layer_coords.y2),
            };
            if (clipped.x1 <= clipped.x2 && clipped.y1 <= clipped.y2) {
                lv_obj_invalidate_area(snow_layer_, &clipped);
            }
        }
    }

    if (rain_active_ && rain_layer_) {
        lv_area_t layer_coords;
        lv_obj_get_coords(rain_layer_, &layer_coords);
        const int16_t ox = static_cast<int16_t>(layer_coords.x1);
        const int16_t oy = static_cast<int16_t>(layer_coords.y1);

        auto invalidate_clipped = [&](const lv_area_t& a) {
            const lv_area_t clipped{
                std::max(a.x1, layer_coords.x1),
                std::max(a.y1, layer_coords.y1),
                std::min(a.x2, layer_coords.x2),
                std::min(a.y2, layer_coords.y2),
            };
            if (clipped.x1 <= clipped.x2 && clipped.y1 <= clipped.y2) {
                lv_obj_invalidate_area(rain_layer_, &clipped);
            }
        };

        for (auto& r : raindrops_) {
            const int16_t old_x = r.x;
            const int16_t old_y = r.y;
            r.y_milli += static_cast<int32_t>(r.speed) * dt_milli;
            r.x_milli += static_cast<int32_t>(r.drift) * dt_milli;
            bool wrapped = false;
            if (r.y_milli > static_cast<int32_t>(kSnowResetY) * 1000) {
                r.y_milli = -static_cast<int32_t>(r.len + kRainPad + 2) * 1000;
                wrapped = true;
            }
            if (r.x_milli < -static_cast<int32_t>(kRainPad + 4) * 1000) {
                r.x_milli = static_cast<int32_t>(theme::kScreenWidth + r.dx + kRainPad + 4) * 1000;
                wrapped = true;
            }
            const int16_t nx = static_cast<int16_t>(r.x_milli / 1000);
            const int16_t ny = static_cast<int16_t>(r.y_milli / 1000);
            if (nx != old_x || ny != old_y) {
                const lv_area_t old_box = rain_drop_area(ox, oy, old_x, old_y, r.dx, r.len);
                r.x = nx;
                r.y = ny;
                const lv_area_t new_box = rain_drop_area(ox, oy, nx, ny, r.dx, r.len);
                if (!wrapped) {
                    const lv_area_t dirty{
                        std::min(old_box.x1, new_box.x1),
                        std::min(old_box.y1, new_box.y1),
                        std::max(old_box.x2, new_box.x2),
                        std::max(old_box.y2, new_box.y2),
                    };
                    invalidate_clipped(dirty);
                } else {
                    invalidate_clipped(old_box);
                    invalidate_clipped(new_box);
                }
            }
        }
    }

    if (clouds_active_) {
        for (auto& c : clouds_) {
            if (!c.root) continue;
            c.x_milli += c.speed_milli * dt_milli / 1000;
            if (c.x_milli > (theme::kScreenWidth + 20) * 1000) {
                c.x_milli = -(static_cast<int32_t>(c.w) + 10) * 1000;
            }
            const int16_t nx = static_cast<int16_t>(c.x_milli / 1000);
            if (nx != c.last_x) {
                c.last_x = nx;
                lv_obj_set_x(c.root, nx);
            }
        }
    }

    if (night_sky_active_ && night_sky_layer_) {
        night_twinkle_acc_ms_ += dt_milli;
        if (night_twinkle_acc_ms_ >= 50) {
            const int32_t step_ms = night_twinkle_acc_ms_;
            night_twinkle_acc_ms_ = 0;

            lv_area_t layer_coords;
            lv_obj_get_coords(night_sky_layer_, &layer_coords);
            const int16_t ox = static_cast<int16_t>(layer_coords.x1);
            const int16_t oy = static_cast<int16_t>(layer_coords.y1);

            static constexpr std::size_t kIndividualInvMax = 6;
            std::array<lv_area_t, kIndividualInvMax> dirty_boxes{};
            std::size_t dirty_count = 0;

            static constexpr int kStripCount = 4;
            static constexpr int32_t kStripW = theme::kScreenWidth / kStripCount;
            std::array<bool, kStripCount> strip_dirty{};
            std::array<lv_area_t, kStripCount> strip_box{};

            for (std::size_t i = 0; i < star_count_; ++i) {
                auto& s = stars_[i];
                if (!s.twinkles) continue;

                s.phase = static_cast<uint16_t>(
                    s.phase + static_cast<uint32_t>((static_cast<uint64_t>(s.speed) * static_cast<uint64_t>(step_ms)) / 1000ULL)
                );
                const double rad = static_cast<double>(s.phase) * (kTwoPi / 65536.0);
                const long delta = std::lround(std::sin(rad) * static_cast<double>(s.amp_opa));
                const int raw_opa = static_cast<int>(s.base_opa) + static_cast<int>(delta);
                const lv_opa_t new_opa = static_cast<lv_opa_t>(std::clamp(raw_opa, 45, 255));
                if (std::abs(static_cast<int>(new_opa) - static_cast<int>(s.opa)) < 10) continue;
                s.opa = new_opa;

                const lv_area_t raw_box = star_area(ox, oy, s);
                const lv_area_t box{
                    std::max(raw_box.x1 - 1, layer_coords.x1),
                    std::max(raw_box.y1 - 1, layer_coords.y1),
                    std::min(raw_box.x2 + 1, layer_coords.x2),
                    std::min(raw_box.y2 + 1, layer_coords.y2),
                };
                if (box.x1 > box.x2 || box.y1 > box.y2) continue;

                if (dirty_count < kIndividualInvMax) {
                    dirty_boxes[dirty_count] = box;
                }
                ++dirty_count;

                const int idx = std::clamp<int>(s.x / kStripW, 0, kStripCount - 1);
                if (!strip_dirty[idx]) {
                    strip_dirty[idx] = true;
                    strip_box[idx] = box;
                } else {
                    strip_box[idx].x1 = std::min(strip_box[idx].x1, box.x1);
                    strip_box[idx].y1 = std::min(strip_box[idx].y1, box.y1);
                    strip_box[idx].x2 = std::max(strip_box[idx].x2, box.x2);
                    strip_box[idx].y2 = std::max(strip_box[idx].y2, box.y2);
                }
            }

            if (dirty_count > 0 && dirty_count <= kIndividualInvMax) {
                for (std::size_t i = 0; i < dirty_count; ++i) {
                    lv_obj_invalidate_area(night_sky_layer_, &dirty_boxes[i]);
                }
            } else if (dirty_count > kIndividualInvMax) {
                for (int i = 0; i < kStripCount; ++i) {
                    if (strip_dirty[i]) {
                        lv_obj_invalidate_area(night_sky_layer_, &strip_box[i]);
                    }
                }
            }
        }
    }

    if (sun_active_ && sun_layer_) {
        sun_angle_acc_ += 80 * dt_milli; // 8 deg/s, in tenths of a degree
        const int new_angle = static_cast<int>((sun_angle_acc_ / 1000) % 3600);
        if (new_angle != sun_angle_) {
            sun_angle_ = new_angle;
            lv_area_t coords;
            lv_obj_get_coords(sun_layer_, &coords);
            const lv_area_t box{
                coords.x1 + kSunCx - 62,
                coords.y1 + kSunCy - 62,
                coords.x1 + kSunCx + 62,
                coords.y1 + kSunCy + 62,
            };
            lv_obj_invalidate_area(sun_layer_, &box);
        }
    }
}

void LockScreenView::set_fx_paused(bool paused) {
    if (fx_paused_ == paused) return;
    fx_paused_ = paused;
    night_twinkle_acc_ms_ = 0;
    if (!fx_timer_) return;
    if (paused) {
        lv_timer_pause(fx_timer_);
        last_fx_ms_ = 0;
    } else if (night_sky_active_ || sun_active_ || clouds_active_ || rain_active_ || snow_active_) {
        last_fx_ms_ = 0;
        lv_timer_resume(fx_timer_);
    }
}

void LockScreenView::update_fx_state(bool night_sky, bool sun, bool clouds, bool rain, bool snow) {
    const bool was_animating = night_sky_active_ || sun_active_ || clouds_active_ || rain_active_ || snow_active_;
    auto toggle = [](lv_obj_t* layer, bool& active, bool want) {
        if (!layer || want == active) return;
        active = want;
        if (want) lv_obj_remove_flag(layer, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(layer, LV_OBJ_FLAG_HIDDEN);
    };
    toggle(night_sky_layer_, night_sky_active_, night_sky);
    toggle(sun_layer_, sun_active_, sun);
    toggle(cloud_layer_, clouds_active_, clouds);
    toggle(rain_layer_, rain_active_, rain);
    toggle(snow_layer_, snow_active_, snow);
    if (!fx_timer_) return;
    const bool animating = night_sky_active_ || sun_active_ || clouds_active_ || rain_active_ || snow_active_;
    if (animating && !fx_paused_) {
        if (!was_animating) {
            last_fx_ms_ = 0;
            night_twinkle_acc_ms_ = 0;
        }
        lv_timer_resume(fx_timer_);
    } else {
        lv_timer_pause(fx_timer_);
    }
}

void LockScreenView::set_ambiance(AmbianceMode mode) {
    ambiance_ = mode;
}

bool LockScreenView::is_night() const {
    if (ambiance_ == AmbianceMode::Day) return false;
    if (ambiance_ == AmbianceMode::Night) return true;
    return auto_night_;
}

void LockScreenView::sync(app::AppState& state) {
    state_ = &state;
    const std::tm tm_now = app::util::local_time_now();

    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s %d %s",
                  i18n::kDaysFull[tm_now.tm_wday % 7],
                  tm_now.tm_mday,
                  i18n::kMonthsFull[tm_now.tm_mon % 12]);
    if (last_date_ != buf) {
        lv_label_set_text(lbl_date_, buf);
        last_date_ = buf;
    }

    std::snprintf(buf, sizeof(buf), "%02d:%02d", tm_now.tm_hour, tm_now.tm_min);
    if (last_time_ != buf) {
        lv_label_set_text(lbl_time_, buf);
        last_time_ = buf;
    }

    const auto& w = state.weather();
    auto_night_ = state.is_night(tm_now.tm_hour);
    const bool night = is_night();
    const bool stormy = is_stormy(w.condition);

    const int sky_key = (night ? 2 : 0) + (stormy ? 1 : 0);
    if (sky_key != last_sky_key_) {
        sky_color_ = sky_color_for(night, w.condition);
        lv_obj_set_style_bg_color(root_, sky_color_, 0);
        last_sky_key_ = sky_key;
    }
    const int mountain_key = night ? 1 : 0;
    if (mountain_key != last_mountain_key_) {
        lv_image_set_src(img_mountains_, night ? &img_mountains_night : &img_mountains_day);
        last_mountain_key_ = mountain_key;
    }

    const bool avail = w.available;
    const auto cond = w.condition;
    const bool want_night_sky = night && (!avail || !stormy);
    const bool want_sun = avail && !night &&
        (cond == app::WeatherCondition::Sunny || cond == app::WeatherCondition::PartlyCloudy);
    const bool want_clouds = avail &&
        (cond == app::WeatherCondition::PartlyCloudy || cond == app::WeatherCondition::Rainy ||
         cond == app::WeatherCondition::RainThunder || cond == app::WeatherCondition::Snowy);
    const bool want_rain = avail &&
        (cond == app::WeatherCondition::Rainy || cond == app::WeatherCondition::RainThunder);
    const bool want_snow = avail && cond == app::WeatherCondition::Snowy;
    update_fx_state(want_night_sky, want_sun, want_clouds, want_rain, want_snow);

    rebuild_widget(state);
}

void LockScreenView::rebuild_widget(app::AppState& state) {
    const auto layout = state.home_layout();
    const std::string type = app::selected_home_widget(layout);
    const auto& w = state.weather();

    const app::HomeWidgetConfig* cfg = nullptr;
    for (const auto& item : layout.widgets) {
        if (item.type == type) cfg = &item;
    }

    std::string sig = type;
    if (cfg) {
        for (const auto& id : cfg->entities) {
            sig += "|";
            sig += id;
        }
    }
    if (type == "weather") {
        sig += w.available ? "1" : "0";
        sig += std::to_string(static_cast<int>(w.condition));
        char b[96];
        std::snprintf(b, sizeof(b), ":%.1f:%.1f:%d", static_cast<double>(w.temp_low), static_cast<double>(w.temp_high), w.available);
        sig += b;
    } else if (type == "alerts") {
        const auto a = state.alerts_summary();
        sig += ":" + std::to_string(a.openings) + ":" + std::to_string(a.hazards) + ":" +
               std::to_string(a.triggered_alarms) + ":" + std::to_string(a.jammed_locks) + ":" +
               std::to_string(a.low_batteries) + ":" + std::to_string(a.unavailable);
    } else if (type == "scenes") {
        for (const auto& a : state.actions()) {
            sig += a.running ? 'R' : (a.available ? 'i' : '-');
            sig += ":" + a.name + ";";
        }
        sig += ":" + std::to_string(state.actions().size());
    } else if (type == "lights") {
        for (const auto& l : state.lights()) {
            sig += l.is_on ? '1' : '0';
            sig += state.is_entity_hidden(l.entity_id) ? 'h' : 'v';
            sig += ":" + l.name + ";";
        }
        sig += ":" + std::to_string(state.lights().size());
    } else if (type == "sensors") {
        for (const auto& s : state.temp_sensors()) {
            char b[48];
            std::snprintf(b, sizeof(b), ":%.1f:%s", static_cast<double>(s.value), s.name.c_str());
            sig += b;
        }
        for (const auto& s : state.humidity_sensors()) {
            char b[48];
            std::snprintf(b, sizeof(b), ":%.1f:%s", static_cast<double>(s.value), s.name.c_str());
            sig += b;
        }
    } else if (type == "energy") {
        const auto& e = state.energy();
        sig += e.available ? "1" : "0";
        for (const auto& m : e.electricity) {
            char b[64];
            std::snprintf(b, sizeof(b), ":%.2f:%s", static_cast<double>(m.value), m.name.c_str());
            sig += b;
        }
        for (const auto& m : e.water) {
            char b[64];
            std::snprintf(b, sizeof(b), ":%.2f:%s", static_cast<double>(m.value), m.name.c_str());
            sig += b;
        }
    }
    if (sig == last_widget_sig_) return;
    last_widget_sig_ = sig;

    lv_obj_clean(widget_slot_);
    const bool visible = !type.empty() && (type != "weather" || w.available);
    if (!visible) {
        lv_obj_add_flag(widget_slot_, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(widget_slot_, LV_OBJ_FLAG_HIDDEN);

    auto add_empty = [&]() {
        lv_obj_t* box = lv_obj_create(widget_slot_);
        lv_obj_set_width(box, LV_PCT(100));
        lv_obj_set_flex_grow(box, 1);
        lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(box, 0, 0);
        lv_obj_set_style_pad_all(box, 0, 0);
        lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t* lbl = lv_label_create(box);
        lv_label_set_text(lbl, i18n::kNoData);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_on_sky(), 0);
    };

    auto style_glass = [&](lv_obj_t* obj, bool accent) {
        lv_obj_set_style_bg_color(obj, accent ? theme::col_amber_dark() : theme::col_surface(), 0);
        lv_obj_set_style_bg_opa(obj, accent ? 150 : 110, 0);
        lv_obj_set_style_border_color(obj, accent ? theme::col_amber() : theme::col_on_sky(), 0);
        lv_obj_set_style_border_opa(obj, accent ? 255 : 65, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_radius(obj, 14, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    };

    auto make_col = [&](lv_flex_align_t main_align, lv_coord_t pad_row) -> lv_obj_t* {
        lv_obj_t* col = lv_obj_create(widget_slot_);
        lv_obj_set_width(col, LV_PCT(100));
        lv_obj_set_flex_grow(col, 1);
        lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(col, 0, 0);
        lv_obj_set_style_pad_all(col, 0, 0);
        lv_obj_set_style_pad_row(col, pad_row, 0);
        lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(col, main_align, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_remove_flag(col, LV_OBJ_FLAG_SCROLLABLE);
        return col;
    };

    auto make_row = [&](lv_coord_t pad_col) -> lv_obj_t* {
        lv_obj_t* row = lv_obj_create(widget_slot_);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_flex_grow(row, 1);
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_pad_column(row, pad_col, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        return row;
    };

    auto make_tile = [&](lv_obj_t* parent, bool accent = false) -> lv_obj_t* {
        lv_obj_t* t = lv_obj_create(parent);
        lv_obj_set_height(t, LV_PCT(100));
        lv_obj_set_flex_grow(t, 1);
        style_glass(t, accent);
        lv_obj_set_style_pad_all(t, 12, 0);
        lv_obj_set_style_pad_row(t, 4, 0);
        lv_obj_set_flex_flow(t, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(t, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_remove_flag(t, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(t, LV_OBJ_FLAG_CLICKABLE);
        return t;
    };

    auto make_tile_icon_row = [&](lv_obj_t* tile, const char* icon, lv_color_t color, const char* name) {
        lv_obj_t* top = theme::make_row(tile, LV_SIZE_CONTENT, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(top, 6, 0);
        lv_obj_remove_flag(top, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t* ico = lv_label_create(top);
        lv_label_set_text(ico, icon);
        lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
        lv_obj_set_style_text_color(ico, color, 0);
        lv_obj_t* lbl = lv_label_create(top);
        lv_label_set_text(lbl, name);
        lv_obj_set_flex_grow(lbl, 1);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
        lv_obj_set_style_text_color(lbl, theme::col_on_sky(), 0);
    };

    if (type == "weather") {
        lv_obj_t* row = make_row(16);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t* txt_col = theme::make_col(row, 2, LV_FLEX_ALIGN_END);
        lv_obj_set_flex_grow(txt_col, 1);
        lv_obj_set_height(txt_col, LV_SIZE_CONTENT);
        lv_obj_remove_flag(txt_col, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t* title = lv_label_create(txt_col);
        lv_label_set_text(title, app::weather_condition_label(w.condition));
        lv_obj_set_width(title, LV_PCT(100));
        lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(title, &font_inter_48, 0);
        lv_obj_set_style_text_color(title, theme::col_on_sky(), 0);
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_RIGHT, 0);
        char rbuf[64];
        std::snprintf(rbuf, sizeof(rbuf), i18n::kWeatherBetweenUnitFmt, w.temp_low, "°C", w.temp_high, "°C");
        lv_obj_t* range = lv_label_create(txt_col);
        lv_label_set_text(range, rbuf);
        lv_obj_set_width(range, LV_PCT(100));
        lv_label_set_long_mode(range, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(range, &font_inter_24, 0);
        lv_obj_set_style_text_color(range, theme::col_on_sky(), 0);
        lv_obj_set_style_text_align(range, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_t* img = lv_image_create(row);
        lv_image_set_src(img, theme::weather_image_for(w.condition));
        lv_obj_set_size(img, 128, 128);
        lv_image_set_inner_align(img, LV_IMAGE_ALIGN_CENTER);
    } else if (type == "alerts") {
        const auto a = state.alerts_summary();
        if (a.total() == 0) {
            add_empty();
        } else {
            lv_obj_t* col = make_col(LV_FLEX_ALIGN_START, 6);
            auto add_alert_row = [&](const char* icon, lv_color_t color, const char* label, int count) {
                if (count <= 0) return;
                lv_obj_t* r = lv_obj_create(col);
                lv_obj_set_width(r, LV_PCT(100));
                lv_obj_set_flex_grow(r, 1);
                style_glass(r, false);
                lv_obj_set_style_radius(r, 10, 0);
                lv_obj_set_style_pad_hor(r, 12, 0);
                lv_obj_set_style_pad_column(r, 10, 0);
                lv_obj_set_style_border_color(r, color, 0);
                lv_obj_set_style_border_opa(r, 120, 0);
                lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
                lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
                lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
                lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_t* ico = lv_label_create(r);
                lv_label_set_text(ico, icon);
                lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
                lv_obj_set_style_text_color(ico, color, 0);
                lv_obj_t* lbl = lv_label_create(r);
                lv_label_set_text(lbl, label);
                lv_obj_set_flex_grow(lbl, 1);
                lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
                lv_obj_set_style_text_color(lbl, theme::col_on_sky(), 0);
                char cnt[16];
                std::snprintf(cnt, sizeof(cnt), "%d", count);
                lv_obj_t* val = lv_label_create(r);
                lv_label_set_text(val, cnt);
                lv_obj_set_style_text_font(val, &font_inter_24, 0);
                lv_obj_set_style_text_color(val, theme::col_on_sky(), 0);
            };
            add_alert_row(icons::kTriangleAlert, theme::col_red(), i18n::kWidgetAlertsCritical,
                          a.hazards + a.triggered_alarms + a.jammed_locks);
            add_alert_row(icons::kDoorOpen, theme::col_amber(), i18n::kWidgetOpenings, a.openings);
            add_alert_row(icons::kShield, theme::col_amber(), i18n::kWidgetLowBatteries, a.low_batteries);
        }
    } else if (type == "scenes") {
        std::vector<const app::ActionEntity*> actions;
        if (cfg && !cfg->entities.empty()) {
            for (const auto& id : cfg->entities) {
                for (const auto& a : state.actions()) {
                    if (a.entity_id == id && a.available && !state.is_entity_hidden(id)) {
                        actions.push_back(&a);
                        break;
                    }
                }
            }
        } else {
            for (const auto& a : state.actions()) {
                if (a.available && !state.is_entity_hidden(a.entity_id)) actions.push_back(&a);
            }
        }
        if (actions.empty()) {
            add_empty();
        } else {
            lv_obj_t* col = make_col(LV_FLEX_ALIGN_START, 8);
            const std::size_t shown = std::min<std::size_t>(actions.size(), 2);
            for (std::size_t i = 0; i < shown; ++i) {
                const auto* a = actions[i];
                lv_obj_t* b = lv_button_create(col);
                theme::style_button_no_press_morph(b);
                lv_obj_set_width(b, LV_PCT(100));
                lv_obj_set_flex_grow(b, 1);
                style_glass(b, false);
                lv_obj_set_style_pad_hor(b, 14, 0);
                lv_obj_set_style_pad_column(b, 10, 0);
                lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
                lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
                lv_obj_t* ico = lv_label_create(b);
                lv_label_set_text(ico, a->is_script ? icons::kRefresh : icons::kPlay);
                lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
                lv_obj_set_style_text_color(ico, a->running ? theme::col_amber() : theme::col_primary(), 0);
                lv_obj_t* lbl = lv_label_create(b);
                lv_label_set_text(lbl, a->name.c_str());
                lv_obj_set_flex_grow(lbl, 1);
                lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
                lv_obj_set_style_text_font(lbl, &font_inter_18, 0);
                lv_obj_set_style_text_color(lbl, theme::col_on_sky(), 0);
                if (a->running) {
                    lv_obj_t* r = lv_label_create(b);
                    lv_label_set_text(r, i18n::kScriptRunning);
                    lv_obj_set_style_text_font(r, &font_inter_18, 0);
                    lv_obj_set_style_text_color(r, theme::col_on_sky(), 0);
                }
                const std::string id = a->entity_id;
                const bool is_script = a->is_script;
                theme::on_click(b, [&state, id, is_script]() {
                    if (is_script) state.run_script(id); else state.run_scene(id);
                });
            }
        }
    } else if (type == "lights") {
        std::vector<const app::LightEntity*> lights;
        if (cfg && !cfg->entities.empty()) {
            for (const auto& id : cfg->entities) {
                for (const auto& l : state.lights()) {
                    if (l.entity_id == id && !state.is_entity_hidden(id)) { lights.push_back(&l); break; }
                }
            }
        } else {
            for (const auto& l : state.lights()) {
                if (!state.is_entity_hidden(l.entity_id)) lights.push_back(&l);
            }
        }
        if (lights.empty()) {
            add_empty();
        } else {
            lv_obj_t* row = make_row(10);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            const std::size_t shown = std::min<std::size_t>(lights.size(), 3);
            for (std::size_t i = 0; i < shown; ++i) {
                const auto* l = lights[i];
                lv_obj_t* t = lv_button_create(row);
                theme::style_button_no_press_morph(t);
                lv_obj_set_height(t, LV_PCT(100));
                lv_obj_set_flex_grow(t, 1);
                style_glass(t, l->is_on);
                lv_obj_set_style_pad_all(t, 10, 0);
                lv_obj_set_style_pad_row(t, 4, 0);
                lv_obj_set_flex_flow(t, LV_FLEX_FLOW_COLUMN);
                lv_obj_set_flex_align(t, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

                lv_obj_t* badge = lv_obj_create(t);
                lv_obj_set_size(badge, 38, 38);
                lv_obj_set_style_radius(badge, LV_RADIUS_CIRCLE, 0);
                lv_obj_set_style_bg_color(badge, l->is_on ? theme::col_amber() : theme::col_surface(), 0);
                lv_obj_set_style_bg_opa(badge, l->is_on ? 60 : 140, 0);
                lv_obj_set_style_border_color(badge, l->is_on ? theme::col_amber() : theme::col_on_sky(), 0);
                lv_obj_set_style_border_width(badge, 1, 0);
                lv_obj_set_style_border_opa(badge, l->is_on ? 255 : 120, 0);
                lv_obj_set_style_pad_all(badge, 0, 0);
                lv_obj_set_flex_flow(badge, LV_FLEX_FLOW_ROW);
                lv_obj_set_flex_align(badge, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
                lv_obj_remove_flag(badge, LV_OBJ_FLAG_SCROLLABLE);
                lv_obj_remove_flag(badge, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_t* ico = lv_label_create(badge);
                lv_label_set_text(ico, icons::kSun);
                lv_obj_set_style_text_font(ico, &font_lucide_22, 0);
                lv_obj_set_style_text_color(ico, l->is_on ? theme::col_amber() : theme::col_on_sky(), 0);

                lv_obj_t* name = lv_label_create(t);
                lv_label_set_text(name, l->name.c_str());
                lv_obj_set_width(name, LV_PCT(100));
                lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
                lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
                lv_obj_set_style_text_font(name, &font_inter_18, 0);
                lv_obj_set_style_text_color(name, theme::col_on_sky(), 0);

                lv_obj_t* st = lv_label_create(t);
                lv_label_set_text(st, l->is_on ? i18n::kLightOn : i18n::kLightOff);
                lv_obj_set_style_text_font(st, &font_inter_18, 0);
                lv_obj_set_style_text_color(st, theme::col_on_sky(), 0);

                const std::string id = l->entity_id;
                theme::on_click(t, [&state, id]() { state.toggle_light(id); });
            }
        }
    } else if (type == "sensors") {
        struct SensorItem { const app::TempSensorEntity* s; bool humidity; };
        std::vector<SensorItem> items;
        auto find_sensor = [&](const std::string& id) -> bool {
            for (const auto& s : state.temp_sensors()) {
                if (s.entity_id == id && !state.is_entity_hidden(id)) { items.push_back({&s, false}); return true; }
            }
            for (const auto& s : state.humidity_sensors()) {
                if (s.entity_id == id && !state.is_entity_hidden(id)) { items.push_back({&s, true}); return true; }
            }
            return false;
        };
        if (cfg && !cfg->entities.empty()) {
            for (const auto& id : cfg->entities) {
                if (items.size() >= 2) break;
                find_sensor(id);
            }
        } else {
            for (const auto& s : state.temp_sensors()) {
                if (items.size() >= 2) break;
                if (!state.is_entity_hidden(s.entity_id)) items.push_back({&s, false});
            }
            for (const auto& s : state.humidity_sensors()) {
                if (items.size() >= 2) break;
                if (!state.is_entity_hidden(s.entity_id)) items.push_back({&s, true});
            }
        }
        if (items.empty()) {
            add_empty();
        } else {
            lv_obj_t* row = make_row(10);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            for (const auto& it : items) {
                lv_obj_t* tile = make_tile(row);
                make_tile_icon_row(tile, it.humidity ? icons::kDroplet : icons::kThermometer,
                    it.humidity ? theme::col_primary() : theme::col_amber(), it.s->name.c_str());
                char val_buf[32];
                std::snprintf(val_buf, sizeof(val_buf), i18n::kSensorValueUnitFmt, it.s->value, it.s->unit.c_str());
                lv_obj_t* val = lv_label_create(tile);
                lv_label_set_text(val, val_buf);
                lv_obj_set_style_text_font(val, &font_inter_24, 0);
                lv_obj_set_style_text_color(val, theme::col_on_sky(), 0);
            }
        }
    } else if (type == "energy") {
        const auto& e = state.energy();
        struct MeterItem { const app::EnergySensorEntity* m; bool water; };
        std::vector<MeterItem> meters;
        for (const auto& m : e.electricity) { if (meters.size() < 2) meters.push_back({&m, false}); }
        for (const auto& m : e.water) { if (meters.size() < 2) meters.push_back({&m, true}); }
        if (!e.available || meters.empty()) {
            add_empty();
        } else {
            lv_obj_t* row = make_row(10);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            for (const auto& it : meters) {
                lv_obj_t* tile = make_tile(row);
                make_tile_icon_row(tile, it.water ? icons::kDroplet : icons::kZap,
                    it.water ? theme::col_primary() : theme::col_amber(), it.m->name.c_str());
                char val_buf[48];
                std::snprintf(val_buf, sizeof(val_buf), "%.1f %s", static_cast<double>(it.m->value), it.m->unit.c_str());
                lv_obj_t* val = lv_label_create(tile);
                lv_label_set_text(val, val_buf);
                lv_obj_set_style_text_font(val, &font_inter_32, 0);
                lv_obj_set_style_text_color(val, theme::col_on_sky(), 0);
            }
        }
    }
}

} // namespace ui
