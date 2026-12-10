# Muris

**Tableau de bord mural tactile Home Assistant** en C++17 et **LVGL 9** (1280×800 paysage), conçu pour la carte **Guition JC8012P4A1C-I-W-Y** (ESP32-P4 + ESP32-C6) et livré avec un **simulateur Windows (SDL2)** complet connecté à Home Assistant en WebSocket (`ws://` et `wss://`).

---

## Aperçu

| Écran d'accueil | Panneau de contrôle |
| :---: | :---: |
| ![Accueil](docs/screenshots/01-accueil.png) | ![Panneau de contrôle](docs/screenshots/02-panneau-controle.png) |

| Températures & Humidité | Météo & Prévisions |
| :---: | :---: |
| ![Températures](docs/screenshots/03-temperatures.png) | ![Météo](docs/screenshots/04-meteo.png) |

| Énergie (Électricité & Eau) | Paramètres |
| :---: | :---: |
| ![Énergie](docs/screenshots/05-energie.png) | ![Paramètres](docs/screenshots/06-parametres.png) |

---

## Fonctionnalités

- **Découverte 100 % dynamique Home Assistant** : récupération automatique des pièces (`area_registry`, `device_registry`, `entity_registry`) et des entités (`get_states` + `state_changed` en temps réel), sans aucune entité codée en dur.
- **Écran d'accueil dynamique** : horloge et date en français, paysage de montagnes adaptatif (jour, nuit, pluie/orage, neige) et widget météo configuré.
- **Panneau de contrôle** : navigation par pièces, filtres dynamiques par catégorie (*Lumières*, *Volets*, *Alarmes*, *Aspirateurs*), action rapide *Tout éteindre*.
- **Contrôle fin par appui long (modales)** :
  - **Lumières** : variateur de luminosité `0–100 %` et raccourcis.
  - **Volets** : slider `0–100 %`, préréglages (`0–100 %`) et `Ouvrir / Stop / Fermer`.
  - **Thermostats** : slider de consigne et sélection de tous les modes HVAC et préréglages disponibles.
  - **Alarme** : pavé numérique PIN tactile pour désarmer.
  - **Aspirateurs robots** : sélection multi-pièces et lancement ciblé.
- **Onglet Températures & Humidité** : regroupement par thermostats, températures et humidité, filtrage par pièce/type et tri (défaut, nom, valeur).
- **Onglet Météo** *(masqué si non disponible)* : métriques actuelles complètes, prévisions heure par heure et jour par jour (`weather.get_forecasts`).
- **Onglet Énergie** *(masqué si non configuré)* : découverte automatique via `energy/get_prefs` (`recorder/statistics_during_period`), navigation jour par jour, graphiques en barres heure par heure lorsqu'ils existent, et suivi des coûts (`EUR`).
- **Paramètres complets & persistance** : masquage et **renommage personnalisé** des appareils avec clavier tactile, choix du capteur de température intérieure du header, réglage de la luminosité et mise en veille par overlay tactile, configuration Wi-Fi (scan + clavier AZERTY), reconnexion manuelle à Home Assistant.

---

## Architecture

```text
├── src/
│   ├── platform/       # Interfaces abstraites (IHaClient, IWifiManager, IBacklight)
│   ├── app/            # AppState, types métier, SettingsStore (persistance JSON/NVS)
│   └── ui/             # Vues LVGL 9 (Dashboard, LockScreen, Weather, Energy, Settings, Modals)
├── sim/                # Simulateur Windows (SDL2 + IXWebSocket/mbedTLS + .env)
├── firmware/           # Squelette ESP-IDF v6.1+ (ESP32-P4 + JD9365 + GSL3680 + ESP-Hosted)
└── docker/             # Environnement Home Assistant local de démonstration
```

---

## Démarrage rapide (Simulateur Windows)

### 1. Prérequis

- [mise](https://mise.jdx.dev/) (gère `xmake` automatiquement via `mise.toml`)
- Compilateur C/C++ Windows (Visual Studio Build Tools / MSVC 2022)

### 2. Configuration `.env`

Copiez `.env.example` vers `.env` et renseignez votre instance Home Assistant :

```env
HA_URL=ws://localhost:8123/api/websocket
# ou wss://mon-ha.exemple.fr/api/websocket (ajouter HA_TLS_INSECURE=1 si certificat auto-signé)
HA_TOKEN=votre_token_longue_duree
HA_WEATHER_ENTITY=weather.maison

# Optionnel (auto-détecté depuis Home Assistant Énergie si omis)
# HA_ENERGY_ELEC_ENTITY=sensor.linky_energie
# HA_ENERGY_WATER_ENTITY=sensor.eau_jour
```

### 3. Compilation & exécution

```powershell
# Installer xmake via mise (première fois)
mise install

# Compiler le simulateur (langue au build : fr par défaut, ou --lang=en)
mise exec -- xmake f --lang=fr -y
mise exec -- xmake -y

# Lancer le simulateur (1280x800)
mise exec -- xmake run controlscreen_sim

# Test de fumée
mise exec -- xmake run controlscreen_sim --smoke-test
```

---

## Environnement Home Assistant de test (Docker)

Un serveur Home Assistant préconfiguré avec des entités virtuelles (lumières, volets, thermostat, alarme code `1234`, capteurs) est fourni dans `docker/` :

```powershell
cd docker
docker compose up -d
```

Accédez ensuite à `http://localhost:8123`, créez un jeton d'accès longue durée dans votre profil Home Assistant, et placez-le dans `.env`.

---

## Cible matérielle finale (ESP-IDF)

- **Carte** : Guition `JC8012P4A1C-I-W-Y` (ESP32-P4 dual-core RISC-V 32 Mo PSRAM / 16 Mo Flash + ESP32-C6 Wi-Fi 6 / BLE)
- **Écran** : IPS 10,1" 1280×800 (`espressif/esp_lcd_jd9365`)
- **Tactile** : Capacitif `guition/esp_lcd_touch_gsl3680` sur I2C
- **Connectivité** : `espressif/esp_hosted`

```bash
cd firmware
idf.py set-target esp32p4
idf.py build
```
