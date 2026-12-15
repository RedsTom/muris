#include "ha_client_win.hpp"

#include "app/i18n.hpp"

#include <ixwebsocket/IXNetSystem.h>

#include <cstdlib>

namespace sim {
namespace {
constexpr int kHandshakeTimeoutSec = 15;
constexpr int kPingIntervalSec = 30;
constexpr uint32_t kReconnectMinMs = 1000;
constexpr uint32_t kReconnectMaxMs = 10000;
} // namespace

WinHaClient::WinHaClient()
    : proto_([this](const std::string& text) {
          return ws_.send(text).success;
      }) {
    ix::initNetSystem();
}

WinHaClient::~WinHaClient() {
    disconnect();
    ix::uninitNetSystem();
}

void WinHaClient::set_callbacks(
    StateCallback on_state,
    ConnCallback on_conn,
    RegistryCallback on_registry,
    ForecastCallback on_forecast,
    EnergyPrefsCallback on_energy_prefs,
    EnergyDayStatsCallback on_energy_stats,
    CalendarEventsCallback on_calendar_events,
    HistoryCallback on_history
) {
    on_conn_ = on_conn;
    proto_.set_callbacks(
        std::move(on_state),
        std::move(on_conn),
        std::move(on_registry),
        std::move(on_forecast),
        std::move(on_energy_prefs),
        std::move(on_energy_stats),
        std::move(on_calendar_events),
        std::move(on_history)
    );
}

bool WinHaClient::connect(const std::string& ws_url, const std::string& token) {
    if (ws_url.empty() || token.empty()) return false;
    url_ = ws_url;
    token_ = token;

    ws_.stop();
    clear_queue();
    proto_.reset(token_);

    ws_.setUrl(url_);
    if (url_.rfind("wss://", 0) == 0) {
        ix::SocketTLSOptions tls_opts;
        const char* insecure = std::getenv("HA_TLS_INSECURE");
        tls_opts.caFile = (insecure && std::string(insecure) == "1") ? "NONE" : "SYSTEM";
        ws_.setTLSOptions(tls_opts);
    }
    ws_.setHandshakeTimeout(kHandshakeTimeoutSec);
    ws_.setPingInterval(kPingIntervalSec);
    ws_.enableAutomaticReconnection();
    ws_.setMinWaitBetweenReconnectionRetries(kReconnectMinMs);
    ws_.setMaxWaitBetweenReconnectionRetries(kReconnectMaxMs);
    ws_.setOnMessageCallback([this](const ix::WebSocketMessagePtr& msg) {
        switch (msg->type) {
            case ix::WebSocketMessageType::Open:
                enqueue_conn(ha::HaConnState::Connecting, i18n::kConnWsOpen);
                break;
            case ix::WebSocketMessageType::Close:
                enqueue_conn(ha::HaConnState::Disconnected, i18n::kConnDisconnected);
                break;
            case ix::WebSocketMessageType::Error:
                enqueue_conn(ha::HaConnState::Error, msg->errorInfo.reason);
                break;
            case ix::WebSocketMessageType::Message:
                enqueue_msg(msg->str);
                break;
            default:
                break;
        }
    });

    enqueue_conn(ha::HaConnState::Connecting, i18n::kConnConnecting);
    ws_.start();
    return true;
}

void WinHaClient::disconnect() {
    ws_.stop();
    clear_queue();
    proto_.set_conn_state(ha::HaConnState::Disconnected);
}

bool WinHaClient::reconnect() {
    if (url_.empty() || token_.empty()) return false;
    return connect(url_, token_);
}

void WinHaClient::poll() {
    std::queue<QueuedEvent> local;
    {
        std::lock_guard<std::mutex> lk(queue_mtx_);
        std::swap(local, queue_);
    }

    while (!local.empty()) {
        const QueuedEvent& ev = local.front();
        if (ev.kind == QueuedEvent::Kind::Conn) {
            if (on_conn_) on_conn_(ev.conn_state, ev.detail);
        } else {
            proto_.handle_message(ev.payload);
        }
        local.pop();
    }
    proto_.pump_pending_states(40);
}

bool WinHaClient::get_states() { return proto_.send_get_states(); }
bool WinHaClient::fetch_registries() { return proto_.send_fetch_registries(); }
bool WinHaClient::fetch_weather_forecast(const std::string& entity_id) {
    return proto_.send_fetch_weather_forecast(entity_id);
}
bool WinHaClient::fetch_energy_prefs() { return proto_.send_fetch_energy_prefs(); }
bool WinHaClient::fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) {
    return proto_.send_fetch_energy_day_stats(day_offset, stat_ids);
}
bool WinHaClient::fetch_calendar_events(const std::vector<std::string>& calendar_ids) {
    return proto_.send_fetch_calendar_events(calendar_ids);
}
bool WinHaClient::fetch_entity_history(const std::string& entity_id) {
    return proto_.send_fetch_entity_history(entity_id);
}
bool WinHaClient::subscribe_state_changed() { return proto_.send_subscribe_state_changed(); }
bool WinHaClient::call_service(
    const std::string& domain,
    const std::string& service,
    const std::string& entity_id,
    const std::string& service_data_json
) {
    return proto_.send_call_service(domain, service, entity_id, service_data_json);
}

void WinHaClient::enqueue_conn(ha::HaConnState st, const std::string& detail) {
    proto_.set_conn_state(st);
    std::lock_guard<std::mutex> lk(queue_mtx_);
    queue_.push(QueuedEvent{QueuedEvent::Kind::Conn, st, detail, {}});
}

void WinHaClient::enqueue_msg(const std::string& payload) {
    std::lock_guard<std::mutex> lk(queue_mtx_);
    queue_.push(QueuedEvent{QueuedEvent::Kind::Message, ha::HaConnState::Connected, {}, payload});
}

void WinHaClient::clear_queue() {
    std::lock_guard<std::mutex> lk(queue_mtx_);
    std::queue<QueuedEvent> empty;
    std::swap(queue_, empty);
}

} // namespace sim
