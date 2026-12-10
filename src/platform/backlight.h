#pragma once

#include <cstdint>

namespace platform {

/**
 * @brief Abstract interface for display backlight brightness and sleep state.
 */
class IBacklight {
public:
    virtual ~IBacklight() = default;

    /** @brief Set normal awake brightness (0..100%). */
    virtual void set_brightness(uint8_t percent) = 0;

    /** @brief Return configured awake brightness (0..100%). */
    [[nodiscard]] virtual uint8_t brightness() const = 0;

    /** @brief Wake or sleep the display (sleep sets effective output to 0%). */
    virtual void set_awake(bool awake) = 0;

    /** @brief Return true when the display is awake. */
    [[nodiscard]] virtual bool is_awake() const = 0;

    /** @brief Effective output brightness (0 when asleep, brightness() when awake). */
    [[nodiscard]] uint8_t effective_brightness() const {
        return is_awake() ? brightness() : 0;
    }
};

} // namespace platform
