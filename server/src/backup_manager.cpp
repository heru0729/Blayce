#include "backup_manager.hpp"

#include "json.hpp"
#include "nexus/runtime/path.h"
#include "server_settings.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>

namespace nexus::server {
namespace {

namespace fs = std::filesystem;

constexpr std::uintmax_t kMaxBackupFileBytes = 64 * 1024 * 1024;

bool is_backup_name(const std::string& name)
{
    // backup-YYYYMMDD-HHMMSS with an optional -N collision suffix.
    if (name.rfind("backup-", 0) != 0 || name.size() < 22) {
        return false;
    }
    for (std::size_t i = 7; i < 22; ++i) {
        const char character = name[i];
        if (i == 15) {
            if (character != '-') {
                return false;
            }
        } else if (character < '0' || character > '9') {
            return false;
        }
    }
    return name.size() == 22 ||
           (name.size() > 23 && name[22] == '-');
}

std::string local_timestamp_name()
{
    const std::time_t now = std::time(nullptr);
    std::tm broken{};
#if defined(_WIN32)
    localtime_s(&broken, &now);
#else
    localtime_r(&now, &broken);
#endif
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "backup-%Y%m%d-%H%M%S", &broken);
    return buffer;
}

struct CopiedFile {
    std::string relative;
    std::uint64_t size_bytes = 0;
};

bool copy_into(const fs::path& source, const fs::path& destination,
               std::vector<CopiedFile>& copied,
               std::vector<std::string>& skipped, std::string& error)
{
    std::error_code ec;
    if (!fs::is_regular_file(source, ec) || fs::is_symlink(source, ec)) {
        return true; // absent or a link: nothing to back up
    }
    const std::uintmax_t size = fs::file_size(source, ec);
    if (ec) {
        return true;
    }
    const std::string relative =
        nexus::runtime::path_to_utf8(destination.filename());
    if (size > kMaxBackupFileBytes) {
        skipped.push_back(relative + " (too large)");
        return true;
    }
    fs::create_directories(destination.parent_path(), ec);
    if (!fs::copy_file(source, destination,
                       fs::copy_options::overwrite_existing, ec)) {
        error = "cannot copy " + relative + ": " + ec.message();
        return false;
    }
    copied.push_back({relative, static_cast<std::uint64_t>(size)});
    return true;
}

bool copy_directory_files(const fs::path& source_dir,
                          const fs::path& destination_dir,
                          const std::string& extension,
                          std::vector<CopiedFile>& copied,
                          std::vector<std::string>& skipped,
                          std::string& error)
{
    std::error_code ec;
    if (source_dir.empty() || !fs::is_directory(source_dir, ec)) {
        return true;
    }
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(source_dir, ec)) {
        if (ec) {
            break;
        }
        std::error_code entry_error;
        if (entry.is_regular_file(entry_error) &&
            !entry.is_symlink(entry_error) &&
            nexus::runtime::path_to_utf8(entry.path().extension()) ==
                extension) {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());
    const std::string folder =
        nexus::runtime::path_to_utf8(destination_dir.filename());
    for (const fs::path& file : files) {
        std::vector<CopiedFile> one;
        if (!copy_into(file, destination_dir / file.filename(), one,
                       skipped, error)) {
            return false;
        }
        for (CopiedFile& item : one) {
            item.relative = folder + "/" + item.relative;
            copied.push_back(std::move(item));
        }
    }
    return true;
}

BackupInfo describe_backup(const fs::path& directory)
{
    BackupInfo info;
    info.name = nexus::runtime::path_to_utf8(directory.filename());
    std::error_code ec;
    for (const auto& entry :
         fs::recursive_directory_iterator(directory, ec)) {
        if (ec) {
            break;
        }
        std::error_code entry_error;
        if (entry.is_regular_file(entry_error)) {
            const std::uintmax_t size = entry.file_size(entry_error);
            if (!entry_error) {
                info.size_bytes += static_cast<std::uint64_t>(size);
            }
            ++info.file_count;
        }
    }
    std::ifstream manifest(directory / "manifest.json", std::ios::binary);
    if (manifest) {
        std::ostringstream buffer;
        buffer << manifest.rdbuf();
        std::string parse_error;
        const JsonValue root =
            JsonValue::parse(buffer.str(), parse_error, 16);
        if (parse_error.empty() && root.is_object()) {
            if (const JsonValue* created = root.find("created");
                created != nullptr && created->is_string()) {
                info.created = created->string;
            }
        }
    }
    if (info.created.empty()) {
        const auto written = fs::last_write_time(directory, ec);
        if (!ec) {
            const auto system_time =
                std::chrono::time_point_cast<std::chrono::system_clock::duration>(
                    written - fs::file_time_type::clock::now() +
                    std::chrono::system_clock::now());
            info.created = iso8601_utc(static_cast<std::int64_t>(
                std::chrono::duration_cast<std::chrono::seconds>(
                    system_time.time_since_epoch())
                    .count()));
        }
    }
    return info;
}

std::vector<fs::path> backup_directories(const fs::path& data_directory)
{
    std::vector<fs::path> result;
    const fs::path root = backups_directory(data_directory);
    std::error_code ec;
    if (!fs::is_directory(root, ec)) {
        return result;
    }
    for (const auto& entry : fs::directory_iterator(root, ec)) {
        if (ec) {
            break;
        }
        std::error_code entry_error;
        if (entry.is_directory(entry_error) &&
            !entry.is_symlink(entry_error) &&
            is_backup_name(
                nexus::runtime::path_to_utf8(entry.path().filename()))) {
            result.push_back(entry.path());
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

} // namespace

fs::path backups_directory(const fs::path& data_directory)
{
    return data_directory / "backups";
}

BackupResult create_backup(const fs::path& data_directory,
                           const fs::path& conversations_directory,
                           const fs::path& session_directory,
                           std::size_t max_generations)
{
    BackupResult result;
    try {
        const fs::path root = backups_directory(data_directory);
        std::error_code ec;
        fs::create_directories(root, ec);
        if (ec) {
            result.error =
                "cannot create backups directory: " + ec.message();
            return result;
        }
        std::string name = local_timestamp_name();
        fs::path target = root / nexus::runtime::path_from_utf8(name);
        for (int suffix = 2; fs::exists(target, ec); ++suffix) {
            name = local_timestamp_name() + "-" + std::to_string(suffix);
            target = root / nexus::runtime::path_from_utf8(name);
        }
        fs::create_directories(target, ec);
        if (ec) {
            result.error = "cannot create backup directory: " + ec.message();
            return result;
        }

        std::vector<CopiedFile> copied;
        std::vector<std::string> skipped;
        std::string error;
        const bool ok =
            copy_into(data_directory / "preferences.ini",
                      target / "preferences.ini", copied, skipped, error) &&
            copy_into(data_directory / "usage-stats.json",
                      target / "usage-stats.json", copied, skipped, error) &&
            copy_directory_files(conversations_directory,
                                 target / "conversations", ".txt", copied,
                                 skipped, error) &&
            copy_directory_files(session_directory, target / "sessions",
                                 ".json", copied, skipped, error);
        if (!ok) {
            // Leave the partial directory in place for inspection; it has
            // no manifest, so pruning will never treat it as a generation.
            result.error = error;
            return result;
        }

        JsonValue manifest = JsonValue::make_object();
        manifest.object["schema"] = JsonValue::make_number(1);
        manifest.object["created"] =
            JsonValue::make_string(iso8601_now_utc());
        manifest.object["note"] = JsonValue::make_string(
            "NEXUS user data backup (conversations, preferences, usage "
            "statistics, sessions). Model files are not included. "
            "Restore by copying files back into the NEXUS data "
            "directory while NEXUS is stopped.");
        JsonValue files = JsonValue::make_array();
        std::uint64_t total_size = 0;
        for (const CopiedFile& file : copied) {
            JsonValue item = JsonValue::make_object();
            item.object["path"] = JsonValue::make_string(file.relative);
            item.object["size_bytes"] =
                JsonValue::make_number(static_cast<double>(file.size_bytes));
            files.array.push_back(std::move(item));
            total_size += file.size_bytes;
        }
        manifest.object["files"] = std::move(files);
        manifest.object["total_size_bytes"] =
            JsonValue::make_number(static_cast<double>(total_size));
        JsonValue skipped_json = JsonValue::make_array();
        for (const std::string& entry : skipped) {
            skipped_json.array.push_back(JsonValue::make_string(entry));
        }
        manifest.object["skipped"] = std::move(skipped_json);
        {
            std::ofstream output(target / "manifest.json",
                                 std::ios::binary | std::ios::trunc);
            if (!output) {
                result.error = "cannot write backup manifest";
                return result;
            }
            output << manifest.dump() << '\n';
            output.flush();
            if (!output) {
                result.error = "cannot write backup manifest";
                return result;
            }
        }

        result.info = describe_backup(target);
        result.ok = true;

        // Prune oldest generations beyond the cap. Only directories with
        // a manifest are removed, so a partial or hand-made directory is
        // never deleted here.
        if (max_generations > 0) {
            std::vector<fs::path> generations;
            for (const fs::path& directory :
                 backup_directories(data_directory)) {
                std::error_code manifest_error;
                if (fs::is_regular_file(directory / "manifest.json",
                                        manifest_error)) {
                    generations.push_back(directory);
                }
            }
            while (generations.size() > max_generations) {
                std::error_code remove_error;
                fs::remove_all(generations.front(), remove_error);
                if (remove_error) {
                    break;
                }
                generations.erase(generations.begin());
                ++result.pruned;
            }
        }
        return result;
    } catch (const std::exception& exception) {
        result.ok = false;
        result.error = exception.what();
        return result;
    }
}

std::vector<BackupInfo> list_backups(const fs::path& data_directory)
{
    std::vector<BackupInfo> result;
    for (const fs::path& directory : backup_directories(data_directory)) {
        result.push_back(describe_backup(directory));
    }
    std::reverse(result.begin(), result.end()); // newest first
    return result;
}

} // namespace nexus::server
