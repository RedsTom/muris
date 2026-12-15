#pragma once

#include <stddef.h>
#include "esp_lcd_jd9365.h"

#ifdef __cplusplus
extern "C" {
#endif

const jd9365_lcd_init_cmd_t* guition_jc8012_get_jd9365_init_cmds(size_t* out_count);

#ifdef __cplusplus
}
#endif
