#include "wifi_manager_win.hpp"

#include "app/i18n.hpp"
#include "app/json_helpers.hpp"
#include "app/wifi_scan_parser.hpp"

#include <cstdio>
#include <sstream>
#include <string>
#include <thread>

namespace sim {
namespace {

std::string read_piped_command(const char* cmd, bool& ok) {
    std::string out;
    ok = false;
    FILE* pipe = _popen(cmd, "r");
    if (!pipe) return out;
    ok = true;
    char buf[512];
    while (std::fgets(buf, sizeof(buf), pipe)) out += buf;
    _pclose(pipe);
    return out;
}

std::string find_wifi_ipv4(const std::string& ipconfig_output) {
    std::istringstream iss(ipconfig_output);
    std::string line;
    bool in_wifi = false;
    std::string ip;
    while (std::getline(iss, line)) {
        const std::string s = app::util::trim_ws(line);
        if (s.find("Wireless") != std::string::npos ||
            s.find("Wi-Fi") != std::string::npos ||
            s.find("WiFi") != std::string::npos) {
            in_wifi = true;
            continue;
        }
        if (in_wifi && (s.find("IPv4") != std::string::npos || s.find("IP Address") != std::string::npos)) {
            const auto pos = s.find(':');
            if (pos != std::string::npos) {
                ip = app::util::trim_ws(s.substr(pos + 1));
                const auto par = ip.find('(');
                if (par != std::string::npos) ip = app::util::trim_ws(ip.substr(0, par));
                break;
            }
        }
    }
    return ip;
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

void WinWifiManager::set_link_callback(LinkCallback cb) {
    on_link_ = std::move(cb);
    last_link_ = -2;
}

bool WinWifiManager::start_scan() {
    if (state_->scanning.exchange(true)) return false;

    auto shared = state_;
    std::thread([shared]() {
        bool pipe_ok = false;
        const std::string output = read_piped_command("netsh wlan show networks mode=bssid 2>&1", pipe_ok);
        const auto nets = pipe_ok ? app::util::parse_netsh_networks(output)
                                  : std::vector<platform::WifiNetwork>{};
        const bool failed = !pipe_ok;
        std::string status;
        if (failed) {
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
            shared->pending_networks = nets;
            shared->pending_scan_status = std::move(status);
            shared->pending_scan_failed = failed;
            shared->has_scan_result = true;
        }
        shared->scanning.store(false);
    }).detach();

    return true;
}

bool WinWifiManager::connect(const std::string& ssid, const std::string& password) {
    (void)password;
    if (ssid.empty()) {
        std::lock_guard<std::mutex> lk(state_->mtx);
        state_->pending_connected = false;
        state_->pending_conn_msg = i18n::kWifiEnterSsid;
        state_->has_conn_result = true;
        return false;
    }
    if (state_->connecting.exchange(true)) return false;

    auto shared = state_;
    std::thread([shared, ssid]() {
        bool ipconfig_ok = false;
        const std::string ip_out = find_wifi_ipv4(read_piped_command("ipconfig 2>&1", ipconfig_ok));

        char msg[192];
        std::snprintf(msg, sizeof(msg), i18n::kWifiSavedDetailFmt, ssid.c_str());

        shared->connected.store(true);
        {
            std::lock_guard<std::mutex> lk(shared->mtx);
            shared->pending_connected = true;
            shared->pending_conn_msg = msg;
            shared->pending_ip = ip_out;
            shared->has_ip_result = true;
            shared->has_conn_result = true;
        }
        shared->connecting.store(false);
    }).detach();
    return true;
}

void WinWifiManager::poll() {
    bool do_scan = false;
    bool scan_failed = false;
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
            scan_failed = state_->pending_scan_failed;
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

    if (do_scan && on_scan_) on_scan_(scan_failed, nets, scan_status);
    if (do_conn && on_status_) on_status_(connected, conn_msg);
    if (do_ip && on_ip_) on_ip_(ip);

    if (on_link_) {
        const int link = state_->connected.load() ? 80 : -1;
        if (link != last_link_) {
            last_link_ = link;
            on_link_(link);
        }
    }
}

} // namespace sim
