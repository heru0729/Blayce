#include "server_settings.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <random>
#include <utility>
#include <vector>

namespace nexus::server {
namespace {

std::string trim(std::string_view value)
{
    std::size_t begin = 0;
    while (begin < value.size() &&
           std::isspace(static_cast<unsigned char>(value[begin])) != 0) {
        ++begin;
    }
    std::size_t end = value.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
        --end;
    }
    return std::string(value.substr(begin, end - begin));
}

std::map<std::string, std::string> read_entries(
    const std::filesystem::path& file)
{
    std::map<std::string, std::string> entries;
    std::ifstream input(file, std::ios::binary);
    if (!input) {
        return entries;
    }
    std::string line;
    while (std::getline(input, line)) {
        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') {
            continue;
        }
        const std::size_t separator = trimmed.find('=');
        if (separator == std::string::npos) {
            continue;
        }
        entries[trim(std::string_view(trimmed).substr(0, separator))] =
            trim(std::string_view(trimmed).substr(separator + 1));
    }
    return entries;
}

// Applies key updates to the file, preserving unrelated lines verbatim.
// An empty value removes the key's line.
bool write_entries(
    const std::filesystem::path& file,
    const std::vector<std::pair<std::string, std::string>>& updates,
    std::string& error)
{
    try {
        if (file.has_parent_path()) {
            std::filesystem::create_directories(file.parent_path());
        }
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
        if (lines.empty()) {
            lines.push_back("# NEXUS shared preferences v1");
        }
        for (const auto& [key, value] : updates) {
            bool handled = false;
            std::vector<std::string> kept;
            kept.reserve(lines.size() + 1);
            for (std::string& line : lines) {
                const std::string trimmed = trim(line);
                const std::size_t separator = trimmed.find('=');
                const bool match =
                    separator != std::string::npos &&
                    trim(std::string_view(trimmed).substr(0, separator)) ==
                        key;
                if (!match) {
                    kept.push_back(std::move(line));
                } else if (!handled && !value.empty()) {
                    kept.push_back(key + "=" + value);
                    handled = true;
                }
                // Duplicate or removed keys drop their lines.
            }
            lines = std::move(kept);
            if (!handled && !value.empty()) {
                lines.push_back(key + "=" + value);
            }
        }
        const std::filesystem::path temporary = file.string() + ".tmp";
        {
            std::ofstream output(temporary,
                                 std::ios::binary | std::ios::trunc);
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
        }
        std::error_code ec;
        std::filesystem::remove(file, ec);
        ec.clear();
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

bool parse_bool(const std::string& value, bool fallback)
{
    const std::string lowered = [&] {
        std::string result = value;
        std::transform(result.begin(), result.end(), result.begin(),
                       [](unsigned char c) {
                           return static_cast<char>(std::tolower(c));
                       });
        return result;
    }();
    if (lowered == "1" || lowered == "true" || lowered == "yes" ||
        lowered == "on") {
        return true;
    }
    if (lowered == "0" || lowered == "false" || lowered == "no" ||
        lowered == "off") {
        return false;
    }
    return fallback;
}

std::string format_hours(double hours)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%g", hours);
    return buffer;
}

// Percent-encodes everything outside [A-Za-z0-9._-] so a model file name
// can sit inside an INI key without colliding with the '=' separator.
std::string encode_key_part(std::string_view value)
{
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string result;
    for (const unsigned char character : value) {
        if (std::isalnum(character) != 0 || character == '.' ||
            character == '_' || character == '-') {
            result.push_back(static_cast<char>(character));
        } else {
            result.push_back('%');
            result.push_back(kHex[character >> 4]);
            result.push_back(kHex[character & 0x0F]);
        }
    }
    return result;
}

bool decode_key_part(std::string_view value, std::string& result)
{
    const auto hex_value = [](char character) -> int {
        if (character >= '0' && character <= '9') {
            return character - '0';
        }
        if (character >= 'A' && character <= 'F') {
            return character - 'A' + 10;
        }
        if (character >= 'a' && character <= 'f') {
            return character - 'a' + 10;
        }
        return -1;
    };
    result.clear();
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%') {
            if (i + 2 >= value.size()) {
                return false;
            }
            const int high = hex_value(value[i + 1]);
            const int low = hex_value(value[i + 2]);
            if (high < 0 || low < 0) {
                return false;
            }
            result.push_back(static_cast<char>(high * 16 + low));
            i += 2;
        } else {
            result.push_back(value[i]);
        }
    }
    return !result.empty();
}

constexpr std::string_view kModelContextPrefix = "model_context.";

} // namespace

ServerSettings load_server_settings(const std::filesystem::path& file)
{
    ServerSettings settings;
    const auto entries = read_entries(file);
    const auto find = [&](const char* key) -> const std::string* {
        const auto it = entries.find(key);
        return it == entries.end() ? nullptr : &it->second;
    };
    if (const std::string* value = find("lan_enabled")) {
        settings.lan_enabled = parse_bool(*value, false);
    }
    if (const std::string* value = find("lan_api_key")) {
        settings.lan_api_key = *value;
    }
    if (const std::string* value = find("backup_interval_hours")) {
        try {
            const double hours = std::stod(*value);
            if (hours >= 0.0 && hours <= 24.0 * 365.0) {
                settings.backup_interval_hours = hours;
            }
        } catch (const std::exception&) {
            // Keep the default on a malformed hand-edited value.
        }
    }
    if (const std::string* value = find("mcp_enabled")) {
        settings.mcp_enabled = parse_bool(*value, true);
    }
    if (const std::string* value = find("mcp_allow_chat")) {
        settings.mcp_allow_chat = parse_bool(*value, false);
    }
    return settings;
}

bool save_server_settings(const std::filesystem::path& file,
                          const ServerSettings& settings,
                          std::string& error)
{
    return write_entries(
        file,
        {{"lan_enabled", settings.lan_enabled ? "1" : "0"},
         {"lan_api_key", settings.lan_api_key},
         {"backup_interval_hours",
          format_hours(settings.backup_interval_hours)},
         {"mcp_enabled", settings.mcp_enabled ? "1" : "0"},
         {"mcp_allow_chat", settings.mcp_allow_chat ? "1" : "0"}},
        error);
}

std::map<std::string, std::uint32_t> load_model_contexts(
    const std::filesystem::path& file)
{
    std::map<std::string, std::uint32_t> contexts;
    for (const auto& [key, value] : read_entries(file)) {
        if (key.rfind(kModelContextPrefix, 0) != 0) {
            continue;
        }
        std::string model;
        if (!decode_key_part(
                std::string_view(key).substr(kModelContextPrefix.size()),
                model)) {
            continue;
        }
        try {
            const long long parsed = std::stoll(value);
            if (parsed > 0 && parsed <= 1048576) {
                contexts[model] = static_cast<std::uint32_t>(parsed);
            }
        } catch (const std::exception&) {
            continue;
        }
    }
    return contexts;
}

bool save_model_context(const std::filesystem::path& file,
                        const std::string& model_file_name,
                        std::uint32_t context_length, std::string& error)
{
    if (model_file_name.empty() || model_file_name.size() > 512) {
        error = "model file name is empty or too long";
        return false;
    }
    const std::string key =
        std::string(kModelContextPrefix) + encode_key_part(model_file_name);
    return write_entries(
        file,
        {{key, context_length == 0 ? std::string{}
                                   : std::to_string(context_length)}},
        error);
}

std::string generate_api_key()
{
    std::random_device random;
    static constexpr char kHex[] = "0123456789abcdef";
    std::string key = "nexus-";
    key.reserve(7 + 48);
    for (int i = 0; i < 24; ++i) {
        const unsigned int value = random();
        key.push_back(kHex[(value >> 4) & 0x0F]);
        key.push_back(kHex[value & 0x0F]);
    }
    return key;
}

bool is_loopback_address(std::string_view address)
{
    if (address.empty() || address == "::1" || address == "[::1]" ||
        address == "localhost") {
        return true;
    }
    // 127.0.0.0/8
    return address.rfind("127.", 0) == 0;
}

std::string iso8601_utc(std::int64_t unix_seconds)
{
    const std::time_t value = static_cast<std::time_t>(unix_seconds);
    std::tm broken{};
#if defined(_WIN32)
    gmtime_s(&broken, &value);
#else
    gmtime_r(&value, &broken);
#endif
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &broken);
    return buffer;
}

std::string iso8601_now_utc()
{
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return iso8601_utc(static_cast<std::int64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(now).count()));
}

} // namespace nexus::server
