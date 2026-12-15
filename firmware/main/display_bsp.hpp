#pragma once

#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_touch.h"
#include "esp_ldo_regulator.h"
#include "lvgl.h"

namespace fw {

class DisplayBsp {
public:
    DisplayBsp() = default;
    ~DisplayBsp() = default;

    // Initializes MIPI-DSI LDO, JD9365 panel, esp_lvgl_port task, and 1280x800 PPA-rotated display.
    bool init_display();

    // Initializes I2C bus, uploads GSL3680 firmware blob, and binds touch to LVGL.
    // Safe to call from a background init task after the first UI frame is visible.
    bool init_touch();

    [[nodiscard]] lv_display_t* display() const { return disp_; }
    [[nodiscard]] lv_indev_t* touch_indev() const { return touch_indev_; }

private:
    esp_ldo_channel_handle_t ldo_mipi_phy_ = nullptr;
    esp_lcd_dsi_bus_handle_t dsi_bus_ = nullptr;
    esp_lcd_panel_io_handle_t dbi_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;

    i2c_master_bus_handle_t i2c_bus_ = nullptr;
    esp_lcd_panel_io_handle_t touch_io_ = nullptr;
    esp_lcd_touch_handle_t touch_ = nullptr;

    lv_display_t* disp_ = nullptr;
    lv_indev_t* touch_indev_ = nullptr;
};

} // namespace fw
