#pragma once

#include "json.hpp"

#include "nexus/shared/model_catalog.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace nexus::server {

// Catalog model downloads: one at a time, written to "<file>.part" in the
// models directory, SHA-256 verified against the catalog entry, then
// renamed to the final file name. A failed or cancelled download removes
// the .part file; there is no resume. An existing final file is never
// overwritten (reported as already_installed instead).
//
// The HTTPS transport is WinHTTP on Windows (redirects followed, except
// https -> http downgrades). Other platforms have no default transport
// and report downloads as unsupported; tests inject a fake transport.

enum class DownloadState {
    idle,
    downloading,
    verifying,
    completed,
    failed,
    cancelled,
    already_installed,
};

std::string_view to_string(DownloadState state) noexcept;

// Whole percent 0..100 for progress display. total == 0 yields 0.
int download_percent(std::uint64_t bytes_downloaded,
                     std::uint64_t total_bytes) noexcept;

struct DownloadStatus {
    std::string catalog_id;
    DownloadState state = DownloadState::idle;
    std::uint64_t bytes_downloaded = 0;
    std::uint64_t total_bytes = 0;
    std::string file_name;
    // Final file path once completed / already installed; empty otherwise.
    std::string path;
    std::string error;
};

JsonValue download_status_json(const DownloadStatus& status);

// Lowercase hex SHA-256 of a file, or empty string when it cannot be
// read. `cancel` (when set) is checked between chunks; a cancelled hash
// also returns empty. Pure file logic, shared by verification and tests.
std::string sha256_file_hex(const std::filesystem::path& path,
                            const std::atomic<bool>* cancel = nullptr);

// Lowercase hex SHA-256 of an in-memory buffer (test vectors, small data).
std::string sha256_hex(const void* data, std::size_t size);

class CatalogDownloader {
public:
    // Transport: fetch `url` into `part_path`, reporting cumulative bytes
    // through `progress`, honouring `cancel` between chunks. Returns
    // false with `error` set on failure.
    using FetchFunction = std::function<bool(
        const std::string& url, const std::filesystem::path& part_path,
        const std::atomic<bool>& cancel,
        const std::function<void(std::uint64_t)>& progress,
        std::string& error)>;

    explicit CatalogDownloader(std::filesystem::path models_directory,
                               FetchFunction fetch = {});
    ~CatalogDownloader();

    CatalogDownloader(const CatalogDownloader&) = delete;
    CatalogDownloader& operator=(const CatalogDownloader&) = delete;

    // False when this build has no HTTPS transport (non-Windows without
    // an injected transport).
    bool supported() const noexcept { return static_cast<bool>(fetch_); }

    const std::filesystem::path& models_directory() const noexcept
    {
        return models_directory_;
    }

    struct StartResult {
        int http_status = 200;
        DownloadStatus status;
        std::string error;
    };

    // Starts a download in a background thread. http_status is 202 when
    // started (or already running for the same id), 200 when the file is
    // already installed, 409 when another download is active, 422 when
    // the catalog entry has no downloadable file, and 501 when downloads
    // are unsupported on this platform.
    StartResult start(const nexus::shared::CatalogModel& model);

    // Current status for an entry; idle (or already_installed when the
    // file is present) when no download was started for it.
    DownloadStatus status(const nexus::shared::CatalogModel& model) const;

    // Snapshot of every status recorded so far, keyed by catalog id.
    std::map<std::string, DownloadStatus> snapshot() const;

    // Requests cancellation of the active download for `catalog_id`.
    // Returns false when no such download is active. Cancellation is
    // cooperative: it takes effect between transport chunks / hash
    // chunks, after which the .part file is removed.
    bool cancel(const std::string& catalog_id);

private:
    void run(nexus::shared::CatalogModel model);
    void set_status(const DownloadStatus& status);
    bool file_installed(const nexus::shared::CatalogModel& model,
                        std::filesystem::path& path) const;

    std::filesystem::path models_directory_;
    FetchFunction fetch_;
    mutable std::mutex mutex_;
    std::map<std::string, DownloadStatus> statuses_;
    std::string active_id_;
    std::atomic<bool> cancel_{false};
    std::thread thread_;
};

} // namespace nexus::server
