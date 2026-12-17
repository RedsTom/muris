#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace app {

/** @brief Default OTA manifest URL: latest GitHub release of this project. */
inline constexpr const char* kDefaultOtaManifestUrl =
    "https://github.com/RedsTom/muris/releases/latest/download/ota_manifest.json";

/** @brief Parsed OTA release manifest. */
struct OtaManifest {
    std::string version;
    std::string url;
    std::string sha256;
    uint32_t size = 0;
    std::string notes;
};

enum class OtaState {
    Idle,
    Checking,
    UpToDate,
    Available,
    Downloading,
    Installed,
    Failed
};

/**
 * @brief Platform hooks used by OtaManager (HTTP fetch, flashing, reboot).
 *
 * start_install() must return quickly and run the download/flash in the background.
 * tick() polls progress/done/error until the platform reports completion.
 */
class IOtaPlatform {
public:
    virtual ~IOtaPlatform() = default;
    virtual bool fetch_manifest(const std::string& url, std::string& body, std::string& error) = 0;
    virtual bool start_install(const std::string& url, const std::string& sha256, std::string& error) = 0;
    virtual int install_progress() const = 0;
    virtual bool install_done() const = 0;
    virtual bool install_ok() const = 0;
    virtual std::string install_error() const = 0;
    virtual void reboot() = 0;

    /** @brief True when start_manifest_fetch() runs in the background. */
    virtual bool supports_async_manifest_fetch() const { return false; }
    /** @brief Start a non-blocking manifest fetch (default: unsupported). */
    virtual bool start_manifest_fetch(const std::string& /*url*/, std::string& /*error*/) { return false; }
    virtual bool manifest_fetch_done() const { return false; }
    virtual bool manifest_fetch_ok() const { return false; }
    virtual std::string manifest_fetch_body() const { return {}; }
    virtual std::string manifest_fetch_error() const { return {}; }
};

/** @brief Verifies the release manifest and drives firmware installation. */
class OtaManager {
public:
    void set_platform(IOtaPlatform* platform) { platform_ = platform; }
    [[nodiscard]] bool has_platform() const { return platform_ != nullptr; }

    /** @brief Parse and validate a manifest JSON payload. */
    static bool parse_manifest(const std::string& body, OtaManifest& out);

    /** @brief Compare dotted numeric versions: returns true when candidate > current. */
    static bool is_newer_version(const std::string& candidate, const std::string& current);

    /** @brief Fetch the manifest and decide whether an update is available. */
    bool check(const std::string& manifest_url, const std::string& current_version);

    /**
     * @brief Start a manifest check.
     *
     * Uses the platform background fetch when supported (hardware) so the UI
     * thread never blocks on the network; falls back to check() otherwise.
     */
    bool begin_check(const std::string& manifest_url, const std::string& current_version);

    /** @brief Start installing the available release (background on real hardware). */
    bool install();

    /** @brief Poll a running install; call periodically from AppState::tick(). */
    void tick();

    /** @brief Reboot the device through the platform when available. */
    void reboot();

    [[nodiscard]] OtaState state() const { return state_; }
    [[nodiscard]] int progress() const { return progress_; }
    [[nodiscard]] const std::string& message() const { return message_; }
    [[nodiscard]] const OtaManifest& manifest() const { return manifest_; }
    [[nodiscard]] const std::string& current_version() const { return current_version_; }

private:
    bool apply_manifest(const std::string& body);

    IOtaPlatform* platform_ = nullptr;
    OtaState state_ = OtaState::Idle;
    OtaManifest manifest_{};
    std::string current_version_;
    std::string message_;
    int progress_ = 0;
    bool reboot_triggered_ = false;
};

} // namespace app
