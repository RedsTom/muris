#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "lvgl.h"

#include "../../src/app/app_state.hpp"
#include "../../src/ui/ui_dashboard.hpp"
#include "ha_client_esp.hpp"

namespace {
constexpr const char* kTag = "controlscreen_p4";
} // namespace

extern "C" void app_main(void) {
    ESP_LOGI(kTag, "Booting ControlScreen on Guition JC8012P4A1C-I-W-Y (ESP32-P4)");

    /* TODO:
     * 1. Initialize esp_hosted (ESP32-C6 Wi-Fi 6 coprocessor) and connect to Wi-Fi.
     * 2. Initialize MIPI-DSI bus + JD9365 panel (native 800x1280) and configure
     *    LVGL software rotation to 1280x800 landscape.
     * 3. Initialize I2C + Silead GSL3680 touch driver and register LVGL pointer indev.
     */

    lv_init();

    static fw::EspHaClient ha;
    static app::AppState app_state(ha);
    ha.set_callbacks(
        [](const ha::HaEntityUpdate& u) { app_state.on_ha_entity(u); },
        [](ha::HaConnState s, const std::string& d) { app_state.on_ha_conn(s, d); }
    );

    /* static ui::UiDashboard dashboard(app_state); */

    while (true) {
        ha.poll();
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
