#include "backlight_esp.hpp"
#include "board_config.hpp"

#include <algorithm>
#include "driver/ledc.h"
#include "esp_log.h"

namespace fw {

namespace {
constexpr const char* kTag = "backlight_esp";
}

bool EspBacklight::init() {
    if (initialized_) {
        return true;
    }

    ledc_timer_config_t timer_cfg = {};
    timer_cfg.speed_mode = board::kBacklightSpeedMode;
    timer_cfg.duty_resolution = board::kBacklightDutyRes;
    timer_cfg.timer_num = board::kBacklightTimer;
    timer_cfg.freq_hz = board::kBacklightFreqHz;
    timer_cfg.clk_cfg = LEDC_AUTO_CLK;

    esp_err_t err = ledc_timer_config(&timer_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "ledc_timer_config failed: %s", esp_err_to_name(err));
        return false;
    }

    ledc_channel_config_t ch_cfg = {};
    ch_cfg.gpio_num = board::kPinLcdBacklight;
    ch_cfg.speed_mode = board::kBacklightSpeedMode;
    ch_cfg.channel = board::kBacklightChannel;
    ch_cfg.intr_type = LEDC_INTR_DISABLE;
    ch_cfg.timer_sel = board::kBacklightTimer;
    ch_cfg.duty = 0; // Keep off until first UI frame is ready
    ch_cfg.hpoint = 0;
    ch_cfg.flags.output_invert = 0;

    err = ledc_channel_config(&ch_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "ledc_channel_config failed: %s", esp_err_to_name(err));
        return false;
    }

    initialized_ = true;
    return true;
}

void EspBacklight::set_brightness(uint8_t percent) {
    brightness_ = std::min<uint8_t>(percent, 100);
    apply_pwm();
}

void EspBacklight::set_awake(bool awake) {
    awake_ = awake;
    apply_pwm();
}

void EspBacklight::apply_pwm() {
    if (!initialized_) {
        return;
    }

    const uint8_t eff = effective_brightness();
    constexpr uint32_t kMaxDuty = (1U << board::kBacklightDutyRes) - 1U;
    uint32_t duty = 0;
    if (eff > 0) {
        // Map 1..100% to 3..100% duty so minimum brightness stays visible without flicker
        const uint32_t scaled = 3U + ((static_cast<uint32_t>(eff) * 97U) / 100U);
        duty = (scaled * kMaxDuty) / 100U;
    }

    ledc_set_duty(board::kBacklightSpeedMode, board::kBacklightChannel, duty);
    ledc_update_duty(board::kBacklightSpeedMode, board::kBacklightChannel);
}

} // namespace fw
