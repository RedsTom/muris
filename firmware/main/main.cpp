#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_spiffs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "app/app_state.hpp"
#include "app/json_helpers.hpp"
#include "ui/ui_dashboard.hpp"

#include "backlight_esp.hpp"
#include "display_bsp.hpp"
#include "ha_client_esp.hpp"
#include "muris_build_env.h"
#include "settings_store_nvs.hpp"
#include "wifi_manager_esp.hpp"

namespace {

constexpr const char* kTag = "muris_main";

struct RuntimeContext {
    fw::DisplayBsp display_bsp;
    fw::EspBacklight backlight;
    fw::NvsSettingsStore settings_store;
    app::FileDeviceCacheStore cache_store{"/cache/devices.json"};
    fw::EspWifiManager wifi_mgr;
    fw::EspHaClient ha_client;
    std::unique_ptr<app::AppState> app_state;
    std::unique_ptr<ui::UiDashboard> dashboard;
};

std::vector<std::string> split_csv(const char* raw) {
    std::vector<std::string> out;
    if (!raw || raw[0] == '\0') {
        return out;
    }
    std::stringstream ss(raw);
    std::string item;
    while (std::getline(ss, item, ',')) {
        item = app::util::trim_ws(item);
        if (!item.empty()) {
            out.push_back(std::move(item));
        }
    }
    return out;
}

void init_nvs() {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void init_cache_spiffs() {
    esp_vfs_spiffs_conf_t conf = {};
    conf.base_path = "/cache";
    conf.partition_label = "cache";
    conf.max_files = 4;
    conf.format_if_mount_failed = true;
    esp_err_t err = esp_vfs_spiffs_register(&conf);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "SPIFFS cache mount failed: %s", esp_err_to_name(err));
    }
}

void poll_timer_cb(lv_timer_t* timer) {
    auto* ctx = static_cast<RuntimeContext*>(lv_timer_get_user_data(timer));
    if (!ctx) {
        return;
    }
    ctx->wifi_mgr.poll();
    ctx->ha_client.poll();
}

void peripheral_init_task(void* arg) {
    auto* ctx = static_cast<RuntimeContext*>(arg);

    // 1. Initialize GSL3680 capacitive touch (~600-800ms firmware upload over I2C)
    if (!ctx->display_bsp.init_touch()) {
        ESP_LOGE(kTag, "Touch initialization failed");
    }

    // 2. Initialize ESP-Hosted Wi-Fi on ESP32-C6 co-processor (non-blocking for UI)
    if (ctx->wifi_mgr.init_stack()) {
        const auto settings = ctx->settings_store.load();
        if (!settings.wifi_ssid.empty()) {
            ctx->wifi_mgr.connect(settings.wifi_ssid, settings.wifi_password);
        }
    }

    vTaskDelete(nullptr);
}

} // namespace

extern "C" void app_main(void) {
    ESP_LOGI(kTag, "Booting Muris on Guition JC8012P4A1C_I_W_Y (ESP32-P4 + ESP32-C6)");

    init_nvs();
    init_cache_spiffs();

    auto* ctx = new RuntimeContext();

    // Initialize backlight PWM at 0% so no garbage/white flash is shown during panel init
    ctx->backlight.init();

    // Initialize MIPI-DSI JD9365 panel & LVGL 9 (PPA hardware landscape rotation)
    if (!ctx->display_bsp.init_display()) {
        ESP_LOGE(kTag, "Fatal: display initialization failed");
        return;
    }

    // Wire AppState (with SPIFFS device cache) and Home Assistant callbacks
    ctx->app_state = std::make_unique<app::AppState>(
        ctx->ha_client, &ctx->settings_store, &ctx->cache_store);
    ctx->app_state->set_settings_backup_path("/cache/settings_backup.json");

    ctx->ha_client.set_callbacks(
        [ctx](const ha::HaEntityUpdate& u) { ctx->app_state->on_ha_entity(u); },
        [ctx](ha::HaConnState s, const std::string& d) { ctx->app_state->on_ha_conn(s, d); },
        [ctx](const std::vector<ha::HaAreaInfo>& areas,
              const std::unordered_map<std::string, std::string>& e2a,
              const std::unordered_set<std::string>& hidden) {
            ctx->app_state->on_ha_registry(areas, e2a, hidden);
        },
        [ctx](const std::string& eid, bool hourly, const std::vector<ha::HaForecastEntry>& entries) {
            ctx->app_state->on_weather_forecast(eid, hourly, entries);
        },
        [ctx](const std::vector<ha::HaEnergyMeterDef>& meters) {
            ctx->app_state->on_energy_prefs(meters);
        },
        [ctx](int day_offset, const std::vector<ha::HaEnergyDayStat>& stats) {
            ctx->app_state->on_energy_stats(day_offset, stats);
        },
        [ctx](const std::vector<ha::HaCalendarEvent>& events) {
            ctx->app_state->on_calendar_events(events);
        },
        [ctx](const std::string& eid, const std::vector<ha::HaHistoryPoint>& pts) {
            ctx->app_state->on_entity_history(eid, pts);
        });

    // Apply build-time .env Home Assistant configuration if present
#if MURIS_ENV_HA_LOCKED
    ctx->app_state->set_ha_config_locked(true);
    ctx->ha_client.set_default_credentials(MURIS_ENV_HA_URL, MURIS_ENV_HA_TOKEN);
    if (MURIS_ENV_HA_WEATHER_ENTITY[0] != '\0') {
        ctx->app_state->set_weather_entity_id(MURIS_ENV_HA_WEATHER_ENTITY);
    }
    {
        auto elec = split_csv(MURIS_ENV_HA_ENERGY_ELEC);
        auto water = split_csv(MURIS_ENV_HA_ENERGY_WATER);
        if (!elec.empty() || !water.empty()) {
            ctx->app_state->set_energy_entities(elec, water);
        }
    }
#else
    if (!ctx->app_state->ha_weather_entity().empty()) {
        ctx->app_state->set_weather_entity_id(ctx->app_state->ha_weather_entity());
    }
#endif

    // Auto-connect to Home Assistant once Wi-Fi obtains an IP address
    ctx->wifi_mgr.set_ip_ready_callback([ctx](const std::string&) {
#if MURIS_ENV_HA_LOCKED
        ESP_LOGI(kTag, "Connecting to Home Assistant (baked from .env)");
        ctx->ha_client.connect(MURIS_ENV_HA_URL, MURIS_ENV_HA_TOKEN);
#else
        const auto& url = ctx->app_state->ha_url();
        const auto& token = ctx->app_state->ha_token();
        if (!url.empty() && !token.empty()) {
            ctx->ha_client.connect(url, token);
        }
#endif
    });

    // Build the entire LVGL dashboard under LVGL port lock, render first frame, then turn backlight ON
    if (lvgl_port_lock(0)) {
        ctx->dashboard = std::make_unique<ui::UiDashboard>(
            *ctx->app_state, ctx->wifi_mgr, ctx->backlight);

        // Poll Wi-Fi & HA queues on the LVGL thread (15ms period, zero extra lock contention)
        lv_timer_create(poll_timer_cb, 15, ctx);

        // Force first frame layout & render before turning on backlight
        lv_refr_now(ctx->display_bsp.display());
        lvgl_port_unlock();
    }

    // Turn on backlight at saved brightness
    ctx->backlight.set_awake(true);
    ctx->backlight.set_brightness(static_cast<uint8_t>(ctx->app_state->brightness()));

    // Initialize GSL3680 touch + ESP-Hosted Wi-Fi asynchronously on Core 0
    // so the UI is visible immediately and never stalls during I2C FW upload or C6 SDIO boot.
    xTaskCreatePinnedToCore(
        peripheral_init_task,
        "muris_periph_init",
        8192,
        ctx,
        4,
        nullptr,
        0);

    ESP_LOGI(kTag, "UI live; background touch & Wi-Fi initialization started");
}
