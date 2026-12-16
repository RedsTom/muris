#include "env_config.hpp"

#include "app/json_helpers.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>

namespace sim {
namespace {

std::vector<std::string> split_csv(const std::string& raw) {
    std::vector<std::string> out;
    std::stringstream ss(raw);
    std::string item;
    while (std::getline(ss, item, ',')) {
        item = app::util::trim_ws(item);
        if (!item.empty()) out.push_back(item);
    }
    return out;
}

std::string strip_quotes(std::string val) {
    val = app::util::trim_ws(val);
    if (val.size() >= 2 &&
        ((val.front() == '"' && val.back() == '"') || (val.front() == '\'' && val.back() == '\''))) {
        val = val.substr(1, val.size() - 2);
    }
    return val;
}

void load_dotenv(HaConfig& cfg, const char* path) {
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line;
    while (std::getline(f, line)) {
        line = app::util::trim_ws(line);
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = app::util::trim_ws(line.substr(0, eq));
        const std::string val = strip_quotes(line.substr(eq + 1));
        if (key == "HA_URL" && cfg.url.empty()) cfg.url = val;
        if (key == "HA_TOKEN" && cfg.token.empty()) cfg.token = val;
        if (key == "HA_WEATHER_ENTITY" && cfg.weather_entity.empty()) cfg.weather_entity = val;
        if (key == "HA_ENERGY_ELEC_ENTITY" && cfg.energy_elec_entities.empty()) cfg.energy_elec_entities = split_csv(val);
        if (key == "HA_ENERGY_WATER_ENTITY" && cfg.energy_water_entities.empty()) cfg.energy_water_entities = split_csv(val);
        if (key == "HA_TLS_INSECURE" && val == "1") cfg.tls_insecure = true;
    }
}

} // namespace

HaConfig resolve_ha_config() {
    HaConfig cfg;
    if (const char* u = std::getenv("HA_URL")) cfg.url = u;
    if (const char* t = std::getenv("HA_TOKEN")) cfg.token = t;
    if (const char* w = std::getenv("HA_WEATHER_ENTITY")) cfg.weather_entity = w;
    if (const char* ee = std::getenv("HA_ENERGY_ELEC_ENTITY")) cfg.energy_elec_entities = split_csv(ee);
    if (const char* ew = std::getenv("HA_ENERGY_WATER_ENTITY")) cfg.energy_water_entities = split_csv(ew);
    if (const char* ins = std::getenv("HA_TLS_INSECURE")) cfg.tls_insecure = (std::string(ins) == "1");
    load_dotenv(cfg, ".env");
    load_dotenv(cfg, "../.env");
    load_dotenv(cfg, "../../.env");
    load_dotenv(cfg, "../../../.env");
    return cfg;
}

bool has_valid_credentials(const HaConfig& cfg) {
    return !cfg.url.empty() && !cfg.token.empty() &&
           cfg.token != "REMPLACER_PAR_VOTRE_TOKEN_LONGUE_DUREE" &&
           cfg.token != "your_long_lived_access_token";
}

} // namespace sim
