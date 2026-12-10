idf_component_register(
    SRCS
        "main.cpp"
        "ha_client_esp.cpp"
        "wifi_manager_esp.cpp"
        "backlight_esp.cpp"
        "../../src/app/app_state.cpp"
        "../../src/app/settings_store.cpp"
        "../../src/ui/ui_widgets.cpp"
        "../../src/ui/ui_device_modal.cpp"
        "../../src/ui/ui_lockscreen.cpp"
        "../../src/ui/ui_settings.cpp"
        "../../src/ui/ui_weather.cpp"
        "../../src/ui/ui_energy.cpp"
        "../../src/ui/ui_dashboard.cpp"
        "../../src/ui/assets/ui_images.c"
        "../../src/ui/assets/font_feather_22.c"
        "../../src/ui/assets/font_feather_44.c"
        "../../src/ui/assets/font_outfit_18.c"
        "../../src/ui/assets/font_outfit_24.c"
        "../../src/ui/assets/font_outfit_32.c"
        "../../src/ui/assets/font_outfit_48.c"
        "../../src/ui/assets/font_outfit_128.c"
    INCLUDE_DIRS
        "."
        "../../src"
    REQUIRES
        json
        esp_lcd
        driver
        mbedtls
)
set_source_files_properties(
    "main.cpp"
    "ha_client_esp.cpp"
    "../../src/app/app_state.cpp"
    "../../src/ui/ui_widgets.cpp"
    "../../src/ui/ui_device_modal.cpp"
    "../../src/ui/ui_weather.cpp"
    "../../src/ui/ui_energy.cpp"
    "../../src/ui/ui_dashboard.cpp"
    PROPERTIES COMPILE_FLAGS "-std=gnu++17"
)
if(DEFINED MURIS_LANG AND MURIS_LANG STREQUAL "en")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MURIS_LANG_EN)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MURIS_LANG_FR)
endif()
