#include "nexus/shared/preferences.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace nexus::shared {
namespace {

constexpr std::array<LanguageChoice, 8> kLanguages{{
    {ResponseLanguage::automatic, "auto", "Auto (match input)"},
    {ResponseLanguage::japanese, "ja", "Japanese (日本語)"},
    {ResponseLanguage::english, "en", "English"},
    {ResponseLanguage::korean, "ko", "Korean (한국어)"},
    {ResponseLanguage::chinese, "zh", "Chinese (中文)"},
    {ResponseLanguage::french, "fr", "French (Français)"},
    {ResponseLanguage::german, "de", "German (Deutsch)"},
    {ResponseLanguage::spanish, "es", "Spanish (Español)"},
}};

std::string lower_ascii(std::string_view text)
{
    std::string result;
    result.reserve(text.size());
    for (const char character : text) {
        const unsigned char value = static_cast<unsigned char>(character);
        if (value < 0x80) {
            result.push_back(static_cast<char>(std::tolower(value)));
        } else {
            result.push_back(character);
        }
    }
    return result;
}

std::string trim(std::string value)
{
    const auto not_space = [](unsigned char character) {
        return std::isspace(character) == 0;
    };
    value.erase(value.begin(),
                std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(),
                value.end());
    return value;
}

std::filesystem::path environment_path(const char* narrow,
                                       const wchar_t* wide)
{
#if defined(_WIN32)
    const wchar_t* value = _wgetenv(wide);
    if (value != nullptr && *value != L'\0') {
        return std::filesystem::path(value);
    }
    (void)narrow;
    return {};
#else
    const char* value = std::getenv(narrow);
    if (value != nullptr && *value != '\0') {
        return std::filesystem::path(value);
    }
    (void)wide;
    return {};
#endif
}

std::filesystem::path app_data_directory()
{
    if (const auto custom = environment_path("NEXUS_HUB_DATA_DIR",
                                             L"NEXUS_HUB_DATA_DIR");
        !custom.empty()) {
        return custom;
    }
#if defined(_WIN32)
    if (const auto local = environment_path("LOCALAPPDATA", L"LOCALAPPDATA");
        !local.empty()) {
        return local / "NEXUS";
    }
#endif
    return std::filesystem::current_path() / "NEXUS";
}

struct Phrase {
    std::string_view text;
    ResponseLanguage language;
};

const std::array<Phrase, 29>& language_phrases()
{
    static const std::array<Phrase, 29> phrases{{
        {"answer in english", ResponseLanguage::english},
        {"respond in english", ResponseLanguage::english},
        {"reply in english", ResponseLanguage::english},
        {"write in english", ResponseLanguage::english},
        {"in english please", ResponseLanguage::english},
        {"english please", ResponseLanguage::english},
        {"use english", ResponseLanguage::english},
        {"英語で", ResponseLanguage::english},
        {"answer in japanese", ResponseLanguage::japanese},
        {"respond in japanese", ResponseLanguage::japanese},
        {"reply in japanese", ResponseLanguage::japanese},
        {"日本語で", ResponseLanguage::japanese},
        {"日語で", ResponseLanguage::japanese},
        {"일본어로", ResponseLanguage::japanese},
        {"answer in korean", ResponseLanguage::korean},
        {"respond in korean", ResponseLanguage::korean},
        {"한국어로", ResponseLanguage::korean},
        {"韓国語で", ResponseLanguage::korean},
        {"answer in chinese", ResponseLanguage::chinese},
        {"respond in chinese", ResponseLanguage::chinese},
        {"用中文", ResponseLanguage::chinese},
        {"中文回答", ResponseLanguage::chinese},
        {"中国語で", ResponseLanguage::chinese},
        {"answer in french", ResponseLanguage::french},
        {"réponds en français", ResponseLanguage::french},
        {"répondez en français", ResponseLanguage::french},
        {"answer in german", ResponseLanguage::german},
        {"antworte auf deutsch", ResponseLanguage::german},
        {"responde en español", ResponseLanguage::spanish},
    }};
    return phrases;
}

} // namespace

const std::vector<LanguageChoice>& response_languages()
{
    static const std::vector<LanguageChoice> choices(kLanguages.begin(),
                                                    kLanguages.end());
    return choices;
}

std::string_view to_code(ResponseLanguage language) noexcept
{
    for (const auto& choice : kLanguages) {
        if (choice.value == language) {
            return choice.code;
        }
    }
    return "auto";
}

ResponseLanguage from_code(std::string_view code) noexcept
{
    const std::string lowered = lower_ascii(code);
    for (const auto& choice : kLanguages) {
        if (choice.code == lowered) {
            return choice.value;
        }
    }
    return ResponseLanguage::automatic;
}

std::string_view english_name(ResponseLanguage language) noexcept
{
    switch (language) {
    case ResponseLanguage::automatic: return "Auto";
    case ResponseLanguage::english: return "English";
    case ResponseLanguage::japanese: return "Japanese";
    case ResponseLanguage::korean: return "Korean";
    case ResponseLanguage::chinese: return "Chinese";
    case ResponseLanguage::french: return "French";
    case ResponseLanguage::german: return "German";
    case ResponseLanguage::spanish: return "Spanish";
    }
    return "Auto";
}

std::filesystem::path preferences_file_path()
{
    if (const auto custom = environment_path("NEXUS_SHARED_PREFERENCES",
                                             L"NEXUS_SHARED_PREFERENCES");
        !custom.empty()) {
        return custom;
    }
    return app_data_directory() / "preferences.ini";
}

Preferences load_preferences()
{
    return load_preferences_from(preferences_file_path());
}

Preferences load_preferences_from(const std::filesystem::path& file)
{
    Preferences preferences;
    std::ifstream input(file, std::ios::binary);
    if (!input) {
        return preferences;
    }
    std::string line;
    while (std::getline(input, line)) {
        line = trim(std::move(line));
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const std::size_t separator = line.find('=');
        if (separator == std::string::npos) {
            continue;
        }
        const std::string key = trim(line.substr(0, separator));
        const std::string value = trim(line.substr(separator + 1));
        if (key == "response_language") {
            preferences.response_language = from_code(value);
        } else if (key == "last_model") {
            preferences.last_model = value;
        }
    }
    return preferences;
}

bool save_preferences(const Preferences& preferences, std::string& error)
{
    return save_preferences_to(preferences_file_path(), preferences, error);
}

bool save_preferences_to(const std::filesystem::path& file,
                         const Preferences& preferences,
                         std::string& error)
{
    try {
        std::filesystem::create_directories(file.parent_path());
        std::vector<std::string> lines;
        {
            std::ifstream input(file, std::ios::binary);
            std::string line;
            while (std::getline(input, line)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                lines.push_back(std::move(line));
            }
        }
        // Keys this writer owns. Every other line (comments, unknown
        // keys, blank lines) is preserved verbatim. last_model is only
        // written when set, so saving an unrelated preference never
        // erases a remembered model the caller did not load.
        std::vector<std::pair<std::string, std::string>> entries;
        entries.emplace_back(
            "response_language",
            std::string(to_code(preferences.response_language)));
        if (!preferences.last_model.empty()) {
            entries.emplace_back("last_model", preferences.last_model);
        }
        if (lines.empty()) {
            lines.push_back("# NEXUS shared preferences v1");
        }
        for (const auto& [key, value] : entries) {
            const std::string entry = key + "=" + value;
            bool replaced = false;
            for (std::string& line : lines) {
                const std::string trimmed = trim(line);
                const std::size_t separator = trimmed.find('=');
                if (separator != std::string::npos &&
                    trim(trimmed.substr(0, separator)) == key) {
                    line = entry;
                    replaced = true;
                }
            }
            if (!replaced) {
                lines.push_back(entry);
            }
        }
        const std::filesystem::path temporary = file.string() + ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            error = "cannot open preferences file for writing";
            return false;
        }
        for (const std::string& line : lines) {
            output << line << '\n';
        }
        output.flush();
        if (!output) {
            error = "failed to write preferences";
            return false;
        }
        output.close();
        std::error_code ec;
        std::filesystem::remove(file, ec);
        std::filesystem::rename(temporary, file, ec);
        if (ec) {
            error = "failed to replace preferences file: " + ec.message();
            return false;
        }
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

ResponseLanguage detect_explicit_language(std::string_view message)
{
    const std::string lowered = lower_ascii(message);
    std::size_t best_position = std::string::npos;
    ResponseLanguage best = ResponseLanguage::automatic;
    for (const auto& phrase : language_phrases()) {
        const std::size_t position = lowered.rfind(phrase.text);
        if (position != std::string::npos &&
            (best_position == std::string::npos || position >= best_position)) {
            best_position = position;
            best = phrase.language;
        }
    }
    return best;
}

ResponseLanguage resolve_response_language(
    ResponseLanguage preferred,
    ResponseLanguage conversation_hint,
    std::string_view latest_message)
{
    if (const ResponseLanguage explicit_language =
            detect_explicit_language(latest_message);
        explicit_language != ResponseLanguage::automatic) {
        return explicit_language;
    }
    if (conversation_hint != ResponseLanguage::automatic) {
        return conversation_hint;
    }
    return preferred;
}

std::string instruction_for(ResponseLanguage language)
{
    switch (language) {
    case ResponseLanguage::automatic:
        return "Reply in the same language as the user's latest message.";
    case ResponseLanguage::english:
        return "Answer in English.";
    case ResponseLanguage::japanese:
        return "Answer in natural Japanese (日本語).";
    case ResponseLanguage::korean:
        return "Answer in natural Korean (한국어).";
    case ResponseLanguage::chinese:
        return "Answer in natural Simplified Chinese (简体中文).";
    case ResponseLanguage::french:
        return "Answer in natural French (français).";
    case ResponseLanguage::german:
        return "Answer in natural German (Deutsch).";
    case ResponseLanguage::spanish:
        return "Answer in natural Spanish (español).";
    }
    return "Reply in the same language as the user's latest message.";
}

std::string apply_language_instruction(std::string_view system_prompt,
                                       ResponseLanguage language)
{
    const std::string instruction = instruction_for(language);
    const std::string trimmed = trim(std::string(system_prompt));
    if (trimmed.empty()) {
        return instruction;
    }
    return trimmed + "\n\n" + instruction;
}

std::string format_count(std::uint64_t value)
{
    std::string digits = std::to_string(value);
    std::string result;
    result.reserve(digits.size() + digits.size() / 3);
    const std::size_t first = digits.size() % 3;
    for (std::size_t index = 0; index < digits.size(); ++index) {
        if (index != 0 && index >= first &&
            (index - first) % 3 == 0) {
            result.push_back(',');
        }
        result.push_back(digits[index]);
    }
    return result;
}

std::string format_context_meter(std::uint32_t used, std::uint32_t maximum)
{
    if (maximum == 0) {
        return "Context N/A";
    }
    const std::uint64_t percent_value =
        std::min<std::uint64_t>(100, static_cast<std::uint64_t>(used) * 100 /
                                         maximum);
    const std::uint32_t remaining = used < maximum ? maximum - used : 0;
    std::ostringstream line;
    line << "Context " << format_count(used) << " / "
         << format_count(maximum) << " tokens (" << percent_value << "%) | "
         << format_count(remaining) << " left";
    if (context_near_limit(used, maximum)) {
        line << " | near limit";
    }
    return line.str();
}

std::string format_context_compact(std::uint32_t used, std::uint32_t maximum)
{
    if (maximum == 0) {
        return "Context: N/A";
    }
    const std::uint64_t percent_value =
        std::min<std::uint64_t>(100, static_cast<std::uint64_t>(used) * 100 /
                                         maximum);
    std::ostringstream line;
    line << "Context: " << format_count(used) << "/"
         << format_count(maximum) << " (" << percent_value << "%)";
    return line.str();
}

bool context_near_limit(std::uint32_t used, std::uint32_t maximum)
{
    if (maximum == 0) {
        return false;
    }
    return static_cast<std::uint64_t>(used) * 10 >=
           static_cast<std::uint64_t>(maximum) * 9;
}

} // namespace nexus::shared
