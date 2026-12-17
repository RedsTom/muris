#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace app {

struct WifiProfile {
    std::string ssid;
    std::string password;
};

/**
 * @brief User preferences persisted across reboots.
 */
struct PersistedSettings {
    int ambiance_mode = 0;        ///< 0 = Auto, 1 = Day, 2 = Night
    int brightness = 100;         ///< 10..100%
    bool night_mode_enabled = false; ///< Auto-dim brightness between 22:00 and 07:00
    int night_brightness = 20;    ///< 10..80% brightness during night mode
    int sleep_timeout_sec = 0;    ///< 0 = Disabled, 30, 60, 300
    std::string settings_pin;     ///< Legacy plaintext PIN (migrated to salt/hash on save)
    std::string pin_salt;         ///< Hex salt for the settings PIN
    std::string pin_hash;         ///< Derived PIN hash (empty = no PIN)
    std::string ha_url;           ///< Optional Home Assistant WebSocket URL override
    std::string ha_token;         ///< Optional Home Assistant access token override
    std::string ha_weather_entity;///< Optional weather.* entity override
    std::string wifi_ssid;
    std::string wifi_password;
    std::vector<WifiProfile> wifi_profiles;
    std::string indoor_temp_entity;
    std::unordered_set<std::string> hidden_entities;
    std::unordered_map<std::string, std::string> custom_names;
    int ui_theme = 0;             ///< 0 = dark, 1 = light
    uint32_t bottom_nav_hidden_mask = 0; ///< Hidden bottom tabs bitmask (Settings hidden by default)
    std::string home_layout_json; ///< Persisted home widget layout JSON (empty = defaults)
    std::string ota_manifest_url; ///< Release manifest URL checked for firmware OTA
};

/**
 * @brief Abstract persistence interface for user settings (JSON file on desktop,
 * ESP-IDF NVS on firmware, or in-memory mock in tests).
 */
class ISettingsStore {
public:
    virtual ~ISettingsStore() = default;

    /** @brief Load persisted settings; returns defaults if missing or unreadable. */
    [[nodiscard]] virtual PersistedSettings load() const = 0;

    /** @brief Persist settings; returns true on success. */
    virtual bool save(const PersistedSettings& settings) const = 0;
};

/** @brief Parse PersistedSettings from a JSON string (clamping numeric fields). */
[[nodiscard]] PersistedSettings deserialize_settings_json(const std::string& json_text);

/**
 * @brief Parse a settings backup strictly.
 * @return false if the text is not valid JSON, is not an object, or contains no known settings key.
 */
[[nodiscard]] bool deserialize_settings_json_strict(const std::string& json_text, PersistedSettings& out);

/** @brief Serialize PersistedSettings to a JSON string (returns empty string on failure). */
[[nodiscard]] std::string serialize_settings_json(const PersistedSettings& settings, bool include_secrets = true);

/** @brief Outcome of reading a settings backup file. */
enum class SettingsBackupRead {
    Ok = 0,
    IoError,
    InvalidFormat
};

/** @brief Write a JSON backup file and flush it to disk (atomic temp+rename). */
bool write_settings_backup(const std::string& path, const PersistedSettings& settings);

/** @brief Read and strictly validate a JSON backup file. */
SettingsBackupRead read_settings_backup(const std::string& path, PersistedSettings& out);

/**
 * @brief JSON file-backed implementation of ISettingsStore.
 *
 * Uses atomic write (temporary file + rename) and clamps numeric fields on load.
 */
class SettingsStore final : public ISettingsStore {
public:
    explicit SettingsStore(std::string file_path = "controlscreen_settings.json");

    [[nodiscard]] PersistedSettings load() const override;
    bool save(const PersistedSettings& settings) const override;

private:
    std::string file_path_;
};

} // namespace app
