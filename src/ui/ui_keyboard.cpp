#include "ui_keyboard.hpp"

#include "ui_theme.hpp"

namespace ui {

lv_obj_t* create_styled_keyboard(lv_obj_t* parent, lv_coord_t height, bool floating) {
#if !defined(MURIS_LANG_EN)
    static const char* const azerty_lower_map[] = {
        "1#", "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", LV_SYMBOL_BACKSPACE, "\n",
        "ABC", "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", LV_SYMBOL_NEW_LINE, "\n",
        "_", "-", "w", "x", "c", "v", "b", "n", ".", ",", ":", "@", "\n",
        LV_SYMBOL_KEYBOARD, LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""
    };
    constexpr auto C = [](int v) -> lv_buttonmatrix_ctrl_t {
        return static_cast<lv_buttonmatrix_ctrl_t>(v);
    };
    static const lv_buttonmatrix_ctrl_t azerty_ctrl[] = {
        C(LV_KEYBOARD_CTRL_BUTTON_FLAGS | 5), C(4), C(4), C(4), C(4), C(4), C(4), C(4), C(4), C(4), C(4), C(LV_BUTTONMATRIX_CTRL_CHECKED | 7),
        C(LV_KEYBOARD_CTRL_BUTTON_FLAGS | 6), C(3), C(3), C(3), C(3), C(3), C(3), C(3), C(3), C(3), C(3), C(LV_BUTTONMATRIX_CTRL_CHECKED | 7),
        C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(1), C(1), C(1), C(1), C(1), C(1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1), C(LV_BUTTONMATRIX_CTRL_CHECKED | 1),
        C(LV_KEYBOARD_CTRL_BUTTON_FLAGS | 2), C(LV_BUTTONMATRIX_CTRL_CHECKED | 2), C(6), C(LV_BUTTONMATRIX_CTRL_CHECKED | 2), C(LV_KEYBOARD_CTRL_BUTTON_FLAGS | 2)
    };
    static const char* const azerty_upper_map[] = {
        "1#", "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", LV_SYMBOL_BACKSPACE, "\n",
        "abc", "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", LV_SYMBOL_NEW_LINE, "\n",
        "_", "-", "W", "X", "C", "V", "B", "N", ".", ",", "!", "?", "\n",
        LV_SYMBOL_KEYBOARD, LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""
    };
#endif

    lv_obj_t* kb = lv_keyboard_create(parent);
    if (floating) lv_obj_add_flag(kb, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_size(kb, theme::kScreenWidth, height);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(kb, theme::col_bar(), 0);
    lv_obj_set_style_bg_color(kb, theme::col_btn(), LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, theme::col_text(), LV_PART_ITEMS);
    // Single documented exception to ui::icons: LVGL's built-in keyboard map renders
    // LV_SYMBOL_* glyphs, which only exist in the bundled Montserrat font.
    lv_obj_set_style_text_font(kb, &lv_font_montserrat_16, LV_PART_ITEMS);
#if !defined(MURIS_LANG_EN)
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_LOWER, azerty_lower_map, azerty_ctrl);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_UPPER, azerty_upper_map, azerty_ctrl);
#endif
    return kb;
}

} // namespace ui
