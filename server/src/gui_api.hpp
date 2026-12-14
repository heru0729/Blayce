#pragma once

#include "json.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace nexus::server {

// APIs backing the Web GUI features ported from the removed interactive CLI:
// legacy conversation import, the builtin model catalog, and the shared
// response-language preference. Filesystem access is read-only except
// deleting legacy sessions on explicit request and saving preferences
// through the existing shared preferences writer, which preserves
// unrelated lines in preferences.ini.

// Default data directory shared with the CLI: the directory containing
// preferences.ini (%LOCALAPPDATA%\NEXUS on Windows). Legacy conversations
// live in its conversations/ subdirectory and models in models/.
std::filesystem::path gui_data_directory();

// One message parsed from a legacy conversations/*.txt file. Role is
// "user", "assistant", or "info" (leading non-role lines, per the legacy
// loader's behavior).
struct LegacyMessage {
    std::string role;
    std::string content;
};

struct LegacyConversation {
    std::string name;    // "# name:" header, or the file stem
    std::string created; // "# created:" header, may be empty
    std::vector<LegacyMessage> messages;
};

// Parses the legacy session text format documented in gui/README.md.
// Pure function; never touches the filesystem.
LegacyConversation parse_legacy_conversation(const std::string& text,
                                             const std::string& fallback_name);

// GET /v1/legacy-conversations body. A missing directory is an empty list,
// not an error. Files larger than the read cap are listed with
// "too_large": true and no message count.
JsonValue legacy_conversations_list(const std::filesystem::path& directory);

// GET /v1/legacy-conversations/{file} body. `file_name` must be a single
// .txt file name inside `directory`; traversal, separators, and symlink
// escapes are rejected. On failure returns false and sets `status`/`error`.
bool legacy_conversation_read(const std::filesystem::path& directory,
                              const std::string& file_name,
                              JsonValue& result, int& status,
                              std::string& error);

// DELETE /v1/legacy-conversations body. Deletes every regular .txt file
// directly inside `directory` (including last-chat.txt), non-recursively.
// Symlinks and non-.txt files are left alone. A missing directory deletes
// nothing. Returns {"deleted": N, "failed": M}.
JsonValue legacy_conversations_delete_all(
    const std::filesystem::path& directory);

// GET /v1/catalog body: the builtin catalog with an explicit
// runtime_supported flag (inference works only for llama/qwen2 families)
// and whether the catalog file already exists in `models_directory`
// (empty path disables the installed check). Downloading is not
// implemented server-side; download_url/source_url are reference links.
JsonValue catalog_list(const std::filesystem::path& models_directory);

// GET /v1/preferences body. `preferences_file` empty uses the shared
// default path. Includes the selectable languages with their system-prompt
// instructions and the legacy default system prompt so the GUI applies
// exactly what the old CLI applied.
JsonValue preferences_get(const std::filesystem::path& preferences_file);

// POST /v1/preferences. Body: {"response_language": "<code>"} where code is
// one of the codes from preferences_get. Unknown codes are rejected instead
// of silently becoming "auto". On success `result` is the new
// preferences_get body.
bool preferences_update(const std::filesystem::path& preferences_file,
                        const JsonValue& body, JsonValue& result, int& status,
                        std::string& error);

} // namespace nexus::server
