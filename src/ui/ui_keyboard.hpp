#pragma once

#include "lvgl.h"

namespace ui {

/**
 * @brief Create a styled bottom-anchored on-screen keyboard.
 *
 * Uses AZERTY layout under MURIS_LANG_FR and standard QWERTY under MURIS_LANG_EN.
 */
lv_obj_t* create_styled_keyboard(lv_obj_t* parent, lv_coord_t height = 300, bool floating = false);

} // namespace ui
