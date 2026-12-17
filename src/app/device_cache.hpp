#pragma once

#include "domain_types.hpp"

#include <string>
#include <unordered_set>
#include <vector>

namespace app {

/** @brief Lightweight snapshot of discovered Home Assistant entities for instant boot display. */
struct DeviceCacheSnapshot {
    std::vector<AreaInfo> areas;
    std::unordered_set<std::string> ha_hidden_entities;
    std::vector<LightEntity> lights;
    std::vector<CoverEntity> covers;
    std::vector<LockEntity> locks;
    std::vector<BinarySensorEntity> binary_sensors;
    std::vector<ClimateEntity> climates;
    std::vector<AlarmEntity> alarms;
    std::vector<VacuumEntity> vacuums;
    std::vector<ActionEntity> actions;
    std::vector<TempSensorEntity> temp_sensors;
    std::vector<TempSensorEntity> humidity_sensors;

    [[nodiscard]] bool empty() const {
        return lights.empty() && covers.empty() && locks.empty() &&
               binary_sensors.empty() && climates.empty() && alarms.empty() &&
               vacuums.empty() && actions.empty() &&
               temp_sensors.empty() && humidity_sensors.empty();
    }
};

/** @brief Abstract persistence interface for the device cache (file on PC, SPIFFS on ESP32-P4). */
class IDeviceCacheStore {
public:
    virtual ~IDeviceCacheStore() = default;
    [[nodiscard]] virtual std::string load_raw() const = 0;
    virtual bool save_raw(const std::string& json) const = 0;
};

/** @brief POSIX/stdio file-backed cache store (works on Windows and ESP-IDF VFS/SPIFFS). */
class FileDeviceCacheStore final : public IDeviceCacheStore {
public:
    explicit FileDeviceCacheStore(std::string path);

    [[nodiscard]] std::string load_raw() const override;
    bool save_raw(const std::string& json) const override;

private:
    std::string path_;
};

std::string serialize_device_cache(const DeviceCacheSnapshot& snap);
bool deserialize_device_cache(const std::string& json_text, DeviceCacheSnapshot& out);

} // namespace app
