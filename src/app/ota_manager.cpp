#include "ota_manager.hpp"

#include "json_helpers.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <memory>
#include <sstream>
#include <vector>

namespace app {

namespace {

bool is_sha256_hex(const std::string& s) {
    if (s.size() != 64) return false;
    for (unsigned char c : s) {
        if (!std::isxdigit(c)) return false;
    }
    return true;
}

struct ParsedVersion {
    std::vector<long> core;
    std::string prerelease;
};

ParsedVersion parse_version(const std::string& v) {
    ParsedVersion out;
    std::string clean = v;
    if (!clean.empty() && (clean[0] == 'v' || clean[0] == 'V')) clean.erase(clean.begin());

    const std::size_t plus_pos = clean.find('+');
    if (plus_pos != std::string::npos) clean.resize(plus_pos);

    const std::size_t dash_pos = clean.find('-');
    std::string core_str = (dash_pos == std::string::npos) ? clean : clean.substr(0, dash_pos);
    if (dash_pos != std::string::npos) {
        out.prerelease = clean.substr(dash_pos + 1);
    }

    std::stringstream ss(core_str);
    std::string item;
    while (std::getline(ss, item, '.')) {
        long n = 0;
        bool any = false;
        for (char c : item) {
            if (c >= '0' && c <= '9') {
                const int digit = c - '0';
                if (n <= (std::numeric_limits<long>::max() - digit) / 10) {
                    n = n * 10 + digit;
                } else {
                    n = std::numeric_limits<long>::max();
                }
                any = true;
            } else {
                break;
            }
        }
        out.core.push_back(any ? n : 0);
        if (out.core.size() >= 4) break;
    }
    return out;
}

std::vector<std::string> split_dots(const std::string& s) {
    std::vector<std::string> parts;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, '.')) {
        parts.push_back(std::move(item));
    }
    return parts;
}

bool is_all_digits(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (!std::isdigit(c)) return false;
    }
    return true;
}

long parse_nonneg_long(const std::string& s) {
    long n = 0;
    for (char c : s) {
        const int digit = c - '0';
        if (n <= (std::numeric_limits<long>::max() - digit) / 10) {
            n = n * 10 + digit;
        } else {
            return std::numeric_limits<long>::max();
        }
    }
    return n;
}

} // namespace

bool OtaManager::parse_manifest(const std::string& body, OtaManifest& out) {
    util::JsonPtr root(cJSON_Parse(body.c_str()));
    if (!root || !cJSON_IsObject(root.get())) return false;
    OtaManifest m;
    m.version = util::json_str(root.get(), "version");
    m.url = util::json_str(root.get(), "url");
    m.sha256 = util::json_str(root.get(), "sha256");
    m.notes = util::json_str(root.get(), "notes");
    const double raw_size = util::json_num(root.get(), "size", 0.0);
    m.size = (std::isfinite(raw_size) && raw_size > 0.0)
        ? static_cast<uint32_t>(std::min(raw_size, static_cast<double>(std::numeric_limits<uint32_t>::max())))
        : 0u;
    if (m.version.empty() || m.url.empty() || !is_sha256_hex(m.sha256)) return false;
    if (m.url.rfind("https://", 0) != 0 && m.url.rfind("http://", 0) != 0) return false;
    out = std::move(m);
    return true;
}

bool OtaManager::is_newer_version(const std::string& candidate, const std::string& current) {
    const ParsedVersion a = parse_version(candidate);
    const ParsedVersion b = parse_version(current);
    const std::size_t n = std::max(a.core.size(), b.core.size());
    for (std::size_t i = 0; i < n; ++i) {
        const long av = i < a.core.size() ? a.core[i] : 0;
        const long bv = i < b.core.size() ? b.core[i] : 0;
        if (av != bv) return av > bv;
    }
    if (a.prerelease.empty() && b.prerelease.empty()) return false;
    if (a.prerelease.empty()) return true;   // stable > prerelease (4.1.3 > 4.1.3-beta)
    if (b.prerelease.empty()) return false;  // prerelease < stable (4.1.3-beta < 4.1.3)

    const auto at = split_dots(a.prerelease);
    const auto bt = split_dots(b.prerelease);
    const std::size_t tn = std::min(at.size(), bt.size());
    for (std::size_t i = 0; i < tn; ++i) {
        if (at[i] == bt[i]) continue;
        const bool a_num = is_all_digits(at[i]);
        const bool b_num = is_all_digits(bt[i]);
        if (a_num && b_num) return parse_nonneg_long(at[i]) > parse_nonneg_long(bt[i]);
        if (a_num != b_num) return !a_num; // SemVer: numeric < alphanumeric
        return at[i] > bt[i];
    }
    return at.size() > bt.size();
}

bool OtaManager::apply_manifest(const std::string& body) {
    OtaManifest parsed;
    if (!parse_manifest(body, parsed)) {
        state_ = OtaState::Failed;
        message_ = "invalid manifest";
        return false;
    }
    manifest_ = std::move(parsed);
    message_.clear();
    if (!is_newer_version(manifest_.version, current_version_)) {
        state_ = OtaState::UpToDate;
        return true;
    }
    state_ = OtaState::Available;
    return true;
}

bool OtaManager::check(const std::string& manifest_url, const std::string& current_version) {
    current_version_ = current_version;
    progress_ = 0;
    reboot_triggered_ = false;
    if (!platform_) {
        state_ = OtaState::Failed;
        message_ = "platform unavailable";
        return false;
    }
    if (manifest_url.empty()) {
        state_ = OtaState::Failed;
        message_ = "manifest url empty";
        return false;
    }
    state_ = OtaState::Checking;
    message_.clear();
    std::string body;
    std::string error;
    if (!platform_->fetch_manifest(manifest_url, body, error)) {
        state_ = OtaState::Failed;
        message_ = error.empty() ? "manifest fetch failed" : error;
        return false;
    }
    return apply_manifest(body);
}

bool OtaManager::begin_check(const std::string& manifest_url, const std::string& current_version) {
    if (state_ == OtaState::Checking || state_ == OtaState::Downloading) return false;
    if (!platform_) {
        state_ = OtaState::Failed;
        message_ = "platform unavailable";
        return false;
    }
    if (manifest_url.empty()) {
        state_ = OtaState::Failed;
        message_ = "manifest url empty";
        return false;
    }
    if (!platform_->supports_async_manifest_fetch()) {
        return check(manifest_url, current_version);
    }
    current_version_ = current_version;
    progress_ = 0;
    reboot_triggered_ = false;
    message_.clear();
    std::string error;
    if (!platform_->start_manifest_fetch(manifest_url, error)) {
        state_ = OtaState::Failed;
        message_ = error.empty() ? "manifest fetch failed" : error;
        return false;
    }
    state_ = OtaState::Checking;
    return true;
}

bool OtaManager::install() {
    if (!platform_ || manifest_.url.empty() || manifest_.sha256.empty()) {
        state_ = OtaState::Failed;
        message_ = "no update available";
        return false;
    }
    if (state_ == OtaState::Downloading) return false;
    std::string error;
    if (!platform_->start_install(manifest_.url, manifest_.sha256, error)) {
        state_ = OtaState::Failed;
        message_ = error.empty() ? "install start failed" : error;
        return false;
    }
    state_ = OtaState::Downloading;
    progress_ = 0;
    reboot_triggered_ = false;
    return true;
}

void OtaManager::reboot() {
    if (platform_) platform_->reboot();
}

void OtaManager::tick() {
    if (state_ == OtaState::Checking) {
        if (!platform_ || !platform_->manifest_fetch_done()) return;
        if (!platform_->manifest_fetch_ok()) {
            const std::string err = platform_->manifest_fetch_error();
            state_ = OtaState::Failed;
            message_ = err.empty() ? "manifest fetch failed" : err;
            return;
        }
        apply_manifest(platform_->manifest_fetch_body());
        return;
    }
    if (state_ != OtaState::Downloading || !platform_) return;
    progress_ = platform_->install_progress();
    if (!platform_->install_done()) return;
    if (platform_->install_ok()) {
        state_ = OtaState::Installed;
        progress_ = 100;
        message_.clear();
        if (!reboot_triggered_) {
            reboot_triggered_ = true;
            platform_->reboot();
        }
    } else {
        state_ = OtaState::Failed;
        message_ = platform_->install_error();
    }
}

} // namespace app
