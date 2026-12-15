#include "sdl_display.hpp"

#include <cstdio>

namespace sim {

SdlDisplay::SdlDisplay(int width, int height, const char* title) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return;
    }

    window_ = SDL_CreateWindow(
        title,
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        width,
        height,
        SDL_WINDOW_SHOWN
    );
    if (!window_) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return;
    }

    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) {
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer_) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        return;
    }

    texture_ = SDL_CreateTexture(
        renderer_,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        width,
        height
    );
    if (!texture_) {
        std::fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        return;
    }

    lv_init();
    lv_display_t* disp = lv_display_create(width, height);
    lv_display_set_user_data(disp, this);
    width_ = width;
    height_ = height;
    draw_buf_.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    fb_copy_.resize(draw_buf_.size(), 0xFF000000U);
    lv_display_set_buffers(
        disp,
        draw_buf_.data(),
        nullptr,
        draw_buf_.size() * sizeof(uint32_t),
        LV_DISPLAY_RENDER_MODE_PARTIAL
    );
    lv_display_set_flush_cb(disp, &SdlDisplay::flush_cb);

    lv_indev_t* mouse = lv_indev_create();
    lv_indev_set_type(mouse, LV_INDEV_TYPE_POINTER);
    lv_indev_set_user_data(mouse, this);
    lv_indev_set_read_cb(mouse, &SdlDisplay::mouse_read_cb);
}

SdlDisplay::~SdlDisplay() {
    if (texture_) SDL_DestroyTexture(texture_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) {
        SDL_DestroyWindow(window_);
        SDL_Quit();
    }
}

bool SdlDisplay::poll_events() {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) return false;
        if (ev.type == SDL_MOUSEMOTION) {
            mouse_x_ = ev.motion.x;
            mouse_y_ = ev.motion.y;
        } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
            mouse_x_ = ev.button.x;
            mouse_y_ = ev.button.y;
            mouse_down_ = true;
        } else if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) {
            mouse_x_ = ev.button.x;
            mouse_y_ = ev.button.y;
            mouse_down_ = false;
        }
    }
    return true;
}

void SdlDisplay::present(uint8_t brightness_percent) {
    SDL_RenderClear(renderer_);
    SDL_RenderCopy(renderer_, texture_, nullptr, nullptr);
    if (brightness_percent < 100) {
        const uint8_t alpha = static_cast<uint8_t>((100 - brightness_percent) * 255 / 100);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, alpha);
        SDL_RenderFillRect(renderer_, nullptr);
    }
    SDL_RenderPresent(renderer_);
}

bool SdlDisplay::save_screenshot_bmp(const char* path) const {
    if (fb_copy_.empty() || width_ <= 0 || height_ <= 0) return false;
    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
        const_cast<uint32_t*>(fb_copy_.data()),
        width_,
        height_,
        32,
        width_ * static_cast<int>(sizeof(uint32_t)),
        SDL_PIXELFORMAT_ARGB8888
    );
    if (!surf) return false;
    const bool ok = (SDL_SaveBMP(surf, path) == 0);
    SDL_FreeSurface(surf);
    return ok;
}

void SdlDisplay::flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    auto* self = static_cast<SdlDisplay*>(lv_display_get_user_data(disp));
    const int32_t w = area->x2 - area->x1 + 1;
    const int32_t h = area->y2 - area->y1 + 1;
    const auto* src = reinterpret_cast<const uint32_t*>(px_map);
    for (int32_t y = 0; y < h; ++y) {
        uint32_t* dst = &self->fb_copy_[static_cast<std::size_t>(area->y1 + y) * static_cast<std::size_t>(self->width_) + static_cast<std::size_t>(area->x1)];
        for (int32_t x = 0; x < w; ++x) {
            dst[x] = src[y * w + x] | 0xFF000000U;
        }
    }
    SDL_Rect rect{area->x1, area->y1, w, h};
    SDL_UpdateTexture(self->texture_, &rect, px_map, w * static_cast<int32_t>(sizeof(uint32_t)));
    lv_display_flush_ready(disp);
}

void SdlDisplay::mouse_read_cb(lv_indev_t* indev, lv_indev_data_t* data) {
    auto* self = static_cast<SdlDisplay*>(lv_indev_get_user_data(indev));
    data->point.x = self->mouse_x_;
    data->point.y = self->mouse_y_;
    data->state = self->mouse_down_ ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

} // namespace sim
