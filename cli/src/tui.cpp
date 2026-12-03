#include "tui.h"

#include "nexus/runtime/benchmark.h"
#include "nexus/runtime/backends.h"
#include "nexus/runtime/chat_template.h"
#include "nexus/runtime/cpu.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/path.h"
#include "nexus/runtime/system.h"
#include "nexus/runtime/vulkan.h"
#include "nexus/runtime/version.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <io.h>
#else
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using namespace nexus::runtime;

namespace nexus::cli {
namespace {

constexpr std::string_view kTuiVersion = "1.0";

std::string trim(std::string value)
{
    while (!value.empty() &&
           (value.back() == '\r' || value.back() == '\n' ||
            value.back() == ' ' || value.back() == '\t')) {
        value.pop_back();
    }
    std::size_t start = 0;
    while (start < value.size() &&
           (value[start] == ' ' || value[start] == '\t')) {
        ++start;
    }
    return value.substr(start);
}

std::string lower_ascii(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return value;
}

std::string human_bytes(std::uint64_t bytes)
{
    constexpr double kKB = 1024.0;
    constexpr double kMB = kKB * 1024.0;
    constexpr double kGB = kMB * 1024.0;
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2);
    if (static_cast<double>(bytes) >= kGB) {
        stream << static_cast<double>(bytes) / kGB << " GiB";
    } else if (static_cast<double>(bytes) >= kMB) {
        stream << static_cast<double>(bytes) / kMB << " MiB";
    } else if (static_cast<double>(bytes) >= kKB) {
        stream << static_cast<double>(bytes) / kKB << " KiB";
    } else {
        stream << bytes << " B";
    }
    return stream.str();
}

fs::path environment_path(const char* name)
{
#if defined(_WIN32)
    const std::wstring wide_name(name, name + std::char_traits<char>::length(name));
    const DWORD length = GetEnvironmentVariableW(wide_name.c_str(), nullptr, 0);
    if (length == 0) {
        return {};
    }
    std::wstring value(length, L'\0');
    const DWORD written =
        GetEnvironmentVariableW(wide_name.c_str(), value.data(), length);
    if (written == 0 || written >= length) {
        return {};
    }
    value.resize(written);
    return fs::path(value);
#else
    if (const char* value = std::getenv(name); value != nullptr &&
        *value != '\0') {
        return fs::path(value);
    }
    return {};
#endif
}

fs::path default_data_directory()
{
    if (const auto custom = environment_path("NEXUS_HUB_DATA_DIR");
        !custom.empty()) {
        return custom;
    }
#if defined(_WIN32)
    if (const auto local = environment_path("LOCALAPPDATA"); !local.empty()) {
        return local / "NEXUS";
    }
#else
    if (const auto local = environment_path("XDG_DATA_HOME"); !local.empty()) {
        return local / "nexus";
    }
    if (const auto home = environment_path("HOME"); !home.empty()) {
        return home / ".local" / "share" / "nexus";
    }
#endif
    return fs::current_path() / "NEXUS";
}

std::string now_stamp()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t value = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &value);
#else
    localtime_r(&value, &local);
#endif
    std::ostringstream stream;
    stream << std::put_time(&local, "%Y%m%d-%H%M%S");
    return stream.str();
}

std::string now_display()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t value = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &value);
#else
    localtime_r(&value, &local);
#endif
    std::ostringstream stream;
    stream << std::put_time(&local, "%Y-%m-%d %H:%M");
    return stream.str();
}

[[maybe_unused]] std::string utf8_from_wide(std::wstring_view text)
{
#if defined(_WIN32)
    if (text.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
        static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
                        static_cast<int>(text.size()), result.data(), length,
                        nullptr, nullptr);
    return result;
#else
    return std::string(text.begin(), text.end());
#endif
}

int codepoint_width(std::uint32_t codepoint)
{
    if (codepoint == 0 || codepoint == '\n' || codepoint == '\r') {
        return 0;
    }
    if (codepoint < 32 || (codepoint >= 0x7f && codepoint < 0xa0)) {
        return 0;
    }
    if (codepoint >= 0x1100 &&
        (codepoint <= 0x115f || codepoint == 0x2329 || codepoint == 0x232a ||
         (codepoint >= 0x2e80 && codepoint <= 0xa4cf) ||
         (codepoint >= 0xac00 && codepoint <= 0xd7a3) ||
         (codepoint >= 0xf900 && codepoint <= 0xfaff) ||
         (codepoint >= 0xfe10 && codepoint <= 0xfe19) ||
         (codepoint >= 0xfe30 && codepoint <= 0xfe6f) ||
         (codepoint >= 0xff00 && codepoint <= 0xff60) ||
         (codepoint >= 0xffe0 && codepoint <= 0xffe6) ||
         (codepoint >= 0x1f300 && codepoint <= 0x1faff))) {
        return 2;
    }
    return 1;
}

std::vector<std::uint32_t> decode_utf8(std::string_view text)
{
    std::vector<std::uint32_t> values;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char first = static_cast<unsigned char>(text[i]);
        std::uint32_t value = 0;
        std::size_t length = 0;
        if (first < 0x80) {
            value = first;
            length = 1;
        } else if ((first & 0xe0) == 0xc0) {
            value = first & 0x1f;
            length = 2;
        } else if ((first & 0xf0) == 0xe0) {
            value = first & 0x0f;
            length = 3;
        } else if ((first & 0xf8) == 0xf0) {
            value = first & 0x07;
            length = 4;
        } else {
            values.push_back(0xfffd);
            ++i;
            continue;
        }
        if (i + length > text.size()) {
            values.push_back(0xfffd);
            break;
        }
        bool valid = true;
        for (std::size_t j = 1; j < length; ++j) {
            const unsigned char next = static_cast<unsigned char>(text[i + j]);
            if ((next & 0xc0) != 0x80) {
                valid = false;
                break;
            }
            value = (value << 6) | (next & 0x3f);
        }
        if (!valid) {
            values.push_back(0xfffd);
            ++i;
            continue;
        }
        values.push_back(value);
        i += length;
    }
    return values;
}

int display_width(std::string_view text)
{
    int width = 0;
    for (const std::uint32_t codepoint : decode_utf8(text)) {
        width += codepoint_width(codepoint);
    }
    return width;
}

std::string truncate_width(std::string_view text, int max_width)
{
    if (max_width <= 0) {
        return {};
    }
    std::string result;
    int width = 0;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char first = static_cast<unsigned char>(text[i]);
        std::size_t length = 1;
        if ((first & 0xe0) == 0xc0) {
            length = 2;
        } else if ((first & 0xf0) == 0xe0) {
            length = 3;
        } else if ((first & 0xf8) == 0xf0) {
            length = 4;
        }
        const std::string_view unit = text.substr(i, length);
        const int unit_width = display_width(unit);
        if (width + unit_width > max_width) {
            break;
        }
        result.append(unit);
        width += unit_width;
        i += length;
    }
    return result;
}

std::vector<std::string> wrap_line(std::string_view text, int width)
{
    std::vector<std::string> lines;
    if (width <= 1) {
        lines.emplace_back(text);
        return lines;
    }
    std::string current;
    for (const std::uint32_t codepoint : decode_utf8(text)) {
        std::string unit;
        if (codepoint < 0x80) {
            unit.push_back(static_cast<char>(codepoint));
        } else if (codepoint < 0x800) {
            unit.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
            unit.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        } else if (codepoint < 0x10000) {
            unit.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
            unit.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
            unit.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        } else {
            unit.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
            unit.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
            unit.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
            unit.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        }
        if (codepoint == '\n') {
            lines.push_back(current);
            current.clear();
            continue;
        }
        if (display_width(current) + codepoint_width(codepoint) > width &&
            !current.empty()) {
            lines.push_back(current);
            current.clear();
        }
        current += unit;
    }
    lines.push_back(current);
    return lines;
}

std::string strip_inline_markdown(std::string line)
{
    std::string result;
    for (std::size_t i = 0; i < line.size();) {
        if (line.compare(i, 2, "**") == 0) {
            i += 2;
            continue;
        }
        if (line.compare(i, 2, "__") == 0) {
            i += 2;
            continue;
        }
        result.push_back(line[i]);
        ++i;
    }
    return result;
}

std::vector<std::string> render_message_lines(const TuiMessage& message,
                                               int width)
{
    std::string prefix;
    switch (message.role) {
    case TuiMessage::Role::user: prefix = "You> "; break;
    case TuiMessage::Role::assistant: prefix = "NEXUS> "; break;
    case TuiMessage::Role::error: prefix = "[error] "; break;
    case TuiMessage::Role::info: prefix = "[i] "; break;
    }
    const int content_width = std::max(8, width - display_width(prefix));
    std::vector<std::string> output;
    bool code_block = false;
    std::istringstream input(message.text);
    std::string line;
    bool first = true;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.rfind("```", 0) == 0) {
            code_block = !code_block;
            output.push_back(prefix + "```");
            first = false;
            continue;
        }
        std::string rendered = code_block ? line : strip_inline_markdown(line);
        const std::string body_prefix = first ? prefix : std::string(
            display_width(prefix), ' ');
        const std::string code_prefix = code_block ? "  | " : "";
        const auto wrapped = wrap_line(code_prefix + rendered,
                                       first ? content_width
                                             : width - display_width(body_prefix));
        for (std::size_t i = 0; i < wrapped.size(); ++i) {
            output.push_back((i == 0 ? body_prefix : std::string(
                                  display_width(prefix), ' ')) + wrapped[i]);
        }
        first = false;
    }
    if (message.text.empty()) {
        output.push_back(prefix);
    } else if (!message.text.empty() && message.text.back() == '\n') {
        output.push_back(std::string(display_width(prefix), ' '));
    }
    return output;
}

std::string render_plain_state(const TuiRenderState& state,
                               const TuiRenderOptions& options)
{
    std::ostringstream output;
    output << "NEXUS " << state.version << " TUI\n";
    output << "model: " << (state.model.empty() ? "none" : state.model) << '\n';
    output << "backend: " << (state.backend.empty() ? "N/A" : state.backend)
           << '\n';
    output << "status: " << state.status << "\n\n";
    for (const TuiMessage& message : state.messages) {
        for (const std::string& line :
             render_message_lines(message, std::max(20, options.width))) {
            output << line << '\n';
        }
    }
    if (!state.status_items.empty()) {
        output << '\n';
        for (std::size_t i = 0; i < state.status_items.size(); ++i) {
            if (i != 0) {
                output << " | ";
            }
            output << state.status_items[i];
        }
        output << '\n';
    }
    output << "> " << state.input;
    if (options.screen) {
        output << '\n';
    }
    return output.str();
}

std::string render_screen_state(const TuiRenderState& state,
                                const TuiRenderOptions& options)
{
    if (!options.screen) {
        return render_plain_state(state, options);
    }
    const int width = std::max(20, options.width);
    const int height = std::max(10, options.height);
    std::vector<std::string> chat;
    for (const TuiMessage& message : state.messages) {
        const auto lines = render_message_lines(message, width);
        chat.insert(chat.end(), lines.begin(), lines.end());
    }
    const int chat_height = std::max(1, height - 6);
    std::size_t first = 0;
    if (chat.size() > static_cast<std::size_t>(chat_height)) {
        const std::size_t bottom =
            chat.size() - static_cast<std::size_t>(chat_height);
        const std::size_t offset = std::min(state.scroll, bottom);
        first = bottom - offset;
    }
    std::ostringstream output;
    const auto color = [&](std::string_view code) {
        if (options.color) {
            output << code;
        }
    };
    output << "\x1b[H\x1b[2J";
    color("\x1b[1;36m");
    output << "NEXUS " << state.version << " TUI";
    color("\x1b[0m");
    output << "  model: " << (state.model.empty() ? "none" : state.model)
           << "  backend: " << (state.backend.empty() ? "N/A" : state.backend)
           << "\r\n";
    color("\x1b[90m");
    output << std::string(static_cast<std::size_t>(width), '-') << "\r\n";
    color("\x1b[0m");
    for (int i = 0; i < chat_height; ++i) {
        const std::size_t index = first + static_cast<std::size_t>(i);
        if (index < chat.size()) {
            const std::string& line = chat[index];
            if (line.rfind("You> ", 0) == 0) {
                color("\x1b[36m");
            } else if (line.rfind("NEXUS> ", 0) == 0) {
                color("\x1b[32m");
            } else if (line.rfind("[error]", 0) == 0) {
                color("\x1b[31m");
            } else if (line.rfind("[i]", 0) == 0) {
                color("\x1b[90m");
            }
            output << truncate_width(line, width);
            color("\x1b[0m");
        }
        output << "\x1b[K\r\n";
    }
    color("\x1b[34m");
    output << "> ";
    color("\x1b[0m");
    output << truncate_width(state.input, width - 2) << "\x1b[K\r\n";
    std::ostringstream status;
    for (std::size_t i = 0; i < state.status_items.size(); ++i) {
        if (i != 0) {
            status << " | ";
        }
        status << state.status_items[i];
    }
    if (options.color) {
        output << "\x1b[7m";
    }
    output << truncate_width(status.str(), width);
    if (options.color) {
        output << "\x1b[0m";
    }
    output << "\x1b[K";
    return output.str();
}

} // namespace

bool parse_tui_options(const std::vector<std::string>& arguments,
                       TuiOptions& options, std::string& error)
{
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const std::string& argument = arguments[i];
        const auto value = [&](const char* name) -> std::string {
            if (i + 1 >= arguments.size()) {
                throw std::invalid_argument(std::string(name) +
                                            " requires a value");
            }
            return arguments[++i];
        };
        try {
            if (argument == "--help" || argument == "-h") {
                options.help = true;
            } else if (argument == "--plain") {
                options.plain = true;
            } else if (argument == "--no-color") {
                options.no_color = true;
            } else if (argument == "--model") {
                options.model = value("--model");
            } else if (argument == "--data-dir") {
                options.data_directory = fs::path(value("--data-dir"));
            } else if (argument == "--models-dir") {
                options.models_directory = fs::path(value("--models-dir"));
            } else if (argument == "--backend") {
                const std::string backend = value("--backend");
                if (backend == "auto" || backend == "automatic") {
                    options.backend = BackendPreference::automatic;
                } else if (backend == "cpu") {
                    options.backend = BackendPreference::cpu;
                } else if (backend == "vulkan" || backend == "gpu") {
                    options.backend = BackendPreference::vulkan;
                } else {
                    throw std::invalid_argument(
                        "backend must be auto, cpu, or vulkan");
                }
            } else if (argument == "--threads") {
                options.threads = static_cast<std::size_t>(
                    std::stoul(value("--threads")));
            } else if (argument == "--context") {
                options.context_length = static_cast<std::uint32_t>(
                    std::stoul(value("--context")));
            } else if (argument == "--max-tokens") {
                options.max_new_tokens = static_cast<std::uint32_t>(
                    std::stoul(value("--max-tokens")));
            } else if (argument == "--width") {
                options.width = std::stoi(value("--width"));
            } else if (argument == "--height") {
                options.height = std::stoi(value("--height"));
            } else if (argument == "--cancel-after-first-token") {
                options.cancel_after_first_token = true;
            } else {
                error = "unknown TUI option: " + argument;
                return false;
            }
        } catch (const std::exception& exception) {
            error = exception.what();
            return false;
        }
    }
    return true;
}

TuiSessionStore::TuiSessionStore(fs::path data_directory)
    : data_directory_(std::move(data_directory))
    , conversations_directory_(data_directory_ / "conversations")
{
}

const fs::path& TuiSessionStore::conversations_directory() const noexcept
{
    return conversations_directory_;
}

std::string TuiSessionStore::sanitize_name(std::string_view name)
{
    std::string result;
    for (const char character : name) {
        const unsigned char value = static_cast<unsigned char>(character);
        if (value < 32 || character == '<' || character == '>' ||
            character == ':' || character == '"' || character == '/' ||
            character == '\\' || character == '|' || character == '?' ||
            character == '*') {
            result.push_back('-');
        } else {
            result.push_back(character);
        }
    }
    while (!result.empty() &&
           (result.back() == ' ' || result.back() == '.')) {
        result.pop_back();
    }
    if (result.empty()) {
        result = "session";
    }
    if (result.size() > 80) {
        result.resize(80);
    }
    return result;
}

std::string TuiSessionStore::default_name()
{
    return "session-" + now_stamp();
}

fs::path TuiSessionStore::resolve(const std::string& name) const
{
    std::string clean = sanitize_name(name.empty() ? default_name() : name);
    if (clean.size() < 4 || clean.substr(clean.size() - 4) != ".txt") {
        clean += ".txt";
    }
    return conversations_directory_ / path_from_utf8(clean);
}

std::vector<TuiSessionInfo> TuiSessionStore::list(std::string& error) const
{
    std::vector<TuiSessionInfo> result;
    std::error_code ec;
    if (!fs::exists(conversations_directory_, ec)) {
        return result;
    }
    for (const auto& entry :
         fs::directory_iterator(conversations_directory_, ec)) {
        if (ec) {
            error = ec.message();
            break;
        }
        if (!entry.is_regular_file(ec) ||
            entry.path().extension() != L".txt") {
            continue;
        }
        TuiSessionInfo info;
        info.path = entry.path();
        info.name = path_to_utf8(entry.path().filename());
        info.bytes = fs::file_size(entry.path(), ec);
        info.modified = fs::last_write_time(entry.path(), ec);
        result.push_back(std::move(info));
    }
    std::sort(result.begin(), result.end(),
              [](const TuiSessionInfo& left, const TuiSessionInfo& right) {
                  return left.modified > right.modified;
              });
    return result;
}

bool TuiSessionStore::load(const std::string& name, TuiSession& session,
                           std::string& error) const
{
    const fs::path file = resolve(name);
    std::ifstream input(file, std::ios::binary);
    if (!input) {
        error = "cannot open session: " + path_to_utf8(file);
        return false;
    }
    session = TuiSession{};
    session.path = file;
    session.name = path_to_utf8(file.filename());
    std::string line;
    TuiMessage* current = nullptr;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.rfind("# name:", 0) == 0) {
            session.name = trim(line.substr(7));
            continue;
        }
        if (!line.empty() && line[0] == '#') {
            continue;
        }
        if (line.rfind("You: ", 0) == 0) {
            session.messages.push_back(
                {TuiMessage::Role::user, line.substr(5)});
            current = &session.messages.back();
        } else if (line.rfind("NEXUS: ", 0) == 0) {
            session.messages.push_back(
                {TuiMessage::Role::assistant, line.substr(7)});
            current = &session.messages.back();
        } else if (line.rfind("Assistant: ", 0) == 0) {
            session.messages.push_back(
                {TuiMessage::Role::assistant, line.substr(11)});
            current = &session.messages.back();
        } else if (current != nullptr) {
            current->text += "\n";
            current->text += line;
        } else if (!trim(line).empty()) {
            session.messages.push_back(
                {TuiMessage::Role::info, line});
        }
    }
    return true;
}

bool TuiSessionStore::save(TuiSession& session, const std::string& name,
                           std::string& error) const
{
    std::error_code ec;
    fs::create_directories(conversations_directory_, ec);
    if (ec) {
        error = "cannot create conversations directory: " + ec.message();
        return false;
    }
    std::string chosen = name;
    if (chosen.empty()) {
        chosen = session.name;
        if (chosen.size() > 4 &&
            chosen.substr(chosen.size() - 4) == ".txt") {
            chosen.resize(chosen.size() - 4);
        }
        if (chosen.empty()) {
            chosen = default_name();
        }
    }
    const fs::path file = resolve(chosen);
    std::ostringstream output;
    output << "# NEXUS TUI session\n"
           << "# name: " << sanitize_name(chosen) << "\n"
           << "# created: " << now_display() << "\n";
    for (const TuiMessage& message : session.messages) {
        if (message.role == TuiMessage::Role::user) {
            output << "You: " << message.text << "\n";
        } else if (message.role == TuiMessage::Role::assistant) {
            output << "NEXUS: " << message.text << "\n";
        }
    }
    const std::string content = output.str();
    fs::path temporary = file; temporary += ".tmp";
    {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        if (!stream) {
            error = "cannot write session: " + path_to_utf8(file);
            return false;
        }
        stream.write(content.data(),
                     static_cast<std::streamsize>(content.size()));
        stream.flush();
        if (!stream) {
            error = "cannot write session: " + path_to_utf8(file);
            return false;
        }
    }
    fs::remove(file, ec);
    fs::rename(temporary, file, ec);
    if (ec) {
        error = "cannot replace session: " + ec.message();
        return false;
    }
    const fs::path last = conversations_directory_ / "last-chat.txt";
    fs::remove(last, ec);
    fs::copy_file(file, last, fs::copy_options::overwrite_existing, ec);
    session.path = file;
    session.name = path_to_utf8(file.filename());
    return true;
}

bool TuiSessionStore::rename(TuiSession& session, const std::string& name,
                             std::string& error) const
{
    if (session.path.empty()) {
        return save(session, name, error);
    }
    const fs::path destination = resolve(name);
    std::error_code ec;
    fs::rename(session.path, destination, ec);
    if (ec) {
        error = "cannot rename session: " + ec.message();
        return false;
    }
    session.path = destination;
    session.name = path_to_utf8(destination.filename());
    return true;
}

bool TuiSessionStore::remove(const std::string& name, std::string& error) const
{
    const fs::path file = resolve(name);
    std::error_code ec;
    if (!fs::remove(file, ec) || ec) {
        error = ec ? ec.message() : "session not found";
        return false;
    }
    return true;
}

TuiCommand parse_tui_command(std::string_view line)
{
    TuiCommand command;
    const std::string trimmed = trim(std::string(line));
    if (trimmed.empty() || trimmed[0] != '/') {
        return command;
    }
    std::vector<std::string> words;
    std::string word;
    bool quoted = false;
    for (const char character : trimmed) {
        if (character == '"') {
            quoted = !quoted;
            continue;
        }
        if (!quoted && (character == ' ' || character == '\t')) {
            if (!word.empty()) {
                words.push_back(word);
                word.clear();
            }
            continue;
        }
        word.push_back(character);
    }
    if (!word.empty()) {
        words.push_back(word);
    }
    if (words.empty()) {
        command.error = "empty command";
        return command;
    }
    command.name = words[0];
    words.erase(words.begin());
    command.arguments = std::move(words);
    const std::string name = lower_ascii(command.name);
    if (name == "/help") {
        command.kind = TuiCommandKind::help;
    } else if (name == "/exit" || name == "/quit") {
        command.kind = TuiCommandKind::exit;
    } else if (name == "/model") {
        command.kind = TuiCommandKind::model;
    } else if (name == "/models") {
        command.kind = TuiCommandKind::models;
    } else if (name == "/session") {
        command.kind = TuiCommandKind::session;
    } else if (name == "/sessions") {
        command.kind = TuiCommandKind::sessions;
    } else if (name == "/clear") {
        command.kind = TuiCommandKind::clear;
    } else if (name == "/history") {
        command.kind = TuiCommandKind::history;
    } else if (name == "/stats") {
        command.kind = TuiCommandKind::stats;
    } else if (name == "/hardware") {
        command.kind = TuiCommandKind::hardware;
    } else if (name == "/backend") {
        command.kind = TuiCommandKind::backend;
    } else if (name == "/settings") {
        command.kind = TuiCommandKind::settings;
    } else if (name == "/benchmark") {
        command.kind = TuiCommandKind::benchmark;
    } else if (name == "/cancel") {
        command.kind = TuiCommandKind::cancel;
    } else {
        command.kind = TuiCommandKind::unknown;
        command.error = "unknown command; run /help";
    }
    return command;
}

std::string render_tui_plain(const TuiRenderState& state,
                             const TuiRenderOptions& options)
{
    return render_plain_state(state, options);
}

std::string render_tui_screen(const TuiRenderState& state,
                              const TuiRenderOptions& options)
{
    return render_screen_state(state, options);
}

namespace {

struct KeyEvent {
    enum class Type {
        none,
        character,
        enter,
        shift_enter,
        backspace,
        delete_key,
        left,
        right,
        up,
        down,
        home,
        end,
        page_up,
        page_down,
        tab,
        escape,
        ctrl_c,
        ctrl_d,
        ctrl_l,
        ctrl_j,
        resize,
    };
    Type type = Type::none;
    std::string text;
};

class Terminal {
public:
    Terminal() = default;
    ~Terminal() { restore(); }

    bool initialize(bool plain)
    {
        if (plain) {
            return false;
        }
#if defined(_WIN32)
        input_ = GetStdHandle(STD_INPUT_HANDLE);
        output_ = GetStdHandle(STD_OUTPUT_HANDLE);
        if (input_ == INVALID_HANDLE_VALUE ||
            output_ == INVALID_HANDLE_VALUE) {
            return false;
        }
        if (!GetConsoleMode(input_, &old_input_mode_) ||
            !GetConsoleMode(output_, &old_output_mode_)) {
            return false;
        }
        DWORD input_mode = ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT |
                           ENABLE_VIRTUAL_TERMINAL_INPUT;
        DWORD output_mode = old_output_mode_ |
                            ENABLE_PROCESSED_OUTPUT |
                            ENABLE_WRAP_AT_EOL_OUTPUT |
                            ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (!SetConsoleMode(input_, input_mode)) {
            return false;
        }
        if (!SetConsoleMode(output_, output_mode)) {
            SetConsoleMode(input_, old_input_mode_);
            return false;
        }
        interactive_ = true;
        ansi_ = true;
        return true;
#else
        if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
            return false;
        }
        if (tcgetattr(STDIN_FILENO, &old_termios_) != 0) {
            return false;
        }
        termios raw = old_termios_;
        cfmakeraw(&raw);
        raw.c_oflag |= OPOST | ONLCR;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) {
            return false;
        }
        interactive_ = true;
        const char* term = std::getenv("TERM");
        ansi_ = term == nullptr || std::string(term) != "dumb";
        return interactive_ && ansi_;
#endif
    }

    void restore()
    {
        if (!interactive_) {
            return;
        }
#if defined(_WIN32)
        SetConsoleMode(input_, old_input_mode_);
        SetConsoleMode(output_, old_output_mode_);
#else
        tcsetattr(STDIN_FILENO, TCSANOW, &old_termios_);
#endif
        interactive_ = false;
    }

    bool interactive() const noexcept { return interactive_; }
    bool ansi() const noexcept { return ansi_; }

    void write(std::string_view text)
    {
        std::cout.write(text.data(), static_cast<std::streamsize>(text.size()));
        std::cout.flush();
    }

    void alternate_screen(bool enable)
    {
        write(enable ? "\x1b[?1049h\x1b[?25l" : "\x1b[?25h\x1b[?1049l");
    }

    void clear_screen() { write("\x1b[2J\x1b[H"); }

    int width() const
    {
#if defined(_WIN32)
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if (GetConsoleScreenBufferInfo(output_, &info)) {
            return std::max(20, static_cast<int>(info.srWindow.Right -
                                                 info.srWindow.Left + 1));
        }
#else
        winsize size{};
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 &&
            size.ws_col != 0) {
            return std::max(20, static_cast<int>(size.ws_col));
        }
#endif
        if (const char* columns = std::getenv("COLUMNS");
            columns != nullptr) {
            try {
                return std::max(20, std::stoi(columns));
            } catch (...) {
            }
        }
        return 80;
    }

    int height() const
    {
#if defined(_WIN32)
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if (GetConsoleScreenBufferInfo(output_, &info)) {
            return std::max(10, static_cast<int>(info.srWindow.Bottom -
                                                 info.srWindow.Top + 1));
        }
#else
        winsize size{};
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 &&
            size.ws_row != 0) {
            return std::max(10, static_cast<int>(size.ws_row));
        }
#endif
        if (const char* lines = std::getenv("LINES"); lines != nullptr) {
            try {
                return std::max(10, std::stoi(lines));
            } catch (...) {
            }
        }
        return 24;
    }

    KeyEvent read_key(int timeout_ms)
    {
#if defined(_WIN32)
        return read_key_windows(timeout_ms);
#else
        return read_key_posix(timeout_ms);
#endif
    }

private:
#if defined(_WIN32)
    KeyEvent read_key_windows(int timeout_ms)
    {
        if (!pending_keys_.empty()) {
            KeyEvent event = std::move(pending_keys_.front());
            pending_keys_.pop_front();
            return event;
        }
        const DWORD wait = WaitForSingleObject(input_,
                                               static_cast<DWORD>(timeout_ms));
        if (wait != WAIT_OBJECT_0) {
            return {};
        }
        INPUT_RECORD records[32]{};
        DWORD count = 0;
        if (!ReadConsoleInputW(input_, records,
                               static_cast<DWORD>(std::size(records)),
                               &count)) {
            return {};
        }
        for (DWORD i = 0; i < count; ++i) {
            const INPUT_RECORD& record = records[i];
            if (record.EventType == WINDOW_BUFFER_SIZE_EVENT) {
                pending_keys_.push_back(
                    {KeyEvent::Type::resize, {}});
                continue;
            }
            if (record.EventType != KEY_EVENT ||
                !record.Event.KeyEvent.bKeyDown) {
                continue;
            }
            const KEY_EVENT_RECORD& key = record.Event.KeyEvent;
            const DWORD control = key.dwControlKeyState;
            const bool ctrl = (control & (LEFT_CTRL_PRESSED |
                                          RIGHT_CTRL_PRESSED)) != 0;
            const bool shift = (control & SHIFT_PRESSED) != 0;
            const wchar_t character = key.uChar.UnicodeChar;
            KeyEvent event;
            if (ctrl && (key.wVirtualKeyCode == 'C' || character == 3)) {
                event.type = KeyEvent::Type::ctrl_c;
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'D' || character == 4)) {
                event.type = KeyEvent::Type::ctrl_d;
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'L' || character == 12)) {
                event.type = KeyEvent::Type::ctrl_l;
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'J' || character == 10)) {
                event.type = KeyEvent::Type::ctrl_j;
            } else {
                switch (key.wVirtualKeyCode) {
                case VK_RETURN:
                    event.type = shift ? KeyEvent::Type::shift_enter
                                       : KeyEvent::Type::enter;
                    break;
                case VK_BACK:
                    event.type = KeyEvent::Type::backspace;
                    break;
                case VK_DELETE:
                    event.type = KeyEvent::Type::delete_key;
                    break;
                case VK_LEFT:
                    event.type = KeyEvent::Type::left;
                    break;
                case VK_RIGHT:
                    event.type = KeyEvent::Type::right;
                    break;
                case VK_UP:
                    event.type = KeyEvent::Type::up;
                    break;
                case VK_DOWN:
                    event.type = KeyEvent::Type::down;
                    break;
                case VK_HOME:
                    event.type = KeyEvent::Type::home;
                    break;
                case VK_END:
                    event.type = KeyEvent::Type::end;
                    break;
                case VK_PRIOR:
                    event.type = KeyEvent::Type::page_up;
                    break;
                case VK_NEXT:
                    event.type = KeyEvent::Type::page_down;
                    break;
                case VK_TAB:
                    event.type = KeyEvent::Type::tab;
                    break;
                case VK_ESCAPE:
                    event.type = KeyEvent::Type::escape;
                    break;
                default:
                    if (character == 13) {
                        event.type = shift ? KeyEvent::Type::shift_enter
                                           : KeyEvent::Type::enter;
                    } else if (character == 8 || character == 127) {
                        event.type = KeyEvent::Type::backspace;
                    } else if (character == 9) {
                        event.type = KeyEvent::Type::tab;
                    } else if (character == 27) {
                        event.type = KeyEvent::Type::escape;
                    } else if (character >= 32) {
                        wchar_t wide[2]{character, 0};
                        if (character >= 0xd800 && character <= 0xdbff) {
                            pending_high_ = character;
                            continue;
                        }
                        if (character >= 0xdc00 && character <= 0xdfff &&
                            pending_high_ != 0) {
                            wide[0] = static_cast<wchar_t>(pending_high_);
                            wide[1] = character;
                            pending_high_ = 0;
                        }
                        event.type = KeyEvent::Type::character;
                        event.text = utf8_from_wide(wide);
                    }
                    break;
                }
            }
            if (event.type != KeyEvent::Type::none) {
                pending_keys_.push_back(std::move(event));
            }
        }
        if (pending_keys_.empty()) {
            return {};
        }
        KeyEvent event = std::move(pending_keys_.front());
        pending_keys_.pop_front();
        return event;
    }

    HANDLE input_ = INVALID_HANDLE_VALUE;
    HANDLE output_ = INVALID_HANDLE_VALUE;
    DWORD old_input_mode_ = 0;
    DWORD old_output_mode_ = 0;
    wchar_t pending_high_ = 0;
    std::deque<KeyEvent> pending_keys_;
#else
    KeyEvent read_key_posix(int timeout_ms)
    {
        fd_set read_set;
        FD_ZERO(&read_set);
        FD_SET(STDIN_FILENO, &read_set);
        timeval timeout{timeout_ms / 1000, (timeout_ms % 1000) * 1000};
        const int ready = select(STDIN_FILENO + 1, &read_set, nullptr,
                                 nullptr, &timeout);
        if (ready <= 0) {
            return {};
        }
        unsigned char byte = 0;
        if (read(STDIN_FILENO, &byte, 1) != 1) {
            return {};
        }
        if (byte == 3) return {KeyEvent::Type::ctrl_c, {}};
        if (byte == 4) return {KeyEvent::Type::ctrl_d, {}};
        if (byte == 12) return {KeyEvent::Type::ctrl_l, {}};
        if (byte == 10) return {KeyEvent::Type::ctrl_j, {}};
        if (byte == 9) return {KeyEvent::Type::tab, {}};
        if (byte == 127 || byte == 8) return {KeyEvent::Type::backspace, {}};
        if (byte == '\r') return {KeyEvent::Type::enter, {}};
        if (byte == 27) {
            const auto second = read_byte(10);
            if (!second.has_value() || *second != '[') {
                return {KeyEvent::Type::escape, {}};
            }
            const auto third = read_byte(10);
            if (!third.has_value()) {
                return {KeyEvent::Type::escape, {}};
            }
            switch (*third) {
            case 'A': return {KeyEvent::Type::up, {}};
            case 'B': return {KeyEvent::Type::down, {}};
            case 'C': return {KeyEvent::Type::right, {}};
            case 'D': return {KeyEvent::Type::left, {}};
            case 'H': return {KeyEvent::Type::home, {}};
            case 'F': return {KeyEvent::Type::end, {}};
            case '3':
                (void)read_byte(10);
                return {KeyEvent::Type::delete_key, {}};
            case '5':
                (void)read_byte(10);
                return {KeyEvent::Type::page_up, {}};
            case '6':
                (void)read_byte(10);
                return {KeyEvent::Type::page_down, {}};
            default: return {KeyEvent::Type::escape, {}};
            }
        }
        if (byte < 0x80) {
            return {KeyEvent::Type::character,
                    std::string(1, static_cast<char>(byte))};
        }
        std::size_t length = 2;
        if ((byte & 0xf0) == 0xe0) length = 3;
        if ((byte & 0xf8) == 0xf0) length = 4;
        std::string text(1, static_cast<char>(byte));
        for (std::size_t i = 1; i < length; ++i) {
            const auto next = read_byte(20);
            if (!next.has_value()) {
                break;
            }
            text.push_back(static_cast<char>(*next));
        }
        return {KeyEvent::Type::character, text};
    }

    std::optional<unsigned char> read_byte(int timeout_ms)
    {
        fd_set read_set;
        FD_ZERO(&read_set);
        FD_SET(STDIN_FILENO, &read_set);
        timeval timeout{timeout_ms / 1000, (timeout_ms % 1000) * 1000};
        if (select(STDIN_FILENO + 1, &read_set, nullptr, nullptr,
                   &timeout) <= 0) {
            return std::nullopt;
        }
        unsigned char byte = 0;
        if (read(STDIN_FILENO, &byte, 1) != 1) {
            return std::nullopt;
        }
        return byte;
    }

    termios old_termios_{};
#endif
    bool interactive_ = false;
    bool ansi_ = false;
};

class CpuSampler {
public:
    double sample()
    {
#if defined(_WIN32)
        FILETIME idle{};
        FILETIME kernel{};
        FILETIME user{};
        if (!GetSystemTimes(&idle, &kernel, &user)) {
            return -1.0;
        }
        const auto to_u64 = [](const FILETIME& value) {
            ULARGE_INTEGER integer{};
            integer.LowPart = value.dwLowDateTime;
            integer.HighPart = value.dwHighDateTime;
            return integer.QuadPart;
        };
        const std::uint64_t idle_now = to_u64(idle);
        const std::uint64_t kernel_now = to_u64(kernel);
        const std::uint64_t user_now = to_u64(user);
        const std::uint64_t idle_delta = idle_now - last_idle_;
        const std::uint64_t total_delta =
            (kernel_now - last_kernel_) + (user_now - last_user_);
        last_idle_ = idle_now;
        last_kernel_ = kernel_now;
        last_user_ = user_now;
        if (total_delta == 0) {
            return -1.0;
        }
        return 100.0 * static_cast<double>(total_delta - idle_delta) /
               static_cast<double>(total_delta);
#else
        std::ifstream input("/proc/stat");
        std::string line;
        if (!std::getline(input, line) || line.rfind("cpu ", 0) != 0) {
            return -1.0;
        }
        std::istringstream stream(line.substr(4));
        std::uint64_t values[10]{};
        for (std::uint64_t& value : values) {
            stream >> value;
        }
        const std::uint64_t idle = values[3] + values[4];
        const std::uint64_t total = values[0] + values[1] + values[2] +
                                    values[3] + values[4] + values[5] +
                                    values[6] + values[7];
        if (last_total_ != 0 && total > last_total_) {
            const double delta_total = static_cast<double>(total - last_total_);
            const double delta_idle = static_cast<double>(idle - last_idle_);
            last_total_ = total;
            last_idle_ = idle;
            return 100.0 * (delta_total - delta_idle) / delta_total;
        }
        last_total_ = total;
        last_idle_ = idle;
        return -1.0;
#endif
    }

private:
    std::uint64_t last_idle_ = 0;
    std::uint64_t last_kernel_ = 0;
    std::uint64_t last_user_ = 0;
    [[maybe_unused]] std::uint64_t last_total_ = 0;
};

struct ModelEntry {
    fs::path path;
    std::string name;
    std::string architecture;
    std::string quantization;
    std::uint64_t bytes = 0;
    std::string error;
};

std::string template_name(ChatTemplateKind kind)
{
    switch (kind) {
    case ChatTemplateKind::mistral: return "Mistral";
    case ChatTemplateKind::chatml: return "ChatML";
    case ChatTemplateKind::llama3: return "Llama 3";
    case ChatTemplateKind::gemma: return "Gemma";
    case ChatTemplateKind::none: return "Raw";
    }
    return "Raw";
}

class TuiApp {
public:
    explicit TuiApp(TuiOptions options)
        : options_(std::move(options))
        , data_directory_(options_.data_directory.empty()
                              ? default_data_directory()
                              : options_.data_directory)
        , store_(data_directory_)
        , backend_(options_.backend)
        , threads_(options_.threads)
        , context_(options_.context_length)
        , max_tokens_(options_.max_new_tokens)
    {
        load_settings();
        if (!options_.models_directory.empty()) {
            models_directory_ = options_.models_directory;
        }
        if (models_directory_.empty()) {
            models_directory_ = data_directory_ / "models";
        }
        width_ = options_.width;
        height_ = options_.height;
        if (const auto custom = environment_path("NEXUS_TUI_LOG");
            !custom.empty()) {
            log_path_ = custom;
        } else {
            std::error_code ec;
            log_path_ = fs::temp_directory_path(ec) / "nexus-tui.log";
        }
    }

    void log(const std::string& message)
    {
        std::ofstream output(log_path_, std::ios::binary | std::ios::app);
        if (output) {
            output << now_display() << " " << message << "\n";
        }
    }

    int run()
    {
        log("start plain=" + std::string(plain_mode() ? "yes" : "no") +
            " tty=" + std::string(is_console_tty() ? "yes" : "no") +
            " data=" + path_to_utf8(data_directory_) +
            " models=" + path_to_utf8(models_directory_));
        if (!options_.model.empty()) {
            if (!load_model(path_from_utf8(options_.model))) {
                startup_error_ = "Model load failed; use /models and /model.";
                log("startup model load failed");
            }
        }
        if (!plain_mode()) {
            if (!terminal_.initialize(false)) {
                log("terminal initialize failed; falling back to plain mode");
                return run_plain();
            }
            log("terminal initialized ansi=" +
                std::string(terminal_.ansi() ? "yes" : "no") +
                " size=" + std::to_string(terminal_.width()) + "x" +
                std::to_string(terminal_.height()));
            return run_interactive();
        }
        log("running in plain mode");
        return run_plain();
    }

private:
    bool plain_mode() const
    {
        return options_.plain || !is_console_tty();
    }

    bool is_console_tty() const
    {
#if defined(_WIN32)
        return _isatty(_fileno(stdin)) != 0 &&
               _isatty(_fileno(stdout)) != 0;
#else
        return isatty(STDIN_FILENO) != 0 && isatty(STDOUT_FILENO) != 0;
#endif
    }

    void load_settings()
    {
        const fs::path tui_file = data_directory_ / "tui-settings.ini";
        std::ifstream input(tui_file, std::ios::binary);
        std::string line;
        while (std::getline(input, line)) {
            line = trim(line);
            if (line.empty() || line[0] == '#') {
                continue;
            }
            const std::size_t separator = line.find('=');
            if (separator == std::string::npos) {
                continue;
            }
            const std::string key = line.substr(0, separator);
            const std::string value = line.substr(separator + 1);
            if (key == "models_dir" && !value.empty()) {
                models_directory_ = path_from_utf8(value);
            } else if (key == "backend") {
                if (value == "cpu") backend_ = BackendPreference::cpu;
                if (value == "vulkan") backend_ = BackendPreference::vulkan;
            } else if (key == "threads") {
                try { threads_ = std::stoul(value); } catch (...) {}
            } else if (key == "context") {
                try { context_ = static_cast<std::uint32_t>(
                          std::stoul(value)); } catch (...) {}
            } else if (key == "max_tokens") {
                try { max_tokens_ = static_cast<std::uint32_t>(
                          std::stoul(value)); } catch (...) {}
            } else if (key == "last_model" && !value.empty()) {
                last_model_ = path_from_utf8(value);
            }
        }
        // Hub settings are read-only here so a TUI session does not rewrite
        // the GUI's full settings file.
        const fs::path hub_file = data_directory_ / "settings.ini";
        std::ifstream hub(hub_file, std::ios::binary);
        while (std::getline(hub, line)) {
            line = trim(line);
            const std::size_t separator = line.find('=');
            if (separator == std::string::npos) {
                continue;
            }
            const std::string key = line.substr(0, separator);
            const std::string value = line.substr(separator + 1);
            if (key == "models_dir" && models_directory_.empty() &&
                !value.empty()) {
                models_directory_ = path_from_utf8(value);
            } else if (key == "last_model" && last_model_.empty() &&
                       !value.empty()) {
                last_model_ = path_from_utf8(value);
            }
        }
        if (models_directory_.empty()) {
            models_directory_ = data_directory_ / "models";
        }
    }

    void save_settings()
    {
        std::error_code ec;
        fs::create_directories(data_directory_, ec);
        const fs::path file = data_directory_ / "tui-settings.ini";
        fs::path temporary = file; temporary += ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            return;
        }
        output << "models_dir=" << path_to_utf8(models_directory_) << "\n"
               << "backend=" << (backend_ == BackendPreference::cpu
                                     ? "cpu"
                                     : backend_ == BackendPreference::vulkan
                                           ? "vulkan"
                                           : "auto")
               << "\n"
               << "threads=" << threads_ << "\n"
               << "context=" << context_ << "\n"
               << "max_tokens=" << max_tokens_ << "\n"
               << "last_model=" << path_to_utf8(last_model_) << "\n";
        output.flush();
        if (!output) {
            return;
        }
        output.close();
        fs::remove(file, ec);
        fs::rename(temporary, file, ec);
    }

    void refresh_models()
    {
        models_.clear();
        std::error_code ec;
        if (!fs::exists(models_directory_, ec)) {
            return;
        }
        for (const auto& entry :
             fs::recursive_directory_iterator(models_directory_, ec)) {
            if (ec) {
                break;
            }
            if (!entry.is_regular_file(ec) ||
                entry.path().extension() != L".gguf") {
                continue;
            }
            ModelEntry model;
            model.path = entry.path();
            model.name = path_to_utf8(entry.path().filename());
            model.bytes = fs::file_size(entry.path(), ec);
            try {
                const GgufFileInfo info = GgufParser::inspect(entry.path());
                model.architecture = info.architecture;
                model.quantization = info.quantization_summary();
            } catch (const std::exception& exception) {
                model.error = exception.what();
            }
            models_.push_back(std::move(model));
        }
        std::sort(models_.begin(), models_.end(),
                  [](const ModelEntry& left, const ModelEntry& right) {
                      return lower_ascii(left.name) <
                             lower_ascii(right.name);
                  });
    }

    bool load_model(const fs::path& path)
    {
        if (worker_.joinable()) {
            cancel_.store(true);
            worker_.join();
        }
        EngineOptions engine_options;
        engine_options.threads = threads_;
        engine_options.context_length = context_;
        engine_options.backend = backend_;
        try {
            auto engine = Engine::load(path, engine_options);
            engine_ = std::move(engine);
            info_ = engine_->info();
            model_path_ = path;
            last_model_ = path;
            status_ = "Ready";
            add_info("Loaded " + path_to_utf8(path.filename()) + " | " +
                     info_.backend_name + " | " +
                     template_name(info_.chat_template));
            log("model loaded " + path_to_utf8(path) + " backend=" +
                info_.backend_name + " context=" +
                std::to_string(info_.context_length));
            save_settings();
            return true;
        } catch (const std::exception& exception) {
            engine_.reset();
            status_ = "Load failed";
            add_error(std::string("Model load failed: ") + exception.what());
            log("model load failed " + path_to_utf8(path) + " error=" +
                exception.what());
            return false;
        }
    }

    std::string build_prompt(const std::string& prompt) const
    {
        std::vector<ChatTurn> turns;
        if (!system_prompt_.empty()) {
            turns.push_back({ChatRole::system, system_prompt_});
        }
        for (const TuiMessage& message : session_.messages) {
            if (message.role == TuiMessage::Role::user) {
                turns.push_back({ChatRole::user, message.text});
            } else if (message.role == TuiMessage::Role::assistant) {
                turns.push_back({ChatRole::assistant, message.text});
            }
        }
        turns.push_back({ChatRole::user, prompt});
        const ChatTemplateKind kind =
            info_.chat_template == ChatTemplateKind::none
                ? ChatTemplateKind::none
                : info_.chat_template;
        return format_chat_messages(kind, turns, true);
    }

    std::string model_label() const
    {
        if (model_path_.empty()) {
            return "none";
        }
        return path_to_utf8(model_path_.filename());
    }

    std::string backend_label() const
    {
        if (engine_) {
            return info_.backend_name;
        }
        switch (backend_) {
        case BackendPreference::cpu: return "CPU (not loaded)";
        case BackendPreference::vulkan: return "Vulkan (not loaded)";
        case BackendPreference::automatic: return "Auto (not loaded)";
        }
        return "N/A";
    }

    std::vector<std::string> status_items()
    {
        std::vector<std::string> items;
        const double cpu = cpu_.sample();
        items.push_back(cpu < 0.0
                            ? "CPU: N/A"
                            : "CPU: " + std::to_string(
                                  static_cast<int>(std::round(cpu))) + "%");
        const GpuMemoryBudgetInfo budget = query_gpu_memory_budget();
        if (budget.available) {
            items.push_back("GPU: N/A");
            items.push_back("VRAM(proc): " +
                            human_bytes(budget.local_usage_bytes) + "/" +
                            human_bytes(budget.local_budget_bytes));
        } else {
            items.push_back("GPU: N/A");
            items.push_back("VRAM: N/A");
        }
        const MemoryInfo memory = query_memory_info();
        if (memory.total_physical_bytes != 0) {
            items.push_back("RAM: " +
                            human_bytes(memory.total_physical_bytes -
                                        memory.available_physical_bytes) +
                            "/" + human_bytes(memory.total_physical_bytes));
        } else {
            items.push_back("RAM: N/A");
        }
        items.push_back(has_stats_
                            ? "Tok/s: " + format_rate(
                                  last_stats_.generation_tokens_per_second)
                            : "Tok/s: N/A");
        if (has_stats_ && info_.context_length != 0) {
            items.push_back("Context: " +
                            std::to_string(last_stats_.prompt_tokens +
                                           last_stats_.generated_tokens) +
                            "/" + std::to_string(info_.context_length));
        } else if (info_.context_length != 0) {
            items.push_back("Context: 0/" +
                            std::to_string(info_.context_length));
        } else {
            items.push_back("Context: N/A");
        }
        items.push_back("Backend: " + backend_label());
        return items;
    }

    std::string format_rate(double value) const
    {
        std::ostringstream stream;
        stream << std::fixed << std::setprecision(1) << value;
        return stream.str();
    }

    void add_info(std::string text)
    {
        transient_.push_back({TuiMessage::Role::info, std::move(text)});
        trim_transient();
    }

    void add_error(std::string text)
    {
        transient_.push_back({TuiMessage::Role::error, std::move(text)});
        trim_transient();
    }

    void trim_transient()
    {
        constexpr std::size_t kMax = 80;
        if (transient_.size() > kMax) {
            transient_.erase(transient_.begin(),
                             transient_.begin() +
                                 static_cast<std::ptrdiff_t>(
                                     transient_.size() - kMax));
        }
    }

    TuiRenderState render_state() const
    {
        TuiRenderState state;
        state.version = std::string(kTuiVersion) + " (" +
                        std::string(nexus::runtime::kVersionString) + ")";
        state.model = model_label();
        state.backend = backend_label();
        state.status = status_;
        state.messages = session_.messages;
        state.messages.insert(state.messages.end(), transient_.begin(),
                              transient_.end());
        if (worker_running_) {
            std::lock_guard lock(mutex_);
            TuiMessage message{TuiMessage::Role::assistant, streaming_};
            if (message.text.empty()) {
                message.text = "...";
            }
            state.messages.push_back(std::move(message));
        }
        state.status_items = const_cast<TuiApp*>(this)->status_items();
        state.input = input_;
        state.scroll = scroll_;
        return state;
    }

    void print_plain_header(std::ostream& output)
    {
        TuiRenderState state = render_state();
        state.messages.clear();
        output << render_tui_plain(
                      state, {width_ > 0 ? width_ : 80, height_, false, false})
               << "\n";
        output << "Type /help for commands; /exit to quit.\n\n";
        if (!startup_error_.empty()) {
            output << "[error] " << startup_error_ << '\n';
        }
        output.flush();
    }

    void emit_info(std::ostream* output, std::string text)
    {
        add_info(text);
        if (output != nullptr) {
            *output << "[i] " << text << '\n';
            output->flush();
        }
    }

    void emit_error(std::ostream* output, std::string text)
    {
        add_error(text);
        if (output != nullptr) {
            *output << "[error] " << text << '\n';
            output->flush();
        }
    }

    int run_plain()
    {
        refresh_models();
        std::ostream& output = std::cout;
        print_plain_header(output);
        std::string line;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line.empty()) {
                continue;
            }
            input_history_.push_back(line);
            history_index_ = input_history_.size();
            const TuiCommand command = parse_tui_command(line);
            if (command.kind != TuiCommandKind::none) {
                handle_command(command, &output);
                if (exit_requested_) {
                    break;
                }
                continue;
            }
            generate_plain(line, output);
            if (exit_requested_) {
                break;
            }
        }
        return 0;
    }

    void generate_plain(const std::string& prompt, std::ostream& output)
    {
        if (!engine_) {
            emit_error(&output, "No model loaded. Use /models and /model <n>.");
            return;
        }
        const std::string full_prompt = build_prompt(prompt);
        session_.messages.push_back({TuiMessage::Role::user, prompt});
        status_ = "Generating...";
        output << "\nYou> " << prompt << "\nNEXUS> ";
        output.flush();
        GenerationConfig config;
        config.max_new_tokens = max_tokens_;
        cancel_.store(false);
        std::string streamed;
        try {
            const GenerationResult result = engine_->generate(
                full_prompt, config,
                [&](const GeneratedToken& token) {
                    if (!token.text.empty()) {
                        streamed += token.text;
                        output << token.text;
                        output.flush();
                    }
                    if (options_.cancel_after_first_token &&
                        token.index == 0) {
                        cancel_.store(true);
                        return false;
                    }
                    return !cancel_.load();
                },
                &cancel_);
            output << '\n';
            output.flush();
            TuiMessage reply{TuiMessage::Role::assistant,
                             result.text.empty() ? streamed : result.text};
            if (reply.text.empty()) {
                reply.text = "(empty)";
            }
            session_.messages.push_back(reply);
            last_stats_ = result.stats;
            has_stats_ = true;
            status_ = result.cancelled ? "Cancelled" : "Ready";
            save_last_chat();
            output << "[finish] " << to_string(result.finish_reason)
                   << " | generated " << result.stats.generated_tokens
                   << " | " << format_rate(
                          result.stats.generation_tokens_per_second)
                   << " tok/s\n";
            output.flush();
        } catch (const std::exception& exception) {
            output << '\n';
            emit_error(&output, std::string("Generation failed: ") +
                                    exception.what());
            status_ = "Error";
        }
    }

    void save_last_chat()
    {
        std::string error;
        TuiSession copy = session_;
        store_.save(copy, "last-chat", error);
    }

    void handle_command(const TuiCommand& command, std::ostream* output)
    {
        switch (command.kind) {
        case TuiCommandKind::help:
            emit_info(output,
                      "/help /exit /quit /model /models /session /sessions "
                      "/clear /history /stats /hardware /backend /settings "
                      "/benchmark /cancel");
            emit_info(output,
                      "Keys: Enter send, Shift+Enter newline (Ctrl+J fallback), "
                      "Ctrl+C stop, Ctrl+D exit, Ctrl+L clear, Up/Down history, "
                      "Tab complete, Esc close info.");
            break;
        case TuiCommandKind::exit:
            exit_requested_ = true;
            break;
        case TuiCommandKind::model:
            if (command.arguments.empty()) {
                list_models(output);
            } else {
                select_model(command.arguments[0], output);
            }
            break;
        case TuiCommandKind::models:
            list_models(output);
            break;
        case TuiCommandKind::session:
            handle_session(command, output);
            break;
        case TuiCommandKind::sessions:
            list_sessions(output);
            break;
        case TuiCommandKind::clear:
            session_.messages.clear();
            session_.path.clear();
            session_.name.clear();
            transient_.clear();
            status_ = "Ready";
            emit_info(output, "Conversation cleared.");
            break;
        case TuiCommandKind::history:
            list_history(output);
            break;
        case TuiCommandKind::stats:
            show_stats(output);
            break;
        case TuiCommandKind::hardware:
            show_hardware(output);
            break;
        case TuiCommandKind::backend:
            handle_backend(command, output);
            break;
        case TuiCommandKind::settings:
            handle_settings(command, output);
            break;
        case TuiCommandKind::benchmark:
            run_benchmark(output);
            break;
        case TuiCommandKind::cancel:
            if (worker_running_) {
                cancel_.store(true);
                status_ = "Stopping...";
                emit_info(output, "Cancellation requested.");
            } else {
                emit_info(output, "No generation is running.");
            }
            break;
        case TuiCommandKind::unknown:
            emit_error(output, command.error.empty()
                                   ? "Unknown command; run /help"
                                   : command.error);
            break;
        case TuiCommandKind::none:
            break;
        }
    }

    void list_models(std::ostream* output)
    {
        refresh_models();
        if (models_.empty()) {
            emit_info(output, "No .gguf models in " +
                                  path_to_utf8(models_directory_));
            return;
        }
        emit_info(output, "Models in " + path_to_utf8(models_directory_) + ":");
        for (std::size_t i = 0; i < models_.size(); ++i) {
            const ModelEntry& model = models_[i];
            std::ostringstream line;
            line << (i + 1) << ". " << model.name << " | "
                 << (model.architecture.empty() ? "?" : model.architecture)
                 << " | "
                 << (model.quantization.empty() ? "?" : model.quantization)
                 << " | " << human_bytes(model.bytes);
            if (!model_path_.empty() &&
                fs::equivalent(model.path, model_path_)) {
                line << " | current";
            }
            if (!model.error.empty()) {
                line << " | error: " << model.error;
            }
            emit_info(output, line.str());
        }
        emit_info(output, "Use /model <index|name|path> to load.");
    }

    void select_model(const std::string& argument, std::ostream* output)
    {
        refresh_models();
        fs::path selected;
        try {
            if (fs::exists(argument)) {
                selected = argument;
            } else {
                bool numeric = !argument.empty() &&
                               std::all_of(argument.begin(), argument.end(),
                                           [](unsigned char c) {
                                               return std::isdigit(c) != 0;
                                           });
                if (numeric) {
                    const std::size_t index =
                        static_cast<std::size_t>(std::stoul(argument));
                    if (index == 0 || index > models_.size()) {
                        emit_error(output, "Model index out of range.");
                        return;
                    }
                    selected = models_[index - 1].path;
                } else {
                    for (const ModelEntry& model : models_) {
                        if (lower_ascii(model.name) == lower_ascii(argument)) {
                            selected = model.path;
                            break;
                        }
                    }
                    if (selected.empty()) {
                        for (const ModelEntry& model : models_) {
                            if (lower_ascii(model.name).find(
                                    lower_ascii(argument)) !=
                                std::string::npos) {
                                selected = model.path;
                                break;
                            }
                        }
                    }
                }
            }
        } catch (const std::exception& exception) {
            emit_error(output, std::string("Invalid model selection: ") +
                                   exception.what());
            return;
        }
        if (selected.empty()) {
            emit_error(output, "Model not found. Run /models.");
            return;
        }
        emit_info(output, "Loading " + path_to_utf8(selected.filename()) + "...");
        if (load_model(selected)) {
            emit_info(output, "Model ready.");
        }
    }

    void list_sessions(std::ostream* output)
    {
        std::string error;
        const auto sessions = store_.list(error);
        if (!error.empty()) {
            emit_error(output, "Cannot list sessions: " + error);
            return;
        }
        if (sessions.empty()) {
            emit_info(output, "No saved sessions in " +
                                  path_to_utf8(store_.conversations_directory()));
            return;
        }
        emit_info(output, "Saved sessions:");
        for (const auto& session : sessions) {
            std::ostringstream line;
            line << session.name << " | " << human_bytes(session.bytes);
            if (!session_.path.empty() &&
                fs::equivalent(session.path, session_.path)) {
                line << " | current";
            }
            emit_info(output, line.str());
        }
    }

    void handle_session(const TuiCommand& command, std::ostream* output)
    {
        if (command.arguments.empty() || command.arguments[0] == "show") {
            emit_info(output, session_.path.empty()
                                  ? "Current session: unsaved"
                                  : "Current session: " +
                                        path_to_utf8(session_.path));
            return;
        }
        const std::string& subcommand = command.arguments[0];
        if (subcommand == "new") {
            session_ = TuiSession{};
            transient_.clear();
            status_ = "Ready";
            emit_info(output, "New session.");
            return;
        }
        if (subcommand == "save") {
            const std::string name =
                command.arguments.size() > 1 ? command.arguments[1] : "";
            std::string error;
            if (!store_.save(session_, name, error)) {
                emit_error(output, "Save failed: " + error);
            } else {
                emit_info(output, "Saved " + path_to_utf8(session_.path.filename()));
            }
            return;
        }
        if (subcommand == "open") {
            if (command.arguments.size() < 2) {
                emit_error(output, "Usage: /session open <name>");
                return;
            }
            TuiSession loaded;
            std::string error;
            if (!store_.load(command.arguments[1], loaded, error)) {
                emit_error(output, "Open failed: " + error);
            } else {
                session_ = std::move(loaded);
                transient_.clear();
                status_ = "Ready";
                emit_info(output, "Opened " + session_.name);
            }
            return;
        }
        if (subcommand == "rename") {
            if (command.arguments.size() < 2) {
                emit_error(output, "Usage: /session rename <name>");
                return;
            }
            std::string error;
            if (!store_.rename(session_, command.arguments[1], error)) {
                emit_error(output, "Rename failed: " + error);
            } else {
                emit_info(output, "Renamed to " + session_.name);
            }
            return;
        }
        if (subcommand == "delete") {
            if (command.arguments.size() < 2) {
                emit_error(output, "Usage: /session delete <name>");
                return;
            }
            std::string error;
            const std::string name = command.arguments[1];
            if (!store_.remove(name, error)) {
                emit_error(output, "Delete failed: " + error);
            } else {
                if (!session_.path.empty() &&
                    lower_ascii(path_to_utf8(session_.path.filename())) ==
                        lower_ascii(name + ".txt")) {
                    session_ = TuiSession{};
                }
                emit_info(output, "Deleted " + name);
            }
            return;
        }
        if (subcommand == "list") {
            list_sessions(output);
            return;
        }
        emit_error(output, "Unknown /session subcommand; use /help.");
    }

    void list_history(std::ostream* output)
    {
        if (session_.messages.empty()) {
            emit_info(output, "No conversation history.");
            return;
        }
        for (const TuiMessage& message : session_.messages) {
            if (message.role == TuiMessage::Role::user) {
                emit_info(output, "You: " + message.text);
            } else if (message.role == TuiMessage::Role::assistant) {
                emit_info(output, "NEXUS: " + message.text);
            }
        }
    }

    void show_stats(std::ostream* output)
    {
        if (!engine_) {
            emit_error(output, "No model loaded.");
            return;
        }
        emit_info(output, "Model: " + model_label());
        emit_info(output, "Backend: " + backend_label());
        if (has_stats_) {
            std::ostringstream line;
            line << "tokens: prompt " << last_stats_.prompt_tokens
                 << " / generated " << last_stats_.generated_tokens
                 << " | TTFT " << last_stats_.ttft_ms << " ms"
                 << " | decode " << last_stats_.decode_ms << " ms"
                 << " | " << format_rate(
                        last_stats_.generation_tokens_per_second)
                 << " tok/s";
            emit_info(output, line.str());
        } else {
            emit_info(output, "No generation stats yet.");
        }
        if (has_stats_) {
            emit_info(output, "Context used: " +
                                  std::to_string(last_stats_.prompt_tokens +
                                                 last_stats_.generated_tokens) +
                                  "/" + std::to_string(info_.context_length));
        } else {
            emit_info(output, "Context: " +
                                  std::to_string(info_.context_length) +
                                  " | KV: " + human_bytes(info_.kv_cache_bytes));
        }
    }

    void show_hardware(std::ostream* output)
    {
        const CpuInfo cpu = CpuInfo::query();
        const MemoryInfo memory = query_memory_info();
        emit_info(output, "CPU: " + cpu.brand);
        emit_info(output, "Cores: " + std::to_string(cpu.logical_cores) +
                              " logical" +
                              (cpu.physical_cores != 0
                                   ? " / " + std::to_string(cpu.physical_cores) +
                                         " physical"
                                   : ""));
        emit_info(output, "RAM: " +
                              (memory.total_physical_bytes != 0
                                   ? human_bytes(memory.total_physical_bytes -
                                                 memory.available_physical_bytes) +
                                         "/" + human_bytes(memory.total_physical_bytes)
                                   : std::string("N/A")));
        const GpuMemoryBudgetInfo budget = query_gpu_memory_budget();
        if (budget.available) {
            emit_info(output, "GPU: " + budget.adapter_name);
            emit_info(output, "VRAM(proc): " +
                                  human_bytes(budget.local_usage_bytes) + "/" +
                                  human_bytes(budget.local_budget_bytes));
        } else {
            emit_info(output, "GPU: N/A");
            emit_info(output, "VRAM: N/A");
        }
        const VulkanDeviceInfo device = query_preferred_vulkan_device();
        emit_info(output, "Vulkan: " +
                              (device.available ? device.name : "N/A"));
    }

    void handle_backend(const TuiCommand& command, std::ostream* output)
    {
        if (command.arguments.empty()) {
            emit_info(output, "Current backend: " + backend_label());
            for (const auto& backend : enumerate_backends()) {
                emit_info(output, std::string(to_string(backend.kind)) +
                                      ": compiled=" +
                                      (backend.compiled ? "yes" : "no") +
                                      " available=" +
                                      (backend.available ? "yes" : "no") +
                                      " | " + backend.reason);
            }
            return;
        }
        const std::string& value = command.arguments[0];
        BackendPreference selected = backend_;
        if (value == "auto" || value == "automatic") {
            selected = BackendPreference::automatic;
        } else if (value == "cpu") {
            selected = BackendPreference::cpu;
        } else if (value == "vulkan" || value == "gpu") {
            selected = BackendPreference::vulkan;
        } else {
            emit_error(output, "Backend must be auto, cpu, or vulkan.");
            return;
        }
        backend_ = selected;
        save_settings();
        emit_info(output, "Backend set to " + backend_label() +
                              ". Reload a model to apply.");
    }

    void handle_settings(const TuiCommand& command, std::ostream* output)
    {
        if (command.arguments.empty()) {
            emit_info(output, "data: " + path_to_utf8(data_directory_));
            emit_info(output, "models: " + path_to_utf8(models_directory_));
            emit_info(output, "backend: " + backend_label());
            emit_info(output, "threads: " + std::to_string(threads_) +
                                  " (0=auto)");
            emit_info(output, "context: " + std::to_string(context_) +
                                  " (0=model)");
            emit_info(output, "max_tokens: " + std::to_string(max_tokens_));
            return;
        }
        const std::string& key = command.arguments[0];
        const std::string value =
            command.arguments.size() > 1 ? command.arguments[1] : "";
        try {
            if (key == "threads") {
                threads_ = static_cast<std::size_t>(std::stoul(value));
            } else if (key == "context") {
                context_ = static_cast<std::uint32_t>(std::stoul(value));
            } else if (key == "max-tokens" || key == "max_tokens") {
                max_tokens_ = static_cast<std::uint32_t>(std::stoul(value));
            } else if (key == "backend") {
                if (value == "cpu") backend_ = BackendPreference::cpu;
                else if (value == "vulkan") backend_ = BackendPreference::vulkan;
                else backend_ = BackendPreference::automatic;
            } else if (key == "save") {
                save_settings();
                emit_info(output, "Settings saved.");
                return;
            } else {
                emit_error(output, "Unknown setting. Use threads, context, "
                                   "max-tokens, backend, or save.");
                return;
            }
            save_settings();
            emit_info(output, key + " updated. Reload model for runtime changes.");
        } catch (const std::exception& exception) {
            emit_error(output, std::string("Invalid setting: ") +
                                   exception.what());
        }
    }

    void run_benchmark(std::ostream* output)
    {
        if (!engine_) {
            emit_error(output, "Load a model first.");
            return;
        }
        if (worker_running_) {
            emit_error(output, "Cannot benchmark while generating.");
            return;
        }
        BenchmarkOptions options;
        options.max_new_tokens = 16;
        options.runs = 1;
        status_ = "Benchmarking...";
        emit_info(output, "Running 1 benchmark run (16 tokens)...");
        try {
            const BenchmarkSummary summary =
                nexus::runtime::run_benchmark(*engine_, options, &cancel_);
            if (summary.runs.empty()) {
                emit_error(output, "Benchmark produced no runs.");
            } else {
                const BenchmarkRun& run = summary.runs.front();
                std::ostringstream line;
                line << "TTFT " << run.ttft_ms << " ms | prefill "
                     << run.prefill_ms << " ms | decode " << run.decode_ms
                     << " ms | " << format_rate(
                            run.generation_tokens_per_second)
                     << " tok/s";
                emit_info(output, line.str());
            }
            status_ = "Ready";
        } catch (const std::exception& exception) {
            status_ = "Error";
            emit_error(output, std::string("Benchmark failed: ") +
                                   exception.what());
        }
    }

    void start_generation(const std::string& prompt)
    {
        if (!engine_ || worker_running_) {
            if (!engine_) {
                add_error("No model loaded. Use /models and /model <n>.");
            }
            return;
        }
        if (worker_.joinable()) {
            worker_.join();
        }
        const std::string full_prompt = build_prompt(prompt);
        session_.messages.push_back({TuiMessage::Role::user, prompt});
        {
            std::lock_guard lock(mutex_);
            streaming_.clear();
        }
        worker_done_ = false;
        worker_error_.clear();
        worker_result_ = GenerationResult{};
        worker_running_ = true;
        cancel_.store(false);
        status_ = "Generating...";
        worker_ = std::thread([this, full_prompt]() {
            GenerationConfig config;
            config.max_new_tokens = max_tokens_;
            try {
                GenerationResult result = engine_->generate(
                    full_prompt, config,
                    [this](const GeneratedToken& token) {
                        if (!token.text.empty()) {
                            std::lock_guard lock(mutex_);
                            streaming_ += token.text;
                        }
                        if (options_.cancel_after_first_token &&
                            token.index == 0) {
                            cancel_.store(true);
                            return false;
                        }
                        return !cancel_.load();
                    },
                    &cancel_);
                std::lock_guard lock(mutex_);
                worker_result_ = std::move(result);
                worker_done_ = true;
            } catch (const std::exception& exception) {
                std::lock_guard lock(mutex_);
                worker_error_ = exception.what();
                worker_done_ = true;
            }
        });
    }

    void drain_worker()
    {
        if (!worker_running_) {
            return;
        }
        bool done = false;
        GenerationResult result;
        std::string error;
        std::string streamed;
        {
            std::lock_guard lock(mutex_);
            done = worker_done_;
            if (done) {
                result = worker_result_;
                error = worker_error_;
                streamed = streaming_;
            }
        }
        if (!done) {
            return;
        }
        if (worker_.joinable()) {
            worker_.join();
        }
        worker_running_ = false;
        if (!error.empty()) {
            add_error("Generation failed: " + error);
            status_ = "Error";
            return;
        }
        TuiMessage reply{TuiMessage::Role::assistant,
                         result.text.empty() ? streamed : result.text};
        if (reply.text.empty()) {
            reply.text = "(empty)";
        }
        session_.messages.push_back(reply);
        last_stats_ = result.stats;
        has_stats_ = true;
        status_ = result.cancelled ? "Cancelled" : "Ready";
        save_last_chat();
        std::ostringstream finish;
        finish << "finish: " << to_string(result.finish_reason)
               << " | generated " << result.stats.generated_tokens
               << " | "
               << format_rate(result.stats.generation_tokens_per_second)
               << " tok/s";
        add_info(finish.str());
    }

    void submit_input()
    {
        if (input_.empty()) {
            return;
        }
        scroll_ = 0;
        const TuiCommand command = parse_tui_command(input_);
        std::string submitted = input_;
        input_.clear();
        if (command.kind != TuiCommandKind::none) {
            handle_command(command, nullptr);
            return;
        }
        start_generation(submitted);
    }

    void complete_input()
    {
        if (input_.empty() || input_[0] != '/') {
            return;
        }
        const auto complete = [this](const std::string& prefix,
                                     const std::vector<std::string>& values) {
            if (input_.rfind(prefix, 0) != 0) {
                return false;
            }
            const std::string base = input_.substr(prefix.size());
            std::vector<std::string> matches;
            for (const auto& value : values) {
                if (value.rfind(base, 0) == 0) {
                    matches.push_back(value);
                }
            }
            if (matches.empty()) {
                return true;
            }
            if (matches.size() == 1) {
                input_ = prefix + matches.front();
            } else {
                std::string common = matches.front();
                for (const auto& match : matches) {
                    std::size_t i = 0;
                    while (i < common.size() && i < match.size() &&
                           common[i] == match[i]) {
                        ++i;
                    }
                    common.resize(i);
                }
                if (common.size() > base.size()) {
                    input_ = prefix + common;
                }
            }
            return true;
        };
        if (input_.rfind("/model ", 0) == 0) {
            refresh_models();
            std::vector<std::string> names;
            for (const auto& model : models_) {
                names.push_back(model.name);
            }
            if (complete("/model ", names)) {
                return;
            }
        }
        if (input_.rfind("/session open ", 0) == 0) {
            std::string error;
            const auto sessions = store_.list(error);
            std::vector<std::string> names;
            for (const auto& session : sessions) {
                names.push_back(session.name);
            }
            if (complete("/session open ", names)) {
                return;
            }
        }
        const std::vector<std::string> commands = {
            "/help", "/exit", "/quit", "/model", "/models", "/session",
            "/sessions", "/clear", "/history", "/stats", "/hardware",
            "/backend", "/settings", "/benchmark", "/cancel"};
        std::vector<std::string> matches;
        for (const auto& command : commands) {
            if (command.rfind(input_, 0) == 0) {
                matches.push_back(command);
            }
        }
        if (matches.size() == 1) {
            input_ = matches.front() + " ";
            return;
        }
        if (matches.size() > 1) {
            std::string prefix = matches.front();
            for (const auto& match : matches) {
                std::size_t i = 0;
                while (i < prefix.size() && i < match.size() &&
                       prefix[i] == match[i]) {
                    ++i;
                }
                prefix.resize(i);
            }
            if (prefix.size() > input_.size()) {
                input_ = prefix;
            }
        }
    }

    void history_previous()
    {
        if (input_history_.empty()) {
            return;
        }
        if (history_index_ == 0) {
            return;
        }
        --history_index_;
        input_ = input_history_[history_index_];
    }

    void history_next()
    {
        if (input_history_.empty()) {
            return;
        }
        if (history_index_ + 1 < input_history_.size()) {
            ++history_index_;
            input_ = input_history_[history_index_];
        } else {
            history_index_ = input_history_.size();
            input_.clear();
        }
    }

    int run_interactive()
    {
        refresh_models();
        terminal_.alternate_screen(true);
        terminal_.clear_screen();
        bool running = true;
        while (running) {
            drain_worker();
            width_ = options_.width > 0 ? options_.width : terminal_.width();
            height_ = options_.height > 0 ? options_.height : terminal_.height();
            TuiRenderState state = render_state();
            terminal_.write(render_tui_screen(
                state, {width_, height_, !options_.no_color, true}));
            const KeyEvent key = terminal_.read_key(50);
            switch (key.type) {
            case KeyEvent::Type::character:
                if (input_.size() < 8192) {
                    input_ += key.text;
                }
                break;
            case KeyEvent::Type::enter:
                if (!input_.empty()) {
                    input_history_.push_back(input_);
                    history_index_ = input_history_.size();
                }
                submit_input();
                break;
            case KeyEvent::Type::shift_enter:
            case KeyEvent::Type::ctrl_j:
                input_ += "\n";
                break;
            case KeyEvent::Type::backspace:
                while (!input_.empty() &&
                       (static_cast<unsigned char>(input_.back()) & 0xc0) ==
                           0x80) {
                    input_.pop_back();
                }
                if (!input_.empty()) {
                    input_.pop_back();
                }
                break;
            case KeyEvent::Type::up:
                history_previous();
                break;
            case KeyEvent::Type::down:
                history_next();
                break;
            case KeyEvent::Type::page_up:
                scroll_ += static_cast<std::size_t>(
                    std::max(1, height_ / 2));
                break;
            case KeyEvent::Type::page_down:
                scroll_ = scroll_ > static_cast<std::size_t>(
                                        std::max(1, height_ / 2))
                              ? scroll_ - static_cast<std::size_t>(
                                              std::max(1, height_ / 2))
                              : 0;
                break;
            case KeyEvent::Type::tab:
                complete_input();
                break;
            case KeyEvent::Type::escape:
                transient_.clear();
                break;
            case KeyEvent::Type::ctrl_c:
                if (worker_running_) {
                    cancel_.store(true);
                    status_ = "Stopping...";
                } else {
                    input_.clear();
                }
                break;
            case KeyEvent::Type::ctrl_d:
                if (input_.empty()) {
                    running = false;
                }
                break;
            case KeyEvent::Type::ctrl_l:
                terminal_.clear_screen();
                break;
            case KeyEvent::Type::resize:
                break;
            case KeyEvent::Type::delete_key:
            case KeyEvent::Type::left:
            case KeyEvent::Type::right:
            case KeyEvent::Type::home:
            case KeyEvent::Type::end:
            case KeyEvent::Type::none:
                break;
            }
            if (exit_requested_) {
                running = false;
            }
        }
        if (worker_.joinable()) {
            cancel_.store(true);
            worker_.join();
        }
        terminal_.alternate_screen(false);
        terminal_.restore();
        return 0;
    }

    TuiOptions options_;
    fs::path data_directory_;
    TuiSessionStore store_;
    TuiSession session_;
    std::vector<TuiMessage> transient_;
    std::vector<ModelEntry> models_;
    std::unique_ptr<Engine> engine_;
    EngineInfo info_;
    fs::path model_path_;
    fs::path models_directory_;
    fs::path last_model_;
    BackendPreference backend_ = BackendPreference::automatic;
    std::size_t threads_ = 0;
    std::uint32_t context_ = 0;
    std::uint32_t max_tokens_ = 256;
    std::string system_prompt_;
    std::string status_ = "Ready";
    std::string input_;
    std::vector<std::string> input_history_;
    std::size_t history_index_ = 0;
    std::size_t scroll_ = 0;
    GenerationStats last_stats_;
    bool has_stats_ = false;
    CpuSampler cpu_;
    Terminal terminal_;
    int width_ = 0;
    int height_ = 0;
    bool exit_requested_ = false;
    std::string startup_error_;
    fs::path log_path_;
    std::thread worker_;
    mutable std::mutex mutex_;
    std::string streaming_;
    std::string worker_error_;
    GenerationResult worker_result_;
    bool worker_running_ = false;
    bool worker_done_ = false;
    std::atomic<bool> cancel_{false};
};

std::string tui_help()
{
    return
        "NEXUS Interactive TUI\n\n"
        "Usage: nexus tui [options]\n\n"
        "Options:\n"
        "  --model PATH       load a GGUF model at startup\n"
        "  --models-dir DIR   override the model directory\n"
        "  --data-dir DIR     override the NEXUS data directory\n"
        "  --backend auto|cpu|vulkan\n"
        "  --threads N        CPU threads (0=auto)\n"
        "  --context N        context length (0=model)\n"
        "  --max-tokens N     generation limit (default 256)\n"
        "  --plain            line-oriented mode (no full-screen UI)\n"
        "  --no-color         disable ANSI color\n"
        "  --width N --height N\n"
        "  --help\n\n"
        "Commands:\n"
        "  /help /exit /quit /model /models /session /sessions /clear\n"
        "  /history /stats /hardware /backend /settings /benchmark /cancel\n\n"
        "Keys:\n"
        "  Enter send; Shift+Enter newline (Ctrl+J fallback); Ctrl+C stop;\n"
        "  Ctrl+D exit; Ctrl+L clear; Up/Down history; Tab complete; Esc close.\n";
}

} // namespace

int run_tui(int argc, char** argv)
{
    TuiOptions options;
    std::vector<std::string> arguments;
    arguments.reserve(static_cast<std::size_t>(std::max(argc, 0)));
    for (int i = 0; i < argc; ++i) {
        arguments.emplace_back(argv[i]);
    }
    std::string error;
    if (!parse_tui_options(arguments, options, error)) {
        std::cerr << "tui: " << error << '\n'
                  << "Run 'nexus tui --help' for options.\n";
        return 2;
    }
    if (options.help) {
        std::cout << tui_help();
        return 0;
    }
    try {
        TuiApp app(std::move(options));
        return app.run();
    } catch (const std::exception& exception) {
        std::error_code ec;
        const fs::path log = fs::temp_directory_path(ec) / "nexus-tui.log";
        std::ofstream output(log, std::ios::binary | std::ios::app);
        if (output) {
            output << now_display() << " fatal: " << exception.what() << "\n";
        }
        std::cerr << "tui: " << exception.what() << '\n';
        return 1;
    }
}

} // namespace nexus::cli

