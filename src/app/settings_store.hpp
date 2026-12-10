#pragma once

#include <string>
#include <unordered_map>
#include <unordered_set>

namespace app {

/**
 * @brief User preferences persisted across reboots.
 *
 * On Windows, serialized to a local JSON file (`controlscreen_settings.json`).
 * On ESP32-P4, maps directly to ESP-IDF NVS (Non-Volatile Storage).
 */
struct PersistedSettings {
    int ambiance_mode = 0;      ///< 0 = Auto, 1 = Day, 2 = Night
    int brightness = 100;       ///< 10..100%
    int sleep_timeout_sec = 0;  ///< 0 = Disabled, 30, 60, 300
    std::string wifi_ssid;
    std::string wifi_password;
    std::string indoor_temp_entity;
    std::unordered_set<std::string> hidden_entities;
    std::unordered_map<std::string, std::string> custom_names;
};

class SettingsStore {
public:
    explicit SettingsStore(std::string file_path = "controlscreen_settings.json");

    [[nodiscard]] PersistedSettings load() const;
    bool save(const PersistedSettings& settings) const;

private:
    std::string file_path_;
};

} // namespace app
