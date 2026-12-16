#include "entity_labels.hpp"

#include "i18n.hpp"

namespace app {

std::string hvac_mode_label(const std::string& mode) {
    if (mode == "off") return i18n::kModeOff;
    if (mode == "heat") return i18n::kModeHeat;
    if (mode == "cool") return i18n::kModeCool;
    if (mode == "auto" || mode == "heat_cool") return i18n::kModeAuto;
    if (mode == "dry") return i18n::kModeDry;
    if (mode == "fan_only" || mode == "fan") return i18n::kModeFan;
    return mode;
}

std::string preset_mode_label(const std::string& preset) {
    if (preset.empty() || preset == "none") return i18n::kPresetNone;
    if (preset == "eco") return i18n::kPresetEco;
    if (preset == "comfort") return i18n::kPresetComfort;
    if (preset == "boost") return i18n::kPresetBoost;
    if (preset == "away") return i18n::kPresetAway;
    if (preset == "sleep") return i18n::kPresetSleep;
    if (preset == "home") return i18n::kPresetHome;
    if (preset == "activity") return i18n::kPresetActivity;
    return preset;
}

std::string vacuum_state_label(const std::string& state, bool full) {
    if (state == "idle") return full ? i18n::kVacIdle : i18n::kVacIdle;
    if (state == "cleaning") return full ? i18n::kVacCleaningFull : i18n::kVacCleaning;
    if (state == "docked") return full ? i18n::kVacDockedFull : i18n::kVacDocked;
    if (state == "paused") return i18n::kVacPaused;
    if (state == "returning") return full ? i18n::kVacReturningFull : i18n::kVacReturning;
    if (state == "error") return i18n::kVacError;
    return state;
}

} // namespace app
