#include "../src/app/app_state.hpp"
#include "../src/ui/ui_dashboard.hpp"
#include "../src/ui/ui_theme.hpp"
#include "backlight_win.hpp"
#include "ha_client_win.hpp"
#include "sdl_display.hpp"
#include "wifi_manager_win.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct HaConfig {
    std::string url;
    std::string token;
    std::string weather_entity;
    std::vector<std::string> energy_elec_entities;
    std::vector<std::string> energy_water_entities;
};

std::string trim_ws(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}

std::vector<std::string> split_csv(const std::string& raw) {
    std::vector<std::string> out;
    std::stringstream ss(raw);
    std::string item;
    while (std::getline(ss, item, ',')) {
        item = trim_ws(item);
        if (!item.empty()) out.push_back(item);
    }
    return out;
}

void load_dotenv(HaConfig& cfg, const char* path) {
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line;
    while (std::getline(f, line)) {
        line = trim_ws(line);
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim_ws(line.substr(0, eq));
        const std::string val = trim_ws(line.substr(eq + 1));
        if (key == "HA_URL" && cfg.url.empty()) cfg.url = val;
        if (key == "HA_TOKEN" && cfg.token.empty()) cfg.token = val;
        if (key == "HA_WEATHER_ENTITY" && cfg.weather_entity.empty()) cfg.weather_entity = val;
        if (key == "HA_ENERGY_ELEC_ENTITY" && cfg.energy_elec_entities.empty()) cfg.energy_elec_entities = split_csv(val);
        if (key == "HA_ENERGY_WATER_ENTITY" && cfg.energy_water_entities.empty()) cfg.energy_water_entities = split_csv(val);
    }
}

HaConfig resolve_ha_config() {
    HaConfig cfg;
    if (const char* u = std::getenv("HA_URL")) cfg.url = u;
    if (const char* t = std::getenv("HA_TOKEN")) cfg.token = t;
    if (const char* w = std::getenv("HA_WEATHER_ENTITY")) cfg.weather_entity = w;
    if (const char* ee = std::getenv("HA_ENERGY_ELEC_ENTITY")) cfg.energy_elec_entities = split_csv(ee);
    if (const char* ew = std::getenv("HA_ENERGY_WATER_ENTITY")) cfg.energy_water_entities = split_csv(ew);
    load_dotenv(cfg, ".env");
    load_dotenv(cfg, "../.env");
    load_dotenv(cfg, "../../.env");
    load_dotenv(cfg, "../../../.env");
    return cfg;
}

} // namespace

int main(int argc, char* argv[]) {
    bool smoke_test = false;
    bool screenshots = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke-test") smoke_test = true;
        if (std::string(argv[i]) == "--screenshots") screenshots = true;
    }

    sim::SdlDisplay display(
        ui::theme::kScreenWidth,
        ui::theme::kScreenHeight,
        "Muris - Home Assistant Wall Panel (1280x800)"
    );
    if (!display.is_valid()) return 1;

    sim::WinHaClient ha;
    sim::WinWifiManager wifi_mgr;
    sim::WinBacklight backlight;
    app::AppState app_state(ha);
    ha.set_callbacks(
        [&app_state](const ha::HaEntityUpdate& u) { app_state.on_ha_entity(u); },
        [&app_state](ha::HaConnState s, const std::string& d) { app_state.on_ha_conn(s, d); },
        [&app_state](const std::vector<ha::HaAreaInfo>& areas,
                     const std::unordered_map<std::string, std::string>& e2a) {
            app_state.on_ha_registry(areas, e2a);
        },
        [&app_state](const std::string& eid, bool is_hourly, const std::vector<ha::HaForecastEntry>& entries) {
            app_state.on_weather_forecast(eid, is_hourly, entries);
        },
        [&app_state](const std::vector<ha::HaEnergyMeterDef>& meters) {
            app_state.on_energy_prefs(meters);
        },
        [&app_state](int day_offset, const std::vector<ha::HaEnergyDayStat>& stats) {
            app_state.on_energy_stats(day_offset, stats);
        }
    );

    const HaConfig cfg = resolve_ha_config();
    if (!cfg.weather_entity.empty()) {
        app_state.set_weather_entity_id(cfg.weather_entity);
    }
    if (!cfg.energy_elec_entities.empty() || !cfg.energy_water_entities.empty()) {
        app_state.set_energy_entities(cfg.energy_elec_entities, cfg.energy_water_entities);
    }

    ui::UiDashboard dashboard(app_state, wifi_mgr, backlight);

    if (!cfg.url.empty() && !cfg.token.empty() &&
        cfg.token != "REMPLACER_PAR_VOTRE_TOKEN_LONGUE_DUREE") {
        ha.connect(cfg.url, cfg.token);
    }

    const uint32_t start_ticks = SDL_GetTicks();
    uint32_t last_ticks = start_ticks;
    uint32_t loaded_ticks = 0;

    while (display.poll_events()) {
        const uint32_t now = SDL_GetTicks();
        lv_tick_inc(now - last_ticks);
        last_ticks = now;

        ha.poll();
        wifi_mgr.poll();
        lv_timer_handler();
        display.present(backlight.effective_brightness());

        if (smoke_test && (now - start_ticks) > 600) break;
        if (screenshots) {
            if (loaded_ticks == 0 && !app_state.is_loading_devices() && !app_state.lights().empty()) {
                loaded_ticks = now;
            }
            const bool ready = (loaded_ticks != 0 && (now - loaded_ticks) > 3000);
            if (ready || (now - start_ticks) > 25000) {
                auto snap = [&](ui::PageId page, const char* bmp_path) {
                    dashboard.select_page(page);
                    for (int f = 0; f < 5; ++f) {
                        ha.poll();
                        lv_tick_inc(25);
                        lv_timer_handler();
                        display.present(100);
                    }
                    display.save_screenshot_bmp(bmp_path);
                };
                snap(ui::PageId::LockScreen,   "docs/screenshots/01-accueil.bmp");
                snap(ui::PageId::ControlPanel, "docs/screenshots/02-panneau-controle.bmp");
                snap(ui::PageId::Temperatures, "docs/screenshots/03-temperatures.bmp");
                if (app_state.weather().has_extended_data()) {
                    snap(ui::PageId::Weather, "docs/screenshots/04-meteo.bmp");
                }
                if (app_state.energy().available) {
                    app_state.shift_energy_day(-2);
                    for (int w = 0; w < 100; ++w) {
                        ha.poll();
                        lv_tick_inc(25);
                        lv_timer_handler();
                        SDL_Delay(20);
                    }
                    snap(ui::PageId::Energy, "docs/screenshots/05-energie.bmp");
                }
                snap(ui::PageId::Settings, "docs/screenshots/06-parametres.bmp");
                break;
            }
        }
        SDL_Delay(5);
    }

    return 0;
}
