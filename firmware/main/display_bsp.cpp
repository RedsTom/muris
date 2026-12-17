#include "display_bsp.hpp"
#include "board_config.hpp"
#include "jd9365_guition_cmds.h"

#include "driver/gpio.h"
#include "esp_lcd_jd9365.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_touch_gsl3680.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "sdkconfig.h"
#include "ui/ui_theme.hpp"

namespace fw {

namespace {
constexpr const char* kTag = "display_bsp";

constexpr lv_display_rotation_t kLandscapeRotation =
#if defined(CONFIG_MURIS_ROTATION_270)
    LV_DISPLAY_ROTATION_270;
#else
    LV_DISPLAY_ROTATION_90;
#endif
} // namespace

bool DisplayBsp::init_display() {
    ESP_LOGI(kTag, "Powering MIPI-DSI PHY LDO ch%d (%d mV)",
             board::kMipiDsiPhyLdoChan, board::kMipiDsiPhyLdoVoltageMv);

    esp_ldo_channel_config_t ldo_cfg = {};
    ldo_cfg.chan_id = board::kMipiDsiPhyLdoChan;
    ldo_cfg.voltage_mv = board::kMipiDsiPhyLdoVoltageMv;
    esp_err_t err = esp_ldo_acquire_channel(&ldo_cfg, &ldo_mipi_phy_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_ldo_acquire_channel failed: %s", esp_err_to_name(err));
        return false;
    }

    esp_lcd_dsi_bus_config_t bus_cfg = {};
    bus_cfg.bus_id = 0;
    bus_cfg.num_data_lanes = board::kMipiDsiLanes;
    bus_cfg.phy_clk_src = MIPI_DSI_PHY_PLLREF_CLK_SRC_DEFAULT;
    bus_cfg.lane_bit_rate_mbps = board::kMipiDsiLaneBitRateMbps;
    err = esp_lcd_new_dsi_bus(&bus_cfg, &dsi_bus_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_new_dsi_bus failed: %s", esp_err_to_name(err));
        return false;
    }

    esp_lcd_dbi_io_config_t dbi_cfg = {};
    dbi_cfg.virtual_channel = 0;
    dbi_cfg.lcd_cmd_bits = 8;
    dbi_cfg.lcd_param_bits = 8;
    err = esp_lcd_new_panel_io_dbi(dsi_bus_, &dbi_cfg, &dbi_io_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_new_panel_io_dbi failed: %s", esp_err_to_name(err));
        return false;
    }

    esp_lcd_dpi_panel_config_t dpi_cfg = {};
    dpi_cfg.virtual_channel = 0;
    dpi_cfg.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
    dpi_cfg.dpi_clock_freq_mhz = board::kMipiDpiClockFreqMhz;
    dpi_cfg.in_color_format = LCD_COLOR_FMT_RGB565;
    dpi_cfg.out_color_format = LCD_COLOR_FMT_RGB565;
    dpi_cfg.num_fbs = 1;
    dpi_cfg.video_timing.h_size = board::kPanelNativeHRes;
    dpi_cfg.video_timing.v_size = board::kPanelNativeVRes;
    dpi_cfg.video_timing.hsync_pulse_width = board::kDpiHsyncPulseWidth;
    dpi_cfg.video_timing.hsync_back_porch = board::kDpiHsyncBackPorch;
    dpi_cfg.video_timing.hsync_front_porch = board::kDpiHsyncFrontPorch;
    dpi_cfg.video_timing.vsync_pulse_width = board::kDpiVsyncPulseWidth;
    dpi_cfg.video_timing.vsync_back_porch = board::kDpiVsyncBackPorch;
    dpi_cfg.video_timing.vsync_front_porch = board::kDpiVsyncFrontPorch;

    size_t init_cmds_count = 0;
    const jd9365_lcd_init_cmd_t* init_cmds = guition_jc8012_get_jd9365_init_cmds(&init_cmds_count);

    jd9365_vendor_config_t vendor_cfg = {};
    vendor_cfg.init_cmds = init_cmds;
    vendor_cfg.init_cmds_size = static_cast<uint16_t>(init_cmds_count);
    vendor_cfg.mipi_config.dsi_bus = dsi_bus_;
    vendor_cfg.mipi_config.dpi_config = &dpi_cfg;
    vendor_cfg.mipi_config.lane_num = board::kMipiDsiLanes;

    esp_lcd_panel_dev_config_t panel_cfg = {};
    panel_cfg.reset_gpio_num = board::kPinLcdReset;
    panel_cfg.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
    panel_cfg.data_endian = LCD_RGB_DATA_ENDIAN_BIG;
    panel_cfg.bits_per_pixel = 16;
    panel_cfg.vendor_config = &vendor_cfg;

    err = esp_lcd_new_panel_jd9365(dbi_io_, &panel_cfg, &panel_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_new_panel_jd9365 failed: %s", esp_err_to_name(err));
        return false;
    }

    err = esp_lcd_panel_reset(panel_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_panel_reset failed: %s", esp_err_to_name(err));
        return false;
    }
    err = esp_lcd_panel_init(panel_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_panel_init failed: %s", esp_err_to_name(err));
        return false;
    }
    err = esp_lcd_panel_disp_on_off(panel_, true);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_panel_disp_on_off failed: %s", esp_err_to_name(err));
        return false;
    }

    err = esp_lcd_dpi_panel_enable_dma2d(panel_);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "esp_lcd_dpi_panel_enable_dma2d failed: %s", esp_err_to_name(err));
    }

    // Start esp_lvgl_port task pinned to Core 1 with generous stack for C++17 UI & PNG decoding
    lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    lvgl_cfg.task_priority = 5;
    lvgl_cfg.task_stack = 16384;
    lvgl_cfg.task_affinity = 1;
    lvgl_cfg.timer_period_ms = 2;
    err = lvgl_port_init(&lvgl_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "lvgl_port_init failed: %s", esp_err_to_name(err));
        return false;
    }

    lvgl_port_display_cfg_t disp_cfg = {};
    disp_cfg.io_handle = dbi_io_;
    disp_cfg.panel_handle = panel_;
    disp_cfg.buffer_size = board::kLvglDrawBufPixels;
    disp_cfg.double_buffer = true;
    disp_cfg.hres = board::kPanelNativeHRes;
    disp_cfg.vres = board::kPanelNativeVRes;
    disp_cfg.monochrome = false;
    disp_cfg.color_format = LV_COLOR_FORMAT_RGB565;
    disp_cfg.flags.buff_dma = true;
    disp_cfg.flags.buff_spiram = true;
    disp_cfg.flags.sw_rotate = true;      // Offloaded to ESP32-P4 PPA (CONFIG_LVGL_PORT_ENABLE_PPA=y)
    disp_cfg.flags.full_refresh = false;  // Must be false with sw_rotate on DSI
    disp_cfg.flags.direct_mode = false;   // Must be false with sw_rotate on DSI

    lvgl_port_display_dsi_cfg_t dsi_port_cfg = {};
    dsi_port_cfg.flags.avoid_tearing = false; // Required when sw_rotate=true

    disp_ = lvgl_port_add_disp_dsi(&disp_cfg, &dsi_port_cfg);
    if (!disp_) {
        ESP_LOGE(kTag, "lvgl_port_add_disp_dsi failed");
        return false;
    }

    if (lvgl_port_lock(0)) {
        lv_display_set_rotation(disp_, kLandscapeRotation);
        lvgl_port_unlock();
    } else {
        ESP_LOGW(kTag, "lvgl_port_lock failed; display rotation not set");
    }

    ESP_LOGI(kTag, "JD9365 MIPI-DSI display ready (1280x800 landscape via PPA)");
    return true;
}

bool DisplayBsp::init_touch() {
    if (!disp_) {
        ESP_LOGE(kTag, "init_touch called before init_display");
        return false;
    }

    i2c_master_bus_config_t i2c_cfg = {};
    i2c_cfg.i2c_port = board::kTouchI2cPort;
    i2c_cfg.sda_io_num = board::kPinI2cSda;
    i2c_cfg.scl_io_num = board::kPinI2cScl;
    i2c_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    i2c_cfg.glitch_ignore_cnt = 7;
    i2c_cfg.flags.enable_internal_pullup = true;

    esp_err_t err = i2c_new_master_bus(&i2c_cfg, &i2c_bus_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "i2c_new_master_bus failed: %s", esp_err_to_name(err));
        return false;
    }

    esp_lcd_panel_io_i2c_config_t tp_io_cfg = {};
    tp_io_cfg.dev_addr = ESP_LCD_TOUCH_IO_I2C_GSL3680_ADDRESS;
    tp_io_cfg.control_phase_bytes = 1;
    tp_io_cfg.dc_bit_offset = 0;
    tp_io_cfg.lcd_cmd_bits = 8;
    tp_io_cfg.lcd_param_bits = 8;
    tp_io_cfg.scl_speed_hz = board::kTouchI2cFreqHz;
    tp_io_cfg.flags.disable_control_phase = 1;
    err = esp_lcd_new_panel_io_i2c(i2c_bus_, &tp_io_cfg, &touch_io_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_new_panel_io_i2c (GSL3680) failed: %s", esp_err_to_name(err));
        return false;
    }

    esp_lcd_touch_io_gsl3680_config_t gsl_dev_cfg = {
        .dev_addr = ESP_LCD_TOUCH_IO_I2C_GSL3680_ADDRESS,
    };

    esp_lcd_touch_config_t tp_cfg = {};
    tp_cfg.x_max = board::kPanelNativeHRes;
    tp_cfg.y_max = board::kPanelNativeVRes;
    tp_cfg.rst_gpio_num = board::kPinTouchReset;
    tp_cfg.int_gpio_num = board::kPinTouchInt;
    tp_cfg.levels.reset = 0;
    tp_cfg.levels.interrupt = 0;
    // Portrait-native calibration; LVGL 9 automatically rotates touch points to match lv_display_set_rotation()
    tp_cfg.flags.swap_xy = 0;
    tp_cfg.flags.mirror_x = 1;
    tp_cfg.flags.mirror_y = 0;
    tp_cfg.driver_data = &gsl_dev_cfg;

    ESP_LOGI(kTag, "Initializing GSL3680 touch controller (uploading firmware over I2C)...");
    err = esp_lcd_touch_new_i2c_gsl3680(touch_io_, &tp_cfg, &touch_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_touch_new_i2c_gsl3680 failed: %s", esp_err_to_name(err));
        return false;
    }

    lvgl_port_touch_cfg_t lv_tp_cfg = {};
    lv_tp_cfg.disp = disp_;
    lv_tp_cfg.handle = touch_;

    if (lvgl_port_lock(0)) {
        touch_indev_ = lvgl_port_add_touch(&lv_tp_cfg);
        ui::theme::apply_scroll_feel(touch_indev_);
        lvgl_port_unlock();
    }

    if (!touch_indev_) {
        ESP_LOGE(kTag, "lvgl_port_add_touch failed");
        return false;
    }

    ESP_LOGI(kTag, "GSL3680 capacitive touch ready");
    return true;
}

} // namespace fw
