#pragma once

/**
 * @file en.hpp
 * @brief Compile-time English UI string table (included by src/app/i18n.hpp).
 *
 * Note: Outfit fonts embed a trimmed glyph subset (ASCII + French accents + ° + •).
 * Avoid unsupported glyphs such as ³ or € (use m3 and EUR).
 */

namespace i18n {

I18N_STR kDaysFull[] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"
};
I18N_STR kDaysShort[] = {
    "Sun.", "Mon.", "Tue.", "Wed.", "Thu.", "Fri.", "Sat."
};
I18N_STR kMonthsFull[] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December",
};
I18N_STR kMonthsShort[] = {
    "Jan.", "Feb.", "Mar.", "Apr.", "May", "Jun.",
    "Jul.", "Aug.", "Sep.", "Oct.", "Nov.", "Dec.",
};
I18N_STR kWindDirs[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

/* Connection & loading */
I18N_STR kOffline               = "Offline";
I18N_STR kConnConnecting        = "Connecting...";
I18N_STR kConnWsOpen            = "WebSocket open";
I18N_STR kConnDisconnected      = "Disconnected";
I18N_STR kConnAuthenticating    = "Authenticating...";
I18N_STR kConnConnected         = "Connected";
I18N_STR kConnInvalidToken      = "Invalid token";
I18N_STR kHaConfigMissing       = "Home Assistant config missing";
I18N_STR kLoadingDevices        = "Loading devices from Home Assistant...";
I18N_STR kLoadingDevicesShort   = "Loading devices...";
I18N_STR kLoadingStageConnect   = "Connecting to Home Assistant...";
I18N_STR kLoadingStageAuth      = "Authenticating...";
I18N_STR kLoadingStageRegsFmt   = "Fetching areas & registries (%d/3)...";
I18N_STR kLoadingStageRegsKbFmt = "Registries (%d/3): %d / %d KB";
I18N_STR kLoadingStageStates    = "Downloading devices...";
I18N_STR kLoadingStageStatesKbFmt = "Downloading devices: %d / %d KB";
I18N_STR kLoadingDevicesProgressFmt = "Loading devices: %d / %d";
I18N_STR kLoadingShort          = "Loading...";
I18N_STR kNoData                = "No data";
I18N_STR kConnectedHome         = "Connected to your home";
I18N_STR kUnreachableHome       = "Unable to reach your home";
I18N_STR kDisconnectedHome      = "Not connected to your home";

/* Weather */
I18N_STR kWeatherStorm          = "Thunderstorms";
I18N_STR kWeatherRainy          = "Rainy";
I18N_STR kWeatherSnowy          = "Snowy";
I18N_STR kWeatherCloudy         = "Cloudy";
I18N_STR kWeatherClearNight     = "Clear night";
I18N_STR kWeatherSunny          = "Sunny";
I18N_STR kWeatherMinMaxFmt      = "Low %.0f° • High %.0f°";
I18N_STR kWeatherBetweenFmt     = "Between %.0f°C and %.0f°C";
I18N_STR kWeatherMinMaxFeelsFmt = "Low %.0f° • High %.0f° • Feels like %.0f°";
I18N_STR kWeatherUnavailable    = "No weather data available.";
I18N_STR kWeatherHumidity       = "Humidity";
I18N_STR kWeatherWind           = "Wind";
I18N_STR kWeatherPressure       = "Pressure";
I18N_STR kWeatherUv             = "UV Index";
I18N_STR kWeatherVisibility     = "Visibility";
I18N_STR kWeatherDewPoint       = "Dew point";
I18N_STR kWeatherClouds         = "Cloudiness";
I18N_STR kWeatherHourly         = "Hourly forecast";
I18N_STR kWeatherDaily          = "Daily forecast";
I18N_STR kWeatherRainPctFmt     = "%d%% rain";
I18N_STR kWeatherRainLabelFmt   = "Rain: %d%%";
I18N_STR kWeatherWindFmt        = "Wind %.0f %s";
I18N_STR kWeatherMinMaxUnitFmt  = "Low %.0f%s • High %.0f%s";
I18N_STR kWeatherBetweenUnitFmt = "Between %.0f%s and %.0f%s";
I18N_STR kWeatherMinMaxFeelsUnitFmt = "Low %.0f%s • High %.0f%s • Feels like %.0f%s";
I18N_STR kHourSuffix            = ":00";

/* Navigation & Topbar */
I18N_STR kNavControlPanel       = "Devices";
I18N_STR kNavTemperatures       = "Temperatures";
I18N_STR kNavWeather            = "Weather";
I18N_STR kNavEnergy             = "Energy";
I18N_STR kNavSettings           = "Settings";
I18N_STR kNavSleep              = "Sleep";
I18N_STR kTopTempsBothFmt       = "%.0f°C out • %.0f°C in";
I18N_STR kTopTempsOutFmt        = "%.0f°C out";
I18N_STR kTopTempsInFmt         = "%.0f°C in";
I18N_STR kTopTempsBothUnitFmt   = "%.0f%s out • %.0f%s in";
I18N_STR kTopTempsOutUnitFmt    = "%.0f%s out";
I18N_STR kTopTempsInUnitFmt     = "%.0f%s in";
I18N_STR kTopTempsUnavailable   = "Temperatures unavailable";

/* Quick panel */
I18N_STR kQuickPanelTitle        = "Quick panel";
I18N_STR kQuickPanelRestart      = "Restart device";
I18N_STR kQuickPanelResync       = "Resync Home Assistant";

/* Rooms, filters & sorting */
I18N_STR kAllRooms              = "All rooms";
I18N_STR kFilterAll             = "All";
I18N_STR kFilterLights          = "Lights";
I18N_STR kFilterCovers          = "Covers";
I18N_STR kFilterLocks           = "Locks";
I18N_STR kFilterSensors         = "Sensors";
I18N_STR kFilterAlarms          = "Alarms";
I18N_STR kFilterVacuums         = "Vacuums";
I18N_STR kFilterThermostats     = "Thermostats";
I18N_STR kFilterTemperatures    = "Temperatures";
I18N_STR kFilterHumidity        = "Humidity";
I18N_STR kTurnOffAll            = "Turn off all";
I18N_STR kSortDefault           = "Sort: Default";
I18N_STR kSortName              = "Sort: Name (A-Z)";
I18N_STR kSortValAsc            = "Sort: Value +";
I18N_STR kSortValDesc           = "Sort: Value -";

/* Section headers & empty states */
I18N_STR kSecLights             = "Lights & Switches";
I18N_STR kSecCovers             = "Covers";
I18N_STR kSecLocks              = "Locks";
I18N_STR kSecSensors            = "Doors, Windows & Sensors";
I18N_STR kSecAlarms             = "Alarms";
I18N_STR kSecVacuums            = "Robot Vacuums";
I18N_STR kSecThermostats        = "Thermostats";
I18N_STR kSecTemperatures       = "Temperatures";
I18N_STR kSecHumidity           = "Humidity";
I18N_STR kEmptyRoom             = "No devices available in this room yet.";
I18N_STR kEmptyTemps            = "No thermostats or sensors available.";

/* Device cards & modals */
I18N_STR kLightOn               = "On";
I18N_STR kLightOff              = "Off";
I18N_STR kLightOnPctFmt         = "On • %d%%";
I18N_STR kLightModalOn          = "On (tap to turn off)";
I18N_STR kLightModalOff         = "Off (tap to turn on)";
I18N_STR kBrightness            = "Brightness";
I18N_STR kColorTemp             = "Color temperature";
I18N_STR kColorTempWarm         = "Warm";
I18N_STR kColorTempCool         = "Cool";
I18N_STR kColor                 = "Color";
I18N_STR kLockLocked            = "Locked";
I18N_STR kLockUnlocked          = "Unlocked";
I18N_STR kLockActionLock        = "Lock";
I18N_STR kLockActionUnlock      = "Unlock";
I18N_STR kSensorOpen            = "Open";
I18N_STR kSensorClosed          = "Closed";
I18N_STR kSensorDetected        = "Detected";
I18N_STR kSensorClear           = "Clear";
I18N_STR kSensorAlert           = "ALERT!";
I18N_STR kTopbarOpenFmt         = "%d open";
I18N_STR kTopbarAlertFmt        = "%d alert(s)";
I18N_STR kHistoryTitle          = "24h History";
I18N_STR kHistoryMin            = "Min";
I18N_STR kHistoryAvg            = "Avg";
I18N_STR kHistoryMax            = "Max";
I18N_STR kHistoryEmpty          = "No history data for the last 24h.";
I18N_STR kHistoryNow            = "Now";
I18N_STR kPosition              = "Position";
I18N_STR kCoverOpen             = "Open";
I18N_STR kCoverStop             = "Stop";
I18N_STR kCoverClose            = "Close";
I18N_STR kCoverStateOpen        = "Open";
I18N_STR kCoverStateClosed      = "Closed";
I18N_STR kCoverStateOpenPctFmt  = "Open • %d%%";
I18N_STR kCoverPresetClosed     = "Closed";
I18N_STR kCoverPresetVent       = "Vent";
I18N_STR kCoverPresetHalf       = "Half";
I18N_STR kCoverPresetOpen       = "Open";
I18N_STR kCoverDragHint         = "Slide up / down";
I18N_STR kCurrentTempFmt        = "Current: %.1f°C";
I18N_STR kCurrentTempUnitFmt    = "Current: %.1f%s";
I18N_STR kSensorValueUnitFmt    = "%.1f %s";
I18N_STR kValuePctFmt           = "%s • %d%%";
I18N_STR kMode                  = "Mode";
I18N_STR kPreset                = "Preset";
I18N_STR kModeOff               = "Off";
I18N_STR kModeHeat              = "Heat";
I18N_STR kModeCool              = "Cool";
I18N_STR kModeAuto              = "Auto";
I18N_STR kModeDry               = "Dry";
I18N_STR kModeFan               = "Fan";
I18N_STR kPresetNone            = "Normal";
I18N_STR kPresetEco             = "Eco";
I18N_STR kPresetComfort         = "Comfort";
I18N_STR kPresetBoost           = "Boost";
I18N_STR kPresetAway            = "Away";
I18N_STR kPresetSleep           = "Sleep";
I18N_STR kPresetHome            = "Home";
I18N_STR kPresetActivity        = "Activity";
I18N_STR kAlarmDisarmed         = "Disarmed";
I18N_STR kAlarmArmedNight       = "Armed Night";
I18N_STR kAlarmArmedAway        = "Armed Away";
I18N_STR kAlarmPending          = "Pending";
I18N_STR kAlarmTriggered        = "TRIGGERED!";
I18N_STR kAlarmDisarm           = "Disarm";
I18N_STR kAlarmNight            = "Night";
I18N_STR kAlarmAway             = "Away";
I18N_STR kAlarmEnterPin         = "Enter code to disarm";
I18N_STR kPinClear              = "Clear";
I18N_STR kPinOk                 = "OK";
I18N_STR kVacIdle               = "Idle";
I18N_STR kVacCleaning           = "Cleaning";
I18N_STR kVacCleaningFull       = "Cleaning in progress";
I18N_STR kVacDocked             = "Docked";
I18N_STR kVacDockedFull         = "On dock";
I18N_STR kVacPaused             = "Paused";
I18N_STR kVacReturning          = "Returning";
I18N_STR kVacReturningFull      = "Returning to dock";
I18N_STR kVacError              = "Error";
I18N_STR kVacStart              = "Start";
I18N_STR kVacPause              = "Pause";
I18N_STR kVacDock               = "Dock";
I18N_STR kVacRoomsTitle         = "Clean specific rooms";
I18N_STR kVacCleanRoomsBtn      = "Start room cleaning";
I18N_STR kVacStateFmt           = "State: %s";
I18N_STR kVacStateBatFmt        = "State: %s • Battery %d%%";
I18N_STR kClose                 = "Close";

/* Energy */
I18N_STR kTodayFmt              = "Today • %s %d %s";
I18N_STR kYesterdayFmt          = "Yesterday • %s %d %s";
I18N_STR kPrevDay               = "< Previous day";
I18N_STR kNextDay               = "Next day >";
I18N_STR kElectricity           = "Electricity";
I18N_STR kWater                 = "Water";
I18N_STR kEnergyMeterElec       = "Electricity meter";
I18N_STR kEnergyMeterWater      = "Water meter";
I18N_STR kEnergyEmpty           = "No energy meters configured.";
I18N_STR kEnergyToday           = "Today";
I18N_STR kEnergyPeriodDay       = "Day";
I18N_STR kEnergyPeriodWeek      = "Week";
I18N_STR kEnergyPeriodMonth     = "Month";
I18N_STR kCurrencyFmt           = "%.2f EUR";
I18N_STR kEnergyAxisHours[5]    = {"00:00", "06:00", "12:00", "18:00", "23:00"};

/* Settings */
I18N_STR kTabGeneral            = "Status";
I18N_STR kTabDisplay            = "Display";
I18N_STR kTabDevices            = "Devices";
I18N_STR kTabSecurity           = "Security";
I18N_STR kTabWifi               = "Wi-Fi";
I18N_STR kTabAdvanced           = "Advanced";
I18N_STR kConnectedHomeCard     = "Home Assistant";
I18N_STR kRetry                 = "Retry";
I18N_STR kStatusBadgeConnected  = "Connected";
I18N_STR kStatusBadgeSyncing    = "Syncing";
I18N_STR kStatusBadgeOffline    = "Disconnected";
I18N_STR kStatusBadgeError      = "Error";
I18N_STR kStatusLiveSync        = "Synced in real time";
I18N_STR kStatusCacheHint       = "Showing local cache while syncing";
I18N_STR kStatAreas             = "Rooms";
I18N_STR kStatDevices           = "Devices";
I18N_STR kStatLightsOn          = "Lights on";
I18N_STR kStatIndoorTemp        = "Indoor temp";
I18N_STR kStatCovers            = "Covers";
I18N_STR kStatClimates          = "Thermostats";
I18N_STR kStatSensors           = "Sensors";
I18N_STR kStatAlarmsVacuums     = "Security & Robots";
I18N_STR kIndoorSensorBtnFmt    = "Indoor temp: %s";
I18N_STR kSummaryFmt            = "%zu lights • %zu covers • %zu thermostats • %zu alarms • %zu vacuums • %zu sensors";
I18N_STR kAmbianceCard          = "Home screen ambiance";
I18N_STR kAmbAuto               = "Auto";
I18N_STR kAmbDay                = "Day";
I18N_STR kAmbNight              = "Night";
I18N_STR kBrightnessCard        = "Brightness & Auto-sleep";
I18N_STR kNightModeLabel        = "Automatic night mode";
I18N_STR kPinLockCard           = "Settings PIN Lock";
I18N_STR kPinLockEnabled        = "PIN protection active";
I18N_STR kPinLockDisabled       = "No PIN configured";
I18N_STR kPinSetBtn             = "Set PIN";
I18N_STR kPinChangeBtn          = "Change PIN";
I18N_STR kPinDisableBtn         = "Disable";
I18N_STR kPinEnterSettings      = "Enter settings PIN";
I18N_STR kPinEnterNew           = "Choose a PIN (4-8 digits)";
I18N_STR kPinConfirmNew         = "Confirm the new PIN";
I18N_STR kPinMismatch           = "PINs do not match";
I18N_STR kPinWrong              = "Incorrect PIN";
I18N_STR kPinUnlockDoor         = "Enter PIN to unlock";
I18N_STR kHaConfigCard          = "Home Assistant Server";
I18N_STR kHaConfigBtn           = "Configure";
I18N_STR kHaUrlHint             = "ws://192.168.1.x:8123/api/websocket";
I18N_STR kHaTokenHint           = "Long-lived access token";
I18N_STR kHaWeatherHint         = "Weather entity (e.g. weather.home)";
I18N_STR kHaConnectBtn          = "Save & Connect";
I18N_STR kKindLock              = "Lock";
I18N_STR kKindSensor            = "Sensor";
I18N_STR kNever                 = "Never";
I18N_STR kSleep30s              = "30 s";
I18N_STR kSleep1m               = "1 min";
I18N_STR kSleep5m               = "5 min";
I18N_STR kIndoorSensorCard      = "Indoor temperature sensor (header)";
I18N_STR kAutoAverage           = "Automatic (average)";
I18N_STR kDevicesVisTitle       = "Show or hide devices";
I18N_STR kRename                = "Rename";
I18N_STR kRenameTitle           = "Rename device";
I18N_STR kDefault               = "Default";
I18N_STR kCancel                = "Cancel";
I18N_STR kSave                  = "Save";
I18N_STR kNoDevicesDetected     = "No devices detected yet.";
I18N_STR kKindLight             = "Light / Switch";
I18N_STR kKindCover             = "Cover";
I18N_STR kKindClimate           = "Thermostat";
I18N_STR kKindAlarm             = "Alarm";
I18N_STR kKindVacuum            = "Vacuum";
I18N_STR kKindTemp              = "Temperature";
I18N_STR kKindHumidity          = "Humidity";
I18N_STR kWifiConfig            = "Wi-Fi Setup";
I18N_STR kScan                  = "Scan";
I18N_STR kWifiScanning          = "Scanning networks...";
I18N_STR kWifiScanError         = "Unable to run Wi-Fi scan";
I18N_STR kWifiScanEmpty         = "No network detected (or no active Wi-Fi adapter)";
I18N_STR kWifiScanOneFmt        = "%zu network detected";
I18N_STR kWifiScanManyFmt       = "%zu networks detected";
I18N_STR kWifiEnterSsid         = "Please enter a network name.";
I18N_STR kWifiSavedDetailFmt    = "Network \"%s\" saved (connection managed on wall panel).";
I18N_STR kWifiSsidHint          = "Network name (SSID)";
I18N_STR kWifiPassHint          = "Wi-Fi Password";
I18N_STR kWifiNoNet             = "No network saved";
I18N_STR kWifiSavedNet          = "Network saved";
I18N_STR kWifiConnectedTitle    = "Connected";
I18N_STR kWifiNotConnected      = "Not connected";
I18N_STR kWifiAvailable         = "Available networks";
I18N_STR kWifiSavedTitle        = "Saved networks";
I18N_STR kWifiConnect           = "Connect";
I18N_STR kWifiForget            = "Forget";
I18N_STR kWifiNewNetwork        = "New network";
I18N_STR kWifiOther             = "Other...";
I18N_STR kWifiSignalFmt         = "Signal: %d%%";
I18N_STR kWifiSignalUnknown     = "Signal: -";
I18N_STR kWifiConnectFailed     = "Wi-Fi connection failed";
I18N_STR kWifiInitError         = "Wi-Fi init error";
I18N_STR kWifiScanFailed        = "Wi-Fi scan failed";
I18N_STR kWifiConfigError       = "Wi-Fi config error";
I18N_STR kWifiConnectError      = "Wi-Fi connect error";
I18N_STR kWifiDisconnected      = "Wi-Fi disconnected";
I18N_STR kWifiInitializing      = "Wi-Fi initializing...";
I18N_STR kHaWsInitError         = "WebSocket init failed";
I18N_STR kHaWsStartError        = "WebSocket start failed";
I18N_STR kHaWsError             = "WebSocket error";
I18N_STR kPinInvalid            = "Invalid PIN (4-8 digits)";

/* Settings backup */
I18N_STR kBackupCard            = "Settings backup";
I18N_STR kBackupHintFmt         = "File: %s";
I18N_STR kBackupExport          = "Export";
I18N_STR kBackupImport          = "Import";
I18N_STR kBackupConfirm         = "Confirm";
I18N_STR kBackupExportConfirm   = "Overwrite the backup with the current settings?";
I18N_STR kBackupImportConfirm   = "Replace all settings with the backup?";
I18N_STR kBackupExportOk        = "Settings exported";
I18N_STR kBackupExportFail      = "Export failed";
I18N_STR kBackupImportOk        = "Settings imported";
I18N_STR kBackupImportFail      = "Import failed";
I18N_STR kBackupImportInvalid   = "Invalid backup file";
I18N_STR kWifiIpFmt             = "Local IP: %s";

/* Themes & personalization */
I18N_STR kPersonalizationCard   = "Personalization";
I18N_STR kPersonalizationHint   = "Theme, home widgets and navigation bar";
I18N_STR kPersonalizationBtn    = "Configure";
I18N_STR kBack                  = "Back";
I18N_STR kThemeCard             = "Appearance";
I18N_STR kThemeDark              = "Dark";
I18N_STR kThemeLight             = "Light";
I18N_STR kHomeWidgetsCard       = "Home screen widgets";
I18N_STR kWidgetAdd             = "Add a widget";
I18N_STR kWidgetEmptyHome       = "Customize home";
I18N_STR kWidgetReset           = "Reset home";
I18N_STR kWidgetClock           = "Clock";
I18N_STR kWidgetWeather         = "Weather";
I18N_STR kWidgetScenes          = "Quick scenes";
I18N_STR kWidgetLights          = "Favorite lights";
I18N_STR kWidgetSensors         = "Sensors";
I18N_STR kWidgetEnergy          = "Energy";
I18N_STR kWidgetAlerts          = "Alerts";
I18N_STR kWidgetNone            = "All widgets are already added";
I18N_STR kWidgetNoneSelected    = "No widget";
I18N_STR kWidgetConfigTitle     = "Configure %s";
I18N_STR kWidgetNoItems         = "No items available";
I18N_STR kWidgetAlertsCritical = "Alerts";
I18N_STR kWidgetOpenings       = "Openings";
I18N_STR kWidgetLowBatteries   = "Low batteries";
I18N_STR kNavBarCard            = "Navigation bar";
I18N_STR kNavAlwaysVisible      = "Always visible";
I18N_STR kNavResetBar           = "Reset navigation bar";
I18N_STR kHiddenTabsTitle       = "Hidden tabs";
I18N_STR kHiddenTabsEmpty       = "All tabs are shown";
I18N_STR kHiddenTabsCustomize   = "Customize";
I18N_STR kFilterScenes          = "Scenes";
I18N_STR kSecScenes             = "Scenes & scripts";
I18N_STR kScriptRunning         = "Running";
I18N_STR kSceneUnavailable      = "Unavailable";

/* Alerts, history & offline */
I18N_STR kAlertOpenings         = "%d open";
I18N_STR kAlertHazards          = "%d alert(s)";
I18N_STR kAlertMoreFmt          = "+%d";
I18N_STR kAlertsTitle           = "Alerts";
I18N_STR kHistoryLoading        = "Loading history...";
I18N_STR kOfflineTitle          = "Offline";
I18N_STR kOfflineCached         = "Last known values";
I18N_STR kOfflineNoCache        = "No cached data";
I18N_STR kOfflineReconnecting   = "Reconnecting to Home Assistant...";
I18N_STR kOfflineRetry          = "Retry";
I18N_STR kActionSent            = "Command sent";
I18N_STR kActionFailed          = "Command failed";

/* Firmware update */
I18N_STR kUpdateCard            = "Firmware update";
I18N_STR kUpdateCheck           = "Check";
I18N_STR kUpdateInstall         = "Install";
I18N_STR kUpdateButton          = "Update";
I18N_STR kUpdateCurrentFmt      = "Current version: %s";
I18N_STR kUpdateAvailableFmt    = "Version %s available";
I18N_STR kUpdateUpToDate        = "Firmware is up to date";
I18N_STR kUpdateChecking        = "Checking for updates...";
I18N_STR kUpdateDownloadingFmt  = "Downloading: %d%%";
I18N_STR kUpdateFailed          = "Update failed";
I18N_STR kUpdateRestarting      = "Restarting...";
I18N_STR kUpdateSourceFmt       = "Source: %s";

} // namespace i18n
