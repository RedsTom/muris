#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "driver/ledc.h"
#include "esp_app_format.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_ota_ops.h"
#include "esp_spiffs.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "app/app_state.hpp"
#include "app/i18n.hpp"
#include "app/json_helpers.hpp"
#include "ui/ui_dashboard.hpp"
#include "ui/ui_reboot_overlay.hpp"

#include "backlight_esp.hpp"
#include "board_config.hpp"
#include "display_bsp.hpp"
#include "ha_client_esp.hpp"
#include "ota_esp.hpp"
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
    fw::EspOtaPlatform ota_platform;
    std::unique_ptr<app::AppState> app_state;
    std::unique_ptr<ui::UiDashboard> dashboard;
};

#if MURIS_ENV_HA_BAKED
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
#endif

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

void shutdown_backlight_handler() {
    ledc_set_duty(board::kBacklightSpeedMode, board::kBacklightChannel, 0);
    ledc_update_duty(board::kBacklightSpeedMode, board::kBacklightChannel);
}

void reboot_timer_cb(lv_timer_t* timer) {
    auto* ctx = static_cast<RuntimeContext*>(lv_timer_get_user_data(timer));
    lv_timer_delete(timer);
    if (ctx) {
        ctx->backlight.set_awake(false);
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    esp_restart();
}

} // namespace

extern "C" void app_main(void) {
    ESP_LOGI(kTag, "Booting Muris on Guition JC8012P4A1C_I_W_Y (ESP32-P4 + ESP32-C6)");

    init_nvs();
    init_cache_spiffs();

    auto* ctx = new RuntimeContext();

    // Initialize backlight PWM at 0% so no garbage/white flash is shown during panel init
    ctx->backlight.init();
    esp_register_shutdown_handler(shutdown_backlight_handler);

    // Initialize MIPI-DSI JD9365 panel & LVGL 9 (PPA hardware landscape rotation)
    if (!ctx->display_bsp.init_display()) {
        ESP_LOGE(kTag, "Fatal: display initialization failed");
        return;
    }

    // Show pure black "Redémarrage..." spinner immediately while AppState & Dashboard load
    lv_obj_t* boot_overlay = nullptr;
    if (lvgl_port_lock(0)) {
        boot_overlay = ui::show_reboot_overlay(i18n::kUpdateRestarting);
        lv_refr_now(ctx->display_bsp.display());
        lvgl_port_unlock();
    }
    const auto initial_settings = ctx->settings_store.load();
    ctx->backlight.set_brightness(static_cast<uint8_t>(initial_settings.brightness));
    ctx->backlight.set_awake(true);

    // Wire AppState (with SPIFFS device cache). AppState registers itself as the
    // Home Assistant client callback target in its constructor.
    ctx->app_state = std::make_unique<app::AppState>(
        ctx->ha_client, &ctx->settings_store, &ctx->cache_store);
    ctx->app_state->set_settings_backup_path("/cache/settings_backup.json");
    ctx->app_state->set_firmware_version(fw::EspOtaPlatform::running_version());
    ctx->app_state->set_ota_platform(&ctx->ota_platform);
    ctx->ota_platform.set_reboot_handler([ctx]() {
        static bool rebooting = false;
        if (rebooting) {
            return;
        }
        rebooting = true;
        ui::show_reboot_overlay(i18n::kUpdateRestarting);
        lv_timer_t* t = lv_timer_create(reboot_timer_cb, 400, ctx);
        if (t) {
            lv_timer_set_repeat_count(t, 1);
        } else {
            ctx->backlight.set_awake(false);
            vTaskDelay(pdMS_TO_TICKS(30));
            esp_restart();
        }
    });
#ifdef MURIS_OTA_MANIFEST_URL
    if (ctx->app_state->ota_manifest_url().empty() && MURIS_OTA_MANIFEST_URL[0] != 0) {
        ctx->app_state->set_ota_manifest_url(MURIS_OTA_MANIFEST_URL);
    }
#endif

    // Optional build-time .env Home Assistant defaults. They only preconfigure
    // the panel when no config is stored, are persisted in NVS (so OTA updates
    // keep the configuration), and stay editable from Settings.
#if MURIS_ENV_HA_BAKED
    ctx->app_state->apply_baked_ha_defaults(
        MURIS_ENV_HA_URL, MURIS_ENV_HA_TOKEN, MURIS_ENV_HA_WEATHER_ENTITY);
    {
        auto elec = split_csv(MURIS_ENV_HA_ENERGY_ELEC);
        auto water = split_csv(MURIS_ENV_HA_ENERGY_WATER);
        if (!elec.empty() || !water.empty()) {
            ctx->app_state->set_energy_entities(elec, water);
        }
    }
#endif

    // Auto-connect to Home Assistant once Wi-Fi obtains an IP address
    ctx->wifi_mgr.set_ip_ready_callback([ctx](const std::string&) {
        const auto& url = ctx->app_state->ha_url();
        const auto& token = ctx->app_state->ha_token();
        if (!url.empty() && !token.empty()) {
            ctx->ha_client.connect(url, token);
        }
    });

    // Build the entire LVGL dashboard under LVGL port lock, render first frame, then turn backlight ON
    if (!lvgl_port_lock(0)) {
        ESP_LOGE(kTag, "Fatal: LVGL port lock failed, UI not started");
        return;
    }
    ctx->dashboard = std::make_unique<ui::UiDashboard>(
        *ctx->app_state, ctx->wifi_mgr, ctx->backlight);

    // Poll Wi-Fi & HA queues on the LVGL thread (15ms period, zero extra lock contention)
    lv_timer_create(poll_timer_cb, 15, ctx);

    // Remove boot splash overlay and render the live dashboard
    if (boot_overlay) {
        lv_obj_delete(boot_overlay);
        boot_overlay = nullptr;
    }

    // Force first frame layout & render before turning on backlight
    lv_refr_now(ctx->display_bsp.display());
    lvgl_port_unlock();

    // Sync backlight to final AppState brightness
    ctx->backlight.set_brightness(static_cast<uint8_t>(ctx->app_state->brightness()));
    ctx->backlight.set_awake(true);

    // Mark OTA image valid once UI initialization has succeeded
    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state = ESP_OTA_IMG_UNDEFINED;
    if (running && esp_ota_get_state_partition(running, &ota_state) == ESP_OK &&
        ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
        if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
            ESP_LOGI(kTag, "OTA image verified; rollback cancelled");
        } else {
            ESP_LOGW(kTag, "esp_ota_mark_app_valid_cancel_rollback failed");
        }
    }

    // Initialize GSL3680 touch + ESP-Hosted Wi-Fi asynchronously on Core 0
    // so the UI is visible immediately and never stalls during I2C FW upload or C6 SDIO boot.
    if (xTaskCreatePinnedToCore(
            peripheral_init_task,
            "muris_periph_init",
            8192,
            ctx,
            4,
            nullptr,
            0) != pdPASS) {
        ESP_LOGE(kTag, "Failed to create muris_periph_init task");
    }

    ESP_LOGI(kTag, "UI live; background touch & Wi-Fi initialization started");
}
