#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace nexus::server {

// Backups of small user data (saved conversations, preferences.ini,
// usage-stats.json, and session files when a session directory is
// configured) under <data dir>/backups/backup-YYYYMMDD-HHMMSS/ with a
// manifest.json. Model files are never copied. Creating a backup never
// deletes user data; pruning only removes older backup generations
// beyond the cap, and only directories this module created (recognized
// by their manifest.json).

inline constexpr std::size_t kBackupMaxGenerations = 10;

struct BackupInfo {
    std::string name;
    std::string created; // ISO 8601 UTC, from the manifest when present
    std::uint64_t size_bytes = 0;
    std::size_t file_count = 0;
};

struct BackupResult {
    bool ok = false;
    std::string error;
    BackupInfo info;
    std::size_t pruned = 0;
};

std::filesystem::path backups_directory(
    const std::filesystem::path& data_directory);

// `conversations_directory` and `session_directory` may be empty.
// Files larger than 64 MiB are skipped and noted in the manifest.
BackupResult create_backup(const std::filesystem::path& data_directory,
                           const std::filesystem::path& conversations_directory,
                           const std::filesystem::path& session_directory,
                           std::size_t max_generations =
                               kBackupMaxGenerations);

// Newest first. A missing backups directory is an empty list.
std::vector<BackupInfo> list_backups(
    const std::filesystem::path& data_directory);

} // namespace nexus::server
