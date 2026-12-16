set(APP_SRCS
    "../../src/app/app_state.cpp"
    "../../src/app/device_cache.cpp"
    "../../src/app/device_commands.cpp"
    "../../src/app/energy_manager.cpp"
    "../../src/app/entity_labels.cpp"
    "../../src/app/ha_entity_parser.cpp"
    "../../src/app/home_layout.cpp"
    "../../src/app/ota_manager.cpp"
    "../../src/app/ha_ws_protocol.cpp"
    "../../src/app/loading_status.cpp"
    "../../src/app/settings_store.cpp"
    "../../src/app/weather_manager.cpp"
)

set(UI_SRCS
    "../../src/ui/ui_control_panel.cpp"
    "../../src/ui/ui_dashboard.cpp"
    "../../src/ui/ui_device_modal.cpp"
    "../../src/ui/ui_drawer_layout.cpp"
    "../../src/ui/ui_energy.cpp"
    "../../src/ui/ui_keyboard.cpp"
    "../../src/ui/ui_lockscreen.cpp"
    "../../src/ui/ui_modal_alarm_vacuum.cpp"
    "../../src/ui/ui_modal_climate.cpp"
    "../../src/ui/ui_modal_history.cpp"
    "../../src/ui/ui_modal_light_cover.cpp"
    "../../src/ui/ui_quick_panel.cpp"
    "../../src/ui/ui_settings.cpp"
    "../../src/ui/ui_settings_advanced.cpp"
    "../../src/ui/ui_settings_devices.cpp"
    "../../src/ui/ui_settings_display.cpp"
    "../../src/ui/ui_settings_personalization.cpp"
    "../../src/ui/ui_settings_general.cpp"
    "../../src/ui/ui_settings_security.cpp"
    "../../src/ui/ui_settings_wifi.cpp"
    "../../src/ui/ui_temperatures.cpp"
    "../../src/ui/ui_weather.cpp"
    "../../src/ui/ui_widgets.cpp"
)

set(ASSET_SRCS
    "../../src/ui/assets/font_lucide_22.c"
    "../../src/ui/assets/font_lucide_44.c"
    "../../src/ui/assets/font_outfit_18.c"
    "../../src/ui/assets/font_outfit_24.c"
    "../../src/ui/assets/font_outfit_32.c"
    "../../src/ui/assets/font_outfit_48.c"
    "../../src/ui/assets/font_outfit_128.c"
    "../../src/ui/assets/ui_images.c"
)

set(FW_SRCS
    "main.cpp"
    "display_bsp.cpp"
    "backlight_esp.cpp"
    "settings_store_nvs.cpp"
    "wifi_manager_esp.cpp"
    "ha_client_esp.cpp"
    "ota_esp.cpp"
)

set(FW_C_SRCS
    "jd9365_guition_cmds.c"
)

idf_component_register(
    SRCS ${FW_SRCS} ${FW_C_SRCS} ${APP_SRCS} ${UI_SRCS} ${ASSET_SRCS}
    INCLUDE_DIRS "." "../../src" "${CMAKE_CURRENT_BINARY_DIR}"
    REQUIRES
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_ledc
        esp_event
        esp_hw_support
        esp_lcd
        esp_netif
        esp_wifi
        app_update
        esp_http_client
        mbedtls
        esp_app_format
        lwip
        nvs_flash
        spiffs
        espressif__cjson
        espressif__esp_lcd_jd9365
        espressif__esp_lcd_touch
        guition__esp_lcd_touch_gsl3680
        espressif__esp_lvgl_port
        espressif__esp_websocket_client
        espressif__esp_hosted
        espressif__esp_wifi_remote
        lvgl__lvgl
)

if(CONFIG_MURIS_LANG_EN)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MURIS_LANG_EN=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MURIS_LANG_FR=1)
endif()

set_source_files_properties(
    ${FW_SRCS} ${APP_SRCS} ${UI_SRCS}
    PROPERTIES COMPILE_OPTIONS "-std=gnu++17"
)

# Bake root .env Home Assistant credentials into a build-dir-only header when present.
# Disable with -DMURIS_DISABLE_ENV_BAKE=ON if the device must not embed HA_TOKEN.
option(MURIS_DISABLE_ENV_BAKE "Do not bake .env HA credentials into firmware" OFF)

set(MURIS_DOTENV_PATH "${CMAKE_CURRENT_LIST_DIR}/../../.env")
set(MURIS_ENV_HA_URL "")
set(MURIS_ENV_HA_TOKEN "")
set(MURIS_ENV_HA_WEATHER_ENTITY "")
set(MURIS_ENV_HA_ENERGY_ELEC "")
set(MURIS_ENV_HA_ENERGY_WATER "")
set(MURIS_ENV_HA_LOCKED 0)

if(NOT MURIS_DISABLE_ENV_BAKE)
    if(EXISTS "${MURIS_DOTENV_PATH}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MURIS_DOTENV_PATH}")
        file(STRINGS "${MURIS_DOTENV_PATH}" MURIS_ENV_LINES ENCODING UTF-8)
        foreach(line ${MURIS_ENV_LINES})
            string(STRIP "${line}" trimmed)
            if(trimmed STREQUAL "" OR trimmed MATCHES "^#")
                continue()
            endif()
            if(trimmed MATCHES "^([A-Za-z0-9_]+)=(.*)$")
                set(k "${CMAKE_MATCH_1}")
                set(v "${CMAKE_MATCH_2}")
                string(STRIP "${v}" v)
                string(REGEX REPLACE "^\"(.*)\"$" "\\1" v "${v}")
                string(REGEX REPLACE "^'(.*)'$" "\\1" v "${v}")
                string(REPLACE "\\" "\\\\" v "${v}")
                string(REPLACE "\"" "\\\"" v "${v}")
                if(k STREQUAL "HA_URL")
                    set(MURIS_ENV_HA_URL "${v}")
                elseif(k STREQUAL "HA_TOKEN")
                    set(MURIS_ENV_HA_TOKEN "${v}")
                elseif(k STREQUAL "HA_WEATHER_ENTITY")
                    set(MURIS_ENV_HA_WEATHER_ENTITY "${v}")
                elseif(k STREQUAL "HA_ENERGY_ELEC_ENTITY")
                    set(MURIS_ENV_HA_ENERGY_ELEC "${v}")
                elseif(k STREQUAL "HA_ENERGY_WATER_ENTITY")
                    set(MURIS_ENV_HA_ENERGY_WATER "${v}")
                endif()
            endif()
        endforeach()
    endif()

    if(NOT MURIS_ENV_HA_URL STREQUAL "" AND NOT MURIS_ENV_HA_TOKEN STREQUAL ""
       AND NOT MURIS_ENV_HA_TOKEN STREQUAL "REMPLACER_PAR_VOTRE_TOKEN_LONGUE_DUREE"
       AND NOT MURIS_ENV_HA_TOKEN STREQUAL "your_long_lived_access_token")
        set(MURIS_ENV_HA_LOCKED 1)
        message(WARNING "Muris: baking Home Assistant credentials from .env into firmware (secrets in flash, HA config locked in Settings)")
    endif()
else()
    message(STATUS "Muris: .env HA credential baking disabled (-DMURIS_DISABLE_ENV_BAKE=ON); configure HA in Settings")
endif()

if(DEFINED ENV{MURIS_OTA_MANIFEST_URL})
    set(MURIS_OTA_MANIFEST_URL "$ENV{MURIS_OTA_MANIFEST_URL}")
else()
    set(MURIS_OTA_MANIFEST_URL "")
endif()

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/muris_build_env.h"
"#pragma once\n"
"#define MURIS_ENV_HA_LOCKED ${MURIS_ENV_HA_LOCKED}\n"
"#define MURIS_ENV_HA_URL \"${MURIS_ENV_HA_URL}\"\n"
"#define MURIS_ENV_HA_TOKEN \"${MURIS_ENV_HA_TOKEN}\"\n"
"#define MURIS_ENV_HA_WEATHER_ENTITY \"${MURIS_ENV_HA_WEATHER_ENTITY}\"\n"
"#define MURIS_ENV_HA_ENERGY_ELEC \"${MURIS_ENV_HA_ENERGY_ELEC}\"\n"
"#define MURIS_ENV_HA_ENERGY_WATER \"${MURIS_ENV_HA_ENERGY_WATER}\"\n"
"#define MURIS_OTA_MANIFEST_URL \"${MURIS_OTA_MANIFEST_URL}\"\n"
)
