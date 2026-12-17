#include "test_framework.hpp"

#include "app/ha_ws_protocol.hpp"
#include "app/domain_types.hpp"

#include <string>
#include <vector>

using namespace ha;

TEST_CASE(ws_auth_handshake) {
    std::vector<std::string> sent;
    HaWsProtocol proto([&](const std::string& s) { sent.push_back(s); return true; });

    int conn_calls = 0;
    HaConnState last_state = HaConnState::Disconnected;
    IHaClient::Callbacks cb;
    cb.on_state = [](const HaEntityUpdate&) {};
    cb.on_conn = [&](HaConnState st, const std::string&) { ++conn_calls; last_state = st; };
    proto.set_callbacks(std::move(cb));
    proto.reset("tok-123");

    CHECK(!proto.send_get_states());
    proto.set_conn_state(HaConnState::Connected);
    proto.set_conn_state(HaConnState::Disconnected);
    proto.set_conn_state(HaConnState::Connected);

    proto.handle_message("{\"type\":\"auth_required\"}");
    CHECK(proto.conn_state() == HaConnState::Authenticating);
    CHECK_EQ(last_state, HaConnState::Authenticating);
    CHECK(!sent.empty());
    CHECK(sent.back().find("tok-123") != std::string::npos);
    CHECK(sent.back().find("auth") != std::string::npos);

    proto.handle_message("{\"type\":\"auth_ok\"}");
    CHECK(proto.conn_state() == HaConnState::Connected);
    CHECK_EQ(last_state, HaConnState::Connected);
    CHECK_EQ(conn_calls, 2);

    proto.handle_message("{\"type\":\"auth_invalid\",\"message\":\"bad\"}");
    CHECK(proto.conn_state() == HaConnState::Error);
    CHECK_EQ(conn_calls, 3);

    // Malformed frames are ignored safely.
    proto.handle_message("{not json");
    proto.handle_message("[]");
}

TEST_CASE(ws_get_states_and_state_changed) {
    std::vector<std::string> sent;
    HaWsProtocol proto([&](const std::string& s) { sent.push_back(s); return true; });

    std::vector<HaEntityUpdate> updates;
    IHaClient::Callbacks cb;
    cb.on_state = [&](const HaEntityUpdate& u) { updates.push_back(u); };
    proto.set_callbacks(std::move(cb));
    proto.reset("token");
    proto.set_conn_state(HaConnState::Connected);

    CHECK(proto.send_get_states());
    CHECK_EQ(sent.size(), static_cast<std::size_t>(1));
    CHECK(sent[0].find("\"type\":\"get_states\"") != std::string::npos);
    CHECK(sent[0].find("\"id\":1") != std::string::npos);

    proto.handle_message(
        "{\"id\":1,\"type\":\"result\",\"success\":true,\"result\":["
        "{\"entity_id\":\"light.kitchen\",\"state\":\"on\",\"attributes\":"
        "{\"friendly_name\":\"Kitchen\",\"brightness\":200,\"supported_features\":1}},"
        "{\"entity_id\":\"media_player.tv\",\"state\":\"playing\",\"attributes\":{}}"
        "]}");
    CHECK_EQ(updates.size(), static_cast<std::size_t>(1));
    CHECK_EQ(updates[0].entity_id, std::string("light.kitchen"));
    CHECK_EQ(updates[0].state, std::string("on"));
    CHECK(updates[0].attributes_json.find("Kitchen") != std::string::npos);
    CHECK(updates[0].attributes_json.find("brightness") != std::string::npos);
    CHECK(updates[0].attributes_json.find("supported_features") == std::string::npos);

    proto.handle_message(
        "{\"type\":\"event\",\"event\":{\"data\":{\"new_state\":"
        "{\"entity_id\":\"light.kitchen\",\"state\":\"off\",\"attributes\":"
        "{\"friendly_name\":\"Kitchen\",\"brightness\":0}}}}}");
    CHECK_EQ(updates.size(), static_cast<std::size_t>(2));
    CHECK_EQ(updates[1].state, std::string("off"));

    CHECK(proto.send_fetch_registries());
    CHECK(sent.back().find("config/area_registry/list") != std::string::npos);
    CHECK(proto.send_subscribe_state_changed());
    CHECK(sent.back().find("subscribe_events") != std::string::npos);
    CHECK(proto.send_call_service("light", "turn_on", "light.kitchen", "{\"brightness_pct\":50}"));
    CHECK(sent.back().find("call_service") != std::string::npos);
    CHECK(sent.back().find("brightness_pct") != std::string::npos);
    CHECK(!proto.send_call_service("light", "turn_on", "light.kitchen", "not json"));
}

TEST_CASE(ws_registry_chain) {
    std::vector<std::string> sent;
    HaWsProtocol proto([&](const std::string& s) { sent.push_back(s); return true; });

    int registry_calls = 0;
    std::vector<HaAreaInfo> areas;
    std::unordered_map<std::string, std::string> entity_to_area;
    std::unordered_set<std::string> hidden;
    IHaClient::Callbacks cb;
    cb.on_registry = [&](const std::vector<HaAreaInfo>& a,
            const std::unordered_map<std::string, std::string>& e2a,
            const std::unordered_set<std::string>& h) {
            ++registry_calls;
            areas = a;
            entity_to_area = e2a;
            hidden = h;
        };
    proto.set_callbacks(std::move(cb));
    proto.reset("t");
    proto.set_conn_state(HaConnState::Connected);
    CHECK(proto.send_fetch_registries());

    proto.handle_message(
        "{\"id\":1,\"type\":\"result\",\"success\":true,\"result\":["
        "{\"area_id\":\"kitchen\",\"name\":\"Kitchen\"}]}");
    CHECK_EQ(registry_calls, 0);
    CHECK_EQ(sent.size(), static_cast<std::size_t>(2));
    CHECK(sent.back().find("config/device_registry/list") != std::string::npos);

    proto.handle_message(
        "{\"id\":2,\"type\":\"result\",\"success\":true,\"result\":["
        "{\"id\":\"dev1\",\"area_id\":\"kitchen\"}]}");
    CHECK_EQ(registry_calls, 0);
    CHECK_EQ(sent.size(), static_cast<std::size_t>(3));
    CHECK(sent.back().find("config/entity_registry/list") != std::string::npos);

    proto.handle_message(
        "{\"id\":3,\"type\":\"result\",\"success\":true,\"result\":["
        "{\"entity_id\":\"light.kitchen\",\"device_id\":\"dev1\"},"
        "{\"entity_id\":\"light.hidden\",\"area_id\":\"kitchen\",\"hidden_by\":\"integration\"}]}");
    CHECK_EQ(registry_calls, 1);
    CHECK_EQ(areas.size(), static_cast<std::size_t>(1));
    CHECK_EQ(areas[0].area_id, std::string("kitchen"));
    CHECK_EQ(entity_to_area["light.kitchen"], std::string("kitchen"));
    CHECK_EQ(entity_to_area["light.hidden"], std::string("kitchen"));
    CHECK(hidden.count("light.hidden") == 1);
}

TEST_CASE(ws_forecast_result) {
    HaWsProtocol proto([](const std::string&) { return true; });

    std::string got_entity;
    bool got_hourly = true;
    std::vector<HaForecastEntry> got_entries;
    IHaClient::Callbacks cb;
    cb.on_forecast = [&](const std::string& entity_id, bool is_hourly, const std::vector<HaForecastEntry>& entries) {
            got_entity = entity_id;
            got_hourly = is_hourly;
            got_entries = entries;
        };
    proto.set_callbacks(std::move(cb));
    proto.reset("t");
    proto.set_conn_state(HaConnState::Connected);
    CHECK(proto.send_fetch_weather_forecast("weather.home"));
    CHECK(!proto.send_fetch_weather_forecast(""));

    proto.handle_message(
        "{\"id\":1,\"type\":\"result\",\"success\":true,\"result\":{\"response\":"
        "{\"weather.home\":{\"forecast\":["
        "{\"datetime\":\"2026-05-04T12:00:00\",\"condition\":\"rainy\","
        "\"temperature\":15.5,\"templow\":8,\"precipitation_probability\":60}]}}}}");
    CHECK_EQ(got_entity, std::string("weather.home"));
    CHECK(!got_hourly);
    CHECK_EQ(got_entries.size(), static_cast<std::size_t>(1));
    CHECK_EQ(got_entries[0].condition, std::string("rainy"));
    CHECK_EQ(got_entries[0].temp, 15.5f);
    CHECK(got_entries[0].has_temp_low);
    CHECK_EQ(got_entries[0].precip_prob, 60);

    proto.handle_message(
        "{\"id\":2,\"type\":\"result\",\"success\":true,\"result\":{\"response\":"
        "{\"weather.home\":{\"forecast\":["
        "{\"datetime\":\"2026-05-04T15:00:00\",\"condition\":\"sunny\",\"temperature\":18}]}}}}");
    CHECK(got_hourly);
    CHECK_EQ(got_entries.size(), static_cast<std::size_t>(1));
    CHECK_EQ(got_entries[0].temp, 18.0f);
}

TEST_CASE(ws_event_filters_unsupported_domains) {
    HaWsProtocol proto([](const std::string&) { return true; });
    std::vector<HaEntityUpdate> updates;
    IHaClient::Callbacks cb;
    cb.on_state = [&](const HaEntityUpdate& u) { updates.push_back(u); };
    proto.set_callbacks(std::move(cb));
    proto.reset("t");
    proto.set_conn_state(HaConnState::Connected);

    proto.handle_message(
        "{\"type\":\"event\",\"event\":{\"data\":{\"new_state\":"
        "{\"entity_id\":\"media_player.tv\",\"state\":\"playing\",\"attributes\":{}}}}}");
    CHECK(updates.empty());

    proto.handle_message(
        "{\"type\":\"event\",\"event\":{\"data\":{\"new_state\":"
        "{\"entity_id\":\"light.kitchen\",\"state\":\"on\",\"attributes\":{}}}}}");
    CHECK_EQ(updates.size(), static_cast<std::size_t>(1));
}

TEST_CASE(ws_failed_result_reports_error_and_finishes_energy) {
    std::vector<std::string> sent;
    HaWsProtocol proto([&](const std::string& s) { sent.push_back(s); return true; });
    int error_calls = 0;
    std::string error_detail;
    std::vector<HaEnergyDayStat> got_stats;
    int stats_calls = 0;
    IHaClient::Callbacks cb;
    cb.on_error = [&](int, const std::string& d) { ++error_calls; error_detail = d; };
    cb.on_energy_stats = [&](EnergyPeriod, int, const std::vector<HaEnergyDayStat>& s) { ++stats_calls; got_stats = s; };
    proto.set_callbacks(std::move(cb));
    proto.reset("t");
    proto.set_conn_state(HaConnState::Connected);

    CHECK(proto.send_fetch_energy_day_stats(0, {"sensor.energy"}));
    // Both hourly and daily requests fail: loading must be cleared with empty stats.
    proto.handle_message("{\"id\":1,\"type\":\"result\",\"success\":false,\"error\":{\"message\":\"boom\"}}");
    proto.handle_message("{\"id\":2,\"type\":\"result\",\"success\":false}");
    CHECK_EQ(error_calls, 2);
    CHECK_EQ(stats_calls, 1);
    CHECK_EQ(got_stats.size(), static_cast<std::size_t>(1));
    CHECK(!got_stats[0].has_data);

    // A failed registry request still advances the chain to the next registry.
    CHECK(proto.send_fetch_registries());
    const std::size_t before = sent.size();
    proto.handle_message("{\"id\":3,\"type\":\"result\",\"success\":false}");
    CHECK_EQ(error_calls, 3);
    CHECK(sent.size() == before + 1);
    CHECK(sent.back().find("config/device_registry/list") != std::string::npos);
    (void)error_detail;
}

TEST_CASE(ws_error_object_non_array_registry_and_energy_gen) {
    std::vector<std::string> sent;
    HaWsProtocol proto([&](const std::string& s) { sent.push_back(s); return true; });
    std::string last_err;
    int err_count = 0;
    int stats_calls = 0;
    EnergyPeriod last_period = EnergyPeriod::Day;
    int last_day_offset = 999;
    std::vector<HaEnergyDayStat> last_stats;

    IHaClient::Callbacks cb;
    cb.on_error = [&](int, const std::string& d) { ++err_count; last_err = d; };
    cb.on_energy_stats = [&](EnergyPeriod period, int day, const std::vector<HaEnergyDayStat>& s) {
        ++stats_calls;
        last_period = period;
        last_day_offset = day;
        last_stats = s;
    };
    proto.set_callbacks(std::move(cb));
    proto.reset("tok");
    proto.set_conn_state(HaConnState::Connected);

    // Error object with code and message is parsed cleanly.
    CHECK(proto.send_get_states()); // id 1
    proto.handle_message("{\"id\":1,\"type\":\"result\",\"success\":false,\"error\":{\"code\":\"unknown_err\",\"message\":\"bad request\"}}");
    CHECK_EQ(err_count, 1);
    CHECK_EQ(last_err, std::string("unknown_err: bad request"));

    // Non-array registry result still advances the registry chain.
    CHECK(proto.send_fetch_registries()); // id 2 (Areas)
    const std::size_t before = sent.size();
    proto.handle_message("{\"id\":2,\"type\":\"result\",\"success\":true,\"result\":{}}");
    CHECK_EQ(err_count, 2);
    CHECK(sent.size() == before + 1);
    CHECK(sent.back().find("config/device_registry/list") != std::string::npos);

    // Energy generation counter ignores late replies from older day requests.
    CHECK(proto.send_fetch_energy_day_stats(-1, {"sensor.e"})); // id 4 (hourly), 5 (daily)
    CHECK(proto.send_fetch_energy_day_stats(-2, {"sensor.e"})); // id 6 (hourly), 7 (daily)
    // Late replies for -1 must be ignored.
    proto.handle_message("{\"id\":4,\"type\":\"result\",\"success\":true,\"result\":{\"sensor.e\":[]}}");
    proto.handle_message("{\"id\":5,\"type\":\"result\",\"success\":true,\"result\":{\"sensor.e\":[{\"change\":1.5}]}}");
    CHECK_EQ(stats_calls, 0);

    // Replies for -2 are accepted.
    proto.handle_message("{\"id\":6,\"type\":\"result\",\"success\":true,\"result\":{\"sensor.e\":[]}}");
    proto.handle_message("{\"id\":7,\"type\":\"result\",\"success\":true,\"result\":{\"sensor.e\":[{\"change\":2.5}]}}");
    CHECK_EQ(stats_calls, 1);
    CHECK_EQ(last_day_offset, -2);
    CHECK_EQ(last_stats.size(), static_cast<std::size_t>(1));
    CHECK_EQ(last_stats[0].daily_total, 2.5f);

    // Week period sends single "day" request and buckets into 7 days.
    CHECK(proto.send_fetch_energy_day_stats(0, {"sensor.e"}, EnergyPeriod::Week)); // id 8
    proto.handle_message("{\"id\":8,\"type\":\"result\",\"success\":true,\"result\":{\"sensor.e\":[{\"start\":\"2026-12-14T00:00:00\",\"change\":3.2},{\"start\":\"2026-12-15T00:00:00\",\"change\":1.8}]}}");
    CHECK_EQ(stats_calls, 2);
    CHECK(last_period == EnergyPeriod::Week);
    CHECK_EQ(last_stats[0].bucket_count, 7);
    CHECK(last_stats[0].has_buckets);
    CHECK_EQ(last_stats[0].buckets[0], 3.2f);
    CHECK_EQ(last_stats[0].buckets[1], 1.8f);
    CHECK_EQ(last_stats[0].daily_total, 5.0f);
}
