#include "wifi_manager_win.hpp"

#include "app/i18n.hpp"
#include "app/json_helpers.hpp"

#include <algorithm>
#include <cstdio>
#include <sstream>
#include <thread>
#include <unordered_map>

namespace sim {
namespace {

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
        line = app::util::trim_ws(line);
        if (line.rfind("SSID ", 0) == 0) {
            commit();
            const auto colon = line.find(':');
            if (colon != std::string::npos) cur.ssid = app::util::trim_ws(line.substr(colon + 1));
        } else if (line.find("Authentification") != std::string::npos ||
                   line.find("Authentication") != std::string::npos) {
            const auto colon = line.find(':');
            if (colon != std::string::npos) {
                const std::string auth = app::util::trim_ws(line.substr(colon + 1));
                cur.secured = (auth.find("Open") == std::string::npos &&
                               auth.find("Ouvert") == std::string::npos &&
                               auth.find("Ouvrir") == std::string::npos);
            }
        } else if (line.find("Chiffrement") != std::string::npos ||
                   line.find("Encryption") != std::string::npos) {
            const auto colon = line.find(':');
            if (colon != std::string::npos) {
                const std::string enc = app::util::trim_ws(line.substr(colon + 1));
                if (enc.find("Aucun") != std::string::npos || enc.find("None") != std::string::npos) {
                    cur.secured = false;
                }
            }
        } else if (line.find("Signal") != std::string::npos) {
            const auto colon = line.find(':');
            if (colon != std::string::npos) {
                cur.signal_percent = std::clamp(std::atoi(app::util::trim_ws(line.substr(colon + 1)).c_str()), 0, 100);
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

WinWifiManager::WinWifiManager() : state_(std::make_shared<SharedState>()) {}

void WinWifiManager::set_callbacks(ScanCallback on_scan, StatusCallback on_status) {
    on_scan_ = std::move(on_scan);
    on_status_ = std::move(on_status);
}

void WinWifiManager::set_ip_callback(IpCallback cb) {
    on_ip_ = std::move(cb);
}

bool WinWifiManager::start_scan() {
    if (state_->scanning.exchange(true)) return false;

    auto shared = state_;
    std::thread([shared]() {
        std::string output;
        bool pipe_ok = false;
        FILE* pipe = _popen("netsh wlan show networks mode=bssid 2>&1", "r");
        if (pipe) {
            pipe_ok = true;
            char buf[512];
            while (std::fgets(buf, sizeof(buf), pipe)) output += buf;
            _pclose(pipe);
        }

        auto nets = pipe_ok ? parse_netsh_output(output) : std::vector<platform::WifiNetwork>{};
        std::string status;
        if (!pipe_ok) {
            status = i18n::kWifiScanError;
        } else if (nets.empty()) {
            status = i18n::kWifiScanEmpty;
        } else {
            char msg[96];
            std::snprintf(msg, sizeof(msg),
                          nets.size() > 1 ? i18n::kWifiScanManyFmt : i18n::kWifiScanOneFmt,
                          nets.size());
            status = msg;
        }

        {
            std::lock_guard<std::mutex> lk(shared->mtx);
            shared->pending_networks = std::move(nets);
            shared->pending_scan_status = std::move(status);
            shared->has_scan_result = true;
        }
        shared->scanning.store(false);
    }).detach();

    return true;
}

bool WinWifiManager::connect(const std::string& ssid, const std::string& password) {
    (void)password;
    state_->connected.store(!ssid.empty());
    std::lock_guard<std::mutex> lk(state_->mtx);
    state_->pending_connected = !ssid.empty();
    if (ssid.empty()) {
        state_->pending_conn_msg = i18n::kWifiEnterSsid;
    } else {
        char buf[192];
        std::snprintf(buf, sizeof(buf), i18n::kWifiSavedDetailFmt, ssid.c_str());
        state_->pending_conn_msg = buf;
        // best-effort: try to read IPv4 via ipconfig (not SSID-specific on Windows in simple form)
        std::string ip_out;
        FILE* pipe = _popen("ipconfig 2>&1", "r");
        if (pipe) {
            char line[512];
            bool in_wifi = false;
            while (std::fgets(line, sizeof(line), pipe)) {
                std::string s = app::util::trim_ws(line);
                if (s.find("Wireless") != std::string::npos || s.find("Wi-Fi") != std::string::npos || s.find("WiFi") != std::string::npos) {
                    in_wifi = true;
                } else if (!s.empty() && s.find(':') == std::string::npos && s.find("adapter") == std::string::npos && s.find("Adaptateur") == std::string::npos) {
                    // heuristic reset
                }
                if (s.find("IPv4") != std::string::npos || s.find("IP Address") != std::string::npos || s.find("Adresse IPv4") != std::string::npos) {
                    auto pos = s.find(':');
                    if (pos != std::string::npos) {
                        ip_out = app::util::trim_ws(s.substr(pos + 1));
                        // strip (Preferred)
                        auto par = ip_out.find('(');
                        if (par != std::string::npos) ip_out = app::util::trim_ws(ip_out.substr(0, par));
                    }
                }
            }
            _pclose(pipe);
        }
        if (!ip_out.empty()) {
            state_->pending_ip = ip_out;
            state_->has_ip_result = true;
        } else {
            state_->pending_ip.clear();
            state_->has_ip_result = true; // still report empty so UI can clear
        }
    }
    state_->has_conn_result = true;
    return !ssid.empty();
}

void WinWifiManager::poll() {
    bool do_scan = false;
    std::vector<platform::WifiNetwork> nets;
    std::string scan_status;

    bool do_conn = false;
    bool connected = false;
    std::string conn_msg;

    bool do_ip = false;
    std::string ip;

    {
        std::lock_guard<std::mutex> lk(state_->mtx);
        if (state_->has_scan_result) {
            do_scan = true;
            nets = std::move(state_->pending_networks);
            scan_status = std::move(state_->pending_scan_status);
            state_->has_scan_result = false;
        }
        if (state_->has_conn_result) {
            do_conn = true;
            connected = state_->pending_connected;
            conn_msg = std::move(state_->pending_conn_msg);
            state_->has_conn_result = false;
        }
        if (state_->has_ip_result) {
            do_ip = true;
            ip = std::move(state_->pending_ip);
            state_->has_ip_result = false;
        }
    }

    if (do_scan && on_scan_) on_scan_(nets, scan_status);
    if (do_conn && on_status_) on_status_(connected, conn_msg);
    if (do_ip && on_ip_) on_ip_(ip);
}

} // namespace sim
