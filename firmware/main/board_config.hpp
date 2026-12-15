#pragma once

#include <cstdint>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"

namespace board {

// Guition JC8012P4A1C_I_W_Y (ESP32-P4NRW32 + ESP32-C6-MINI-1)
// Native 10.1" IPS panel: 800x1280 portrait (JD9365 MIPI-DSI 2-lane)
// Displayed in 1280x800 landscape via ESP32-P4 hardware PPA rotation.

// MIPI-DSI PHY internal LDO power supply
constexpr int kMipiDsiPhyLdoChan = 3;
constexpr int kMipiDsiPhyLdoVoltageMv = 2500;

// Display geometry (native portrait panel)
constexpr uint16_t kPanelNativeHRes = 800;
constexpr uint16_t kPanelNativeVRes = 1280;

// MIPI-DSI & DPI timing (official Guition JC8012P4A1 v0.3.0)
constexpr uint8_t kMipiDsiLanes = 2;
constexpr uint32_t kMipiDsiLaneBitRateMbps = 1500;
constexpr uint32_t kDpiHsyncPulseWidth = 20;
constexpr uint32_t kDpiHsyncBackPorch = 20;
constexpr uint32_t kDpiHsyncFrontPorch = 40;
#if defined(CONFIG_MURIS_LCD_V1)
constexpr uint32_t kMipiDpiClockFreqMhz = 60;
constexpr uint32_t kDpiVsyncPulseWidth = 4;
constexpr uint32_t kDpiVsyncBackPorch = 8;
constexpr uint32_t kDpiVsyncFrontPorch = 20;
#else
constexpr uint32_t kMipiDpiClockFreqMhz = 70;
constexpr uint32_t kDpiVsyncPulseWidth = 10;
constexpr uint32_t kDpiVsyncBackPorch = 4;
constexpr uint32_t kDpiVsyncFrontPorch = 30;
#endif

// Display control GPIOs
constexpr gpio_num_t kPinLcdReset = GPIO_NUM_27;
constexpr gpio_num_t kPinLcdBacklight = GPIO_NUM_23;

// Backlight LEDC PWM configuration (active-high)
constexpr ledc_mode_t kBacklightSpeedMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kBacklightTimer = LEDC_TIMER_0;
constexpr ledc_channel_t kBacklightChannel = LEDC_CHANNEL_0;
constexpr ledc_timer_bit_t kBacklightDutyRes = LEDC_TIMER_10_BIT;
constexpr uint32_t kBacklightFreqHz = 1000;

// Capacitive Touch: Silead GSL3680 on shared I2C bus
constexpr i2c_port_num_t kTouchI2cPort = I2C_NUM_0;
constexpr gpio_num_t kPinI2cSda = GPIO_NUM_7;
constexpr gpio_num_t kPinI2cScl = GPIO_NUM_8;
constexpr gpio_num_t kPinTouchReset = GPIO_NUM_22;
constexpr gpio_num_t kPinTouchInt = GPIO_NUM_21;
constexpr uint32_t kTouchI2cFreqHz = 400000;

// LVGL draw buffer size (in pixels): full-frame 800 x 1280 (~2 MB per buffer in 32 MB PSRAM)
// Renders the entire scrolled frame off-screen then blits in a single hardware PPA rotation
// pass, eliminating multi-band progressive line drawing during scrolling.
constexpr uint32_t kLvglDrawBufLines = kPanelNativeVRes;
constexpr uint32_t kLvglDrawBufPixels = kPanelNativeHRes * kLvglDrawBufLines;

} // namespace board
