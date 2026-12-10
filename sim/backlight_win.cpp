#include "backlight_win.hpp"

#include <algorithm>

namespace sim {

void WinBacklight::set_brightness(uint8_t percent) {
    brightness_ = std::min<uint8_t>(percent, 100);
}

void WinBacklight::set_awake(bool awake) {
    awake_ = awake;
}

} // namespace sim
