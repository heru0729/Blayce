#pragma once

#include "nexus/runtime/engine.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::cli {

struct TuiOptions {
    bool plain = false;
    bool no_color = false;
    bool help = false;
    bool cancel_after_first_token = false;
    bool prefix_cache = true;
    std::string model;
    std::filesystem::path data_directory;
    std::filesystem::path models_directory;
    runtime::BackendPreference backend = runtime::BackendPreference::automatic;
    std::size_t threads = 0;
    std::uint32_t context_length = 0;
    std::uint32_t max_new_tokens = 256;
    int width = 0;
    int height = 0;
};

bool parse_tui_options(const std::vector<std::string>& arguments,
                       TuiOptions& options, std::string& error);

struct TuiMessage {
    enum class Role { user, assistant, info, error };
    Role role = Role::info;
    std::string text;
};

struct TuiSession {
    std::string name;
    std::filesystem::path path;
    std::vector<TuiMessage> messages;
};

struct TuiSessionInfo {
    std::filesystem::path path;
    std::string name;
    std::uint64_t bytes = 0;
    std::filesystem::file_time_type modified{};
};

class TuiSessionStore {
public:
    explicit TuiSessionStore(std::filesystem::path data_directory);

    const std::filesystem::path& conversations_directory() const noexcept;
    std::vector<TuiSessionInfo> list(std::string& error) const;
    bool load(const std::string& name, TuiSession& session,
              std::string& error) const;
    bool save(TuiSession& session, const std::string& name,
              std::string& error) const;
    bool rename(TuiSession& session, const std::string& name,
                std::string& error) const;
    bool remove(const std::string& name, std::string& error) const;

    static std::string sanitize_name(std::string_view name);
    static std::string default_name();

private:
    std::filesystem::path resolve(const std::string& name) const;

    std::filesystem::path data_directory_;
    std::filesystem::path conversations_directory_;
};

enum class TuiCommandKind {
    none,
    help,
    exit,
    model,
    models,
    new_session,
    session,
    sessions,
    clear,
    copy,
    undo,
    redo,
    agent,
    attach,
    write,
    commands,
    history,
    stats,
    hardware,
    backend,
    settings,
    benchmark,
    cancel,
    lang,
    catalog,
    unknown,
};

struct TuiCommand {
    TuiCommandKind kind = TuiCommandKind::none;
    std::string name;
    std::vector<std::string> arguments;
    std::string error;
};

TuiCommand parse_tui_command(std::string_view line);

// Subsequence fuzzy match used by the command palette. Case-insensitive on
// ASCII; an empty query matches everything.
bool tui_fuzzy_match(std::string_view query, std::string_view text);

struct TuiSuggestion {
    std::string label;
    std::string description;
    std::string usage;
    std::string completion;
    bool submit_on_accept = false;
};

struct TuiRenderState {
    std::string version;
    std::string model;
    std::string backend;
    std::string status;
    std::string session;
    std::string model_state;
    std::string models_directory;
    std::size_t model_count = 0;
    std::size_t catalog_count = 0;
    std::string recommended_model;
    std::string working_directory;
    bool welcome = false;
    std::vector<TuiMessage> messages;
    std::vector<TuiMessage> notices;
    std::vector<std::string> status_items;
    std::string input;
    std::size_t scroll = 0;
    bool suggestions_visible = false;
    std::string suggestions_title;
    std::string suggestions_query;
    std::string suggestions_empty;
    std::vector<TuiSuggestion> suggestions;
    std::size_t suggestion_selected = 0;
    std::vector<std::string> sidebar_recent_sessions;
    std::size_t sidebar_selected = 0;
    bool sidebar_focus = false;
    bool sidebar_visible = true;
    std::string agent_mode = "Build";
    std::string spinner;
    std::vector<std::string> session_tabs;
    std::size_t active_tab = 0;
    std::vector<std::string> attached_files;
    std::size_t queued_count = 0;
    bool leader_active = false;
};

struct TuiRenderOptions {
    int width = 80;
    int height = 24;
    bool color = true;
    bool screen = false;
};

std::string render_tui_plain(const TuiRenderState& state,
                             const TuiRenderOptions& options);
std::string render_tui_screen(const TuiRenderState& state,
                              const TuiRenderOptions& options);

int run_tui(int argc, char** argv);

// Concise-by-default system prompt used when the user has not configured one.
std::string default_tui_system_prompt();

} // namespace nexus::cli
