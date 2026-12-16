#pragma once

#include "catalog_download.hpp"
#include "json.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace nexus::server {

// In-app update: download the official NEXUS-Setup.exe for the latest
// GitHub release of heru0729/NEXUS, verify it against the release
// checksums.txt (SHA-256), then launch it as a silent in-place update
// (/VERYSILENT /NEXUSUPDATE=1). The installer stops the resident
// tray/server, replaces files, keeps user data, and relaunches the
// tray + GUI. The download origin is fixed in code: no request input
// can influence which URL is fetched or which file is executed, and an
// installer whose hash does not match checksums.txt is never launched.
//
// Transport and installer launch are injected so the orchestration is
// unit-testable off Windows; the defaults are WinHTTP (redirects
// followed except https -> http downgrades) and CreateProcess.

enum class UpdateState {
    idle,
    checking,    // fetching release metadata + checksums
    downloading, // fetching NEXUS-Setup.exe (resumable .part)
    verifying,   // SHA-256 check against checksums.txt
    launching,   // starting the silent installer
    installing,  // installer started; this server is about to exit
    up_to_date,  // latest release is not newer than the running build
    failed,
};

std::string_view to_string(UpdateState state) noexcept;

// Fixed official endpoints. The asset URLs are constructed from the
// validated version only; asset URLs from the API response are never
// used, so a tampered response cannot redirect the download.
inline constexpr std::string_view kLatestReleaseApiUrl =
    "https://api.github.com/repos/heru0729/NEXUS/releases/latest";
inline constexpr std::string_view kReleaseDownloadBaseUrl =
    "https://github.com/heru0729/NEXUS/releases/download/v";
inline constexpr std::string_view kSetupFileName = "NEXUS-Setup.exe";
inline constexpr std::string_view kChecksumsFileName = "checksums.txt";

// "1.2.3" style versions only (1-4 dot-separated numeric components).
// A leading "v" in a release tag is stripped by parse_release_tag.
bool valid_version(std::string_view version) noexcept;
bool parse_release_tag(std::string_view tag, std::string& version_out);

// -1 if a < b, 0 if equal, 1 if a > b. Missing components count as 0.
int compare_versions(std::string_view a, std::string_view b) noexcept;

struct LatestRelease {
    std::string version; // without the leading "v"
    std::uint64_t setup_size_bytes = 0; // 0 when the API omits it
};

// Parses the GitHub releases/latest JSON. Requires a valid version tag
// and both NEXUS-Setup.exe and checksums.txt assets to be present.
bool parse_latest_release(std::string_view json_text, LatestRelease& out,
                          std::string& error);

// Extracts the SHA-256 (lowercase hex) recorded for `file_name` in a
// checksums.txt body ("<sha256>  <name>" lines, "#" comments allowed).
bool parse_checksums_entry(std::string_view checksums_text,
                           std::string_view file_name,
                           std::string& sha256_out);

std::string setup_download_url(std::string_view version);
std::string checksums_download_url(std::string_view version);

struct UpdateStatus {
    UpdateState state = UpdateState::idle;
    std::string current_version;
    std::string latest_version; // empty until the release is known
    std::uint64_t bytes_downloaded = 0;
    std::uint64_t total_bytes = 0;
    std::string error;
};

JsonValue update_status_json(const UpdateStatus& status);

struct AppUpdateOptions {
    // Total download attempts including the first (transient
    // failures resume from the kept .part prefix).
    int max_attempts = 3;
    int retry_delay_ms = 1000;
    // Pause after the installer starts so the GUI can observe the
    // "installing" state before this server exits.
    int exit_delay_ms = 2000;
};

class AppUpdater {
public:
    // Launches the verified installer as a silent in-place update.
    // Returns false with `error` set when it cannot be started.
    using LaunchFunction = std::function<bool(
        const std::filesystem::path& installer_path, std::string& error)>;

    using Options = AppUpdateOptions;

    // `updates_directory` holds the downloaded installer
    // (%LOCALAPPDATA%\NEXUS\updates in production; user data, never
    // touched by the installer itself). `on_installer_launched` is
    // invoked once the silent installer is running so the server
    // process can exit and stop blocking file replacement; the
    // installer also stops the resident tray/server itself, so this
    // is a courtesy exit, not a correctness requirement.
    AppUpdater(std::filesystem::path updates_directory,
               std::string current_version, HttpsFetchFunction fetch,
               LaunchFunction launch,
               std::function<void()> on_installer_launched,
               Options options = Options{});
    ~AppUpdater();

    AppUpdater(const AppUpdater&) = delete;
    AppUpdater& operator=(const AppUpdater&) = delete;

    bool supported() const noexcept
    {
        return static_cast<bool>(fetch_) && static_cast<bool>(launch_);
    }

    struct StartResult {
        int http_status = 200;
        UpdateStatus status;
        std::string error;
    };

    // Starts the update in a background thread. http_status is 202
    // when started, 409 when an update is already in progress, and
    // 501 when this build has no transport/launcher (non-Windows).
    StartResult start();

    UpdateStatus status() const;

    struct CheckResult {
        bool ok = false;
        std::string latest_version;
        bool update_available = false;
        std::string error;
    };

    // Fetches the latest-release metadata only (no download, no
    // installer). Used by the tray menu's update check; the GUI does
    // its own check against the GitHub API. Blocks on the network, so
    // call it from a worker thread. Fails while an update is active
    // rather than racing the update thread over the metadata file.
    CheckResult check_latest();

private:
    void run();
    bool fetch_latest_release(LatestRelease& release, std::string& error);
    void set_status(const UpdateStatus& status);
    bool fail(UpdateStatus& status, std::string error);

    std::filesystem::path updates_directory_;
    std::string current_version_;
    HttpsFetchFunction fetch_;
    LaunchFunction launch_;
    std::function<void()> on_installer_launched_;
    Options options_;
    mutable std::mutex mutex_;
    UpdateStatus status_;
    bool active_ = false;
    std::atomic<bool> cancel_{false};
    std::thread thread_;
};

// The platform default installer launcher (CreateProcess with
// /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NEXUSUPDATE=1), or an
// empty function on non-Windows builds.
AppUpdater::LaunchFunction default_installer_launcher();

} // namespace nexus::server
