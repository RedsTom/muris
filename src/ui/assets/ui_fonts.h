#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(font_lucide_22);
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

/* Lucide Icons (lucide-static 0.545.0, see generated font_lucide_22.c / font_lucide_44.c) */
inline constexpr const char* kArrowDown    = "\xEE\x81\x82"; /* arrow-down e042 */
inline constexpr const char* kArrowUp      = "\xEE\x81\x8A"; /* arrow-up e04a */
inline constexpr const char* kBlinds       = "\xEE\x8F\x84"; /* blinds e3c4 */
inline constexpr const char* kBot          = "\xEE\x86\xBB"; /* bot e1bb */
inline constexpr const char* kCheck        = "\xEE\x81\xAC"; /* check e06c */
inline constexpr const char* kChevronLeft  = "\xEE\x81\xAE"; /* chevron-left e06e */
inline constexpr const char* kChevronRight = "\xEE\x81\xAF"; /* chevron-right e06f */
inline constexpr const char* kClapperboard = "\xEE\x8A\x9B"; /* clapperboard e29b */
inline constexpr const char* kClock        = "\xEE\x82\x87"; /* clock e087 */
inline constexpr const char* kDelete       = "\xEE\x82\xAE"; /* delete e0ae */
inline constexpr const char* kDoorOpen     = "\xEE\x8F\x9A"; /* door-open e3da */
inline constexpr const char* kDroplet      = "\xEE\x82\xB4"; /* droplet e0b4 */
inline constexpr const char* kEye          = "\xEE\x82\xBA"; /* eye e0ba */
inline constexpr const char* kEyeOff       = "\xEE\x82\xBB"; /* eye-off e0bb */
inline constexpr const char* kGlobe        = "\xEE\x83\xA8"; /* globe e0e8 */
inline constexpr const char* kHome         = "\xEE\x83\xB5"; /* house e0f5 */
inline constexpr const char* kLayoutGrid   = "\xEE\x83\xBF"; /* layout-grid e0ff */
inline constexpr const char* kLock         = "\xEE\x84\x8B"; /* lock e10b */
inline constexpr const char* kMenu         = "\xEE\x84\x95"; /* menu e115 */
inline constexpr const char* kMonitor      = "\xEE\x84\x9D"; /* monitor e11d */
inline constexpr const char* kMoon         = "\xEE\x84\x9E"; /* moon e11e */
inline constexpr const char* kPaintbrush   = "\xEE\x8B\xA7"; /* paintbrush e2e7 */
inline constexpr const char* kPalette      = "\xEE\x87\x9D"; /* palette e1dd */
inline constexpr const char* kPause        = "\xEE\x84\xAE"; /* pause e12e */
inline constexpr const char* kPlay         = "\xEE\x84\xBC"; /* play e13c */
inline constexpr const char* kPlug         = "\xEE\x8E\x83"; /* plug e383 */
inline constexpr const char* kPlus         = "\xEE\x84\xBD"; /* plus e13d */
inline constexpr const char* kPower        = "\xEE\x85\x80"; /* power e140 */
inline constexpr const char* kRefresh      = "\xEE\x85\x85"; /* refresh-cw e145 */
inline constexpr const char* kSettings     = "\xEE\x85\x94"; /* settings e154 */
inline constexpr const char* kShield       = "\xEE\x85\x98"; /* shield e158 */
inline constexpr const char* kSliders      = "\xEE\x8A\x9A"; /* sliders-horizontal e29a */
inline constexpr const char* kSquare       = "\xEE\x85\xA7"; /* square e167 */
inline constexpr const char* kStop         = "\xEE\x85\xA7"; /* square e167 (stop alias) */
inline constexpr const char* kSun          = "\xEE\x85\xB8"; /* sun e178 */
inline constexpr const char* kThermometer  = "\xEE\x86\x86"; /* thermometer e186 */
inline constexpr const char* kTriangleAlert= "\xEE\x86\x93"; /* triangle-alert e193 */
inline constexpr const char* kUnlock       = "\xEE\x84\x8C"; /* lock-open e10c */
inline constexpr const char* kWifi         = "\xEE\x86\xAE"; /* wifi e1ae */
inline constexpr const char* kX            = "\xEE\x86\xB2"; /* x e1b2 */
inline constexpr const char* kZap          = "\xEE\x86\xB4"; /* zap e1b4 */
inline constexpr const char* kBolt         = kZap;            /* legacy alias */
inline constexpr const char* kGear         = kSettings;      /* legacy alias */

} // namespace ui::icons
