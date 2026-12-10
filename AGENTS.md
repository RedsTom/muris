# AGENTS.md — Muris

Guide de référence pour les agents travaillant sur **Muris**, un tableau de bord mural tactile Home Assistant (1280×800 paysage) en C++17 / LVGL 9, ciblant la carte **Guition JC8012P4A1C-I-W-Y** (ESP32-P4 + ESP32-C6) et un simulateur PC Windows (SDL2).

## Architecture du dépôt

Séparation stricte entre logique portable et implémentations matérielles/OS :

- `src/platform/` : Interfaces abstraites uniquement (`ha_client.h`, `wifi_manager.h`, `backlight.h`). Aucune dépendance Windows ou ESP-IDF.
- `src/app/` : Logique métier portable C++17 (`domain_types.hpp`, `app_state.hpp/.cpp`, `settings_store.hpp/.cpp`). Découverte dynamique Home Assistant (entités, pièces, météo, énergie), persistance JSON/NVS.
- `src/ui/` : Interface LVGL 9 (`ui_dashboard.*`, `ui_lockscreen.*`, `ui_widgets.*`, `ui_device_modal.*`, `ui_weather.*`, `ui_energy.*`, `ui_settings.*`, `ui_theme.hpp`).
- `src/ui/assets/` : Polices générées (`Outfit` 400/800, `Feather Icons` 22/44) et images météo / montagnes.
- `sim/` : Cible Windows (SDL2, `WinHaClient` via IXWebSocket + mbedTLS `ws://`/`wss://`, `WinWifiManager`, `WinBacklight`).
- `firmware/` : Squelette ESP-IDF (`esp32p4`) avec `idf_component.yml` et stubs `EspHaClient`, `EspWifiManager`, `EspBacklight`.
- `docker/` : Environnement Home Assistant local de test avec entités virtuelles (`docker-compose.yml` + `ha-config/configuration.yaml`).

## Commandes de build et de test

Le projet utilise `mise` + `xmake` (configuré dans `mise.toml` et `xmake.lua`) :

```powershell
# Compiler le simulateur Windows (fr par défaut, ou --lang=en)
mise exec -- xmake f --lang=fr -y
mise exec -- xmake -y

# Reconstruire proprement (obligatoire après ajout d'un nouveau .cpp dans src/)
mise exec -- xmake -r -y

# Test de fumée (lance l'UI, exécute quelques frames et quitte avec code 0)
mise exec -- xmake run controlscreen_sim --smoke-test

# Générer les screenshots BMP dans docs/screenshots/
mise exec -- xmake run controlscreen_sim --screenshots
```

> Sous Windows, arrêter `controlscreen_sim.exe` avant de relinker pour éviter `LNK1104`.

## Conventions et points d'attention

- **C++17 / SOLID / DRY** : fichiers courts et segmentés, pas d'IDs ou pièces codés en dur dans le code.
- **Sync ESP-IDF** : tout nouveau `.cpp` ajouté dans `src/app/` ou `src/ui/` doit aussi être ajouté dans `firmware/main/CMakeLists.txt` (`SRCS` et `set_source_files_properties`).
- **UTF-8 & polices** :
  - MSVC compile avec `/utf-8`.
  - Les polices `Outfit` embarquent un sous-ensemble de glyphes (ASCII + accents français + `°` + `•`). Éviter les caractères absents comme `³` ou `€` (utiliser `m3` et `EUR`).
  - Toutes les icônes d'interface proviennent exclusivement de `ui::icons` (`font_feather_22` / `font_feather_44`).
- **Pièges LVGL 9** :
  - Ne jamais combiner `LV_SIZE_CONTENT` en largeur avec `LV_FLEX_ALIGN_END` sur `theme::make_row` (utiliser `LV_FLEX_ALIGN_START` dans un parent `SPACE_BETWEEN`).
  - Pour redimensionner une `lv_image`, utiliser `lv_obj_set_size(img, w, h)` + `lv_image_set_inner_align(img, LV_IMAGE_ALIGN_STRETCH)`.
  - Sur `LV_EVENT_LONG_PRESSED` ouvrant une modale, appeler `lv_indev_wait_release(lv_indev_active())` avant d'ouvrir la modale.
