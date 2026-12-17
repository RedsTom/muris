#include "energy_manager.hpp"

#include "i18n.hpp"
#include "json_helpers.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>

namespace app {

void EnergyManager::set_configured_entities(
    const std::vector<std::string>& elec_ids,
    const std::vector<std::string>& water_ids,
    const std::unordered_map<std::string, KnownSensor>& known_sensors,
    const NameResolver& resolve_name
) {
    configured_elec_entities_ = elec_ids;
    configured_water_entities_ = water_ids;
    rebuild_meters(known_sensors, resolve_name);
}

void EnergyManager::on_energy_prefs(
    const std::vector<ha::HaEnergyMeterDef>& meters,
    const std::unordered_map<std::string, KnownSensor>& known_sensors,
    const NameResolver& resolve_name
) {
    ha_energy_meters_ = meters;
    rebuild_meters(known_sensors, resolve_name);
}

void EnergyManager::rebuild_meters(
    const std::unordered_map<std::string, KnownSensor>& known_sensors,
    const NameResolver& resolve_name
) {
    auto clean_stat_name = [&](const std::string& id, bool is_water) -> std::string {
        auto it = known_sensors.find(id);
        if (it != known_sensors.end() && !it->second.name.empty()) {
            return resolve_name(id, it->second.name);
        }
        std::string fallback = is_water ? i18n::kEnergyMeterWater : i18n::kEnergyMeterElec;
        if (id.find(':') != std::string::npos) {
            std::string prefix = id.substr(0, id.find(':'));
            for (char& ch : prefix) if (ch == '_') ch = ' ';
            if (!prefix.empty()) prefix[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(prefix[0])));
            fallback = prefix;
        }
        return resolve_name(id, fallback);
    };

    const int prev_offset = energy_.day_offset;
    energy_ = EnergyState{};
    energy_.day_offset = prev_offset;

    auto add_def = [&](const ha::HaEnergyMeterDef& def) {
        auto& dest = def.is_water ? energy_.water : energy_.electricity;
        for (const auto& existing : dest) {
            if (existing.entity_id == def.stat_id) return;
        }
        EnergySensorEntity e;
        e.entity_id = def.stat_id;
        e.cost_stat_id = def.cost_stat_id;
        e.price_entity = def.price_entity;
        e.fixed_price = def.fixed_price;
        e.name = clean_stat_name(def.stat_id, def.is_water);
        e.kind = def.is_water ? EnergyKind::Water : EnergyKind::Electricity;
        e.unit = def.is_water ? "m3" : "kWh";
        auto it = known_sensors.find(def.stat_id);
        if (it != known_sensors.end() && !it->second.unit.empty()) {
            e.unit = util::sanitize_unit(it->second.unit);
        }
        dest.push_back(std::move(e));
    };

    for (const auto& m : ha_energy_meters_) add_def(m);
    for (const auto& id : configured_elec_entities_) add_def(ha::HaEnergyMeterDef{id, {}, {}, -1.0, false});
    for (const auto& id : configured_water_entities_) add_def(ha::HaEnergyMeterDef{id, {}, {}, -1.0, true});

    energy_.available = (!energy_.electricity.empty() || !energy_.water.empty());
}

void EnergyManager::request_day(int day_offset, ha::IHaClient& client, ha::HaConnState conn_state) {
    energy_.day_offset = std::min(0, day_offset);
    if (!energy_.available || conn_state != ha::HaConnState::Connected) return;

    std::vector<std::string> ids;
    auto collect = [&](const std::vector<EnergySensorEntity>& list) {
        for (const auto& m : list) {
            ids.push_back(m.entity_id);
            if (!m.cost_stat_id.empty()) ids.push_back(m.cost_stat_id);
        }
    };
    collect(energy_.electricity);
    collect(energy_.water);
    if (!ids.empty()) {
        energy_.loading = true;
        if (!client.fetch_energy_day_stats(energy_.day_offset, ids)) {
            energy_.loading = false;
        }
    }
}

void EnergyManager::shift_day(int delta, ha::IHaClient& client, ha::HaConnState conn_state) {
    const int next = std::min(0, energy_.day_offset + delta);
    if (next == energy_.day_offset && !energy_.loading) return;
    request_day(next, client, conn_state);
}

bool EnergyManager::on_stats(
    int day_offset,
    const std::vector<ha::HaEnergyDayStat>& stats,
    const std::unordered_map<std::string, KnownSensor>& known_sensors
) {
    if (day_offset != energy_.day_offset) return false;

    std::unordered_map<std::string, const ha::HaEnergyDayStat*> by_id;
    for (const auto& s : stats) by_id[s.stat_id] = &s;

    auto apply = [&](std::vector<EnergySensorEntity>& list) {
        for (auto& m : list) {
            m.available = false;
            m.has_hourly = false;
            m.has_cost = false;
            m.value = 0.0f;
            m.daily_cost = 0.0f;
            m.hourly.fill(0.0f);

            auto it = by_id.find(m.entity_id);
            if (it != by_id.end() && it->second->has_data) {
                m.available = true;
                m.value = it->second->daily_total;
                m.has_hourly = it->second->has_hourly;
                m.hourly = it->second->hourly;
            }
            // Cost priority: 1) HA dedicated cost statistic, 2) fixed tariff, 3) tariff sensor entity.
            if (!m.cost_stat_id.empty()) {
                auto cit = by_id.find(m.cost_stat_id);
                if (cit != by_id.end() && cit->second->has_data) {
                    m.has_cost = true;
                    m.daily_cost = cit->second->daily_total;
                }
            }
            if (!m.has_cost && m.available) {
                if (m.fixed_price >= 0.0) {
                    m.has_cost = true;
                    m.daily_cost = m.value * static_cast<float>(m.fixed_price);
                } else if (!m.price_entity.empty()) {
                    auto pit = known_sensors.find(m.price_entity);
                    if (pit != known_sensors.end() && pit->second.valid) {
                        m.has_cost = true;
                        m.daily_cost = m.value * pit->second.value;
                    }
                }
            }
        }
    };

    apply(energy_.electricity);
    apply(energy_.water);
    energy_.loading = false;
    return true;
}

bool EnergyManager::on_entity_metadata(const std::string& entity_id, const std::string& friendly, const cJSON* attrs) {
    bool updated = false;
    auto update_list = [&](std::vector<EnergySensorEntity>& list) {
        for (auto& e : list) {
            if (e.entity_id == entity_id) {
                e.name = friendly;
                const std::string u = util::sanitize_unit(util::json_str(attrs, "unit_of_measurement", e.unit.c_str()));
                if (!u.empty()) e.unit = u;
                updated = true;
            }
        }
    };
    update_list(energy_.electricity);
    update_list(energy_.water);
    return updated;
}

bool EnergyManager::rename_entity(const std::string& entity_id, const std::string& new_name) {
    bool updated = false;
    for (auto& e : energy_.electricity) {
        if (e.entity_id == entity_id) { e.name = new_name; updated = true; }
    }
    for (auto& e : energy_.water) {
        if (e.entity_id == entity_id) { e.name = new_name; updated = true; }
    }
    return updated;
}

void EnergyManager::on_disconnected() {
    energy_.loading = false;
}

std::string EnergyManager::format_day_title(int day_offset) {
    std::tm tm_val = util::local_time_now();
    tm_val.tm_mday += day_offset;
    tm_val.tm_isdst = -1;
    std::mktime(&tm_val);

    const char* day_name = (tm_val.tm_wday >= 0 && tm_val.tm_wday < 7) ? i18n::kDaysFull[tm_val.tm_wday] : "";
    const char* month_name = (tm_val.tm_mon >= 0 && tm_val.tm_mon < 12) ? i18n::kMonthsFull[tm_val.tm_mon] : "";

    char buf[96];
    if (day_offset == 0) {
        std::snprintf(buf, sizeof(buf), i18n::kTodayFmt, day_name, tm_val.tm_mday, month_name);
    } else if (day_offset == -1) {
        std::snprintf(buf, sizeof(buf), i18n::kYesterdayFmt, day_name, tm_val.tm_mday, month_name);
    } else {
        std::snprintf(buf, sizeof(buf), "%s %d %s", day_name, tm_val.tm_mday, month_name);
    }
    return buf;
}

} // namespace app
