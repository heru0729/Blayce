#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::shared {

// Preferred answer language. This is intentionally separate from the CLI UI
// language: a user can run the English UI and still prefer Japanese answers.
enum class ResponseLanguage {
    automatic = 0,
    english,
    japanese,
    korean,
    chinese,
    french,
    german,
    spanish,
};

struct LanguageChoice {
    ResponseLanguage value = ResponseLanguage::automatic;
    std::string_view code;
    std::string_view label;
};

// Ordered for pickers; every entry is implemented by instruction injection.
const std::vector<LanguageChoice>& response_languages();

std::string_view to_code(ResponseLanguage language) noexcept;
ResponseLanguage from_code(std::string_view code) noexcept;
std::string_view english_name(ResponseLanguage language) noexcept;

struct Preferences {
    ResponseLanguage response_language = ResponseLanguage::automatic;
    // Path of the model most recently loaded successfully, remembered so
    // the server can reopen it when started without --model. Empty means
    // no model has been recorded yet. Stored as the `last_model` key.
    std::string last_model;
};

// Shared across the GUI server and the administrator commands so both read
// one value instead of keeping separate copies.
std::filesystem::path preferences_file_path();
Preferences load_preferences();
Preferences load_preferences_from(const std::filesystem::path& file);
bool save_preferences(const Preferences& preferences, std::string& error);
bool save_preferences_to(const std::filesystem::path& file,
                         const Preferences& preferences,
                         std::string& error);

// Returns automatic when the message contains no explicit language request.
// Only instruction-shaped phrases are accepted ("answer in English",
// "日本語で"), so "I am learning English" does not change the reply language.
ResponseLanguage detect_explicit_language(std::string_view message);

// Priority: explicit request in the latest message, an earlier explicit
// request in this conversation, the saved preference, then automatic (follow
// the language of the latest message).
ResponseLanguage resolve_response_language(
    ResponseLanguage preferred,
    ResponseLanguage conversation_hint,
    std::string_view latest_message);

std::string instruction_for(ResponseLanguage language);
std::string apply_language_instruction(std::string_view system_prompt,
                                       ResponseLanguage language);

std::string format_count(std::uint64_t value);
// Exact measured values only: callers must pass token counts from the Runtime.
// maximum == 0 renders N/A instead of inventing a limit.
std::string format_context_meter(std::uint32_t used, std::uint32_t maximum);
std::string format_context_compact(std::uint32_t used, std::uint32_t maximum);
bool context_near_limit(std::uint32_t used, std::uint32_t maximum);

} // namespace nexus::shared
