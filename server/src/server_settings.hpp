#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace nexus::server {

// Server-side settings persisted as extra key=value lines in the shared
// preferences.ini. The shared preferences writer preserves unknown lines,
// and this module does the same, so old builds keep working with a file
// written by a newer one (they simply ignore these keys).
//
// Keys:
//   lan_enabled=0|1            LAN (0.0.0.0) bind opt-in, default off
//   lan_api_key=<token>        key required from non-loopback clients
//                              while LAN access is enabled
//   backup_interval_hours=<n>  automatic backup interval, 0 disables
//   mcp_enabled=0|1            MCP stdio server master switch
//   mcp_allow_chat=0|1         expose the nexus_chat MCP tool
//   model_context.<encoded model file name>=<tokens>
//                              per-model context length applied at load
struct ServerSettings {
    bool lan_enabled = false;
    std::string lan_api_key;
    // Automatic backups are on by default at a daily cadence; only small
    // user files are copied and old generations are capped (see
    // backup_manager.hpp). 0 disables.
    double backup_interval_hours = 24.0;
    // The MCP server historically worked whenever an MCP client launched
    // it, so the master switch defaults to enabled; the chat tool stays
    // opt-in, matching the previous allowlist default.
    bool mcp_enabled = true;
    bool mcp_allow_chat = false;
};

ServerSettings load_server_settings(const std::filesystem::path& file);

// Writes only the keys above, preserving every other line verbatim.
bool save_server_settings(const std::filesystem::path& file,
                          const ServerSettings& settings,
                          std::string& error);

// Per-model context lengths keyed by model file name (not full path, so
// moving the models directory keeps the setting).
std::map<std::string, std::uint32_t> load_model_contexts(
    const std::filesystem::path& file);

// context_length == 0 removes the stored setting for the model.
bool save_model_context(const std::filesystem::path& file,
                        const std::string& model_file_name,
                        std::uint32_t context_length, std::string& error);

// Random bearer token for LAN access ("nexus-" + 48 hex chars).
std::string generate_api_key();

// True for 127.0.0.0/8, ::1, and the empty address (in-process test
// requests have no remote address and are treated as local).
bool is_loopback_address(std::string_view address);

// "2026-12-16T14:08:56Z" (UTC).
std::string iso8601_now_utc();
std::string iso8601_utc(std::int64_t unix_seconds);

} // namespace nexus::server
