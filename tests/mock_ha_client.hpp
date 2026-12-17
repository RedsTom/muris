#pragma once

#include "platform/ha_client.h"
#include "platform/wifi_manager.h"

#include <string>
#include <vector>

namespace test {

class MockHaClient final : public ha::IHaClient {
public:
    void set_callbacks(Callbacks callbacks) override {
        callbacks_ = std::move(callbacks);
    }

    bool connect(const std::string& url, const std::string& token) override {
        last_url = url;
        last_token = token;
        return true;
    }
    bool reconnect() override { return true; }
    void disconnect() override { ++disconnect_calls; }
    void poll() override {}

    bool get_states() override { ++get_states_calls; return true; }
    bool fetch_registries() override { return true; }
    bool fetch_weather_forecast(const std::string& entity_id) override {
        weather_requests.push_back(entity_id);
        return true;
    }
    bool fetch_energy_prefs() override { return true; }
    bool fetch_energy_day_stats(int day_offset, const std::vector<std::string>& stat_ids, ha::EnergyPeriod period = ha::EnergyPeriod::Day) override {
        last_energy_period = period;
        last_day_offset = day_offset;
        last_stat_ids = stat_ids;
        return true;
    }
    bool fetch_entity_history(const std::string&) override { return true; }
    bool subscribe_state_changed() override { return true; }

    bool call_service(
        const std::string& domain,
        const std::string& service,
        const std::string& entity_id,
        const std::string& service_data_json = {}
    ) override {
        if (fail_services) return false;
        ++service_calls;
        last_domain = domain;
        last_service = service;
        last_entity_id = entity_id;
        last_service_data = service_data_json;
        return true;
    }

    ha::HaConnState conn_state() const override { return state; }
    ha::IHaClient::HaLoadProgress load_progress() const override {
        return ha::IHaClient::HaLoadProgress{0, 0, 3, states_received, false, 0, 0};
    }

    ha::HaConnState state = ha::HaConnState::Connected;
    bool states_received = true;
    bool fail_services = false;
    std::string last_url;
    std::string last_token;
    std::string last_domain;
    std::string last_service;
    std::string last_entity_id;
    std::string last_service_data;
    int get_states_calls = 0;
    int disconnect_calls = 0;
    int service_calls = 0;
    ha::EnergyPeriod last_energy_period = ha::EnergyPeriod::Day;
    int last_day_offset = 0;
    std::vector<std::string> last_stat_ids;
    std::vector<std::string> weather_requests;

private:
    Callbacks callbacks_;
};

} // namespace test
