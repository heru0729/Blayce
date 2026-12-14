#pragma once

#include "json.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace nexus::server {

// APIs backing Web GUI features: saved conversation import, the
// builtin model catalog, and the shared
// response-language preference. Filesystem access is read-only except
// deleting saved sessions on explicit request and saving preferences
// through the existing shared preferences writer, which preserves
// unrelated lines in preferences.ini.

// Default data directory shared with the CLI: the directory containing
// preferences.ini (%LOCALAPPDATA%\NEXUS on Windows). Saved conversations
// live in its conversations/ subdirectory and models in models/.
std::filesystem::path gui_data_directory();

// One message parsed from a saved conversations/*.txt file. Role is
// "user", "assistant", or "info" (leading non-role lines, per the saved
// loader's behavior).
struct SavedMessage {
    std::string role;
    std::string content;
};

struct SavedConversation {
    std::string name;    // "# name:" header, or the file stem
    std::string created; // "# created:" header, may be empty
    std::vector<SavedMessage> messages;
};

// Parses the saved session text format documented in gui/README.md.
// Pure function; never touches the filesystem.
SavedConversation parse_saved_conversation(const std::string& text,
                                             const std::string& fallback_name);

// GET /v1/saved-conversations body. A missing directory is an empty list,
// not an error. Files larger than the read cap are listed with
// "too_large": true and no message count.
JsonValue saved_conversations_list(const std::filesystem::path& directory);

// GET /v1/saved-conversations/{file} body. `file_name` must be a single
// .txt file name inside `directory`; traversal, separators, and symlink
// escapes are rejected. On failure returns false and sets `status`/`error`.
bool saved_conversation_read(const std::filesystem::path& directory,
                              const std::string& file_name,
                              JsonValue& result, int& status,
                              std::string& error);

// DELETE /v1/saved-conversations body. Deletes every regular .txt file
// directly inside `directory` (including last-chat.txt), non-recursively.
// Symlinks and non-.txt files are left alone. A missing directory deletes
// nothing. Returns {"deleted": N, "failed": M}.
JsonValue saved_conversations_delete_all(
    const std::filesystem::path& directory);

// GET /v1/catalog body: the builtin catalog with an explicit
// runtime_supported flag (llama/qwen2/gemma2/phi3; gemma2/phi3 are
// CPU-graph only with Vulkan falling back to CPU),
// a recommended flag (Qwen2.5-7B-Instruct), and whether the catalog file
// already exists in `models_directory` (empty path disables the
// installed check; installed_path is included when present).
// download_supported reports whether this build has a download transport
// (Windows WinHTTP); the download endpoints themselves live in
// catalog_download.hpp.
JsonValue catalog_list(const std::filesystem::path& models_directory);

// Reads only the GGUF header metadata needed to find
// general.architecture, without loading tensor data or the full
// tokenizer vocabulary. Returns an empty string when the file is not a
// readable GGUF or the key is absent/unreadable.
std::string gguf_architecture(const std::filesystem::path& path);

// GET /v1/installed-models body: every .gguf file directly inside
// `models_directory` (missing directory is an empty list), sorted by
// file name, with size, architecture (null when unreadable), and
// inference support: "supported" for llama/qwen2/gemma2/phi3,
// "unsupported" for a
// known other architecture, "unknown" when the header cannot be read.
// runtime_supported mirrors that as true/false/null.
JsonValue installed_models_list(const std::filesystem::path& models_directory);

// GET /v1/preferences body. `preferences_file` empty uses the shared
// default path. Includes the selectable languages with their system-prompt
// instructions and the saved default system prompt so the GUI applies
// consistently.
JsonValue preferences_get(const std::filesystem::path& preferences_file);

// POST /v1/preferences. Body: {"response_language": "<code>"} where code is
// one of the codes from preferences_get. Unknown codes are rejected instead
// of silently becoming "auto". On success `result` is the new
// preferences_get body.
bool preferences_update(const std::filesystem::path& preferences_file,
                        const JsonValue& body, JsonValue& result, int& status,
                        std::string& error);

} // namespace nexus::server
