# AGENTS.md — Muris

Reference guide for agents working on **Muris**, a touch-screen wall dashboard for Home Assistant (1280×800 landscape) written in C++17 / LVGL 9, targeting the **Guition JC8012P4A1C-I-W-Y** board (ESP32-P4 + ESP32-C6) and a Windows PC simulator (SDL2).

## Repository Architecture

Strict separation between portable logic and hardware/OS implementations:

- `src/platform/`: Abstract interfaces only (`ha_client.h`, `wifi_manager.h`, `backlight.h`). No Windows or ESP-IDF dependencies.
- `src/app/`: Portable C++17 business logic (`domain_types.hpp`, `app_state.*`, `ha_ws_protocol.*`, `ha_entity_parser.*`, `energy_manager.*`, `weather_manager.*`, `settings_store.*`, `json_helpers.hpp`, `i18n.hpp` + `i18n/{fr,en}.hpp`). Dynamic Home Assistant discovery (entities, areas, weather, energy), JSON/NVS persistence interface (`ISettingsStore`), compile-time localization (`MURIS_LANG_FR` / `MURIS_LANG_EN`).
- `src/ui/`: Modular LVGL 9 interface (`ui_dashboard.*`, `ui_control_panel.*`, `ui_temperatures.*`, `ui_drawer_layout.*`, `ui_lockscreen.*`, `ui_widgets.*`, `ui_device_modal.*`, `ui_modal_*.cpp`, `ui_weather.*`, `ui_energy.*`, `ui_settings*.*`, `ui_keyboard.*`, `ui_theme.hpp`).
- `src/ui/assets/`: Generated fonts (`Outfit` 400/800, `Feather Icons` 22/44) and weather / mountain images.
- `sim/`: Windows target (SDL2, `WinHaClient` via IXWebSocket + mbedTLS `ws://`/`wss://`, `WinWifiManager`, `WinBacklight`, `env_config.*`).
- `firmware/`: ESP-IDF (`esp32p4`) skeleton with `idf_component.yml` and `EspHaClient`, `EspWifiManager`, `EspBacklight` stubs.
- `docker/`: Local Home Assistant test environment with virtual entities (`docker-compose.yml` + `ha-config/configuration.yaml`).

## Build and Test Commands

The project uses `mise` + `xmake` (configured in `mise.toml` and `xmake.lua`):

```powershell
# Build the Windows simulator (fr by default, or --lang=en)
mise exec -- xmake f --lang=fr -y
mise exec -- xmake -y

# Clean rebuild (required after adding a new .cpp file under src/)
mise exec -- xmake -r -y

# Smoke test (launches UI, runs a few frames, and exits with code 0)
mise exec -- xmake run controlscreen_sim --smoke-test

# Run portable src/app unit tests (settings, parsers, weather, energy, protocol, AppState)
mise exec -- xmake run controlscreen_tests

# Capture BMP screenshots into docs/screenshots/
mise exec -- xmake run controlscreen_sim --screenshots

# Regenerate embedded fonts from src/ui/assets/*.ttf (needs node + lv_font_conv)
# Outfit 400/800 + Feather 22/44, trimmed glyph subset (ASCII + French accents + ° + •)
lv_font_conv --no-compress --format lvgl --bpp 4 --size 22 \
  --font src/ui/assets/feather.ttf --range 0x20-0x7F \
  --symbols "check,x,plus,chevron-left,chevron-right,wifi,settings,power,lock,unlock,home,thermometer,wind,droplet,zap,calendar,star,arrow-up,arrow-down,refresh,shield,sliders,trash-2,edit-3,volume-2,play,pause,stop-circle,battery" \
  -o src/ui/assets/feather_22.c --lv-font-name feather_22
# Repeat for size 44 with 4x4 glyphs; Outfit uses `--range 0x20-0x7F --range 0xA0-0xFF --symbols "°.•"`.
```

> On Windows, stop `controlscreen_sim.exe` before relinking to avoid `LNK1104`.

## Conventions and Gotchas

- **C++17 / SOLID / DRY**: keep files short and modular; never hardcode entity IDs or room names.
- **ESP-IDF sync**: any new `.cpp` added under `src/app/` or `src/ui/` must also be listed in `firmware/main/CMakeLists.txt` (`SRCS` and `set_source_files_properties`).
- **Compile-time i18n**: all UI strings live in `src/app/i18n/fr.hpp` and `src/app/i18n/en.hpp` (selected via `src/app/i18n.hpp`, `MURIS_LANG_FR` / `MURIS_LANG_EN`). Never introduce runtime translation maps.
- **UTF-8 & fonts**:
  - MSVC compiles with `/utf-8`.
  - `Outfit` fonts embed a trimmed glyph subset (ASCII + French accents + `°` + `•`). Avoid missing glyphs such as `³` or `€` (use `m3` and `EUR`).
  - All UI icons must come exclusively from `ui::icons` (`font_feather_22` / `font_feather_44`).
- **LVGL 9 pitfalls**:
  - Never combine `LV_SIZE_CONTENT` width with `LV_FLEX_ALIGN_END` on `theme::make_row` (use `LV_FLEX_ALIGN_START` inside a `SPACE_BETWEEN` parent).
  - To resize an `lv_image`, use `lv_obj_set_size(img, w, h)` + `lv_image_set_inner_align(img, LV_IMAGE_ALIGN_STRETCH)`.
  - On `LV_EVENT_LONG_PRESSED` opening a modal, call `lv_indev_wait_release(lv_indev_active())` before opening the modal.
