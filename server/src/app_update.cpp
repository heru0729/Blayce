#include "app_update.hpp"

#include "nexus/runtime/path.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace nexus::server {
namespace {

namespace fs = std::filesystem;

// Every stage of the update goes to stdout/stderr, which the tray
// redirects into nexus-server.log. The first real-machine update
// failure left no trace at all (the GUI banner was the only record),
// so nothing in this flow may fail silently anymore.
void log_update(const std::string& message)
{
    std::cout << "[update] " << message << '\n' << std::flush;
}

void log_update_error(const std::string& message)
{
    std::cerr << "[update] " << message << '\n' << std::flush;
}

std::string lower_ascii(std::string value)
{
    for (char& character : value) {
        character = static_cast<char>(
            std::tolower(static_cast<unsigned char>(character)));
    }
    return value;
}

bool is_hex_digest(std::string_view text) noexcept
{
    if (text.size() != 64) {
        return false;
    }
    for (const char character : text) {
        const bool digit = character >= '0' && character <= '9';
        const bool lower = character >= 'a' && character <= 'f';
        const bool upper = character >= 'A' && character <= 'F';
        if (!digit && !lower && !upper) {
            return false;
        }
    }
    return true;
}

std::vector<std::uint64_t> version_components(std::string_view version)
{
    std::vector<std::uint64_t> components;
    std::size_t begin = 0;
    while (begin <= version.size()) {
        const std::size_t dot = version.find('.', begin);
        const std::string_view part = version.substr(
            begin, dot == std::string_view::npos ? std::string_view::npos
                                                 : dot - begin);
        std::uint64_t value = 0;
        for (const char character : part) {
            if (character < '0' || character > '9') {
                break;
            }
            value = value * 10 +
                    static_cast<std::uint64_t>(character - '0');
        }
        components.push_back(value);
        if (dot == std::string_view::npos) {
            break;
        }
        begin = dot + 1;
    }
    return components;
}

bool read_small_file(const fs::path& path, std::string& contents,
                     std::size_t max_bytes)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return false;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        return false;
    }
    contents = buffer.str();
    return contents.size() <= max_bytes;
}

#if defined(_WIN32)

// Silent in-place update. /NEXUSUPDATE=1 is the installer's explicit
// "this is an in-app update" marker: it skips the maintenance page
// (silent runs already do), preserves the autostart/desktop-shortcut
// settings instead of applying task defaults, refuses to downgrade,
// and relaunches the tray (which opens the GUI) when done.
bool launch_installer_windows(const fs::path& installer_path,
                              std::string& error)
{
    const std::wstring exe = installer_path.wstring();
    std::wstring command_line = L"\"" + exe +
        L"\" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NEXUSUPDATE=1";
    // Keep the installer's own log next to nexus-server.log
    // (%LOCALAPPDATA%\NEXUS\logs) so a silent-update failure is
    // diagnosable after the fact.
    const fs::path logs_directory =
        installer_path.parent_path().parent_path() / "logs";
    std::error_code directory_error;
    fs::create_directories(logs_directory, directory_error);
    if (!directory_error) {
        command_line += L" /LOG=\"" +
            (logs_directory / "nexus-setup-update.log").wstring() + L"\"";
    }
    const std::wstring working_dir =
        installer_path.parent_path().wstring();
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    // The tray runs this server inside a kill-on-close job object, and
    // a child process joins that job by default. The installer stops
    // the tray as its first step; closing the tray's job handle then
    // terminates every process in the job -- including the installer
    // itself, before it replaces a single file. That is exactly how
    // the first real-machine update died. Break away from the job so
    // the installer survives stopping the resident app. A tray build
    // whose job does not allow breakaway (pre-fix versions) makes
    // CreateProcess fail with ERROR_ACCESS_DENIED; fall back to a
    // plain launch then, which at least works when this server was
    // not started by the tray.
    BOOL created = CreateProcessW(
        exe.c_str(), command_line.data(), nullptr, nullptr, FALSE,
        CREATE_BREAKAWAY_FROM_JOB, nullptr,
        working_dir.empty() ? nullptr : working_dir.c_str(), &startup,
        &process);
    if (!created && GetLastError() == ERROR_ACCESS_DENIED) {
        log_update_error(
            "installer launch with CREATE_BREAKAWAY_FROM_JOB was "
            "denied (older tray job?); retrying without breakaway");
        created = CreateProcessW(
            exe.c_str(), command_line.data(), nullptr, nullptr, FALSE, 0,
            nullptr, working_dir.empty() ? nullptr : working_dir.c_str(),
            &startup, &process);
    }
    if (!created) {
        error = "could not start the update installer (Windows error " +
                std::to_string(GetLastError()) + ")";
        return false;
    }
    log_update("installer process started (pid " +
               std::to_string(process.dwProcessId) + ")");
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

#endif // _WIN32

} // namespace

std::string_view to_string(UpdateState state) noexcept
{
    switch (state) {
    case UpdateState::idle: return "idle";
    case UpdateState::checking: return "checking";
    case UpdateState::downloading: return "downloading";
    case UpdateState::verifying: return "verifying";
    case UpdateState::launching: return "launching";
    case UpdateState::installing: return "installing";
    case UpdateState::up_to_date: return "up_to_date";
    case UpdateState::failed: return "failed";
    }
    return "idle";
}

bool valid_version(std::string_view version) noexcept
{
    if (version.empty() || version.size() > 32) {
        return false;
    }
    int components = 0;
    std::size_t begin = 0;
    while (begin <= version.size()) {
        const std::size_t dot = version.find('.', begin);
        const std::string_view part = version.substr(
            begin, dot == std::string_view::npos ? std::string_view::npos
                                                 : dot - begin);
        if (part.empty() || part.size() > 6) {
            return false;
        }
        for (const char character : part) {
            if (character < '0' || character > '9') {
                return false;
            }
        }
        ++components;
        if (components > 4 || dot == std::string_view::npos) {
            break;
        }
        begin = dot + 1;
    }
    return components >= 1 && components <= 4 &&
           version.back() != '.';
}

bool parse_release_tag(std::string_view tag, std::string& version_out)
{
    if (!tag.empty() && (tag.front() == 'v' || tag.front() == 'V')) {
        tag.remove_prefix(1);
    }
    if (!valid_version(tag)) {
        return false;
    }
    version_out = std::string(tag);
    return true;
}

int compare_versions(std::string_view a, std::string_view b) noexcept
{
    const std::vector<std::uint64_t> left = version_components(a);
    const std::vector<std::uint64_t> right = version_components(b);
    const std::size_t count = std::max(left.size(), right.size());
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint64_t l = i < left.size() ? left[i] : 0;
        const std::uint64_t r = i < right.size() ? right[i] : 0;
        if (l < r) {
            return -1;
        }
        if (l > r) {
            return 1;
        }
    }
    return 0;
}

bool parse_latest_release(std::string_view json_text, LatestRelease& out,
                          std::string& error)
{
    std::string parse_error;
    const JsonValue root = JsonValue::parse(json_text, parse_error);
    if (!parse_error.empty() || !root.is_object()) {
        error = "could not parse the latest-release response";
        return false;
    }
    const JsonValue* tag = root.find("tag_name");
    if (tag == nullptr || !tag->is_string() ||
        !parse_release_tag(tag->as_string(), out.version)) {
        error = "latest release has no valid version tag";
        return false;
    }
    const JsonValue* assets = root.find("assets");
    bool has_setup = false;
    bool has_checksums = false;
    out.setup_size_bytes = 0;
    if (assets != nullptr && assets->is_array()) {
        for (const JsonValue& asset : assets->array) {
            const JsonValue* name = asset.find("name");
            if (name == nullptr || !name->is_string()) {
                continue;
            }
            if (name->as_string() == kSetupFileName) {
                has_setup = true;
                const JsonValue* size = asset.find("size");
                if (size != nullptr && size->is_number() &&
                    size->as_number() > 0) {
                    out.setup_size_bytes =
                        static_cast<std::uint64_t>(size->as_number());
                }
            } else if (name->as_string() == kChecksumsFileName) {
                has_checksums = true;
            }
        }
    }
    if (!has_setup || !has_checksums) {
        error = "latest release v" + out.version +
                " does not publish NEXUS-Setup.exe and checksums.txt";
        return false;
    }
    return true;
}

bool parse_checksums_entry(std::string_view checksums_text,
                           std::string_view file_name,
                           std::string& sha256_out)
{
    std::size_t begin = 0;
    while (begin <= checksums_text.size()) {
        const std::size_t newline = checksums_text.find('\n', begin);
        std::string_view line = checksums_text.substr(
            begin, newline == std::string_view::npos
                       ? std::string_view::npos
                       : newline - begin);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        // "<sha256>  <name>" (a "*" binary marker before the name, as
        // sha256sum emits, is also accepted). Comments are skipped.
        const std::size_t split = line.find_first_of(" \t");
        if (split != std::string_view::npos && line.front() != '#') {
            const std::string_view digest = line.substr(0, split);
            std::string_view name = line.substr(split);
            const std::size_t name_begin =
                name.find_first_not_of(" \t*");
            if (name_begin != std::string_view::npos) {
                name = name.substr(name_begin);
                const std::size_t name_end =
                    name.find_first_of(" \t");
                if (name_end != std::string_view::npos) {
                    name = name.substr(0, name_end);
                }
                if (name == file_name && is_hex_digest(digest)) {
                    sha256_out = lower_ascii(std::string(digest));
                    return true;
                }
            }
        }
        if (newline == std::string_view::npos) {
            break;
        }
        begin = newline + 1;
    }
    return false;
}

std::string setup_download_url(std::string_view version)
{
    return std::string(kReleaseDownloadBaseUrl) + std::string(version) +
           "/" + std::string(kSetupFileName);
}

std::string checksums_download_url(std::string_view version)
{
    return std::string(kReleaseDownloadBaseUrl) + std::string(version) +
           "/" + std::string(kChecksumsFileName);
}

JsonValue update_status_json(const UpdateStatus& status)
{
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("app.update");
    root.object["state"] =
        JsonValue::make_string(std::string(to_string(status.state)));
    root.object["current_version"] =
        JsonValue::make_string(status.current_version);
    root.object["latest_version"] =
        JsonValue::make_string(status.latest_version);
    root.object["bytes_downloaded"] =
        JsonValue::make_number(static_cast<double>(status.bytes_downloaded));
    root.object["total_bytes"] =
        JsonValue::make_number(static_cast<double>(status.total_bytes));
    root.object["percent"] = JsonValue::make_number(
        status.state == UpdateState::installing ||
                status.state == UpdateState::launching ||
                status.state == UpdateState::verifying
            ? 100
            : download_percent(status.bytes_downloaded,
                               status.total_bytes));
    root.object["active"] = JsonValue::make_bool(
        status.state == UpdateState::checking ||
        status.state == UpdateState::downloading ||
        status.state == UpdateState::verifying ||
        status.state == UpdateState::launching ||
        status.state == UpdateState::installing);
    if (!status.error.empty()) {
        root.object["error"] = JsonValue::make_string(status.error);
    }
    return root;
}

AppUpdater::LaunchFunction default_installer_launcher()
{
#if defined(_WIN32)
    return launch_installer_windows;
#else
    return {};
#endif
}

AppUpdater::AppUpdater(fs::path updates_directory,
                       std::string current_version,
                       HttpsFetchFunction fetch, LaunchFunction launch,
                       std::function<void()> on_installer_launched,
                       Options options)
    : updates_directory_(std::move(updates_directory))
    , current_version_(std::move(current_version))
    , fetch_(std::move(fetch))
    , launch_(std::move(launch))
    , on_installer_launched_(std::move(on_installer_launched))
    , options_(options)
{
    status_.current_version = current_version_;
}

AppUpdater::~AppUpdater()
{
    cancel_.store(true);
    if (thread_.joinable()) {
        thread_.join();
    }
}

void AppUpdater::set_status(const UpdateStatus& status)
{
    std::lock_guard lock(mutex_);
    status_ = status;
}

UpdateStatus AppUpdater::status() const
{
    std::lock_guard lock(mutex_);
    return status_;
}

bool AppUpdater::fail(UpdateStatus& status, std::string error)
{
    log_update_error("update failed: " + error);
    status.state = UpdateState::failed;
    status.error = std::move(error);
    {
        std::lock_guard lock(mutex_);
        status_ = status;
        active_ = false;
    }
    return false;
}

AppUpdater::StartResult AppUpdater::start()
{
    StartResult result;
    if (!supported()) {
        result.http_status = 501;
        result.error =
            "in-app update is not supported on this platform "
            "(Windows only); use the release page instead";
        result.status = status();
        result.status.state = UpdateState::failed;
        result.status.error = result.error;
        return result;
    }
    {
        std::lock_guard lock(mutex_);
        if (active_) {
            result.http_status = 409;
            result.error = "an update is already in progress";
            result.status = status_;
            return result;
        }
        active_ = true;
        cancel_.store(false);
        status_ = UpdateStatus{};
        status_.state = UpdateState::checking;
        status_.current_version = current_version_;
        result.status = status_;
    }
    if (thread_.joinable()) {
        thread_.join();
    }
    result.http_status = 202;
    thread_ = std::thread([this] { run(); });
    return result;
}

bool AppUpdater::fetch_latest_release(LatestRelease& release,
                                      std::string& error)
{
    std::error_code error_code;
    fs::create_directories(updates_directory_, error_code);
    if (error_code) {
        error = "cannot create the updates directory: " +
                error_code.message();
        return false;
    }
    // Metadata is always fetched fresh: a kept prefix from an earlier
    // attempt must never be resumed into.
    const fs::path release_json_path =
        updates_directory_ / "latest-release.json";
    fs::remove(release_json_path, error_code);
    if (!fetch_(std::string(kLatestReleaseApiUrl), release_json_path,
                cancel_, nullptr, error)) {
        error = "could not check for updates: " + error;
        return false;
    }
    std::string release_json;
    if (!read_small_file(release_json_path, release_json,
                         4 * 1024 * 1024)) {
        error = "could not read the latest-release response";
        return false;
    }
    return parse_latest_release(release_json, release, error);
}

AppUpdater::CheckResult AppUpdater::check_latest()
{
    CheckResult result;
    if (!supported()) {
        result.error =
            "in-app update is not supported on this platform "
            "(Windows only)";
        log_update_error("update check failed: " + result.error);
        return result;
    }
    {
        std::lock_guard lock(mutex_);
        if (active_) {
            result.error = "an update is already in progress";
            return result;
        }
    }
    log_update("update check started (current version " +
               current_version_ + ")");
    LatestRelease release;
    if (!fetch_latest_release(release, result.error)) {
        log_update_error("update check failed: " + result.error);
        return result;
    }
    result.ok = true;
    result.latest_version = release.version;
    result.update_available =
        compare_versions(release.version, current_version_) > 0;
    log_update("update check: latest release is v" + release.version +
               (result.update_available ? " (update available)"
                                        : " (already up to date)"));
    return result;
}

void AppUpdater::run()
{
    UpdateStatus status;
    status.state = UpdateState::checking;
    status.current_version = current_version_;
    set_status(status);
    log_update("update started (current version " + current_version_ +
               ")");

    std::error_code error_code;
    // Small metadata files are always fetched fresh: a kept prefix
    // from an earlier attempt must never be resumed into.
    const auto fetch_fresh = [this](const std::string& url,
                                    const fs::path& path,
                                    std::string& error) {
        std::error_code remove_error;
        fs::remove(path, remove_error);
        return fetch_(url, path, cancel_, nullptr, error);
    };

    // 1. Latest release metadata from the fixed official endpoint.
    LatestRelease release;
    std::string error;
    if (!fetch_latest_release(release, error)) {
        fail(status, error);
        return;
    }
    status.latest_version = release.version;
    status.total_bytes = release.setup_size_bytes;
    set_status(status);
    log_update("latest release is v" + release.version + " (installer " +
               std::to_string(release.setup_size_bytes) + " bytes)");
    if (compare_versions(release.version, current_version_) <= 0) {
        log_update("already up to date; nothing to do");
        status.state = UpdateState::up_to_date;
        {
            std::lock_guard lock(mutex_);
            status_ = status;
            active_ = false;
        }
        return;
    }

    // 2. checksums.txt for exactly this version, from the fixed
    //    official download origin.
    const fs::path checksums_path =
        updates_directory_ /
        nexus::runtime::path_from_utf8(
            "checksums-" + release.version + ".txt");
    if (!fetch_fresh(checksums_download_url(release.version),
                     checksums_path, error)) {
        fail(status, "could not download checksums.txt: " + error);
        return;
    }
    std::string checksums_text;
    std::string expected_sha256;
    if (!read_small_file(checksums_path, checksums_text, 1024 * 1024) ||
        !parse_checksums_entry(checksums_text, kSetupFileName,
                               expected_sha256)) {
        fail(status,
             "checksums.txt has no SHA-256 entry for NEXUS-Setup.exe; "
             "the update was not started");
        return;
    }
    log_update("checksums.txt downloaded; expected installer SHA-256 " +
               expected_sha256);

    // 3. The installer itself, resumable across attempts. The file
    //    name carries the version so a stale prefix from another
    //    release can never be resumed into this one.
    const fs::path final_path =
        updates_directory_ /
        nexus::runtime::path_from_utf8("NEXUS-Setup-" + release.version +
                                       ".exe");
    const fs::path part_path = fs::path(final_path.string() + ".part");
    const auto file_size = [](const fs::path& path) -> std::uint64_t {
        std::error_code size_error;
        const std::uintmax_t size = fs::file_size(path, size_error);
        return size_error ? 0 : static_cast<std::uint64_t>(size);
    };
    const auto verified = [&](const fs::path& path) {
        if (release.setup_size_bytes > 0 &&
            file_size(path) != release.setup_size_bytes) {
            return false;
        }
        const std::string digest = sha256_file_hex(path, &cancel_);
        return !digest.empty() &&
               lower_ascii(digest) == expected_sha256;
    };

    status.state = UpdateState::downloading;
    set_status(status);
    bool have_installer = false;
    if (fs::is_regular_file(final_path, error_code)) {
        // Downloaded by an earlier attempt: reuse only when it still
        // verifies against this release's checksums.
        status.state = UpdateState::verifying;
        status.bytes_downloaded = file_size(final_path);
        set_status(status);
        have_installer = verified(final_path);
        log_update(have_installer
                       ? "previously downloaded installer verified; "
                         "reusing it"
                       : "previously downloaded installer did not "
                         "verify; downloading again");
        if (!have_installer) {
            fs::remove(final_path, error_code);
        }
    }
    if (!have_installer) {
        if (release.setup_size_bytes > 0 &&
            file_size(part_path) > release.setup_size_bytes) {
            fs::remove(part_path, error_code);
        }
        status.state = UpdateState::downloading;
        status.bytes_downloaded = file_size(part_path);
        set_status(status);
        const int max_attempts = std::max(1, options_.max_attempts);
        bool fetched = false;
        for (int attempt = 1; attempt <= max_attempts; ++attempt) {
            log_update("downloading installer v" + release.version +
                       " (attempt " + std::to_string(attempt) + "/" +
                       std::to_string(max_attempts) + ", resuming from " +
                       std::to_string(file_size(part_path)) + " bytes)");
            error.clear();
            fetched = fetch_(
                setup_download_url(release.version), part_path, cancel_,
                [this, &status](std::uint64_t downloaded) {
                    status.bytes_downloaded = downloaded;
                    set_status(status);
                },
                error);
            if (cancel_.load()) {
                fail(status, "update cancelled");
                return;
            }
            if (fetched && release.setup_size_bytes > 0 &&
                file_size(part_path) < release.setup_size_bytes) {
                fetched = false;
                error = "installer download truncated: got " +
                        std::to_string(file_size(part_path)) + " of " +
                        std::to_string(release.setup_size_bytes) +
                        " bytes";
            }
            if (fetched) {
                log_update("installer download complete (" +
                           std::to_string(file_size(part_path)) +
                           " bytes)");
                break;
            }
            log_update_error("installer download attempt " +
                             std::to_string(attempt) + " failed: " +
                             error);
            if (attempt == max_attempts) {
                break;
            }
            const bool http_client_error =
                error.rfind("download failed: HTTP 4", 0) == 0 &&
                error.find("HTTP 408") == std::string::npos &&
                error.find("HTTP 429") == std::string::npos;
            if (http_client_error) {
                break;
            }
            const int delay_ms = options_.retry_delay_ms * attempt;
            for (int waited = 0; waited < delay_ms && !cancel_.load();
                 waited += 50) {
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(50));
            }
        }
        if (!fetched) {
            // The .part prefix is kept; pressing update again resumes.
            fail(status, "could not download NEXUS-Setup.exe v" +
                             release.version + ": " + error);
            return;
        }

        // 4. Verify before anything is executed. A mismatch deletes
        //    the download and never reaches the launcher.
        status.state = UpdateState::verifying;
        status.bytes_downloaded = file_size(part_path);
        if (status.total_bytes == 0) {
            status.total_bytes = status.bytes_downloaded;
        }
        set_status(status);
        if (!verified(part_path)) {
            fs::remove(part_path, error_code);
            fail(status,
                 "SHA-256 verification of the downloaded installer "
                 "failed; it was deleted and not executed");
            return;
        }
        log_update("installer SHA-256 verified");
        fs::remove(final_path, error_code);
        fs::rename(part_path, final_path, error_code);
        if (error_code) {
            fail(status, "downloaded installer verified but could not "
                         "be finalized: " +
                             error_code.message());
            return;
        }
    }

    // 5. Launch the silent in-place update, then let this server exit
    //    so file replacement is unobstructed. The installer stops the
    //    resident tray/server itself and relaunches tray + GUI.
    status.state = UpdateState::launching;
    status.bytes_downloaded = file_size(final_path);
    if (status.total_bytes == 0) {
        status.total_bytes = status.bytes_downloaded;
    }
    set_status(status);
    log_update("launching silent installer: " +
               nexus::runtime::path_to_utf8(final_path));
    error.clear();
    if (!launch_(final_path, error)) {
        fail(status, error.empty()
                         ? "could not start the update installer"
                         : error);
        return;
    }
    status.state = UpdateState::installing;
    {
        std::lock_guard lock(mutex_);
        status_ = status;
        active_ = false;
    }
    log_update("installer launched; this server exits in " +
               std::to_string(options_.exit_delay_ms) +
               " ms so files can be replaced");
    if (options_.exit_delay_ms > 0) {
        std::this_thread::sleep_for(
            std::chrono::milliseconds(options_.exit_delay_ms));
    }
    if (on_installer_launched_) {
        on_installer_launched_();
    }
}

} // namespace nexus::server
