# AGENTS.md — Muris

Reference guide for agents working on **Muris**, a touch-screen wall dashboard for Home Assistant (1280×800 landscape) written in C++17 / LVGL 9, targeting the **Guition JC8012P4A1C-I-W-Y** board (ESP32-P4 + ESP32-C6) and a Windows PC simulator (SDL2).

## Repository Architecture

Strict separation between portable logic and hardware/OS implementations:

- `src/platform/`: Abstract interfaces only (`ha_client.h`, `wifi_manager.h`, `backlight.h`). No Windows or ESP-IDF dependencies.
- `src/app/`: Portable C++17 business logic (`domain_types.hpp`, `app_state.*`, `ha_ws_protocol.*`, `ha_entity_parser.*`, `energy_manager.*`, `weather_manager.*`, `settings_store.*`, `home_layout.*`, `ota_manager.*`, `json_helpers.hpp`, `i18n.hpp` + `i18n/{fr,en}.hpp`). Dynamic Home Assistant discovery (entities, areas, weather, energy), JSON/NVS persistence interface (`ISettingsStore`), compile-time localization (`MURIS_LANG_FR` / `MURIS_LANG_EN`).
- `src/ui/`: Modular LVGL 9 interface (`ui_dashboard.*`, `ui_control_panel.*`, `ui_temperatures.*`, `ui_drawer_layout.*`, `ui_lockscreen.*`, `ui_widgets.*`, `ui_device_modal.*`, `ui_modal_*.cpp`, `ui_weather.*`, `ui_energy.*`, `ui_settings*.*` (including `ui_settings_personalization.*`), `ui_keyboard.*`, `ui_theme.hpp`).
- `src/ui/assets/`: Generated fonts (`Outfit` 400/800, `Lucide Icons` 22/44) and weather / mountain images.
- `sim/`: Windows target (SDL2, `WinHaClient` via IXWebSocket + mbedTLS `ws://`/`wss://`, `WinWifiManager`, `WinBacklight`, `env_config.*`).
- `firmware/`: ESP-IDF (`esp32p4`) target with `idf_component.yml`, `EspHaClient`, `EspWifiManager`, `EspBacklight` stubs, NVS settings store and `EspOtaPlatform` (HTTPS OTA with SHA-256 check).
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

# Regenerate embedded fonts (needs node + lv_font_conv)
# Outfit 400/800: `--range 0x20-0x7F --range 0xA0-0xFF --symbols "°.•"`.
# Lucide 22/44: `--font lucide.ttf -r <codepoints>` with the codepoints used in
# `src/ui/assets/ui_fonts.h` (the exact list is in the header of font_lucide_*.c).
# After adding an icon, add its codepoint to font_lucide_22.c and font_lucide_44.c
# and expose it as a constant in `ui::icons`.
```

> On Windows, stop `controlscreen_sim.exe` before relinking to avoid `LNK1104`.

## Conventions and Gotchas

- **C++17 / SOLID / DRY**: keep files short and modular; never hardcode entity IDs or room names.
- **ESP-IDF sync**: any new `.cpp` added under `src/app/` or `src/ui/` must also be listed in `firmware/main/CMakeLists.txt` (`SRCS` and `set_source_files_properties`).
- **Compile-time i18n**: all UI strings live in `src/app/i18n/fr.hpp` and `src/app/i18n/en.hpp` (selected via `src/app/i18n.hpp`, `MURIS_LANG_FR` / `MURIS_LANG_EN`). Never introduce runtime translation maps.
- **UTF-8 & fonts**:
  - MSVC compiles with `/utf-8`.
  - `Outfit` fonts embed a trimmed glyph subset (ASCII + French accents + `°` + `•`). Avoid missing glyphs such as `³` or `€` (use `m3` and `EUR`).
  - All UI icons must come exclusively from `ui::icons` (`font_lucide_22` / `font_lucide_44`).
- **LVGL 9 pitfalls**:
  - Never combine `LV_SIZE_CONTENT` width with `LV_FLEX_ALIGN_END` on `theme::make_row` (use `LV_FLEX_ALIGN_START` inside a `SPACE_BETWEEN` parent).
  - To resize an `lv_image`, use `lv_obj_set_size(img, w, h)` + `lv_image_set_inner_align(img, LV_IMAGE_ALIGN_STRETCH)`.
  - On `LV_EVENT_LONG_PRESSED` opening a modal, call `lv_indev_wait_release(lv_indev_active())` before opening the modal.
- **Releases & `VERSION`**:
  - `VERSION` tracks the **in-development `-beta` version** (e.g. `1.1.5-beta` while working toward `v1.1.5`). Local ESP-IDF builds read `VERSION` (auto-appending `-beta` if absent).
  - When cutting a release `vX.Y.Z`: ensure `VERSION` matches `X.Y.Z-beta` (adjust it first if releasing a minor/major bump instead of a patch), create and push tag `vX.Y.Z` (CI builds the stable artifact with `MURIS_VERSION=vX.Y.Z`), and **after the release**, bump `VERSION` on `main` to the next dev version (`X.Y.(Z+1)-beta`, e.g. `1.1.6-beta` after `v1.1.5` — CI auto-bumps `main`, or bump it manually if needed or when targeting a non-patch next version).
