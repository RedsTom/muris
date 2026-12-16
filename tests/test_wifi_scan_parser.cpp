#include "test_framework.hpp"

#include "app/wifi_scan_parser.hpp"

#include <string>

TEST_CASE(netsh_parser_french_output) {
    const std::string raw =
        "\r\nInterface name : Wi-Fi\r\n"
        "There are 2 networks currently visible.\r\n\r\n"
        "SSID 1 : Maison\r\n"
        "    Network type            : Infrastructure\r\n"
        "    Authentication          : WPA2-Personal\r\n"
        "    Encryption              : CCMP\r\n"
        "    BSSID 1                 : 00:11:22:33:44:55\r\n"
        "         Signal             : 82%  \r\n"
        "SSID 2 : Guest\r\n"
        "    Authentication          : Open\r\n"
        "    Encryption              : None\r\n"
        "    BSSID 1                 : 00:11:22:33:44:66\r\n"
        "         Signal             : 40%  \r\n";

    const auto nets = app::util::parse_netsh_networks(raw);
    CHECK_EQ(nets.size(), static_cast<std::size_t>(2));
    CHECK_EQ(nets[0].ssid, std::string("Maison"));
    CHECK_EQ(nets[0].signal_percent, 82);
    CHECK(nets[0].secured);
    CHECK_EQ(nets[1].ssid, std::string("Guest"));
    CHECK_EQ(nets[1].signal_percent, 40);
    CHECK(!nets[1].secured);
}

TEST_CASE(netsh_parser_english_output_and_dedup) {
    const std::string raw =
        "SSID 1 : Office\n"
        "    Authentication         : WPA2-Enterprise\n"
        "    Encryption             : CCMP\n"
        "    BSSID 1                : aa:bb:cc:dd:ee:01\n"
        "         Signal            : 55%\n"
        "    BSSID 2                : aa:bb:cc:dd:ee:02\n"
        "         Signal            : 88%\n"
        "SSID 2 : Café\n"
        "    Authentication         : WPA2-Personal\n"
        "    Encryption             : CCMP\n"
        "         Signal            : 70%\n";

    const auto nets = app::util::parse_netsh_networks(raw);
    CHECK_EQ(nets.size(), static_cast<std::size_t>(2));
    CHECK_EQ(nets[0].ssid, std::string("Office"));
    CHECK_EQ(nets[0].signal_percent, 88);
    CHECK_EQ(nets[1].ssid, std::string("Café"));
    CHECK_EQ(nets[1].signal_percent, 70);

    CHECK(app::util::parse_netsh_networks("").empty());
    CHECK(app::util::parse_netsh_networks("garbage without ssid").empty());
}
