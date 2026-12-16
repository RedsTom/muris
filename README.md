# Muris

**Touch-screen wall dashboard for Home Assistant** built with **C++17** and **LVGL 9** (1280×800 landscape), targeting the **Guition JC8012P4A1C-I-W-Y** (ESP32-P4 + ESP32-C6) and shipping with a full **Windows simulator (SDL2)** connected to Home Assistant over WebSocket (`ws://` and `wss://`).

---

## Screenshots

| Home Screen | Control Panel |
| :---: | :---: |
| ![Home](docs/screenshots/01-accueil.png) | ![Control Panel](docs/screenshots/02-panneau-controle.png) |

| Temperatures & Humidity | Weather & Forecasts |
| :---: | :---: |
| ![Temperatures](docs/screenshots/03-temperatures.png) | ![Weather](docs/screenshots/04-meteo.png) |

| Energy (Electricity & Water) | Settings |
| :---: | :---: |
| ![Energy](docs/screenshots/05-energie.png) | ![Settings](docs/screenshots/06-parametres.png) |

---

## Features

- **100% Dynamic Home Assistant Discovery**: automatically fetches areas (`area_registry`, `device_registry`, `entity_registry`) and entities (`get_states` + real-time `state_changed` events), with zero hardcoded IDs or room names.
- **Adaptive Home Screen**: clock and date, dynamic mountain landscape with animated weather (sun rays, clouds, rain, snow), and a configurable widget slot (weather, scenes, lights, sensors, energy, alerts or none).
- **Control Panel**: room navigation drawer, dynamic category filters (*Lights*, *Covers*, *Alarms*, *Vacuums*), and quick *Turn off all* action.
- **Long-Press Detail Modals**:
  - **Lights**: `0–100%` brightness slider and quick presets.
  - **Covers**: `0–100%` position slider, presets (`0–100%`), and `Open / Stop / Close`.
  - **Thermostats**: target temperature slider and all available HVAC modes & presets.
  - **Alarm**: touch PIN keypad for disarming.
  - **Robot Vacuums**: multi-room selection for targeted cleaning.
- **Temperatures & Humidity Tab**: grouped by thermostats, temperatures, and humidity sensors, with room filtering, category filtering, and sorting (default, name, value).
- **Weather Tab** *(hidden when unavailable)*: full current metrics plus hourly and daily forecasts (`weather.get_forecasts`).
- **Energy Tab** *(hidden when unconfigured)*: automatic discovery via `energy/get_prefs` (`recorder/statistics_during_period`), day-by-day navigation, hourly bar charts when available, and daily cost tracking (`EUR`).
- **Settings & Persistence**: hide/show and **custom-rename** devices with an on-screen keyboard, choose the header indoor temperature sensor, adjust brightness & auto-sleep touch wake overlay, Wi-Fi setup (scan + AZERTY/QWERTY keyboard), manual Home Assistant reconnect, settings export/import, and security PIN / screen lock.
- **Personalization**: light or dark theme, home widget selection and entity configuration, and bottom navigation page visibility.
- **Firmware Updates (OTA)**: check a release manifest URL from *Settings > Advanced*, download over HTTPS, verify SHA-256, and reboot into the new partition. Release manifest generation/signing/verification scripts and a GitHub release workflow are included in `scripts/` and `.github/workflows/`.
- **Compile-Time Localization**: choose French (`--lang=fr`, default) or English (`--lang=en`) at build time with zero runtime overhead.

---

## Architecture

```text
├── src/
│   ├── platform/       # Abstract interfaces (IHaClient, IWifiManager, IBacklight)
│   ├── app/            # Portable logic: AppState, HaWsProtocol, parsers, Energy/Weather managers, SettingsStore, i18n/
│   └── ui/             # Modular LVGL 9 views (Dashboard, ControlPanel, Temperatures, LockScreen, Weather, Energy, Settings, Modals)
├── sim/                # Windows simulator (SDL2 + IXWebSocket/mbedTLS + .env)
├── firmware/           # ESP-IDF v6.1+ skeleton (ESP32-P4 + JD9365 + GSL3680 + ESP-Hosted)
└── docker/             # Local Home Assistant test environment
```

---

## Quick Start (Windows Simulator)

### 1. Prerequisites

- [mise](https://mise.jdx.dev/) (automatically manages `xmake` via `mise.toml`)
- Windows C/C++ compiler (Visual Studio Build Tools / MSVC 2022)

### 2. Configure `.env`

Copy `.env.example` to `.env` and set your Home Assistant credentials:

```env
HA_URL=ws://localhost:8123/api/websocket
# or wss://my-ha.example.com/api/websocket (add HA_TLS_INSECURE=1 in .env for self-signed certs)
HA_TOKEN=your_long_lived_access_token
HA_WEATHER_ENTITY=weather.home
# HA_TLS_INSECURE=1

# Optional (auto-discovered from Home Assistant Energy if omitted)
# HA_ENERGY_ELEC_ENTITY=sensor.grid_energy
# HA_ENERGY_WATER_ENTITY=sensor.water_daily
```

### 3. Build & Run

```powershell
# Install xmake via mise (first time)
mise install

# Build the simulator (compile-time language: fr by default, or --lang=en)
mise exec -- xmake f --lang=en -y
mise exec -- xmake -y

# Launch the simulator (1280x800)
mise exec -- xmake run controlscreen_sim

# Smoke test
mise exec -- xmake run controlscreen_sim --smoke-test

# Shortcut tasks defined in mise.toml
mise run build
mise run run
mise run smoke-test
mise run ha-up      # start local Docker Home Assistant
mise run ha-down    # stop local Docker Home Assistant
```

---

## Local Test Environment (Docker)

A preconfigured Home Assistant instance with virtual entities (lights, covers, thermostat, alarm code `1234`, sensors) is provided in `docker/`:

```powershell
cd docker
docker compose up -d
```

Open `http://localhost:8123`, create a long-lived access token in your Home Assistant profile, and put it in `.env`.

---

## Target Hardware (ESP-IDF)

- **Board**: Guition `JC8012P4A1C-I-W-Y` (ESP32-P4 dual-core RISC-V, 32 MB PSRAM / 16 MB Flash + ESP32-C6 Wi-Fi 6 / BLE)
- **Display**: 10.1" IPS 1280×800 (`espressif/esp_lcd_jd9365`)
- **Touch**: Capacitive `guition/esp_lcd_touch_gsl3680` over I2C
- **Connectivity**: `espressif/esp_hosted`

> **Note:** `firmware/` currently contains the ESP-IDF skeleton and portable `HaWsProtocol` integration; MIPI-DSI (`JD9365`), touch (`GSL3680`), Wi-Fi (`esp_hosted`), and LEDC backlight drivers remain hardware stubs pending on-device bring-up.

> **Secrets:** When the root `.env` contains `HA_URL` and `HA_TOKEN`, the firmware build uses them as defaults: on first boot they preconfigure the panel and are saved in NVS (encrypted), so OTA updates keep the configuration. They stay editable from the Settings screen. Use `-DMURIS_DISABLE_ENV_BAKE=ON` to skip the bake and configure Home Assistant from the Settings screen instead.

```bash
cd firmware
idf.py set-target esp32p4
idf.py build                # French (default), HA configured in Settings
# or: idf.py -DMURIS_LANG_EN build
# .env URL/token are baked automatically when present
# optional: idf.py -DMURIS_DISABLE_ENV_BAKE=ON build   # configure HA from Settings instead
```

---

## License

This project is licensed under the [MIT License](LICENSE).
