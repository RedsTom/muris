#include "wifi_manager_win.hpp"

#include <algorithm>
#include <cstdio>
#include <sstream>
#include <thread>
#include <unordered_map>

namespace sim {
namespace {

std::string trim(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}

std::vector<platform::WifiNetwork> parse_netsh_output(const std::string& raw) {
    std::unordered_map<std::string, platform::WifiNetwork> by_ssid;
    std::istringstream iss(raw);
    std::string line;
    platform::WifiNetwork cur;

    auto commit = [&]() {
        if (cur.ssid.empty()) return;
        auto it = by_ssid.find(cur.ssid);
        if (it == by_ssid.end() || cur.signal_percent > it->second.signal_percent) {
            by_ssid[cur.ssid] = cur;
        }
        cur = platform::WifiNetwork{};
    };

    while (std::getline(iss, line)) {
        line = trim(line);
        if (line.rfind("SSID ", 0) == 0) {
            commit();
            const auto colon = line.find(':');
            if (colon != std::string::npos) cur.ssid = trim(line.substr(colon + 1));
        } else if (line.find("Authentification") != std::string::npos ||
                   line.find("Authentication") != std::string::npos) {
            const auto colon = line.find(':');
            if (colon != std::string::npos) {
                const std::string auth = trim(line.substr(colon + 1));
                cur.secured = (auth.find("Open") == std::string::npos &&
                               auth.find("Ouvert") == std::string::npos &&
                               auth.find("Ouvrir") == std::string::npos);
            }
        } else if (line.find("Chiffrement") != std::string::npos ||
                   line.find("Encryption") != std::string::npos) {
            const auto colon = line.find(':');
            if (colon != std::string::npos) {
                const std::string enc = trim(line.substr(colon + 1));
                if (enc.find("Aucun") != std::string::npos || enc.find("None") != std::string::npos) {
                    cur.secured = false;
                }
            }
        } else if (line.find("Signal") != std::string::npos) {
            const auto colon = line.find(':');
            if (colon != std::string::npos) {
                cur.signal_percent = std::clamp(std::atoi(trim(line.substr(colon + 1)).c_str()), 0, 100);
            }
        }
    }
    commit();

    std::vector<platform::WifiNetwork> list;
    list.reserve(by_ssid.size());
    for (auto& [k, v] : by_ssid) list.push_back(std::move(v));
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) {
        return a.signal_percent > b.signal_percent;
    });
    return list;
}

} // namespace

void WinWifiManager::set_callbacks(ScanCallback on_scan, StatusCallback on_status) {
    on_scan_ = std::move(on_scan);
    on_status_ = std::move(on_status);
}

bool WinWifiManager::start_scan() {
    if (scanning_.exchange(true)) return false;

    std::thread([this]() {
        std::string output;
        FILE* pipe = _popen("netsh wlan show networks mode=bssid 2>&1", "r");
        if (pipe) {
            char buf[512];
            while (std::fgets(buf, sizeof(buf), pipe)) output += buf;
            _pclose(pipe);
        }

        auto nets = parse_netsh_output(output);
        std::string status;
        if (nets.empty()) {
            status = "Aucun réseau détecté (ou aucune carte Wi-Fi active)";
        } else {
            char msg[64];
            std::snprintf(msg, sizeof(msg), "%zu réseau%s détecté%s",
                          nets.size(),
                          nets.size() > 1 ? "x" : "",
                          nets.size() > 1 ? "s" : "");
            status = msg;
        }

        {
            std::lock_guard<std::mutex> lk(mtx_);
            pending_networks_ = std::move(nets);
            pending_scan_status_ = std::move(status);
            has_scan_result_ = true;
        }
        scanning_.store(false);
    }).detach();

    return true;
}

bool WinWifiManager::connect(const std::string& ssid, const std::string& password) {
    (void)password;
    std::lock_guard<std::mutex> lk(mtx_);
    pending_connected_ = !ssid.empty();
    pending_conn_msg_ = ssid.empty()
        ? "Veuillez saisir un nom de réseau."
        : "Réseau \"" + ssid + "\" enregistré (connexion gérée sur l'écran mural).";
    has_conn_result_ = true;
    return !ssid.empty();
}

void WinWifiManager::poll() {
    bool do_scan = false;
    std::vector<platform::WifiNetwork> nets;
    std::string scan_status;

    bool do_conn = false;
    bool connected = false;
    std::string conn_msg;

    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (has_scan_result_) {
            do_scan = true;
            nets = std::move(pending_networks_);
            scan_status = std::move(pending_scan_status_);
            has_scan_result_ = false;
        }
        if (has_conn_result_) {
            do_conn = true;
            connected = pending_connected_;
            conn_msg = std::move(pending_conn_msg_);
            has_conn_result_ = false;
        }
    }

    if (do_scan && on_scan_) on_scan_(nets, scan_status);
    if (do_conn && on_status_) on_status_(connected, conn_msg);
}

} // namespace sim
