#pragma once

/**
 * @file fr.hpp
 * @brief Compile-time French UI string table (included by src/app/i18n.hpp).
 *
 * Note: Outfit fonts embed a trimmed glyph subset (ASCII + French accents + ° + •).
 * Avoid unsupported glyphs such as ³ or € (use m3 and EUR).
 */

namespace i18n {

I18N_STR kDaysFull[] = {
    "Dimanche", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"
};
I18N_STR kDaysShort[] = {
    "Dim.", "Lun.", "Mar.", "Mer.", "Jeu.", "Ven.", "Sam."
};
I18N_STR kMonthsFull[] = {
    "janvier", "février", "mars", "avril", "mai", "juin",
    "juillet", "août", "septembre", "octobre", "novembre", "décembre"
};
I18N_STR kMonthsShort[] = {
    "janv.", "févr.", "mars", "avr.", "mai", "juin",
    "juil.", "août", "sept.", "oct.", "nov.", "déc."
};
I18N_STR kWindDirs[] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};

/* Connection & loading */
I18N_STR kOffline               = "Hors ligne";
I18N_STR kConnConnecting        = "Connexion...";
I18N_STR kConnWsOpen            = "WebSocket ouvert";
I18N_STR kConnDisconnected      = "Déconnecté";
I18N_STR kConnAuthenticating    = "Authentification...";
I18N_STR kConnConnected         = "Connecté";
I18N_STR kConnInvalidToken      = "Token invalide";
I18N_STR kHaConfigMissing       = "Configuration Home Assistant manquante";
I18N_STR kLoadingDevices        = "Chargement des appareils depuis Home Assistant...";
I18N_STR kLoadingDevicesShort   = "Chargement des appareils en cours...";
I18N_STR kLoadingStageConnect   = "Connexion au serveur Home Assistant...";
I18N_STR kLoadingStageAuth      = "Authentification en cours...";
I18N_STR kLoadingStageRegsFmt   = "Récupération des pièces et registres (%d/3)...";
I18N_STR kLoadingStageRegsKbFmt = "Registres (%d/3) : %d / %d Ko";
I18N_STR kLoadingStageStates    = "Téléchargement des appareils...";
I18N_STR kLoadingStageStatesKbFmt = "Téléchargement des appareils : %d / %d Ko";
I18N_STR kLoadingDevicesProgressFmt = "Chargement des appareils : %d / %d";
I18N_STR kLoadingShort          = "Chargement...";
I18N_STR kNoData                = "Aucune donnée";
I18N_STR kConnectedHome         = "Connecté à votre maison";
I18N_STR kUnreachableHome       = "Impossible de joindre votre maison";
I18N_STR kDisconnectedHome      = "Non connecté à votre maison";

/* Weather */
I18N_STR kWeatherStorm          = "Orages";
I18N_STR kWeatherRainy          = "Pluvieux";
I18N_STR kWeatherSnowy          = "Neigeux";
I18N_STR kWeatherCloudy         = "Nuageux";
I18N_STR kWeatherClearNight     = "Nuit claire";
I18N_STR kWeatherSunny          = "Ensoleillé";
I18N_STR kWeatherMinMaxFmt      = "Min %.0f° • Max %.0f°";
I18N_STR kWeatherBetweenFmt     = "Entre %.0f°C et %.0f°C";
I18N_STR kWeatherMinMaxFeelsFmt = "Min %.0f° • Max %.0f° • Ressenti %.0f°";
I18N_STR kWeatherUnavailable    = "Aucune donnée météo disponible.";
I18N_STR kWeatherHumidity       = "Humidité";
I18N_STR kWeatherWind           = "Vent";
I18N_STR kWeatherPressure       = "Pression";
I18N_STR kWeatherUv             = "Indice UV";
I18N_STR kWeatherVisibility     = "Visibilité";
I18N_STR kWeatherDewPoint       = "Point de rosée";
I18N_STR kWeatherClouds         = "Nébulosité";
I18N_STR kWeatherHourly         = "Prévisions heure par heure";
I18N_STR kWeatherDaily          = "Prévisions jour par jour";
I18N_STR kWeatherRainPctFmt     = "%d%% pluie";
I18N_STR kWeatherRainLabelFmt   = "Pluie : %d%%";
I18N_STR kWeatherWindFmt        = "Vent %.0f %s";
I18N_STR kWeatherMinMaxUnitFmt  = "Min %.0f%s • Max %.0f%s";
I18N_STR kWeatherBetweenUnitFmt = "Entre %.0f%s et %.0f%s";
I18N_STR kWeatherMinMaxFeelsUnitFmt = "Min %.0f%s • Max %.0f%s • Ressenti %.0f%s";
I18N_STR kHourSuffix            = "h";

/* Navigation & Topbar */
I18N_STR kNavControlPanel       = "Appareils";
I18N_STR kNavTemperatures       = "Températures";
I18N_STR kNavWeather            = "Météo";
I18N_STR kNavEnergy             = "Énergie";
I18N_STR kNavSettings           = "Paramètres";
I18N_STR kNavSleep              = "Mettre en veille";
I18N_STR kTopTempsBothFmt       = "%.0f°C dehors • %.0f°C dedans";
I18N_STR kTopTempsOutFmt        = "%.0f°C dehors";
I18N_STR kTopTempsInFmt         = "%.0f°C dedans";
I18N_STR kTopTempsBothUnitFmt   = "%.0f%s dehors • %.0f%s dedans";
I18N_STR kTopTempsOutUnitFmt    = "%.0f%s dehors";
I18N_STR kTopTempsInUnitFmt     = "%.0f%s dedans";
I18N_STR kTopTempsUnavailable   = "Températures indisponibles";

/* Quick panel */
I18N_STR kQuickPanelTitle        = "Panneau rapide";
I18N_STR kQuickPanelRestart      = "Redémarrer l'appareil";
I18N_STR kQuickPanelResync       = "Resynchroniser Home Assistant";

/* Rooms, filters & sorting */
I18N_STR kAllRooms              = "Toutes les pièces";
I18N_STR kFilterAll             = "Tous";
I18N_STR kFilterLights          = "Lumières";
I18N_STR kFilterCovers          = "Volets";
I18N_STR kFilterLocks           = "Serrures";
I18N_STR kFilterSensors         = "Capteurs";
I18N_STR kFilterAlarms          = "Alarmes";
I18N_STR kFilterVacuums         = "Aspirateurs";
I18N_STR kFilterThermostats     = "Thermostats";
I18N_STR kFilterTemperatures    = "Températures";
I18N_STR kFilterHumidity        = "Humidité";
I18N_STR kTurnOffAll            = "Tout éteindre";
I18N_STR kSortDefault           = "Tri : Défaut";
I18N_STR kSortName              = "Tri : Nom (A-Z)";
I18N_STR kSortValAsc            = "Tri : Valeur +";
I18N_STR kSortValDesc           = "Tri : Valeur -";

/* Section headers & empty states */
I18N_STR kSecLights             = "Lumières & Prises";
I18N_STR kSecCovers             = "Volets";
I18N_STR kSecLocks              = "Serrures";
I18N_STR kSecSensors            = "Ouvertures & Capteurs";
I18N_STR kSecAlarms             = "Alarmes";
I18N_STR kSecVacuums            = "Aspirateurs robots";
I18N_STR kSecThermostats        = "Thermostats";
I18N_STR kSecTemperatures       = "Températures";
I18N_STR kSecHumidity           = "Humidité";
I18N_STR kEmptyRoom             = "Aucun appareil disponible dans cette pièce pour le moment.";
I18N_STR kEmptyTemps            = "Aucun thermostat ou capteur disponible.";

/* Device cards & modals */
I18N_STR kLightOn               = "Allumée";
I18N_STR kLightOff              = "Éteinte";
I18N_STR kLightOnPctFmt         = "Allumée • %d%%";
I18N_STR kLightModalOn          = "Allumée (appuyer pour éteindre)";
I18N_STR kLightModalOff         = "Éteinte (appuyer pour allumer)";
I18N_STR kBrightness            = "Luminosité";
I18N_STR kColorTemp             = "Température de couleur";
I18N_STR kColorTempWarm         = "Chaud";
I18N_STR kColorTempCool         = "Froid";
I18N_STR kColor                 = "Couleur";
I18N_STR kLockLocked            = "Verrouillée";
I18N_STR kLockUnlocked          = "Déverrouillée";
I18N_STR kLockActionLock        = "Verrouiller";
I18N_STR kLockActionUnlock      = "Déverrouiller";
I18N_STR kSensorOpen            = "Ouvert";
I18N_STR kSensorClosed          = "Fermé";
I18N_STR kSensorDetected        = "Détecté";
I18N_STR kSensorClear           = "Rien";
I18N_STR kSensorAlert           = "ALERTE !";
I18N_STR kTopbarOpenFmt         = "%d ouvert(s)";
I18N_STR kTopbarAlertFmt        = "%d alerte(s)";
I18N_STR kHistoryTitle          = "Historique 24h";
I18N_STR kHistoryMin            = "Min";
I18N_STR kHistoryAvg            = "Moy.";
I18N_STR kHistoryMax            = "Max";
I18N_STR kHistoryEmpty          = "Aucun historique sur les dernières 24h.";
I18N_STR kHistoryNow            = "Maintenant";
I18N_STR kPosition              = "Position";
I18N_STR kCoverOpen             = "Ouvrir";
I18N_STR kCoverStop             = "Stop";
I18N_STR kCoverClose            = "Fermer";
I18N_STR kCoverStateOpen        = "Ouvert";
I18N_STR kCoverStateClosed      = "Fermé";
I18N_STR kCoverStateOpenPctFmt  = "Ouvert • %d%%";
I18N_STR kCoverPresetClosed     = "Fermé";
I18N_STR kCoverPresetVent       = "Aéré";
I18N_STR kCoverPresetHalf       = "Moitié";
I18N_STR kCoverPresetOpen       = "Ouvert";
I18N_STR kCoverDragHint         = "Glisser haut / bas";
I18N_STR kCurrentTempFmt        = "Actuelle : %.1f°C";
I18N_STR kCurrentTempUnitFmt    = "Actuelle : %.1f%s";
I18N_STR kSensorValueUnitFmt    = "%.1f %s";
I18N_STR kValuePctFmt           = "%s • %d%%";
I18N_STR kMode                  = "Mode";
I18N_STR kPreset                = "Préréglage";
I18N_STR kModeOff               = "Éteint";
I18N_STR kModeHeat              = "Chauffage";
I18N_STR kModeCool              = "Climatisation";
I18N_STR kModeAuto              = "Auto";
I18N_STR kModeDry               = "Déshum.";
I18N_STR kModeFan               = "Ventilation";
I18N_STR kPresetNone            = "Normal";
I18N_STR kPresetEco             = "Éco";
I18N_STR kPresetComfort         = "Confort";
I18N_STR kPresetBoost           = "Boost";
I18N_STR kPresetAway            = "Absent";
I18N_STR kPresetSleep           = "Nuit";
I18N_STR kPresetHome            = "Présent";
I18N_STR kPresetActivity        = "Activité";
I18N_STR kAlarmDisarmed         = "Désarmée";
I18N_STR kAlarmArmedNight       = "Armée Nuit";
I18N_STR kAlarmArmedAway        = "Armée Absent";
I18N_STR kAlarmPending          = "Temporisation";
I18N_STR kAlarmTriggered        = "DÉCLENCHÉE !";
I18N_STR kAlarmDisarm           = "Désarmer";
I18N_STR kAlarmNight            = "Nuit";
I18N_STR kAlarmAway             = "Absent";
I18N_STR kAlarmEnterPin         = "Entrez le code pour désarmer";
I18N_STR kPinClear              = "Effacer";
I18N_STR kPinOk                 = "OK";
I18N_STR kVacIdle               = "Inactif";
I18N_STR kVacCleaning           = "Nettoyage";
I18N_STR kVacCleaningFull       = "Nettoyage en cours";
I18N_STR kVacDocked             = "Sur base";
I18N_STR kVacDockedFull         = "Sur sa base";
I18N_STR kVacPaused             = "En pause";
I18N_STR kVacReturning          = "Retour";
I18N_STR kVacReturningFull      = "Retour à la base";
I18N_STR kVacError              = "Erreur";
I18N_STR kVacStart              = "Démarrer";
I18N_STR kVacPause              = "Pause";
I18N_STR kVacDock               = "Base";
I18N_STR kVacRoomsTitle         = "Nettoyer des pièces spécifiques";
I18N_STR kVacCleanRoomsBtn      = "Lancer le nettoyage des pièces";
I18N_STR kVacStateFmt           = "État : %s";
I18N_STR kVacStateBatFmt        = "État : %s • Batterie %d%%";
I18N_STR kClose                 = "Fermer";

/* Energy */
I18N_STR kTodayFmt              = "Aujourd'hui • %s %d %s";
I18N_STR kYesterdayFmt          = "Hier • %s %d %s";
I18N_STR kPrevDay               = "< Jour précédent";
I18N_STR kNextDay               = "Jour suivant >";
I18N_STR kElectricity           = "Électricité";
I18N_STR kWater                 = "Eau";
I18N_STR kEnergyMeterElec       = "Compteur électrique";
I18N_STR kEnergyMeterWater      = "Compteur d'eau";
I18N_STR kEnergyEmpty           = "Aucun capteur d'énergie configuré.";
I18N_STR kEnergyToday           = "Aujourd'hui";
I18N_STR kEnergyPeriodDay       = "Jour";
I18N_STR kEnergyPeriodWeek      = "Semaine";
I18N_STR kEnergyPeriodMonth     = "Mois";
I18N_STR kCurrencyFmt           = "%.2f EUR";
I18N_STR kEnergyAxisHours[5]    = {"00h", "06h", "12h", "18h", "23h"};

/* Settings */
I18N_STR kTabGeneral            = "Status";
I18N_STR kTabDisplay            = "Affichage";
I18N_STR kTabDevices            = "Appareils";
I18N_STR kTabSecurity           = "Sécurité";
I18N_STR kTabWifi               = "Wi-Fi";
I18N_STR kTabAdvanced           = "Avancé";
I18N_STR kConnectedHomeCard     = "Home Assistant";
I18N_STR kRetry                 = "Réessayer";
I18N_STR kStatusBadgeConnected  = "Connecté";
I18N_STR kStatusBadgeSyncing    = "Synchronisation";
I18N_STR kStatusBadgeOffline    = "Déconnecté";
I18N_STR kStatusBadgeError      = "Erreur";
I18N_STR kStatusLiveSync        = "Synchronisé en temps réel";
I18N_STR kStatusCacheHint       = "Affichage du cache local pendant la synchronisation";
I18N_STR kStatAreas             = "Pièces";
I18N_STR kStatDevices           = "Appareils";
I18N_STR kStatLightsOn          = "Lumières allumées";
I18N_STR kStatIndoorTemp        = "Temp. intérieure";
I18N_STR kStatCovers            = "Volets";
I18N_STR kStatClimates          = "Thermostats";
I18N_STR kStatSensors           = "Capteurs";
I18N_STR kStatAlarmsVacuums     = "Sécurité & Robots";
I18N_STR kIndoorSensorBtnFmt    = "Temp. int. : %s";
I18N_STR kSummaryFmt            = "%zu lumières • %zu volets • %zu thermostats • %zu alarmes • %zu aspirateurs • %zu capteurs";
I18N_STR kAmbianceCard          = "Ambiance de l'écran d'accueil";
I18N_STR kAmbAuto               = "Auto";
I18N_STR kAmbDay                = "Jour";
I18N_STR kAmbNight              = "Nuit";
I18N_STR kBrightnessCard        = "Luminosité & Veille automatique";
I18N_STR kNightModeLabel        = "Mode nuit automatique";
I18N_STR kPinLockCard           = "Verrouillage des paramètres (PIN)";
I18N_STR kPinLockEnabled        = "Code PIN actif";
I18N_STR kPinLockDisabled       = "Aucun code PIN défini";
I18N_STR kPinSetBtn             = "Définir PIN";
I18N_STR kPinChangeBtn          = "Modifier PIN";
I18N_STR kPinDisableBtn         = "Désactiver";
I18N_STR kPinEnterSettings      = "Entrez le code PIN des paramètres";
I18N_STR kPinEnterNew           = "Choisissez un code PIN (4-8 chiffres)";
I18N_STR kPinConfirmNew         = "Confirmez le nouveau code PIN";
I18N_STR kPinMismatch           = "Les codes PIN ne correspondent pas";
I18N_STR kPinWrong              = "Code PIN incorrect";
I18N_STR kPinUnlockDoor         = "Entrez le code PIN pour déverrouiller";
I18N_STR kHaConfigCard          = "Serveur Home Assistant";
I18N_STR kHaConfigBtn           = "Configurer";
I18N_STR kHaUrlHint             = "ws://192.168.1.x:8123/api/websocket";
I18N_STR kHaTokenHint           = "Token d'accès longue durée";
I18N_STR kHaWeatherHint         = "Entité météo (ex: weather.maison)";
I18N_STR kHaConnectBtn          = "Enregistrer & Connecter";
I18N_STR kKindLock              = "Serrure";
I18N_STR kKindSensor            = "Capteur";
I18N_STR kNever                 = "Jamais";
I18N_STR kSleep30s              = "30 s";
I18N_STR kSleep1m               = "1 min";
I18N_STR kSleep5m               = "5 min";
I18N_STR kIndoorSensorCard      = "Capteur de température intérieure (en-tête)";
I18N_STR kAutoAverage           = "Automatique (moyenne)";
I18N_STR kDevicesVisTitle       = "Afficher ou masquer des appareils";
I18N_STR kRename                = "Renommer";
I18N_STR kRenameTitle           = "Renommer l'appareil";
I18N_STR kDefault               = "Par défaut";
I18N_STR kCancel                = "Annuler";
I18N_STR kSave                  = "Enregistrer";
I18N_STR kNoDevicesDetected     = "Aucun appareil détecté pour le moment.";
I18N_STR kKindLight             = "Lumière / Prise";
I18N_STR kKindCover             = "Volet";
I18N_STR kKindClimate           = "Thermostat";
I18N_STR kKindAlarm             = "Alarme";
I18N_STR kKindVacuum            = "Aspirateur";
I18N_STR kKindTemp              = "Température";
I18N_STR kKindHumidity          = "Humidité";
I18N_STR kWifiConfig            = "Configuration Wi-Fi";
I18N_STR kScan                  = "Scanner";
I18N_STR kWifiScanning          = "Recherche des réseaux en cours...";
I18N_STR kWifiScanError         = "Impossible de lancer le scan Wi-Fi";
I18N_STR kWifiScanEmpty         = "Aucun réseau détecté (ou aucune carte Wi-Fi active)";
I18N_STR kWifiScanOneFmt        = "%zu réseau détecté";
I18N_STR kWifiScanManyFmt       = "%zu réseaux détectés";
I18N_STR kWifiEnterSsid         = "Veuillez saisir un nom de réseau.";
I18N_STR kWifiSavedDetailFmt    = "Réseau \"%s\" enregistré (connexion gérée sur l'écran mural).";
I18N_STR kWifiSsidHint          = "Nom du réseau (SSID)";
I18N_STR kWifiPassHint          = "Mot de passe Wi-Fi";
I18N_STR kWifiNoNet             = "Aucun réseau enregistré";
I18N_STR kWifiSavedNet          = "Réseau enregistré";
I18N_STR kWifiConnectedTitle    = "Connecté";
I18N_STR kWifiNotConnected      = "Non connecté";
I18N_STR kWifiAvailable         = "Réseaux disponibles";
I18N_STR kWifiSavedTitle        = "Réseaux enregistrés";
I18N_STR kWifiConnect           = "Connecter";
I18N_STR kWifiForget            = "Oublier";
I18N_STR kWifiNewNetwork        = "Nouveau réseau";
I18N_STR kWifiOther             = "Autre...";
I18N_STR kWifiSignalFmt         = "Signal : %d%%";
I18N_STR kWifiSignalUnknown     = "Signal : -";
I18N_STR kWifiConnectFailed     = "Échec de la connexion Wi-Fi";
I18N_STR kWifiInitError         = "Erreur d'initialisation Wi-Fi";
I18N_STR kWifiScanFailed        = "Échec du scan Wi-Fi";
I18N_STR kWifiConfigError       = "Erreur de configuration Wi-Fi";
I18N_STR kWifiConnectError      = "Erreur de connexion Wi-Fi";
I18N_STR kWifiDisconnected      = "Wi-Fi déconnecté";
I18N_STR kWifiInitializing      = "Wi-Fi en cours d'initialisation...";
I18N_STR kHaWsInitError         = "Échec d'initialisation WebSocket";
I18N_STR kHaWsStartError        = "Échec du démarrage WebSocket";
I18N_STR kHaWsError             = "Erreur WebSocket";
I18N_STR kPinInvalid            = "PIN invalide (4 à 8 chiffres)";

/* Settings backup */
I18N_STR kBackupCard            = "Sauvegarde des réglages";
I18N_STR kBackupHintFmt         = "Fichier : %s";
I18N_STR kBackupExport          = "Exporter";
I18N_STR kBackupImport          = "Importer";
I18N_STR kBackupConfirm         = "Confirmer";
I18N_STR kBackupExportConfirm   = "Écraser la sauvegarde avec les réglages actuels ?";
I18N_STR kBackupImportConfirm   = "Remplacer tous les réglages par la sauvegarde ?";
I18N_STR kBackupExportOk        = "Réglages exportés";
I18N_STR kBackupExportFail      = "Échec de l'export";
I18N_STR kBackupImportOk        = "Réglages importés";
I18N_STR kBackupImportFail      = "Échec de l'import";
I18N_STR kBackupImportInvalid   = "Fichier de sauvegarde invalide";
I18N_STR kWifiIpFmt             = "IP locale : %s";

/* Themes & personalization */
I18N_STR kPersonalizationCard   = "Personnalisation";
I18N_STR kPersonalizationHint   = "Theme, widgets de l'accueil et barre de navigation";
I18N_STR kPersonalizationBtn    = "Configurer";
I18N_STR kBack                  = "Retour";
I18N_STR kThemeCard             = "Apparence";
I18N_STR kThemeDark              = "Sombre";
I18N_STR kThemeLight             = "Clair";
I18N_STR kHomeWidgetsCard       = "Widgets de l'ecran d'accueil";
I18N_STR kWidgetAdd             = "Ajouter un widget";
I18N_STR kWidgetEmptyHome       = "Personnaliser l'accueil";
I18N_STR kWidgetReset           = "Reinitialiser l'accueil";
I18N_STR kWidgetClock           = "Horloge";
I18N_STR kWidgetWeather         = "Meteo";
I18N_STR kWidgetScenes          = "Scenes rapides";
I18N_STR kWidgetLights          = "Lumieres favorites";
I18N_STR kWidgetSensors         = "Capteurs";
I18N_STR kWidgetEnergy          = "Energie";
I18N_STR kWidgetAlerts          = "Alertes";
I18N_STR kWidgetNone            = "Tous les widgets sont deja ajoutes";
I18N_STR kWidgetNoneSelected    = "Aucun widget";
I18N_STR kWidgetConfigTitle     = "Configurer %s";
I18N_STR kWidgetNoItems         = "Aucun element disponible";
I18N_STR kWidgetAlertsCritical = "Alertes";
I18N_STR kWidgetOpenings       = "Ouvertures";
I18N_STR kWidgetLowBatteries   = "Batteries faibles";
I18N_STR kNavBarCard            = "Barre de navigation";
I18N_STR kNavAlwaysVisible      = "Toujours affiche";
I18N_STR kNavResetBar           = "Reinitialiser la barre";
I18N_STR kHiddenTabsTitle       = "Onglets masques";
I18N_STR kHiddenTabsEmpty       = "Tous les onglets sont affiches";
I18N_STR kHiddenTabsCustomize   = "Personnaliser";
I18N_STR kFilterScenes          = "Scenes";
I18N_STR kSecScenes             = "Scenes & scripts";
I18N_STR kScriptRunning         = "En cours";
I18N_STR kSceneUnavailable      = "Indisponible";

/* Alerts, history & offline */
I18N_STR kAlertOpenings         = "%d ouvert(s)";
I18N_STR kAlertHazards          = "%d alerte(s)";
I18N_STR kAlertMoreFmt          = "+%d";
I18N_STR kAlertsTitle           = "Alertes";
I18N_STR kHistoryLoading        = "Chargement de l'historique...";
I18N_STR kOfflineTitle          = "Hors ligne";
I18N_STR kOfflineCached         = "Dernieres valeurs connues";
I18N_STR kOfflineNoCache        = "Aucune donnee en cache";
I18N_STR kOfflineReconnecting   = "Reconnexion a Home Assistant...";
I18N_STR kOfflineRetry          = "Reessayer";
I18N_STR kActionSent            = "Commande envoyee";
I18N_STR kActionFailed          = "Echec de la commande";

/* Firmware update */
I18N_STR kUpdateCard            = "Mise a jour du firmware";
I18N_STR kUpdateCheck           = "Verifier";
I18N_STR kUpdateInstall         = "Installer";
I18N_STR kUpdateButton          = "Mettre à jour";
I18N_STR kUpdateCurrentFmt      = "Version actuelle : %s";
I18N_STR kUpdateAvailableFmt    = "Version %s disponible";
I18N_STR kUpdateUpToDate        = "Le firmware est a jour";
I18N_STR kUpdateChecking        = "Verification des mises a jour...";
I18N_STR kUpdateDownloadingFmt  = "Telechargement : %d%%";
I18N_STR kUpdateFailed          = "Echec de la mise a jour";
I18N_STR kUpdateRestarting      = "Redémarrage...";
I18N_STR kUpdateSourceFmt       = "Source : %s";

} // namespace i18n
