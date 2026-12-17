#include "ota_esp.hpp"

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "psa/crypto.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>

namespace fw {

namespace {

constexpr const char* kTag = "muris_ota";
constexpr size_t kMaxManifestBytes = 16384;

struct InstallJob {
    EspOtaPlatform* platform;
    std::string url;
    std::string sha256;
};

struct ManifestJob {
    EspOtaPlatform* platform;
    std::string url;
};

bool is_https_url(const std::string& url) {
    return url.size() >= 8 && strncasecmp(url.c_str(), "https://", 8) == 0;
}

// Open the request and follow HTTP 3xx redirects (GitHub release assets redirect
// to objects.githubusercontent.com). The low-level open/fetch_headers API does
// not follow redirects automatically; only esp_http_client_perform does.
bool http_open_following_redirects(
    esp_http_client_handle_t client,
    int max_redirects,
    int64_t& content_len,
    std::string& error
) {
    for (int redirects = 0; ; ++redirects) {
        esp_err_t err = esp_http_client_open(client, 0);
        if (err != ESP_OK) {
            error = esp_err_to_name(err);
            return false;
        }
        content_len = esp_http_client_fetch_headers(client);
        const int status = esp_http_client_get_status_code(client);
        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            if (redirects >= max_redirects) {
                error = "too many redirects";
                return false;
            }
            if (esp_http_client_set_redirection(client) != ESP_OK) {
                error = "redirect failed";
                return false;
            }
            std::vector<char> redir_url(2048, '\0');
            const esp_err_t url_err = esp_http_client_get_url(client, redir_url.data(), static_cast<int>(redir_url.size()));
            if (url_err != ESP_OK) {
                ESP_LOGW(kTag, "Redirect URL read failed: %s", esp_err_to_name(url_err));
                error = "redirect url too long";
                return false;
            }
            if (!is_https_url(redir_url.data())) {
                ESP_LOGW(kTag, "Rejected non-HTTPS redirect: %s", redir_url.data());
                error = "non-https redirect rejected";
                return false;
            }
            esp_http_client_close(client);
            esp_http_client_prepare(client);
            continue;
        }
        if (status < 200 || status >= 300) {
            error = "http " + std::to_string(status);
            return false;
        }
        return true;
    }
}

bool http_get(const std::string& url, int timeout_ms, std::string& body, std::string& error) {
    if (!is_https_url(url)) {
        error = "https required";
        return false;
    }
    esp_http_client_config_t cfg = {};
    cfg.url = url.c_str();
    cfg.method = HTTP_METHOD_GET;
    cfg.timeout_ms = timeout_ms;
    cfg.buffer_size = 2048;
    cfg.buffer_size_tx = 1024;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.max_redirection_count = 5;
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        error = "http init failed";
        return false;
    }
    int64_t content_len = 0;
    if (!http_open_following_redirects(client, 5, content_len, error)) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return false;
    }
    body.clear();
    char buf[1024];
    bool read_error = false;
    while (body.size() < kMaxManifestBytes) {
        const int to_read = static_cast<int>(
            std::min(sizeof(buf), kMaxManifestBytes - body.size()));
        const int n = esp_http_client_read(client, buf, to_read);
        if (n < 0) {
            read_error = true;
            break;
        }
        if (n == 0) break;
        body.append(buf, static_cast<size_t>(n));
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    if (read_error) {
        error = "http read failed";
        return false;
    }
    if (body.empty()) {
        error = "empty manifest";
        return false;
    }
    return true;
}

} // namespace

std::string EspOtaPlatform::running_version() {
    const esp_app_desc_t* desc = esp_app_get_description();
    return desc ? std::string(desc->version) : std::string("unknown");
}

std::string EspOtaPlatform::install_error() const {
    std::lock_guard<std::mutex> lock(error_mutex_);
    return error_;
}

void EspOtaPlatform::reboot() {
    if (reboot_handler_) {
        reboot_handler_();
        return;
    }
    esp_restart();
}

bool EspOtaPlatform::fetch_manifest(const std::string& url, std::string& body, std::string& error) {
    return http_get(url, 15000, body, error);
}

bool EspOtaPlatform::start_manifest_fetch(const std::string& url, std::string& error) {
    if (!is_https_url(url)) {
        error = "https required";
        return false;
    }
    if (check_running_.exchange(true)) {
        error = "already running";
        return false;
    }
    check_done_.store(false);
    check_ok_.store(false);
    {
        std::lock_guard<std::mutex> lock(check_mutex_);
        check_body_.clear();
        check_error_.clear();
    }
    auto* job = new ManifestJob{this, url};
    // TLS handshake + certificate bundle need more than 8 KB of stack on ESP32-P4.
    if (xTaskCreatePinnedToCore(&EspOtaPlatform::manifest_task, "muris_ota_check", 16384, job, 3, nullptr, 0) != pdPASS) {
        delete job;
        check_running_.store(false);
        error = "task create failed";
        return false;
    }
    return true;
}

void EspOtaPlatform::manifest_task(void* arg) {
    {
        std::unique_ptr<ManifestJob> job(static_cast<ManifestJob*>(arg));
        EspOtaPlatform* self = job->platform;
        std::string body;
        std::string error;
        const bool ok = http_get(job->url, 15000, body, error);
        {
            std::lock_guard<std::mutex> lock(self->check_mutex_);
            self->check_body_ = std::move(body);
            self->check_error_ = std::move(error);
        }
        self->check_ok_.store(ok);
        self->check_done_.store(true);
        self->check_running_.store(false);
    }
    // A task function must not return: with CONFIG_FREERTOS_TASK_FUNCTION_WRAPPER
    // disabled (default), returning jumps to RA=0 and faults.
    vTaskDelete(nullptr);
}

std::string EspOtaPlatform::manifest_fetch_body() const {
    std::lock_guard<std::mutex> lock(check_mutex_);
    return check_body_;
}

std::string EspOtaPlatform::manifest_fetch_error() const {
    std::lock_guard<std::mutex> lock(check_mutex_);
    return check_error_;
}

bool EspOtaPlatform::start_install(const std::string& url, const std::string& sha256, std::string& error) {
    if (!is_https_url(url)) {
        error = "https required";
        return false;
    }
    if (running_.exchange(true)) {
        error = "already running";
        return false;
    }
    done_.store(false);
    ok_.store(false);
    progress_.store(0);
    {
        std::lock_guard<std::mutex> lock(error_mutex_);
        error_.clear();
    }
    auto* job = new InstallJob{this, url, sha256};
    if (xTaskCreatePinnedToCore(&EspOtaPlatform::install_task, "muris_ota", 16384, job, 3, nullptr, 0) != pdPASS) {
        delete job;
        running_.store(false);
        error = "task create failed";
        return false;
    }
    return true;
}

void EspOtaPlatform::install_task(void* arg) {
    auto run = [arg]() {
    std::unique_ptr<InstallJob> job(static_cast<InstallJob*>(arg));
    EspOtaPlatform* self = job->platform;
    auto fail = [&](const std::string& msg) {
        std::lock_guard<std::mutex> lock(self->error_mutex_);
        self->error_ = msg;
        ESP_LOGE(kTag, "OTA failed: %s", msg.c_str());
        self->ok_.store(false);
        self->done_.store(true);
        self->running_.store(false);
    };

    const esp_partition_t* part = esp_ota_get_next_update_partition(nullptr);
    if (!part) {
        fail("no update partition");
        return;
    }

    esp_http_client_config_t cfg = {};
    cfg.url = job->url.c_str();
    cfg.method = HTTP_METHOD_GET;
    cfg.timeout_ms = 30000;
    cfg.buffer_size = 4096;
    cfg.buffer_size_tx = 1024;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.max_redirection_count = 5;
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        fail("http init failed");
        return;
    }
    int64_t content_len = 0;
    std::string open_error;
    if (!http_open_following_redirects(client, 5, content_len, open_error)) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        fail(open_error.empty() ? "http open failed" : open_error);
        return;
    }

    esp_ota_handle_t ota = 0;
    esp_err_t err = esp_ota_begin(part, content_len > 0 ? static_cast<size_t>(content_len) : OTA_WITH_SEQUENTIAL_WRITES, &ota);
    if (err != ESP_OK) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        fail(std::string("ota_begin: ") + esp_err_to_name(err));
        return;
    }

    if (psa_crypto_init() != PSA_SUCCESS) {
        esp_ota_abort(ota);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        fail("psa_crypto_init failed");
        return;
    }

    psa_hash_operation_t sha = PSA_HASH_OPERATION_INIT;
    if (psa_hash_setup(&sha, PSA_ALG_SHA_256) != PSA_SUCCESS) {
        esp_ota_abort(ota);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        fail("sha256 setup failed");
        return;
    }

    size_t total = 0;
    std::vector<char> buf(4096);
    bool read_error = false;
    while (true) {
        const int n = esp_http_client_read(client, buf.data(), static_cast<int>(buf.size()));
        if (n < 0) { read_error = true; break; }
        if (n == 0) break;
        if (psa_hash_update(&sha, reinterpret_cast<const uint8_t*>(buf.data()), static_cast<size_t>(n)) != PSA_SUCCESS) {
            psa_hash_abort(&sha);
            esp_ota_abort(ota);
            esp_http_client_close(client);
            esp_http_client_cleanup(client);
            fail("sha256 update failed");
            return;
        }
        err = esp_ota_write(ota, buf.data(), static_cast<size_t>(n));
        if (err != ESP_OK) {
            psa_hash_abort(&sha);
            esp_ota_abort(ota);
            esp_http_client_close(client);
            esp_http_client_cleanup(client);
            fail(std::string("ota_write: ") + esp_err_to_name(err));
            return;
        }
        total += static_cast<size_t>(n);
        if (content_len > 0) {
            self->progress_.store(static_cast<int>((total * 100) / static_cast<size_t>(content_len)));
        }
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    if (read_error || total == 0) {
        psa_hash_abort(&sha);
        esp_ota_abort(ota);
        fail("download incomplete");
        return;
    }

    unsigned char digest[32];
    size_t digest_len = 0;
    if (psa_hash_finish(&sha, digest, sizeof(digest), &digest_len) != PSA_SUCCESS ||
        digest_len != sizeof(digest)) {
        esp_ota_abort(ota);
        fail("sha256 finish failed");
        return;
    }
    char hex[65];
    for (int i = 0; i < 32; ++i) snprintf(hex + i * 2, 3, "%02x", digest[i]);
    hex[64] = '\0';
    if (job->sha256.size() != 64 || strncasecmp(hex, job->sha256.c_str(), 64) != 0) {
        esp_ota_abort(ota);
        fail("sha256 mismatch");
        return;
    }

    err = esp_ota_end(ota);
    if (err != ESP_OK) {
        fail(std::string("ota_end: ") + esp_err_to_name(err));
        return;
    }
    err = esp_ota_set_boot_partition(part);
    if (err != ESP_OK) {
        fail(std::string("set_boot: ") + esp_err_to_name(err));
        return;
    }
    self->progress_.store(100);
    self->ok_.store(true);
    self->done_.store(true);
    self->running_.store(false);
    };
    run();
    // A task function must not return: with CONFIG_FREERTOS_TASK_FUNCTION_WRAPPER
    // disabled (default), returning jumps to RA=0 and faults.
    vTaskDelete(nullptr);
}

} // namespace fw
