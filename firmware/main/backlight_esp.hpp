#pragma once

#include "../../src/platform/backlight.h"
#include "driver/ledc.h"

namespace fw {

/**
 * @brief ESP-IDF LEDC PWM backlight controller for Guition JC8012P4A1C-I-W-Y.
 */
class EspBacklight final : public platform::IBacklight {
public:
    explicit EspBacklight(int gpio_num = 26, ledc_channel_t channel = LEDC_CHANNEL_0);

    void set_brightness(uint8_t percent) override;
    [[nodiscard]] uint8_t brightness() const override { return brightness_; }

    void set_awake(bool awake) override;
    [[nodiscard]] bool is_awake() const override { return awake_; }

private:
    void apply_pwm(uint8_t effective_percent) const;

    int gpio_num_;
    ledc_channel_t channel_;
    uint8_t brightness_ = 100;
    bool awake_ = true;
};

} // namespace fw
