#include "backlight_esp.hpp"
#include "esp_log.h"

namespace fw {
namespace {
constexpr const char* kTag = "backlight_esp";
} // namespace

EspBacklight::EspBacklight(int gpio_num, ledc_channel_t channel)
    : gpio_num_(gpio_num), channel_(channel) {
    ESP_LOGI(kTag, "LEDC backlight stub initialized on GPIO %d", gpio_num_);
    /* TODO: Configure ledc_timer_config_t + ledc_channel_config_t (10-bit PWM @ 5 kHz) */
}

void EspBacklight::set_brightness(uint8_t percent) {
    brightness_ = (percent > 100) ? 100 : percent;
    if (awake_) apply_pwm(brightness_);
}

void EspBacklight::set_awake(bool awake) {
    awake_ = awake;
    apply_pwm(awake_ ? brightness_ : 0);
}

void EspBacklight::apply_pwm(uint8_t effective_percent) const {
    const uint32_t duty = (static_cast<uint32_t>(effective_percent) * 1023U) / 100U;
    (void)duty;
    (void)channel_;
    /* TODO:
     * ledc_set_duty(LEDC_LOW_SPEED_MODE, channel_, duty);
     * ledc_update_duty(LEDC_LOW_SPEED_MODE, channel_);
     */
}

} // namespace fw
