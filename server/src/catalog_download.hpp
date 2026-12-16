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
// renamed to the final file name. A failed or cancelled download keeps
// the .part file and the next attempt resumes from it (HTTP Range when
// the server honours it, restart otherwise); transient failures are
// retried automatically. Only a size/hash mismatch deletes the .part
// file. An existing final file is never overwritten (reported as
// already_installed instead).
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

// True when `available_bytes` on the models volume can hold the rest of
// a download of `total_bytes` that already has `existing_part_bytes`
// on disk, plus a safety margin for the rename/metadata. Pure logic so
// the disk-space precheck is unit-testable without a full volume.
bool download_space_sufficient(std::uint64_t available_bytes,
                               std::uint64_t total_bytes,
                               std::uint64_t existing_part_bytes) noexcept;

// Seconds remaining at `bytes_per_second`, or -1 when unknown
// (no speed sample yet). 0 when nothing remains.
double download_eta_seconds(std::uint64_t bytes_downloaded,
                            std::uint64_t total_bytes,
                            double bytes_per_second) noexcept;

struct DownloadStatus {
    std::string catalog_id;
    DownloadState state = DownloadState::idle;
    std::uint64_t bytes_downloaded = 0;
    std::uint64_t total_bytes = 0;
    std::string file_name;
    // Final file path once completed / already installed; empty otherwise.
    std::string path;
    std::string error;
    // Smoothed transfer speed while downloading; 0 when unknown.
    double bytes_per_second = 0.0;
    // Estimated seconds remaining; -1 when unknown.
    double eta_seconds = -1.0;
    // 1-based attempt counter (automatic retries included); 0 before start.
    int attempt = 0;
    // Bytes already on disk when this run started (resumed prefix).
    std::uint64_t resumed_bytes = 0;
    // True when a .part prefix is kept and the next start resumes it.
    bool resumable = false;
};

JsonValue download_status_json(const DownloadStatus& status);

// Lowercase hex SHA-256 of a file, or empty string when it cannot be
// read. `cancel` (when set) is checked between chunks; a cancelled hash
// also returns empty. Pure file logic, shared by verification and tests.
std::string sha256_file_hex(const std::filesystem::path& path,
                            const std::atomic<bool>* cancel = nullptr);

// Lowercase hex SHA-256 of an in-memory buffer (test vectors, small data).
std::string sha256_hex(const void* data, std::size_t size);

// Shared HTTPS fetch transport (WinHTTP on Windows; redirects followed
// except https -> http downgrades). Fetches `url` into `part_path`,
// reporting cumulative bytes (including any resumed prefix) through
// `progress` and honouring `cancel` between chunks. When `part_path`
// already holds a prefix of the file, the transport resumes it (Range
// request + append) and falls back to a full restart when the server
// does not honour ranges. Returns false with `error` set on failure;
// the partial file is kept for the next attempt. Only https:// URLs
// are accepted.
using HttpsFetchFunction = std::function<bool(
    const std::string& url, const std::filesystem::path& part_path,
    const std::atomic<bool>& cancel,
    const std::function<void(std::uint64_t)>& progress,
    std::string& error)>;

// The platform default transport, or an empty function when this build
// has none (non-Windows). Tests inject fakes instead.
HttpsFetchFunction default_https_fetch();

struct CatalogDownloadOptions {
    // Total attempts including the first; transient failures retry
    // with a growing delay, resuming from the .part prefix.
    int max_attempts = 3;
    int retry_delay_ms = 1000;
};

class CatalogDownloader {
public:
    using FetchFunction = HttpsFetchFunction;

    using Options = CatalogDownloadOptions;

    explicit CatalogDownloader(std::filesystem::path models_directory,
                               FetchFunction fetch = {},
                               Options options = Options{});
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
    // the catalog entry has no downloadable file, 501 when downloads
    // are unsupported on this platform, and 507 when the models volume
    // does not have room for the remaining bytes.
    StartResult start(const nexus::shared::CatalogModel& model);

    // Current status for an entry; idle (or already_installed when the
    // file is present) when no download was started for it.
    DownloadStatus status(const nexus::shared::CatalogModel& model) const;

    // Snapshot of every status recorded so far, keyed by catalog id.
    std::map<std::string, DownloadStatus> snapshot() const;

    // Requests cancellation of the active download for `catalog_id`.
    // Returns false when no such download is active. Cancellation is
    // cooperative: it takes effect between transport chunks / hash
    // chunks. The .part file is kept so the download can resume.
    bool cancel(const std::string& catalog_id);

private:
    void run(nexus::shared::CatalogModel model);
    void set_status(const DownloadStatus& status);
    bool file_installed(const nexus::shared::CatalogModel& model,
                        std::filesystem::path& path) const;

    std::filesystem::path models_directory_;
    FetchFunction fetch_;
    Options options_;
    mutable std::mutex mutex_;
    std::map<std::string, DownloadStatus> statuses_;
    std::string active_id_;
    std::atomic<bool> cancel_{false};
    std::thread thread_;
};

} // namespace nexus::server
