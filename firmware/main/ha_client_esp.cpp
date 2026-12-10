#include "ha_client_esp.hpp"
#include "esp_crt_bundle.h"
#include "esp_log.h"

namespace fw {
namespace {
constexpr const char* kTag = "ha_client_esp";
} // namespace

EspHaClient::~EspHaClient() {
    disconnect();
}

void EspHaClient::set_callbacks(
    StateCallback on_state,
    ConnCallback on_conn,
    RegistryCallback on_registry,
    ForecastCallback on_forecast,
    EnergyPrefsCallback on_energy_prefs,
    EnergyDayStatsCallback on_energy_stats
) {
    on_state_ = std::move(on_state);
    on_conn_ = std::move(on_conn);
    on_registry_ = std::move(on_registry);
    on_forecast_ = std::move(on_forecast);
    on_energy_prefs_ = std::move(on_energy_prefs);
    on_energy_stats_ = std::move(on_energy_stats);
}

bool EspHaClient::connect(const std::string& ws_url, const std::string& token) {
    if (ws_url.empty() || token.empty()) return false;
    url_ = ws_url;
    token_ = token;

    esp_websocket_client_config_t cfg{};
    cfg.uri = url_.c_str();
    cfg.network_timeout_ms = 15000;
    cfg.reconnect_timeout_ms = 10000;
    if (url_.rfind("wss://", 0) == 0) {
        cfg.crt_bundle_attach = esp_crt_bundle_attach;
    }

    ws_ = esp_websocket_client_init(&cfg);
    if (!ws_) return false;

    esp_websocket_register_events(ws_, WEBSOCKET_EVENT_ANY, &EspHaClient::ws_event_handler, this);
    state_.store(ha::HaConnState::Connecting);
    return esp_websocket_client_start(ws_) == ESP_OK;
}

void EspHaClient::disconnect() {
    if (ws_) {
        esp_websocket_client_stop(ws_);
        esp_websocket_client_destroy(ws_);
        ws_ = nullptr;
    }
    state_.store(ha::HaConnState::Disconnected);
}

bool EspHaClient::reconnect() {
    if (url_.empty() || token_.empty()) return false;
    disconnect();
    return connect(url_, token_);
}

void EspHaClient::poll() {
    /* TODO: Drain FreeRTOS event queue and invoke on_state_ / on_conn_ on LVGL task. */
}

bool EspHaClient::get_states() {
    if (!ws_ || state_.load() != ha::HaConnState::Connected) return false;
    /* TODO: Send {"id": <next_id_++>, "type": "get_states"} via esp_websocket_client_send_text. */
    return true;
}

bool EspHaClient::fetch_registries() {
    if (!ws_ || state_.load() != ha::HaConnState::Connected) return false;
    /* TODO: Send config/area_registry/list, device_registry/list, entity_registry/list. */
    return true;
}

bool EspHaClient::fetch_weather_forecast(const std::string& entity_id) {
    (void)entity_id;
    if (!ws_ || state_.load() != ha::HaConnState::Connected) return false;
    /* TODO: Call weather.get_forecasts with return_response: true. */
    return true;
}

bool EspHaClient::fetch_energy_prefs() {
    if (!ws_ || state_.load() != ha::HaConnState::Connected) return false;
    /* TODO: Send {"id": <next_id_++>, "type": "energy/get_prefs"}. */
    return true;
}

bool EspHaClient::fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) {
    (void)day_offset;
    (void)stat_ids;
    if (!ws_ || state_.load() != ha::HaConnState::Connected) return false;
    return true;
}

bool EspHaClient::subscribe_state_changed() {
    if (!ws_ || state_.load() != ha::HaConnState::Connected) return false;
    /* TODO: Send {"id": <next_id_++>, "type": "subscribe_events", "event_type": "state_changed"}. */
    return true;
}

bool EspHaClient::call_service(
    const std::string& domain,
    const std::string& service,
    const std::string& entity_id,
    const std::string& service_data_json
) {
    (void)domain;
    (void)service;
    (void)entity_id;
    (void)service_data_json;
    if (!ws_ || state_.load() != ha::HaConnState::Connected) return false;
    /* TODO: Serialize call_service JSON and send via esp_websocket_client_send_text. */
    return true;
}

void EspHaClient::ws_event_handler(void* arg, esp_event_base_t base, int32_t event_id, void* event_data) {
    (void)base;
    auto* self = static_cast<EspHaClient*>(arg);
    auto* data = static_cast<esp_websocket_event_data_t*>(event_data);

    switch (event_id) {
        case WEBSOCKET_EVENT_CONNECTED:
            ESP_LOGI(kTag, "WebSocket connected");
            self->state_.store(ha::HaConnState::Authenticating);
            break;
        case WEBSOCKET_EVENT_DISCONNECTED:
            ESP_LOGW(kTag, "WebSocket disconnected");
            self->state_.store(ha::HaConnState::Disconnected);
            break;
        case WEBSOCKET_EVENT_DATA:
            if (data->op_code == 0x01 && data->data_len > 0) {
                /* TODO: Enqueue JSON payload for poll() on LVGL task. */
                ESP_LOGD(kTag, "RX (%d bytes)", data->data_len);
            }
            break;
        case WEBSOCKET_EVENT_ERROR:
            self->state_.store(ha::HaConnState::Error);
            break;
        default:
            break;
    }
}

} // namespace fw
