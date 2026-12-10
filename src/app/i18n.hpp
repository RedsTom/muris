#pragma once

namespace i18n {

#if defined(MURIS_LANG_EN)

inline constexpr const char* kDaysFull[] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"
};
inline constexpr const char* kDaysShort[] = {
    "Sun.", "Mon.", "Tue.", "Wed.", "Thu.", "Fri.", "Sat."
};
inline constexpr const char* kMonthsFull[] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"
};
inline constexpr const char* kMonthsShort[] = {
    "Jan.", "Feb.", "Mar.", "Apr.", "May", "Jun.",
    "Jul.", "Aug.", "Sep.", "Oct.", "Nov.", "Dec."
};
inline constexpr const char* kWindDirs[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

/* Connection & loading */
inline constexpr const char* kOffline               = "Offline";
inline constexpr const char* kHaConfigMissing       = "Home Assistant config missing";
inline constexpr const char* kLoadingDevices        = "Loading devices from Home Assistant...";
inline constexpr const char* kLoadingDevicesShort   = "Loading devices...";
inline constexpr const char* kLoadingShort          = "Loading...";
inline constexpr const char* kNoData                = "No data";
inline constexpr const char* kConnectedHome         = "Connected to your home";
inline constexpr const char* kUnreachableHome       = "Unable to reach your home";
inline constexpr const char* kDisconnectedHome      = "Not connected to your home";

/* Weather */
inline constexpr const char* kWeatherStorm          = "Thunderstorms";
inline constexpr const char* kWeatherRainy          = "Rainy";
inline constexpr const char* kWeatherSnowy          = "Snowy";
inline constexpr const char* kWeatherCloudy         = "Cloudy";
inline constexpr const char* kWeatherClearNight     = "Clear night";
inline constexpr const char* kWeatherSunny          = "Sunny";
inline constexpr const char* kWeatherMinMaxFmt      = "Low %.0f° • High %.0f°";
inline constexpr const char* kWeatherBetweenFmt     = "Between %.0f°C and %.0f°C";
inline constexpr const char* kWeatherMinMaxFeelsFmt = "Low %.0f° • High %.0f° • Feels like %.0f°";
inline constexpr const char* kWeatherUnavailable    = "No weather data available.";
inline constexpr const char* kWeatherHumidity       = "Humidity";
inline constexpr const char* kWeatherWind           = "Wind";
inline constexpr const char* kWeatherPressure       = "Pressure";
inline constexpr const char* kWeatherUv             = "UV Index";
inline constexpr const char* kWeatherVisibility     = "Visibility";
inline constexpr const char* kWeatherDewPoint       = "Dew point";
inline constexpr const char* kWeatherClouds         = "Cloudiness";
inline constexpr const char* kWeatherHourly         = "Hourly forecast";
inline constexpr const char* kWeatherDaily          = "Daily forecast";
inline constexpr const char* kWeatherRainPctFmt     = "%d%% rain";
inline constexpr const char* kWeatherRainLabelFmt   = "Rain: %d%%";
inline constexpr const char* kWeatherWindFmt        = "Wind %.0f %s";

/* Navigation & Topbar */
inline constexpr const char* kNavControlPanel       = "Control Panel";
inline constexpr const char* kNavTemperatures       = "Temperatures";
inline constexpr const char* kNavWeather            = "Weather";
inline constexpr const char* kNavEnergy             = "Energy";
inline constexpr const char* kNavSettings           = "Settings";
inline constexpr const char* kNavSleep              = "Sleep";
inline constexpr const char* kTopTempsBothFmt       = "%.0f°C out • %.0f°C in";
inline constexpr const char* kTopTempsOutFmt        = "%.0f°C out";
inline constexpr const char* kTopTempsInFmt         = "%.0f°C in";
inline constexpr const char* kTopTempsUnavailable   = "Temperatures unavailable";

/* Rooms, filters & sorting */
inline constexpr const char* kAllRooms              = "All rooms";
inline constexpr const char* kFilterAll             = "All";
inline constexpr const char* kFilterLights          = "Lights";
inline constexpr const char* kFilterCovers          = "Covers";
inline constexpr const char* kFilterAlarms          = "Alarms";
inline constexpr const char* kFilterVacuums         = "Vacuums";
inline constexpr const char* kFilterThermostats     = "Thermostats";
inline constexpr const char* kFilterTemperatures    = "Temperatures";
inline constexpr const char* kFilterHumidity        = "Humidity";
inline constexpr const char* kTurnOffAll            = "Turn off all";
inline constexpr const char* kSortDefault           = "Sort: Default";
inline constexpr const char* kSortName              = "Sort: Name (A-Z)";
inline constexpr const char* kSortValAsc            = "Sort: Value +";
inline constexpr const char* kSortValDesc           = "Sort: Value -";

/* Section headers & empty states */
inline constexpr const char* kSecLights             = "Lights & Switches";
inline constexpr const char* kSecCovers             = "Covers";
inline constexpr const char* kSecAlarms             = "Alarms";
inline constexpr const char* kSecVacuums            = "Robot Vacuums";
inline constexpr const char* kSecThermostats        = "Thermostats";
inline constexpr const char* kSecTemperatures       = "Temperatures";
inline constexpr const char* kSecHumidity           = "Humidity";
inline constexpr const char* kEmptyRoom             = "No devices available in this room yet.";
inline constexpr const char* kEmptyTemps            = "No thermostats or sensors available.";

/* Device cards & modals */
inline constexpr const char* kLightOn               = "On";
inline constexpr const char* kLightOff              = "Off";
inline constexpr const char* kLightOnPctFmt         = "On • %d%%";
inline constexpr const char* kLightModalOn          = "On (tap to turn off)";
inline constexpr const char* kLightModalOff         = "Off (tap to turn on)";
inline constexpr const char* kBrightness            = "Brightness";
inline constexpr const char* kPosition              = "Position";
inline constexpr const char* kCoverOpen             = "Open";
inline constexpr const char* kCoverStop             = "Stop";
inline constexpr const char* kCoverClose            = "Close";
inline constexpr const char* kCurrentTempFmt        = "Current: %.1f°C";
inline constexpr const char* kMode                  = "Mode";
inline constexpr const char* kPreset                = "Preset";
inline constexpr const char* kModeOff               = "Off";
inline constexpr const char* kModeHeat              = "Heat";
inline constexpr const char* kModeCool              = "Cool";
inline constexpr const char* kModeAuto              = "Auto";
inline constexpr const char* kModeDry               = "Dry";
inline constexpr const char* kModeFan               = "Fan";
inline constexpr const char* kPresetNone            = "Normal";
inline constexpr const char* kPresetEco             = "Eco";
inline constexpr const char* kPresetComfort         = "Comfort";
inline constexpr const char* kPresetBoost           = "Boost";
inline constexpr const char* kPresetAway            = "Away";
inline constexpr const char* kPresetSleep           = "Sleep";
inline constexpr const char* kPresetHome            = "Home";
inline constexpr const char* kPresetActivity        = "Activity";
inline constexpr const char* kAlarmDisarmed         = "Disarmed";
inline constexpr const char* kAlarmArmedNight       = "Armed Night";
inline constexpr const char* kAlarmArmedAway        = "Armed Away";
inline constexpr const char* kAlarmPending          = "Pending";
inline constexpr const char* kAlarmTriggered        = "TRIGGERED!";
inline constexpr const char* kAlarmDisarm           = "Disarm";
inline constexpr const char* kAlarmNight            = "Night";
inline constexpr const char* kAlarmAway             = "Away";
inline constexpr const char* kAlarmEnterPin         = "Enter code to disarm";
inline constexpr const char* kPinClear              = "Clear";
inline constexpr const char* kPinOk                 = "OK";
inline constexpr const char* kVacIdle               = "Idle";
inline constexpr const char* kVacCleaning           = "Cleaning";
inline constexpr const char* kVacCleaningFull       = "Cleaning in progress";
inline constexpr const char* kVacDocked             = "Docked";
inline constexpr const char* kVacDockedFull         = "On dock";
inline constexpr const char* kVacPaused             = "Paused";
inline constexpr const char* kVacReturning          = "Returning";
inline constexpr const char* kVacReturningFull      = "Returning to dock";
inline constexpr const char* kVacError              = "Error";
inline constexpr const char* kVacStart              = "Start";
inline constexpr const char* kVacPause              = "Pause";
inline constexpr const char* kVacDock               = "Dock";
inline constexpr const char* kVacRoomsTitle         = "Clean specific rooms";
inline constexpr const char* kVacCleanRoomsBtn      = "Start room cleaning";
inline constexpr const char* kVacStateFmt           = "State: %s";
inline constexpr const char* kVacStateBatFmt        = "State: %s • Battery %d%%";
inline constexpr const char* kClose                 = "Close";

/* Energy */
inline constexpr const char* kTodayFmt              = "Today • %s %d %s";
inline constexpr const char* kYesterdayFmt          = "Yesterday • %s %d %s";
inline constexpr const char* kPrevDay               = "< Previous day";
inline constexpr const char* kNextDay               = "Next day >";
inline constexpr const char* kElectricity           = "Electricity";
inline constexpr const char* kWater                 = "Water";
inline constexpr const char* kEnergyMeterElec       = "Electricity meter";
inline constexpr const char* kEnergyMeterWater      = "Water meter";
inline constexpr const char* kEnergyEmpty           = "No energy meters configured.";

/* Settings */
inline constexpr const char* kTabGeneral            = "General";
inline constexpr const char* kTabDevices            = "Devices";
inline constexpr const char* kTabWifi               = "Wi-Fi";
inline constexpr const char* kConnectedHomeCard     = "Smart Home";
inline constexpr const char* kRetry                 = "Retry";
inline constexpr const char* kSummaryFmt            = "%zu lights • %zu covers • %zu thermostats • %zu alarms • %zu vacuums • %zu sensors";
inline constexpr const char* kAmbianceCard          = "Home screen ambiance";
inline constexpr const char* kAmbAuto               = "Auto";
inline constexpr const char* kAmbDay                = "Day";
inline constexpr const char* kAmbNight              = "Night";
inline constexpr const char* kBrightnessCard        = "Brightness & Auto-sleep";
inline constexpr const char* kNever                 = "Never";
inline constexpr const char* kIndoorSensorCard      = "Indoor temperature sensor (header)";
inline constexpr const char* kAutoAverage           = "Automatic (average)";
inline constexpr const char* kDevicesVisTitle       = "Show or hide devices";
inline constexpr const char* kRename                = "Rename";
inline constexpr const char* kRenameTitle           = "Rename device";
inline constexpr const char* kDefault               = "Default";
inline constexpr const char* kCancel                = "Cancel";
inline constexpr const char* kSave                  = "Save";
inline constexpr const char* kNoDevicesDetected     = "No devices detected yet.";
inline constexpr const char* kKindLight             = "Light / Switch";
inline constexpr const char* kKindCover             = "Cover";
inline constexpr const char* kKindClimate           = "Thermostat";
inline constexpr const char* kKindAlarm             = "Alarm";
inline constexpr const char* kKindVacuum            = "Vacuum";
inline constexpr const char* kKindTemp              = "Temperature";
inline constexpr const char* kKindHumidity          = "Humidity";
inline constexpr const char* kWifiConfig            = "Wi-Fi Setup";
inline constexpr const char* kScan                  = "Scan";
inline constexpr const char* kWifiScanning          = "Scanning networks...";
inline constexpr const char* kWifiSsidHint          = "Network name (SSID)";
inline constexpr const char* kWifiPassHint          = "Wi-Fi Password";
inline constexpr const char* kWifiNoNet             = "No network saved";
inline constexpr const char* kWifiSavedNet          = "Network saved";

#else /* MURIS_LANG_FR (default) */

inline constexpr const char* kDaysFull[] = {
    "Dimanche", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"
};
inline constexpr const char* kDaysShort[] = {
    "Dim.", "Lun.", "Mar.", "Mer.", "Jeu.", "Ven.", "Sam."
};
inline constexpr const char* kMonthsFull[] = {
    "janvier", "février", "mars", "avril", "mai", "juin",
    "juillet", "août", "septembre", "octobre", "novembre", "décembre"
};
inline constexpr const char* kMonthsShort[] = {
    "janv.", "févr.", "mars", "avr.", "mai", "juin",
    "juil.", "août", "sept.", "oct.", "nov.", "déc."
};
inline constexpr const char* kWindDirs[] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};

/* Connection & loading */
inline constexpr const char* kOffline               = "Hors ligne";
inline constexpr const char* kHaConfigMissing       = "Configuration Home Assistant manquante";
inline constexpr const char* kLoadingDevices        = "Chargement des appareils depuis Home Assistant...";
inline constexpr const char* kLoadingDevicesShort   = "Chargement des appareils en cours...";
inline constexpr const char* kLoadingShort          = "Chargement...";
inline constexpr const char* kNoData                = "Aucune donnée";
inline constexpr const char* kConnectedHome         = "Connecté à votre maison";
inline constexpr const char* kUnreachableHome       = "Impossible de joindre votre maison";
inline constexpr const char* kDisconnectedHome      = "Non connecté à votre maison";

/* Weather */
inline constexpr const char* kWeatherStorm          = "Orages";
inline constexpr const char* kWeatherRainy          = "Pluvieux";
inline constexpr const char* kWeatherSnowy          = "Neigeux";
inline constexpr const char* kWeatherCloudy         = "Nuageux";
inline constexpr const char* kWeatherClearNight     = "Nuit claire";
inline constexpr const char* kWeatherSunny          = "Ensoleillé";
inline constexpr const char* kWeatherMinMaxFmt      = "Min %.0f° • Max %.0f°";
inline constexpr const char* kWeatherBetweenFmt     = "Entre %.0f°C et %.0f°C";
inline constexpr const char* kWeatherMinMaxFeelsFmt = "Min %.0f° • Max %.0f° • Ressenti %.0f°";
inline constexpr const char* kWeatherUnavailable    = "Aucune donnée météo disponible.";
inline constexpr const char* kWeatherHumidity       = "Humidité";
inline constexpr const char* kWeatherWind           = "Vent";
inline constexpr const char* kWeatherPressure       = "Pression";
inline constexpr const char* kWeatherUv             = "Indice UV";
inline constexpr const char* kWeatherVisibility     = "Visibilité";
inline constexpr const char* kWeatherDewPoint       = "Point de rosée";
inline constexpr const char* kWeatherClouds         = "Nébulosité";
inline constexpr const char* kWeatherHourly         = "Prévisions heure par heure";
inline constexpr const char* kWeatherDaily          = "Prévisions jour par jour";
inline constexpr const char* kWeatherRainPctFmt     = "%d%% pluie";
inline constexpr const char* kWeatherRainLabelFmt   = "Pluie : %d%%";
inline constexpr const char* kWeatherWindFmt        = "Vent %.0f %s";

/* Navigation & Topbar */
inline constexpr const char* kNavControlPanel       = "Panneau de contrôle";
inline constexpr const char* kNavTemperatures       = "Températures";
inline constexpr const char* kNavWeather            = "Météo";
inline constexpr const char* kNavEnergy             = "Énergie";
inline constexpr const char* kNavSettings           = "Paramètres";
inline constexpr const char* kNavSleep              = "Mettre en veille";
inline constexpr const char* kTopTempsBothFmt       = "%.0f°C dehors • %.0f°C dedans";
inline constexpr const char* kTopTempsOutFmt        = "%.0f°C dehors";
inline constexpr const char* kTopTempsInFmt         = "%.0f°C dedans";
inline constexpr const char* kTopTempsUnavailable   = "Températures indisponibles";

/* Rooms, filters & sorting */
inline constexpr const char* kAllRooms              = "Toutes les pièces";
inline constexpr const char* kFilterAll             = "Tous";
inline constexpr const char* kFilterLights          = "Lumières";
inline constexpr const char* kFilterCovers          = "Volets";
inline constexpr const char* kFilterAlarms          = "Alarmes";
inline constexpr const char* kFilterVacuums         = "Aspirateurs";
inline constexpr const char* kFilterThermostats     = "Thermostats";
inline constexpr const char* kFilterTemperatures    = "Températures";
inline constexpr const char* kFilterHumidity        = "Humidité";
inline constexpr const char* kTurnOffAll            = "Tout éteindre";
inline constexpr const char* kSortDefault           = "Tri : Défaut";
inline constexpr const char* kSortName              = "Tri : Nom (A-Z)";
inline constexpr const char* kSortValAsc            = "Tri : Valeur +";
inline constexpr const char* kSortValDesc           = "Tri : Valeur -";

/* Section headers & empty states */
inline constexpr const char* kSecLights             = "Lumières & Prises";
inline constexpr const char* kSecCovers             = "Volets";
inline constexpr const char* kSecAlarms             = "Alarmes";
inline constexpr const char* kSecVacuums            = "Aspirateurs robots";
inline constexpr const char* kSecThermostats        = "Thermostats";
inline constexpr const char* kSecTemperatures       = "Températures";
inline constexpr const char* kSecHumidity           = "Humidité";
inline constexpr const char* kEmptyRoom             = "Aucun appareil disponible dans cette pièce pour le moment.";
inline constexpr const char* kEmptyTemps            = "Aucun thermostat ou capteur disponible.";

/* Device cards & modals */
inline constexpr const char* kLightOn               = "Allumée";
inline constexpr const char* kLightOff              = "Éteinte";
inline constexpr const char* kLightOnPctFmt         = "Allumée • %d%%";
inline constexpr const char* kLightModalOn          = "Allumée (appuyer pour éteindre)";
inline constexpr const char* kLightModalOff         = "Éteinte (appuyer pour allumer)";
inline constexpr const char* kBrightness            = "Luminosité";
inline constexpr const char* kPosition              = "Position";
inline constexpr const char* kCoverOpen             = "Ouvrir";
inline constexpr const char* kCoverStop             = "Stop";
inline constexpr const char* kCoverClose            = "Fermer";
inline constexpr const char* kCurrentTempFmt        = "Actuelle : %.1f°C";
inline constexpr const char* kMode                  = "Mode";
inline constexpr const char* kPreset                = "Préréglage";
inline constexpr const char* kModeOff               = "Éteint";
inline constexpr const char* kModeHeat              = "Chauffage";
inline constexpr const char* kModeCool              = "Climatisation";
inline constexpr const char* kModeAuto              = "Auto";
inline constexpr const char* kModeDry               = "Déshum.";
inline constexpr const char* kModeFan               = "Ventilation";
inline constexpr const char* kPresetNone            = "Normal";
inline constexpr const char* kPresetEco             = "Éco";
inline constexpr const char* kPresetComfort         = "Confort";
inline constexpr const char* kPresetBoost           = "Boost";
inline constexpr const char* kPresetAway            = "Absent";
inline constexpr const char* kPresetSleep           = "Nuit";
inline constexpr const char* kPresetHome            = "Présent";
inline constexpr const char* kPresetActivity        = "Activité";
inline constexpr const char* kAlarmDisarmed         = "Désarmée";
inline constexpr const char* kAlarmArmedNight       = "Armée Nuit";
inline constexpr const char* kAlarmArmedAway        = "Armée Absent";
inline constexpr const char* kAlarmPending          = "Temporisation";
inline constexpr const char* kAlarmTriggered        = "DÉCLENCHÉE !";
inline constexpr const char* kAlarmDisarm           = "Désarmer";
inline constexpr const char* kAlarmNight            = "Nuit";
inline constexpr const char* kAlarmAway             = "Absent";
inline constexpr const char* kAlarmEnterPin         = "Entrez le code pour désarmer";
inline constexpr const char* kPinClear              = "Effacer";
inline constexpr const char* kPinOk                 = "OK";
inline constexpr const char* kVacIdle               = "Inactif";
inline constexpr const char* kVacCleaning           = "Nettoyage";
inline constexpr const char* kVacCleaningFull       = "Nettoyage en cours";
inline constexpr const char* kVacDocked             = "Sur base";
inline constexpr const char* kVacDockedFull         = "Sur sa base";
inline constexpr const char* kVacPaused             = "En pause";
inline constexpr const char* kVacReturning          = "Retour";
inline constexpr const char* kVacReturningFull      = "Retour à la base";
inline constexpr const char* kVacError              = "Erreur";
inline constexpr const char* kVacStart              = "Démarrer";
inline constexpr const char* kVacPause              = "Pause";
inline constexpr const char* kVacDock               = "Base";
inline constexpr const char* kVacRoomsTitle         = "Nettoyer des pièces spécifiques";
inline constexpr const char* kVacCleanRoomsBtn      = "Lancer le nettoyage des pièces";
inline constexpr const char* kVacStateFmt           = "État : %s";
inline constexpr const char* kVacStateBatFmt        = "État : %s • Batterie %d%%";
inline constexpr const char* kClose                 = "Fermer";

/* Energy */
inline constexpr const char* kTodayFmt              = "Aujourd'hui • %s %d %s";
inline constexpr const char* kYesterdayFmt          = "Hier • %s %d %s";
inline constexpr const char* kPrevDay               = "< Jour précédent";
inline constexpr const char* kNextDay               = "Jour suivant >";
inline constexpr const char* kElectricity           = "Électricité";
inline constexpr const char* kWater                 = "Eau";
inline constexpr const char* kEnergyMeterElec       = "Compteur électrique";
inline constexpr const char* kEnergyMeterWater      = "Compteur d'eau";
inline constexpr const char* kEnergyEmpty           = "Aucun capteur d'énergie configuré.";

/* Settings */
inline constexpr const char* kTabGeneral            = "Général";
inline constexpr const char* kTabDevices            = "Appareils";
inline constexpr const char* kTabWifi               = "Wi-Fi";
inline constexpr const char* kConnectedHomeCard     = "Maison connectée";
inline constexpr const char* kRetry                 = "Réessayer";
inline constexpr const char* kSummaryFmt            = "%zu lumières • %zu volets • %zu thermostats • %zu alarmes • %zu aspirateurs • %zu capteurs";
inline constexpr const char* kAmbianceCard          = "Ambiance de l'écran d'accueil";
inline constexpr const char* kAmbAuto               = "Auto";
inline constexpr const char* kAmbDay                = "Jour";
inline constexpr const char* kAmbNight              = "Nuit";
inline constexpr const char* kBrightnessCard        = "Luminosité & Veille automatique";
inline constexpr const char* kNever                 = "Jamais";
inline constexpr const char* kIndoorSensorCard      = "Capteur de température intérieure (en-tête)";
inline constexpr const char* kAutoAverage           = "Automatique (moyenne)";
inline constexpr const char* kDevicesVisTitle       = "Afficher ou masquer des appareils";
inline constexpr const char* kRename                = "Renommer";
inline constexpr const char* kRenameTitle           = "Renommer l'appareil";
inline constexpr const char* kDefault               = "Par défaut";
inline constexpr const char* kCancel                = "Annuler";
inline constexpr const char* kSave                  = "Enregistrer";
inline constexpr const char* kNoDevicesDetected     = "Aucun appareil détecté pour le moment.";
inline constexpr const char* kKindLight             = "Lumière / Prise";
inline constexpr const char* kKindCover             = "Volet";
inline constexpr const char* kKindClimate           = "Thermostat";
inline constexpr const char* kKindAlarm             = "Alarme";
inline constexpr const char* kKindVacuum            = "Aspirateur";
inline constexpr const char* kKindTemp              = "Température";
inline constexpr const char* kKindHumidity          = "Humidité";
inline constexpr const char* kWifiConfig            = "Configuration Wi-Fi";
inline constexpr const char* kScan                  = "Scanner";
inline constexpr const char* kWifiScanning          = "Recherche des réseaux en cours...";
inline constexpr const char* kWifiSsidHint          = "Nom du réseau (SSID)";
inline constexpr const char* kWifiPassHint          = "Mot de passe Wi-Fi";
inline constexpr const char* kWifiNoNet             = "Aucun réseau enregistré";
inline constexpr const char* kWifiSavedNet          = "Réseau enregistré";

#endif

} // namespace i18n
