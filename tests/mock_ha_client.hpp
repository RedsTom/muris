#pragma once

#include "platform/ha_client.h"
#include "platform/wifi_manager.h"

#include <string>
#include <vector>

namespace test {

class MockHaClient final : public ha::IHaClient {
public:
    void set_callbacks(
        StateCallback on_state,
        ConnCallback on_conn,
        RegistryCallback on_registry = nullptr,
        ForecastCallback on_forecast = nullptr,
        EnergyPrefsCallback on_energy_prefs = nullptr,
        EnergyDayStatsCallback on_energy_stats = nullptr,
        CalendarEventsCallback on_calendar_events = nullptr,
        HistoryCallback on_history = nullptr
    ) override {
        on_state_ = std::move(on_state);
        on_conn_ = std::move(on_conn);
        on_registry_ = std::move(on_registry);
        on_forecast_ = std::move(on_forecast);
        on_energy_prefs_ = std::move(on_energy_prefs);
        on_energy_stats_ = std::move(on_energy_stats);
        on_calendar_events_ = std::move(on_calendar_events);
        on_history_ = std::move(on_history);
    }

    bool connect(const std::string& url, const std::string& token) override {
        last_url = url;
        last_token = token;
        return true;
    }
    bool reconnect() override { return true; }
    void disconnect() override {}
    void poll() override {}

    bool get_states() override { ++get_states_calls; return true; }
    bool fetch_registries() override { return true; }
    bool fetch_weather_forecast(const std::string& entity_id) override {
        weather_requests.push_back(entity_id);
        return true;
    }
    bool fetch_energy_prefs() override { return true; }
    bool fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids) override {
        last_day_offset = day_offset;
        last_stat_ids = stat_ids;
        return true;
    }
    bool fetch_calendar_events(const std::vector<std::string>&) override { return true; }
    bool fetch_entity_history(const std::string&) override { return true; }
    bool subscribe_state_changed() override { return true; }

    bool call_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& service_data_json = {}
    ) override {
        last_domain = domain;
        last_service = service;
        last_entity_id = entity_id;
        last_service_data = service_data_json;
        return true;
    }

    ha::HaConnState conn_state() const override { return state; }

    ha::HaConnState state = ha::HaConnState::Connected;
    std::string last_url;
    std::string last_token;
    std::string last_domain;
    std::string last_service;
    std::string last_entity_id;
    std::string last_service_data;
    int get_states_calls = 0;
    int last_day_offset = 0;
    std::vector<std::string> last_stat_ids;
    std::vector<std::string> weather_requests;

private:
    StateCallback on_state_;
    ConnCallback on_conn_;
    RegistryCallback on_registry_;
    ForecastCallback on_forecast_;
    EnergyPrefsCallback on_energy_prefs_;
    EnergyDayStatsCallback on_energy_stats_;
    CalendarEventsCallback on_calendar_events_;
    HistoryCallback on_history_;
};

} // namespace test
