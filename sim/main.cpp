#include "../src/app/app_state.hpp"
#include "../src/ui/ui_dashboard.hpp"
#include "../src/ui/ui_theme.hpp"
#include "backlight_win.hpp"
#include "env_config.hpp"
#include "ha_client_win.hpp"
#include "sdl_display.hpp"
#include "wifi_manager_win.hpp"

#include <cstdio>
#include <string>

namespace {

void capture_screenshots(
    sim::SdlDisplay& display,
    sim::WinHaClient& ha,
    app::AppState& app_state,
    ui::UiDashboard& dashboard
) {
    auto snap = [&](ui::PageId page, const char* bmp_path) {
        dashboard.select_page(page);
        for (int f = 0; f < 5; ++f) {
            ha.poll();
            lv_tick_inc(25);
            lv_timer_handler();
            display.present(100);
        }
        if (!display.save_screenshot_bmp(bmp_path)) {
            std::fprintf(stderr, "Failed to save screenshot: %s\n", bmp_path);
        }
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
                     const std::unordered_map<std::string, std::string>& e2a,
                     const std::unordered_set<std::string>& hidden) {
            app_state.on_ha_registry(areas, e2a, hidden);
        },
        [&app_state](const std::string& eid, bool is_hourly, const std::vector<ha::HaForecastEntry>& entries) {
            app_state.on_weather_forecast(eid, is_hourly, entries);
        },
        [&app_state](const std::vector<ha::HaEnergyMeterDef>& meters) {
            app_state.on_energy_prefs(meters);
        },
        [&app_state](int day_offset, const std::vector<ha::HaEnergyDayStat>& stats) {
            app_state.on_energy_stats(day_offset, stats);
        },
        [&app_state](const std::vector<ha::HaCalendarEvent>& events) {
            app_state.on_calendar_events(events);
        },
        [&app_state](const std::string& entity_id, const std::vector<ha::HaHistoryPoint>& points) {
            app_state.on_entity_history(entity_id, points);
        }
    );

    sim::HaConfig cfg = sim::resolve_ha_config();
    const bool env_has_ha = sim::has_valid_credentials(cfg);
    if (env_has_ha) {
        app_state.set_ha_config_locked(true);
    } else if (!app_state.ha_url().empty() && !app_state.ha_token().empty()) {
        cfg.url = app_state.ha_url();
        cfg.token = app_state.ha_token();
    }
    if (cfg.weather_entity.empty() && !app_state.ha_weather_entity().empty()) {
        cfg.weather_entity = app_state.ha_weather_entity();
    }
    if (!cfg.weather_entity.empty()) {
        app_state.set_weather_entity_id(cfg.weather_entity);
    }
    if (!cfg.energy_elec_entities.empty() || !cfg.energy_water_entities.empty()) {
        app_state.set_energy_entities(cfg.energy_elec_entities, cfg.energy_water_entities);
    }

    ui::UiDashboard dashboard(app_state, wifi_mgr, backlight);

    if (sim::has_valid_credentials(cfg)) {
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
            if (ready || (now - start_ticks) > 90000) {
                capture_screenshots(display, ha, app_state, dashboard);
                break;
            }
        }
        SDL_Delay(5);
    }

    return 0;
}
