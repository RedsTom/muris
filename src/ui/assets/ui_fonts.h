#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(font_feather_22);
LV_FONT_DECLARE(font_feather_44);
LV_FONT_DECLARE(font_outfit_18);
LV_FONT_DECLARE(font_outfit_24);
LV_FONT_DECLARE(font_outfit_32);
LV_FONT_DECLARE(font_outfit_48);
LV_FONT_DECLARE(font_outfit_128);

#ifdef __cplusplus
}
#endif

/* Convenience aliases for typography */
#define font_inter_18  font_outfit_18
#define font_inter_24  font_outfit_24
#define font_inter_32  font_outfit_32
#define font_inter_48  font_outfit_48
#define font_inter_128 font_outfit_128

namespace ui::icons {

/* Official Feather Icons (feather-icons / react-native-vector-icons Feather.ttf) */
inline constexpr const char* kArrowDown   = "\xEF\x84\x8C"; /* 0xf10c arrow-down */
inline constexpr const char* kArrowUp     = "\xEF\x84\x94"; /* 0xf114 arrow-up */
inline constexpr const char* kCheck       = "\xEF\x84\xAB"; /* 0xf12b check */
inline constexpr const char* kClock       = "\xEF\x84\xB9"; /* 0xf139 clock */
inline constexpr const char* kDroplet     = "\xEF\x85\x9E"; /* 0xf15e droplet */
inline constexpr const char* kEye         = "\xEF\x85\xA3"; /* 0xf163 eye */
inline constexpr const char* kEyeOff      = "\xEF\x85\xA4"; /* 0xf164 eye-off */
inline constexpr const char* kGlobe       = "\xEF\x85\xBC"; /* 0xf17c globe */
inline constexpr const char* kHome        = "\xEF\x86\x84"; /* 0xf184 home */
inline constexpr const char* kLock        = "\xEF\x86\x93"; /* 0xf193 lock */
inline constexpr const char* kMenu        = "\xEF\x86\x9C"; /* 0xf19c menu */
inline constexpr const char* kMoon        = "\xEF\x86\xA7"; /* 0xf1a7 moon */
inline constexpr const char* kPlus        = "\xEF\x87\x80"; /* 0xf1c0 plus */
inline constexpr const char* kPower       = "\xEF\x87\x84"; /* 0xf1c4 power */
inline constexpr const char* kRefresh     = "\xEF\x87\x88"; /* 0xf1c8 refresh-cw */
inline constexpr const char* kGear        = "\xEF\x87\x93"; /* 0xf1d3 settings */
inline constexpr const char* kShield      = "\xEF\x87\x96"; /* 0xf1d6 shield */
inline constexpr const char* kSliders     = "\xEF\x87\xA0"; /* 0xf1e0 sliders */
inline constexpr const char* kStop        = "\xEF\x87\xA4"; /* 0xf1e4 square */
inline constexpr const char* kSun         = "\xEF\x87\xA7"; /* 0xf1e7 sun */
inline constexpr const char* kThermometer = "\xEF\x87\xAE"; /* 0xf1ee thermometer */
inline constexpr const char* kUnlock      = "\xEF\x88\x81"; /* 0xf201 unlock */
inline constexpr const char* kWifi        = "\xEF\x88\x92"; /* 0xf212 wifi */
inline constexpr const char* kX           = "\xEF\x88\x95"; /* 0xf215 x */
inline constexpr const char* kBolt        = "\xEF\x88\x9A"; /* 0xf21a zap */

} // namespace ui::icons
