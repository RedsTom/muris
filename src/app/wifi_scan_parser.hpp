#pragma once

/**
 * @file wifi_scan_parser.hpp
 * @brief Portable parser for Windows `netsh wlan show networks mode=bssid` output.
 *
 * Handles French and English localized labels, keeps the strongest BSSID per
 * SSID, and sorts networks from strongest to weakest signal.
 */

#include "platform/wifi_manager.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace app::util {
namespace netsh_detail {

inline std::string trim(const std::string& s) {
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return s.substr(b, e - b);
}

inline std::string lower(const std::string& s) {
    std::string out = s;
    for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

inline std::string value_after_colon(const std::string& line) {
    const auto pos = line.find(':');
    return pos == std::string::npos ? std::string{} : trim(line.substr(pos + 1));
}

} // namespace netsh_detail

inline std::vector<platform::WifiNetwork> parse_netsh_networks(const std::string& raw) {
    using namespace netsh_detail;
    std::unordered_map<std::string, platform::WifiNetwork> by_ssid;
    std::istringstream iss(raw);
    std::string line;
    platform::WifiNetwork cur;
    bool has_cur = false;

    auto commit = [&]() {
        if (!has_cur || cur.ssid.empty()) {
            cur = platform::WifiNetwork{};
            has_cur = false;
            return;
        }
        auto it = by_ssid.find(cur.ssid);
        if (it == by_ssid.end() || cur.signal_percent > it->second.signal_percent) {
            by_ssid[cur.ssid] = cur;
        }
        cur = platform::WifiNetwork{};
        has_cur = false;
    };

    while (std::getline(iss, line)) {
        line = trim(line);
        if (line.empty()) continue;
        const std::string low = lower(line);

        // "SSID 1 : name" (FR/EN); ignore "BSSID 1 : ..." lines.
        if (line.rfind("SSID", 0) == 0 && (line.size() == 4 || line[4] == ' ' || line[4] == ':')) {
            commit();
            cur.ssid = value_after_colon(line);
            has_cur = true;
        } else if (low.find("authentification") != std::string::npos ||
                   low.find("authentication") != std::string::npos) {
            if (!has_cur) continue;
            const std::string auth = lower(value_after_colon(line));
            cur.secured = (auth.find("open") == std::string::npos &&
                           auth.find("ouvert") == std::string::npos &&
                           auth.find("ouvrir") == std::string::npos);
        } else if (low.find("chiffrement") != std::string::npos ||
                   low.find("encryption") != std::string::npos) {
            if (!has_cur) continue;
            const std::string enc = lower(value_after_colon(line));
            if (enc.find("aucun") != std::string::npos || enc.find("none") != std::string::npos) {
                cur.secured = false;
            }
        } else if (low.find("signal") != std::string::npos) {
            if (!has_cur) continue;
            const std::string val = value_after_colon(line);
            if (!val.empty() && val.back() == '%') {
                cur.signal_percent = std::clamp(std::atoi(val.c_str()), 0, 100);
            }
        }
    }
    commit();

    std::vector<platform::WifiNetwork> list;
    list.reserve(by_ssid.size());
    for (auto& [ssid, net] : by_ssid) list.push_back(std::move(net));
    std::sort(list.begin(), list.end(), [](const platform::WifiNetwork& a, const platform::WifiNetwork& b) {
        return a.signal_percent > b.signal_percent;
    });
    return list;
}

} // namespace app::util
