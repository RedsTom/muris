#pragma once

#include <cstdint>
#include "platform/backlight.h"

namespace fw {

class EspBacklight final : public platform::IBacklight {
public:
    EspBacklight() = default;
    ~EspBacklight() override = default;

    bool init();

    void set_brightness(uint8_t percent) override;
    [[nodiscard]] uint8_t brightness() const override { return brightness_; }

    void set_awake(bool awake) override;
    [[nodiscard]] bool is_awake() const override { return awake_; }

private:
    void apply_pwm();

    bool initialized_ = false;
    bool awake_ = false;
    uint8_t brightness_ = 85;
};

} // namespace fw
