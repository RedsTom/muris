#pragma once

#include "lvgl.h"
#include <SDL.h>
#include <cstdint>
#include <vector>

namespace sim {

/**
 * @brief RAII wrapper managing the SDL2 window, renderer, framebuffer texture,
 * and LVGL 9 display + mouse input device.
 */
class SdlDisplay {
public:
    SdlDisplay(int width, int height, const char* title);
    ~SdlDisplay();

    SdlDisplay(const SdlDisplay&) = delete;
    SdlDisplay& operator=(const SdlDisplay&) = delete;

    [[nodiscard]] bool is_valid() const { return window_ != nullptr && renderer_ != nullptr && texture_ != nullptr; }

    /** @brief Process SDL events; returns false when window close is requested. */
    bool poll_events();

    /** @brief Present the LVGL framebuffer texture with simulated backlight brightness (0..100%). */
    void present(uint8_t brightness_percent = 100);

    /** @brief Save the current rendered 1280x800 frame as a BMP file. */
    bool save_screenshot_bmp(const char* path) const;

private:
    static void flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map);
    static void mouse_read_cb(lv_indev_t* indev, lv_indev_data_t* data);

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* texture_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    std::vector<uint32_t> draw_buf_;
    std::vector<uint32_t> fb_copy_;

    int32_t mouse_x_ = 0;
    int32_t mouse_y_ = 0;
    bool mouse_down_ = false;
};

} // namespace sim
