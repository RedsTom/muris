#include "ha_client_esp.hpp"

#include <algorithm>
#include "esp_log.h"

namespace fw {

namespace {
constexpr const char* kTag = "ha_client_esp";
constexpr size_t kMaxRxMessageBytes = 3 * 1024 * 1024;
}

EspHaClient::EspHaClient()
    : protocol_([this](const std::string& json) { return send_text(json); }) {
    xTaskCreatePinnedToCore(
        &EspHaClient::lifecycle_task_entry,
        "ha_ws_lifecycle",
        6144,
        this,
        4,
        &lifecycle_task_,
        0);
}

EspHaClient::~EspHaClient() {
    disconnect();
}

void EspHaClient::set_default_credentials(const std::string& ws_url, const std::string& token) {
    std::lock_guard<std::mutex> lock(cmd_mutex_);
    if (ws_url_.empty()) ws_url_ = ws_url;
    if (token_.empty()) token_ = token;
}

void EspHaClient::set_callbacks(
    StateCallback on_state,
    ConnCallback on_conn,
    RegistryCallback on_registry,
    ForecastCallback on_forecast,
    EnergyPrefsCallback on_energy_prefs,
    EnergyDayStatsCallback on_energy_stats,
    CalendarEventsCallback on_calendar_events,
    HistoryCallback on_history) {
    on_conn_ = on_conn;
    protocol_.set_callbacks(
        std::move(on_state),
        std::move(on_conn),
        std::move(on_registry),
        std::move(on_forecast),
        std::move(on_energy_prefs),
        std::move(on_energy_stats),
        std::move(on_calendar_events),
        std::move(on_history));
}

bool EspHaClient::connect(const std::string& ws_url, const std::string& token) {
    if (ws_url.empty() || token.empty()) {
        return false;
    }

    // Copy by value first in case caller passed our own members
    std::string url_copy = ws_url;
    std::string token_copy = token;

    // Advance generation immediately so any in-flight events from the previous client are ignored
    conn_gen_.fetch_add(1);

    {
        std::lock_guard<std::mutex> lock(rx_mutex_);
        rx_fragment_.clear();
        pending_messages_.clear();
        pending_conn_events_.clear();
    }
    rx_cur_bytes_.store(0);
    rx_total_bytes_.store(0);

    protocol_.reset(token_copy);
    {
        std::lock_guard<std::mutex> lock(cmd_mutex_);
        ws_url_ = std::move(url_copy);
        token_ = std::move(token_copy);
        want_connected_ = true;
    }

    protocol_.set_conn_state(ha::HaConnState::Connecting);
    if (on_conn_) {
        on_conn_(ha::HaConnState::Connecting, "Connecting to Home Assistant...");
    }

    if (lifecycle_task_) {
        xTaskNotifyGive(lifecycle_task_);
    }
    return true;
}

bool EspHaClient::reconnect() {
    std::string url_copy;
    std::string token_copy;
    {
        std::lock_guard<std::mutex> lock(cmd_mutex_);
        url_copy = ws_url_;
        token_copy = token_;
    }
    if (url_copy.empty() || token_copy.empty()) {
        return false;
    }
    return connect(url_copy, token_copy);
}

void EspHaClient::disconnect() {
    conn_gen_.fetch_add(1);

    {
        std::lock_guard<std::mutex> lock(cmd_mutex_);
        want_connected_ = false;
    }
    {
        std::lock_guard<std::mutex> lock(rx_mutex_);
        rx_fragment_.clear();
        pending_messages_.clear();
        pending_conn_events_.clear();
    }
    rx_cur_bytes_.store(0);
    rx_total_bytes_.store(0);

    protocol_.set_conn_state(ha::HaConnState::Disconnected);
    if (on_conn_) {
        on_conn_(ha::HaConnState::Disconnected, "Disconnected");
    }

    if (lifecycle_task_) {
        xTaskNotifyGive(lifecycle_task_);
    }
}

void EspHaClient::lifecycle_task_entry(void* arg) {
    static_cast<EspHaClient*>(arg)->lifecycle_loop();
}

void EspHaClient::destroy_client_locked() {
    if (!client_) {
        return;
    }
    esp_websocket_client_handle_t old_client = client_;
    client_ = nullptr;

    // Release client_mutex_ while stopping/destroying so send_text() never deadlocks
    client_mutex_.unlock();
    esp_websocket_client_stop(old_client);
    esp_websocket_client_destroy(old_client);
    client_mutex_.lock();
}

void EspHaClient::lifecycle_loop() {
    uint32_t active_gen = 0;

    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        while (true) {
            const uint32_t target_gen = conn_gen_.load();
            bool want_conn = false;
            std::string url;
            {
                std::lock_guard<std::mutex> lock(cmd_mutex_);
                want_conn = want_connected_;
                url = ws_url_;
            }

            if (active_gen == target_gen) {
                break;
            }
            active_gen = target_gen;

            // Safely tear down any previous WebSocket client off the UI thread
            {
                std::lock_guard<std::mutex> lock(client_mutex_);
                destroy_client_locked();
            }

            if (!want_conn || url.empty()) {
                continue;
            }

            // If another connect/disconnect arrived while tearing down, loop immediately
            if (conn_gen_.load() != target_gen) {
                continue;
            }

            esp_websocket_client_config_t ws_cfg = {};
            ws_cfg.uri = url.c_str();
            ws_cfg.buffer_size = 32768;
            ws_cfg.task_stack = 12288;
            ws_cfg.reconnect_timeout_ms = 5000;
            ws_cfg.network_timeout_ms = 30000;
            ws_cfg.ping_interval_sec = 60;
            ws_cfg.pingpong_timeout_sec = 30;
            ws_cfg.keep_alive_enable = true;
            ws_cfg.keep_alive_idle = 15;
            ws_cfg.keep_alive_interval = 5;
            ws_cfg.keep_alive_count = 3;
            ws_cfg.disable_auto_reconnect = false;

            esp_websocket_client_handle_t new_client = esp_websocket_client_init(&ws_cfg);
            if (!new_client) {
                ESP_LOGE(kTag, "esp_websocket_client_init failed");
                std::lock_guard<std::mutex> lock(rx_mutex_);
                if (conn_gen_.load() == target_gen) {
                    pending_conn_events_.push_back({ha::HaConnState::Error, "WS init failed"});
                }
                continue;
            }

            handler_ctx_ = WsHandlerCtx{this, target_gen};
            esp_websocket_register_events(new_client, WEBSOCKET_EVENT_ANY,
                                          &EspHaClient::ws_event_handler, &handler_ctx_);

            esp_err_t err = esp_websocket_client_start(new_client);
            if (err != ESP_OK) {
                ESP_LOGE(kTag, "esp_websocket_client_start failed: %s", esp_err_to_name(err));
                esp_websocket_client_destroy(new_client);
                std::lock_guard<std::mutex> lock(rx_mutex_);
                if (conn_gen_.load() == target_gen) {
                    pending_conn_events_.push_back({ha::HaConnState::Error, "WS start failed"});
                }
                continue;
            }

            {
                std::lock_guard<std::mutex> lock(client_mutex_);
                client_ = new_client;
            }
        }
    }
}

void EspHaClient::poll() {
    std::vector<ConnEvent> conn_events;
    std::vector<std::string> messages;
    {
        std::lock_guard<std::mutex> lock(rx_mutex_);
        conn_events.swap(pending_conn_events_);
        messages.swap(pending_messages_);
    }

    for (const auto& ev : conn_events) {
        protocol_.set_conn_state(ev.state);
        if (on_conn_) {
            on_conn_(ev.state, ev.detail);
        }
    }
    for (auto& msg : messages) {
        protocol_.handle_message(std::move(msg)); // payload freed right after parse
    }
    protocol_.pump_pending_states(40);
}

bool EspHaClient::get_states() { return protocol_.send_get_states(); }
bool EspHaClient::fetch_registries() { return protocol_.send_fetch_registries(); }
bool EspHaClient::fetch_weather_forecast(const std::string& entity_id) {
    return protocol_.send_fetch_weather_forecast(entity_id);
}
bool EspHaClient::fetch_energy_prefs() { return protocol_.send_fetch_energy_prefs(); }
bool EspHaClient::fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) {
    return protocol_.send_fetch_energy_day_stats(day_offset, stat_ids);
}
bool EspHaClient::fetch_calendar_events(const std::vector<std::string>& calendar_ids) {
    return protocol_.send_fetch_calendar_events(calendar_ids);
}
bool EspHaClient::fetch_entity_history(const std::string& entity_id) {
    return protocol_.send_fetch_entity_history(entity_id);
}
bool EspHaClient::subscribe_state_changed() { return protocol_.send_subscribe_state_changed(); }
bool EspHaClient::call_service(const std::string& domain, const std::string& service,
                               const std::string& entity_id,
                               const std::string& service_data_json) {
    return protocol_.send_call_service(domain, service, entity_id, service_data_json);
}

ha::HaConnState EspHaClient::conn_state() const {
    return protocol_.conn_state();
}

ha::IHaClient::HaLoadProgress EspHaClient::load_progress() const {
    auto p = protocol_.load_progress();
    p.rx_bytes = rx_cur_bytes_.load();
    p.rx_total_bytes = rx_total_bytes_.load();
    return p;
}

void EspHaClient::ws_event_handler(void* handler_args, esp_event_base_t,
                                   int32_t event_id, void* event_data) {
    const auto* ctx = static_cast<const WsHandlerCtx*>(handler_args);
    if (!ctx || !ctx->self) {
        return;
    }
    const auto* data = static_cast<const esp_websocket_event_data_t*>(event_data);
    ctx->self->handle_ws_event(ctx->gen, event_id, data);
}

void EspHaClient::handle_ws_event(uint32_t gen, int32_t event_id,
                                  const esp_websocket_event_data_t* data) {
    // Ignore stale events from a client being torn down
    if (gen != conn_gen_.load()) {
        return;
    }

    switch (event_id) {
        case WEBSOCKET_EVENT_CONNECTED: {
            ESP_LOGI(kTag, "WebSocket connected");
            std::lock_guard<std::mutex> lock(rx_mutex_);
            if (gen != conn_gen_.load()) break;
            rx_fragment_.clear();
            pending_conn_events_.push_back({ha::HaConnState::Authenticating, "Authenticating..."});
            break;
        }
        case WEBSOCKET_EVENT_DISCONNECTED: {
            ESP_LOGW(kTag, "WebSocket disconnected (close_code=%d, err_type=%d)",
                     data ? data->close_status_code : -1,
                     data ? static_cast<int>(data->error_handle.error_type) : -1);
            rx_cur_bytes_.store(0);
            rx_total_bytes_.store(0);
            std::lock_guard<std::mutex> lock(rx_mutex_);
            if (gen != conn_gen_.load()) break;
            rx_fragment_.clear();
            pending_conn_events_.push_back({ha::HaConnState::Disconnected, "Disconnected"});
            break;
        }
        case WEBSOCKET_EVENT_ERROR: {
            if (data) {
                ESP_LOGE(kTag, "WebSocket error: type=%d tls_err=0x%x stack_err=0x%x errno=%d http=%d",
                         static_cast<int>(data->error_handle.error_type),
                         static_cast<unsigned>(data->error_handle.esp_tls_last_esp_err),
                         static_cast<unsigned>(data->error_handle.esp_tls_stack_err),
                         data->error_handle.esp_transport_sock_errno,
                         data->error_handle.esp_ws_handshake_status_code);
            } else {
                ESP_LOGE(kTag, "WebSocket error (no data)");
            }
            std::lock_guard<std::mutex> lock(rx_mutex_);
            if (gen != conn_gen_.load()) break;
            pending_conn_events_.push_back({ha::HaConnState::Error, "WebSocket error"});
            break;
        }
        case WEBSOCKET_EVENT_DATA: {
            if (!data || !data->data_ptr || data->data_len <= 0) {
                break;
            }
            if (data->op_code != 0x01 && data->op_code != 0x00) {
                ESP_LOGI(kTag, "WS ctrl op=0x%02x fin=%d len=%d", data->op_code, data->fin, data->data_len);
                break;
            }
            std::lock_guard<std::mutex> lock(rx_mutex_);
            if (gen != conn_gen_.load()) break;
            const size_t prev_step = rx_fragment_.size() / 16384;
            if (data->op_code == 0x01 && data->payload_offset == 0) {
                rx_fragment_.clear();
                rx_oversized_ = false;
                if (data->payload_len > 0 && static_cast<size_t>(data->payload_len) <= kMaxRxMessageBytes) {
                    rx_fragment_.reserve(static_cast<size_t>(data->payload_len));
                }
                if (data->payload_len > 4096) {
                    ESP_LOGI(kTag, "WS rx start: total=%d bytes (first chunk=%d)", data->payload_len, data->data_len);
                }
            }
            if (rx_fragment_.size() + static_cast<size_t>(data->data_len) <= kMaxRxMessageBytes) {
                rx_fragment_.append(data->data_ptr, static_cast<size_t>(data->data_len));
                rx_cur_bytes_.store(static_cast<int>(rx_fragment_.size()));
                const int frame_total = (data->payload_len > 0) ? data->payload_len : static_cast<int>(rx_fragment_.size());
                rx_total_bytes_.store(std::max(frame_total, static_cast<int>(rx_fragment_.size())));
                const size_t cur_step = rx_fragment_.size() / 16384;
                if (cur_step > prev_step) {
                    ESP_LOGI(kTag, "WS rx progress: %u / %d bytes",
                             static_cast<unsigned>(rx_fragment_.size()), data->payload_len);
                }
            } else {
                ESP_LOGW(kTag, "Dropping oversized WebSocket message (> %u bytes)",
                         static_cast<unsigned>(kMaxRxMessageBytes));
                std::string().swap(rx_fragment_);
                rx_oversized_ = true;
            }
            if (data->fin && (data->payload_offset + data->data_len >= data->payload_len)) {
                ESP_LOGI(kTag, "WS rx complete: %u bytes", static_cast<unsigned>(rx_fragment_.size()));
                rx_cur_bytes_.store(0);
                rx_total_bytes_.store(0);
                if (rx_oversized_) {
                    rx_oversized_ = false; // never forward a truncated message
                    std::string().swap(rx_fragment_);
                } else if (!rx_fragment_.empty()) {
                    pending_messages_.push_back(std::move(rx_fragment_));
                    rx_fragment_.clear();
                }
            }
            break;
        }
        default:
            break;
    }
}

bool EspHaClient::send_text(const std::string& text) {
    std::lock_guard<std::mutex> lock(client_mutex_);
    if (!client_ || !esp_websocket_client_is_connected(client_)) {
        ESP_LOGW(kTag, "WS tx skipped (not connected)");
        return false;
    }
    if (text.find("access_token") == std::string::npos) {
        ESP_LOGI(kTag, "WS tx (%u B): %.90s", static_cast<unsigned>(text.size()), text.c_str());
    } else {
        ESP_LOGI(kTag, "WS tx: auth (redacted)");
    }
    const int sent = esp_websocket_client_send_text(
        client_, text.c_str(), static_cast<int>(text.size()), pdMS_TO_TICKS(2000));
    if (sent < 0) {
        ESP_LOGE(kTag, "WS tx failed: sent=%d", sent);
    }
    return sent >= 0;
}

} // namespace fw
