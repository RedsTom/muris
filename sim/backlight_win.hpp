#pragma once

#include "../src/platform/backlight.h"

namespace sim {

/**
 * @brief Windows simulator backlight controller.
 *
 * Stores brightness (0..100%) and awake state; SdlDisplay::present() reads
 * effective_brightness() to render a hardware-accurate dark veil over SDL2.
 */
class WinBacklight final : public platform::IBacklight {
public:
    void set_brightness(uint8_t percent) override;
    [[nodiscard]] uint8_t brightness() const override { return brightness_; }

    void set_awake(bool awake) override;
    [[nodiscard]] bool is_awake() const override { return awake_; }

private:
    uint8_t brightness_ = 100;
    bool awake_ = true;
};

} // namespace sim
