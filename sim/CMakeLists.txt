cmake_minimum_required(VERSION 3.20)
project(controlscreen_sim LANGUAGES C CXX)

set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# ---------------------------------------------------------------------------
# LVGL 9
# ---------------------------------------------------------------------------
set(LV_CONF_INCLUDE_SIMPLE ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
FetchContent_Declare(
    lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG v9.2.2
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(lvgl)
target_include_directories(lvgl PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
    # LVGL 9's CMakeLists forces dllimport/dllexport on MSVC even for static builds.
    set_target_properties(lvgl PROPERTIES
        INTERFACE_COMPILE_DEFINITIONS "LV_LVGL_H_INCLUDE_SIMPLE;LV_CONF_INCLUDE_SIMPLE;LV_ATTRIBUTE_EXTERN_DATA="
    )
    target_compile_definitions(lvgl PRIVATE LV_ATTRIBUTE_EXTERN_DATA=)
endif()

# ---------------------------------------------------------------------------
# SDL2 (disable uninstall target to avoid collision with cJSON)
# ---------------------------------------------------------------------------
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL2_DISABLE_UNINSTALL ON CACHE BOOL "" FORCE)
FetchContent_Declare(
    SDL2
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-2.30.11
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL2)

# ---------------------------------------------------------------------------
# cJSON
# ---------------------------------------------------------------------------
set(ENABLE_CJSON_TEST OFF CACHE BOOL "" FORCE)
set(ENABLE_CJSON_UTILS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    cjson
    GIT_REPOSITORY https://github.com/DaveGamble/cJSON.git
    GIT_TAG v1.7.18
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(cjson)

# ---------------------------------------------------------------------------
# IXWebSocket (native Windows ws:// without OpenSSL)
# ---------------------------------------------------------------------------
set(USE_TLS OFF CACHE BOOL "" FORCE)
set(USE_ZLIB OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    ixwebsocket
    GIT_REPOSITORY https://github.com/machinezone/IXWebSocket.git
    GIT_TAG v11.4.5
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(ixwebsocket)

# ---------------------------------------------------------------------------
# Simulator Executable
# ---------------------------------------------------------------------------
set(APP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_executable(controlscreen_sim
    main.cpp
    sdl_display.cpp
    ha_client_win.cpp
    "${APP_ROOT}/src/app/app_state.cpp"
    "${APP_ROOT}/src/ui/ui_widgets.cpp"
    "${APP_ROOT}/src/ui/ui_dashboard.cpp"
)

target_include_directories(controlscreen_sim PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${APP_ROOT}/src"
    "${cjson_SOURCE_DIR}"
)

target_link_libraries(controlscreen_sim PRIVATE
    lvgl
    SDL2::SDL2
    SDL2::SDL2main
    cjson
    ixwebsocket
)

if(WIN32)
    target_link_libraries(controlscreen_sim PRIVATE ws2_32)
    add_custom_command(TARGET controlscreen_sim POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL2::SDL2>
            $<TARGET_FILE_DIR:controlscreen_sim>
        COMMENT "Copying SDL2.dll next to controlscreen_sim.exe"
    )
endif()
