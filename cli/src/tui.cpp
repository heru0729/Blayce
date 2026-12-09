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
#include "nexus/shared/preferences.h"
#include "nexus/shared/model_catalog.h"
#include "nexus/shared/context.h"
#include "nexus/shared/hardware.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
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
#include <utility>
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
namespace shared = nexus::shared;
using namespace nexus::runtime;

namespace nexus::cli {
namespace {

constexpr std::string_view kTuiVersion = "1.0";

bool copy_text_to_clipboard(const std::string& text, std::string& error)
{
#if defined(_WIN32)
    if (text.empty()) {
        error = "nothing to copy";
        return false;
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) {
        error = "text is not valid UTF-8";
        return false;
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(),
                        static_cast<int>(text.size()), wide.data(), length);
    if (!OpenClipboard(nullptr)) {
        error = "could not open the Windows clipboard";
        return false;
    }
    bool ok = false;
    if (EmptyClipboard()) {
        const std::size_t bytes =
            (wide.size() + 1) * sizeof(wchar_t);
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (memory != nullptr) {
            void* target = GlobalLock(memory);
            if (target != nullptr) {
                std::memcpy(target, wide.c_str(), bytes);
                GlobalUnlock(memory);
                if (SetClipboardData(CF_UNICODETEXT, memory) != nullptr) {
                    ok = true;
                }
            }
            if (!ok) {
                GlobalFree(memory);
            }
        }
    }
    CloseClipboard();
    if (!ok) {
        error = "could not write to the Windows clipboard";
    }
    return ok;
#else
    (void)text;
    error = "clipboard copy is available on Windows builds only";
    return false;
#endif
}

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

bool tui_japanese()
{
    const char* value = std::getenv("NEXUS_TUI_LANG");
    if (value == nullptr) {
        return false;
    }
    const std::string language = lower_ascii(value);
    return language == "ja" || language == "japanese";
}

const char* tui_tr(const char* english, const char* japanese)
{
    return tui_japanese() ? japanese : english;
}

void pop_last_utf8(std::string& text)
{
    while (!text.empty() &&
           (static_cast<unsigned char>(text.back()) & 0xc0) == 0x80) {
        text.pop_back();
    }
    if (!text.empty()) {
        text.pop_back();
    }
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
    if (const auto custom = environment_path("NEXUS_DATA_DIR");
        !custom.empty()) {
        return custom;
    }
    if (const auto legacy = environment_path("NEXUS_HUB_DATA_DIR");
        !legacy.empty()) {
        return legacy;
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
    if (display_width(text) <= max_width) {
        return std::string(text);
    }
    const int limit = max_width > 1 ? max_width - 1 : max_width;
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
        if (width + unit_width > limit) {
            break;
        }
        result.append(unit);
        width += unit_width;
        i += length;
    }
    if (max_width > 1) {
        result += "\xE2\x80\xA6";
    }
    return result;
}

std::string pad_to_width(std::string_view text, int target_width)
{
    std::string result = truncate_width(text, target_width);
    const int current = display_width(result);
    if (current < target_width) {
        result.append(static_cast<std::size_t>(target_width - current), ' ');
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

std::string sanitize_message_text(std::string_view input)
{
    std::string result;
    result.reserve(input.size());
    for (std::size_t i = 0; i < input.size();) {
        const unsigned char byte = static_cast<unsigned char>(input[i]);
        if (byte == 0x1b) {
            ++i;
            if (i < input.size() && input[i] == '[') {
                ++i;
                while (i < input.size()) {
                    const unsigned char code =
                        static_cast<unsigned char>(input[i]);
                    ++i;
                    if (code >= 0x40 && code <= 0x7e) {
                        break;
                    }
                }
            }
            continue;
        }
        if (byte < 0x20 && byte != '\n' && byte != '\t') {
            ++i;
            continue;
        }
        if (byte == 0x7f) {
            ++i;
            continue;
        }
        result.push_back(input[i]);
        ++i;
    }
    return result;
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
        if (line[i] == '`') {
            ++i;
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
    const std::string indentation(display_width(prefix), ' ');
    std::vector<std::string> output;
    bool code_block = false;
    std::istringstream input(sanitize_message_text(message.text));
    std::string line;
    bool first = true;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::string body_prefix = first ? prefix : indentation;
        if (line.rfind("```", 0) == 0) {
            const std::string fence =
                code_block ? "```" : line;
            code_block = !code_block;
            output.push_back(body_prefix + fence);
            first = false;
            continue;
        }
        if (code_block) {
            const std::string code_line =
                line.empty() ? std::string("\xE2\x94\x82")
                             : "\xE2\x94\x82 " + line;
            const auto wrapped =
                wrap_line(code_line, width - display_width(indentation));
            for (const std::string& text : wrapped) {
                output.push_back(indentation + text);
            }
            first = false;
            continue;
        }
        // Light Markdown block rendering: headings, quotes, bullets, rules.
        std::size_t marker = 0;
        while (marker < line.size() && line[marker] == ' ') {
            ++marker;
        }
        const std::string lead = line.substr(0, marker);
        std::string body = line.substr(marker);
        if (body.size() > 1 && body[0] == '#') {
            std::size_t hashes = 0;
            while (hashes < body.size() && body[hashes] == '#') {
                ++hashes;
            }
            if (hashes <= 6 &&
                (hashes == body.size() || body[hashes] == ' ')) {
                body = body.substr(std::min(body.size(), hashes + 1));
                line = lead + "\xE2\x96\x8C " + body;
            }
        } else if (body.rfind("> ", 0) == 0) {
            line = lead + "\xE2\x94\x82 " + body.substr(2);
        } else if (body.rfind("- ", 0) == 0 ||
                   body.rfind("* ", 0) == 0 ||
                   body.rfind("+ ", 0) == 0) {
            line = lead + "\xE2\x80\xA2 " + body.substr(2);
        } else if (body.size() >= 3 &&
                   body.find_first_not_of('-') == std::string::npos) {
            const int rule_width = std::max(3, width);
            line = lead;
            for (int i = 0; i < rule_width; ++i) {
                line += "\xE2\x94\x80";
            }
        }
        const std::string rendered = strip_inline_markdown(line);
        const auto wrapped = wrap_line(
            rendered, first ? content_width
                            : width - display_width(indentation));
        for (std::size_t i = 0; i < wrapped.size(); ++i) {
            output.push_back((i == 0 ? body_prefix : indentation) +
                             wrapped[i]);
        }
        first = false;
    }
    if (message.text.empty()) {
        output.push_back(prefix);
    } else if (message.text.back() == '\n') {
        output.push_back(indentation);
    }
    return output;
}

struct ScreenLine {
    std::string text;
    const char* color = nullptr;
    const char* background = nullptr;
};

// OpenCode "opencode" dark theme, mapped to the xterm-256 palette so the
// terminal UI works in Windows Terminal, conhost, and POSIX terminals.
constexpr const char* kColorText = "\x1b[38;5;255m";
constexpr const char* kColorMuted = "\x1b[38;5;244m";
constexpr const char* kColorFaint = "\x1b[38;5;238m";
constexpr const char* kColorAccent = "\x1b[38;5;111m";
constexpr const char* kColorSuccess = "\x1b[38;5;156m";
constexpr const char* kColorError = "\x1b[38;5;203m";
constexpr const char* kColorWarning = "\x1b[38;5;215m";
constexpr const char* kBgBase = "\x1b[48;5;232m";
constexpr const char* kBgRaised = "\x1b[48;5;234m";
constexpr const char* kBgPrompt = "\x1b[48;5;233m";

std::string split_input_line(const std::string& input, std::size_t index)
{
    std::size_t begin = 0;
    for (std::size_t line = 0; line < index; ++line) {
        const std::size_t next = input.find('\n', begin);
        if (next == std::string::npos) {
            return {};
        }
        begin = next + 1;
    }
    const std::size_t end = input.find('\n', begin);
    return input.substr(begin, end == std::string::npos ? std::string::npos
                                                       : end - begin);
}

std::size_t input_line_count(const std::string& input)
{
    if (input.empty()) {
        return 1;
    }
    return 1 + static_cast<std::size_t>(
                   std::count(input.begin(), input.end(), '\n'));
}

std::vector<ScreenLine> make_input_lines(const TuiRenderState& state,
                                         int width, bool fancy)
{
    std::vector<ScreenLine> lines;
    const bool palette = state.suggestions_visible &&
                         state.suggestions_title == "Command Palette";
    const int content_width = std::max(8, width);
    const int max_content_lines = std::min<int>(
        6, std::max<int>(1, static_cast<int>(input_line_count(state.input))));
    // OpenCode's prompt: a narrow surface with a coloured left rule, a
    // metadata row (agent · model · provider), and a shortcut footer.
    const std::string label =
        tui_tr("Message", "メッセージ");
    lines.push_back({"  " + label, kColorMuted, kBgBase});
    lines.push_back({"", nullptr, kBgPrompt});
    const std::string rule = fancy ? "┃" : "|";
    const std::string pad = fancy ? "┃ > " : "| > ";
    if (state.input.empty()) {
        const std::string placeholder =
            palette ? tui_tr("Filter commands...",
                             "コマンドを絞り"
                             "込む...")
                    : tui_tr("Message NEXUS...",
                             "NEXUSへメッセージ...");
        lines.push_back({truncate_width("  " + pad + placeholder,
                                        content_width),
                         kColorMuted, kBgPrompt});
    } else {
        const std::size_t count = input_line_count(state.input);
        for (std::size_t index = 0;
             index < count &&
             index < static_cast<std::size_t>(max_content_lines);
             ++index) {
            std::string text = split_input_line(state.input, index);
            if (index + 1 == count && text.size() < 8192) {
                text += fancy ? "▌" : "|";
            }
            lines.push_back({truncate_width("  " + pad + text,
                                            content_width),
                             index == 0 ? kColorText : kColorMuted,
                             kBgPrompt});
        }
        if (count > static_cast<std::size_t>(max_content_lines)) {
            lines.push_back({"  " + rule + " ...", kColorFaint, kBgPrompt});
        }
    }
    const std::string agent =
        state.agent_mode.empty() ? std::string("Build") : state.agent_mode;
    const std::string model = state.model.empty() ? "no model" : state.model;
    const std::string backend = state.backend.empty() ? "N/A" : state.backend;
    lines.push_back({truncate_width("  " + agent + " · " + model +
                                        " · " + backend,
                                    content_width),
                     kColorMuted, kBgPrompt});
    std::string hint;
    if (state.suggestions_visible &&
        state.suggestions_title == "Command Palette") {
        hint = width < 60
                   ? tui_tr("enter select  arrows move  esc close",
                            "Enter 選択  ↑↓ 移動  "
                            "Esc 閉じる")
                   : tui_tr("enter select  ·  arrows move  ·  "
                            "esc close",
                            "Enter 選択  ·  ↑↓ 移"
                            "動  ·  Esc 閉じる");
    } else if (width < 60) {
        hint = tui_tr("enter send  ·  Ctrl+P palette",
                      "Enter 送信  ·  Ctrl+P パレッ"
                      "ト");
    } else {
        hint = tui_tr("esc interrupt  ·  enter send  ·  shift+enter newline  "
                      "·  Ctrl+P palette",
                      "Esc 中断  ·  Enter 送信  ·  "
                      "Shift+Enter 改行  ·  Tab 補完  "
                      "·  Ctrl+P パレット");
    }
    lines.push_back({truncate_width("  " + hint, content_width),
                     kColorFaint, kBgBase});
    if (state.leader_active) {
        lines.push_back(
            {truncate_width(
                 tui_tr("Ctrl+X: B sidebar · M model · L sessions "
                        "· A agent · T terminal status · esc "
                        "cancel",
                        "Ctrl+X: B サイドバー · M "
                        "モデル · L セッシ"
                        "ョン · A エージェ"
                        "ント · T 端末状態 "
                        "· Esc キャンセル"),
                 content_width),
             kColorWarning, kBgBase});
    }
    if (!state.attached_files.empty() || state.queued_count != 0) {
        std::string footer = "  ";
        if (!state.attached_files.empty()) {
            footer += std::to_string(state.attached_files.size()) +
                      tui_tr(" attached", " 添付");
        }
        if (state.queued_count != 0) {
            if (footer.size() > 2) {
                footer += "  ·  ";
            }
            footer += std::to_string(state.queued_count) +
                      tui_tr(" queued", " 保留");
        }
        lines.push_back({truncate_width(footer, content_width),
                         kColorFaint, kBgBase});
    }
    return lines;
}

std::vector<ScreenLine> make_suggestion_lines(const TuiRenderState& state,
                                               int width, int max_height,
                                               bool fancy)
{
    (void)fancy;
    std::vector<ScreenLine> lines;
    if (!state.suggestions_visible || max_height < 3) {
        return lines;
    }
    std::string title = state.suggestions_title;
    if (tui_japanese()) {
        if (title == "Command Palette") {
            title = "コマンドパレット";
        } else if (title == "Commands") {
            title = "コマンド";
        } else if (title == "Models") {
            title = "モデル";
        } else if (title == "Sessions") {
            title = "セッション";
        } else if (title == "Languages") {
            title = "言語";
        } else if (title == "Catalog") {
            title = "カタログ";
        }
    }
    if (state.suggestions_title == "Command Palette" &&
        !state.suggestions_query.empty()) {
        title += "  " + state.suggestions_query;
    }
    lines.push_back({truncate_width(title, width), "\x1b[1;36m"});
    const int visible = std::max(1, max_height - 2);
    int first = 0;
    if (static_cast<int>(state.suggestion_selected) >= visible) {
        first = static_cast<int>(state.suggestion_selected) - visible + 1;
    }
    if (state.suggestions.empty()) {
        lines.push_back({truncate_width(state.suggestions_empty, width),
                         "\x1b[33m"});
    } else {
        for (int row = 0; row < visible; ++row) {
            const int index = first + row;
            if (index >= static_cast<int>(state.suggestions.size())) {
                break;
            }
            const auto& item =
                state.suggestions[static_cast<std::size_t>(index)];
            const bool selected =
                index == static_cast<int>(state.suggestion_selected);
            std::ostringstream text;
            text << (selected ? "\xE2\x80\xBA " : "  ") << item.label;
            if (!item.description.empty()) {
                text << "  " << item.description;
            }
            if (!item.usage.empty() && item.usage != item.label) {
                text << "  [" << item.usage << "]";
            }
            lines.push_back(
                {truncate_width(text.str(), width),
                 selected ? "\x1b[7m" : nullptr});
        }
    }
    lines.push_back({truncate_width(
                         width < 60
                             ? tui_tr("Tab/Enter select  Esc close",
                                      "Tab/Enter 選択  Esc 閉じる")
                             : tui_tr("Tab/Enter select  \xC2\xB7  "
                                      "Up/Down/Left/Right move  \xC2\xB7  Esc close",
                                      "Tab/Enter 選択  \xC2\xB7  ↑↓ 移動  "
                                      "\xC2\xB7  Esc 閉じる"),
                         width),
                     "\x1b[90m"});
    return lines;
}

std::vector<ScreenLine> make_status_lines(const TuiRenderState& state,
                                          int width)
{
    std::vector<ScreenLine> lines;
    const std::string backend =
        state.backend.empty() ? "N/A" : state.backend;
    const auto item = [&](std::string_view prefix) -> std::string {
        for (const auto& value : state.status_items) {
            if (value.rfind(prefix, 0) == 0) {
                return value;
            }
        }
        return std::string(prefix) + " N/A";
    };
    const std::string context = item("Context:");
    lines.push_back(
        {truncate_width(std::string(tui_tr("State: ", "状態: ")) +
                            state.status + "  \xC2\xB7  " +
                            backend,
                        width),
         state.status == "Ready"
             ? kColorSuccess
             : (state.status.find("failed") != std::string::npos ||
                state.status == "Error")
                   ? kColorError
                   : kColorWarning});
    std::string runtime_line;
    if (width < 60) {
        // Narrow terminals keep the two most useful readings instead of
        // truncating five fields into an ellipsis.
        std::string compact_context = context;
        compact_context.erase(
            std::remove(compact_context.begin(), compact_context.end(), ','),
            compact_context.end());
        const std::string marker = "Context: ";
        const std::size_t position = compact_context.find(marker);
        if (position != std::string::npos) {
            compact_context.replace(position, marker.size(), "Ctx: ");
        }
        runtime_line = item("RAM:") + " \xC2\xB7 " + compact_context;
    } else {
        runtime_line = item("RAM:") + "  \xC2\xB7  " + context;
        if (width >= 88 && width < 110) {
            runtime_line += "  \xC2\xB7  " + item("GPU:");
        }
        runtime_line += "  \xC2\xB7  " + item("Tok/s:");
    }
    if (width >= 110) {
        const std::string session =
            state.session.empty() ? "unsaved" : state.session;
        const std::string cwd = state.working_directory.empty()
                                    ? "?"
                                    : state.working_directory;
        runtime_line += "  \xC2\xB7  " +
                        std::string(tui_tr("Agent: ", "\u30a8\u30fc\u30b8"
                                                        "\u30a7\u30f3\u30c8: ")) +
                        state.agent_mode +
                        "  \xC2\xB7  " +
                        std::string(tui_tr("Session: ",
                                           "\u30bb\u30c3\u30b7\u30e7\u30f3: ")) +
                        session +
                        "  \xC2\xB7  " +
                        std::string(tui_tr("Cwd: ",
                                           "\u30ab\u30ec\u30f3\u30c8\u30c7\u30a3"
                                           "\u30ec\u30af\u30c8\u30ea: ")) +
                        cwd;
        if (width >= 140) {
            runtime_line += "  \xC2\xB7  " +
                            std::string(tui_tr("MCP: API tools",
                                               "MCP: API\u30c4\u30fc\u30eb"));
        }
    }
    lines.push_back(
        {truncate_width(runtime_line, width), "\x1b[90m"});
    return lines;
}

std::vector<ScreenLine> make_empty_lines(const TuiRenderState& state,
                                         int width)
{
    (void)width;
    std::vector<ScreenLine> lines;
    const std::string model = state.model.empty() ? "none" : state.model;
    const std::string backend =
        state.backend.empty() ? "N/A" : state.backend;
    if (state.welcome) {
        lines.push_back({tui_tr("Welcome to NEXUS CLI",
                                "NEXUS CLIへようこそ"),
                         "\x1b[1;36m"});
        lines.push_back({tui_tr("What can I help with?",
                                "何をお手伝いしましょうか？"),
                         "\x1b[1;37m"});
        lines.push_back({tui_tr("Ask anything. Everything stays on this PC.",
                                "何でも質問してください。データはこのPC内に留まります。"),
                         "\x1b[37m"});
        lines.push_back({"", nullptr});
        lines.push_back(
            {std::string(tui_tr("Model: ", "モデル: ")) + model +
                 "  \xC2\xB7  " + tui_tr("Backend: ", "バックエンド: ") +
                 backend + "  \xC2\xB7  " +
                 tui_tr("Model state: ", "モデル状態: ") +
                 state.model_state,
             "\x1b[90m"});
        lines.push_back(
            {std::to_string(state.model_count) +
                 tui_tr(" local model(s)", " ローカルモデル") +
                 "  \xC2\xB7  " + std::to_string(state.catalog_count) +
                 tui_tr(" catalog candidate(s)", " カタログ候補") +
                 "  \xC2\xB7  " +
                 tui_tr("Models: ", "モデル: ") +
                 state.models_directory,
             "\x1b[90m"});
        if (!state.recommended_model.empty()) {
            lines.push_back(
                {tui_tr("Recommended: ", "推奨: ") + state.recommended_model +
                     "  \xC2\xB7  /catalog list",
                 "\x1b[90m"});
        }
        lines.push_back(
            {tui_tr("Working directory: ", "作業ディレクトリ: ") +
                 state.working_directory,
             "\x1b[90m"});
        lines.push_back({"", nullptr});
        lines.push_back(
            {tui_tr("Type a message and press Enter  \xC2\xB7  "
                    "/ commands  \xC2\xB7  Ctrl+P palette",
                    "メッセージを入力してEnter  \xC2\xB7  / コマンド  "
                    "\xC2\xB7  Ctrl+P パレット"),
             "\x1b[90m"});
        lines.push_back(
            {tui_tr("Use /help for every key and command.",
                    "キーとコマンドの一覧は /help"),
             "\x1b[90m"});
    } else {
        lines.push_back({tui_tr("Ready for a local conversation.",
                                "ローカル会話の準備ができました。"),
                         "\x1b[37m"});
        if (state.sidebar_visible && width >= 70) {
            lines.push_back(
                {tui_tr("New Chat (Ctrl+N) opens a fresh session in a new tab.",
                        "New Chat (Ctrl+N) で新しいタブのセッションを開始します。"),
                 "\x1b[90m"});
        }
        lines.push_back(
            {std::string(tui_tr("Model: ", "モデル: ")) + model +
                 "  \xC2\xB7  " + tui_tr("Backend: ", "バックエンド: ") +
                 backend + "  \xC2\xB7  " +
                 tui_tr("Model state: ", "モデル状態: ") +
                 state.model_state,
             "\x1b[90m"});
        lines.push_back(
            {tui_tr("Type a message and press Enter. / commands  "
                    "Ctrl+P palette.",
                    "メッセージを入力してEnter。 / コマンド  Ctrl+P パレット。"),
             "\x1b[90m"});
    }
    return lines;
}

std::string render_plain_state(const TuiRenderState& state,
                               const TuiRenderOptions& options)
{
    std::ostringstream output;
    output << "NEXUS " << state.version << " CLI\n";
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
    for (const TuiMessage& message : state.notices) {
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

std::vector<ScreenLine> render_screen_message_lines(
    const TuiMessage& message, int width)
{
    std::vector<ScreenLine> lines;
    if (message.role == TuiMessage::Role::user) {
        // OpenCode user prompt: raised block, heavy left rule, padding 2.
        lines.push_back({"", nullptr, kBgRaised});
        const std::string user_text = sanitize_message_text(message.text);
        const auto wrapped = wrap_line(user_text.empty()
                                           ? std::string(" ")
                                           : user_text,
                                       std::max(8, width - 4));
        for (const std::string& text : wrapped) {
            lines.push_back({"\xE2\x94\x83  " + text, kColorText, kBgRaised});
        }
        lines.push_back({"", nullptr, kBgRaised});
        lines.push_back({"", nullptr, nullptr});
        return lines;
    }
    if (message.role == TuiMessage::Role::assistant) {
        const auto rendered =
            render_message_lines(message, std::max(8, width - 3));
        for (std::size_t i = 0; i < rendered.size(); ++i) {
            std::string text = rendered[i];
            if (i == 0 && text.rfind("NEXUS> ", 0) == 0) {
                text.erase(0, 7);
            } else if (i != 0 && text.size() >= 7 &&
                       text.rfind("       ", 0) == 0) {
                text.erase(0, 7);
            }
            lines.push_back({"   " + text, kColorText});
        }
        lines.push_back({"", nullptr, nullptr});
        return lines;
    }
    const bool error = message.role == TuiMessage::Role::error;
    const std::string prefix = error ? "\xE2\x9C\x96 " : "\xC2\xB7 ";
    const auto wrapped = wrap_line(prefix + message.text,
                                   std::max(8, width));
    for (const std::string& text : wrapped) {
        lines.push_back({text, error ? kColorError : kColorMuted});
    }
    return lines;
}

std::vector<ScreenLine> make_tabs_lines(const TuiRenderState& state,
                                        int width)
{
    std::vector<ScreenLine> lines;
    if (state.session_tabs.empty()) {
        return lines;
    }
    std::ostringstream text;
    std::size_t shown = 0;
    for (std::size_t index = 0; index < state.session_tabs.size(); ++index) {
        const bool active = index == state.active_tab;
        const std::string label = state.session_tabs[index];
        const std::string cell =
            std::string(active ? "[" : " ") + label +
            std::string(active ? "]" : " ");
        if (display_width(text.str()) + display_width(cell) + 2 > width) {
            break;
        }
        if (index != 0) {
            text << " ";
        }
        text << cell;
        ++shown;
    }
    if (shown < state.session_tabs.size()) {
        text << "  +" << (state.session_tabs.size() - shown)
             << tui_tr(" more", "他");
    }
    lines.push_back({truncate_width(text.str(), width), nullptr});
    return lines;
}

std::vector<ScreenLine> make_sidebar_lines(const TuiRenderState& state,
                                           int height)
{
    // OpenCode's docked sidebar: 42 columns by default, horizontal padding 2,
    // vertical padding 1, raised background, no frame, title at the top.
    const int width = 42;
    std::vector<ScreenLine> lines;
    const auto add = [&](std::string text, const char* color = nullptr,
                         const char* background = kBgRaised) {
        lines.push_back({truncate_width(text, width), color, background});
    };
    const std::string title =
        (state.session.empty() || state.session == "unsaved")
            ? tui_tr("New session", "新規セッション")
            : state.session;
    add("");
    add("  " + title, kColorText);
    add("");
    struct Item {
        const char* en;
        const char* ja;
    };
    const Item items[] = {
        {"New Session", "新規セッション"},
        {"Sessions", "セッション"},
        {"Models", "モデル"},
        {"Agents", "エージェント"},
        {"Commands", "コマンド"},
        {"Settings", "設定"},
        {"Help", "ヘルプ"},
    };
    for (std::size_t index = 0; index < 7; ++index) {
        const bool selected = index == state.sidebar_selected;
        std::string text = std::string(selected ? "▌ " : "  ") +
                           tui_tr(items[index].en, items[index].ja);
        add("  " + text,
            selected ? (state.sidebar_focus ? "\x1b[7m" : kColorText)
                     : kColorMuted);
    }
    add("");
    add("  " + std::string(tui_tr("RECENT SESSIONS", "最近のセッション")),
        kColorFaint);
    const std::size_t base = 7;
    const std::size_t max_recent = static_cast<std::size_t>(
        std::max(0, height - static_cast<int>(lines.size()) - 3));
    std::size_t shown = 0;
    for (const std::string& name : state.sidebar_recent_sessions) {
        if (shown >= max_recent) {
            break;
        }
        const std::size_t index = base + shown;
        const bool selected = index == state.sidebar_selected;
        std::string text = std::string(selected ? "▌ " : "  ") + name;
        if (!state.session.empty() && name == state.session) {
            text += " ·";
        }
        add("  " + text, selected ? kColorAccent : kColorMuted);
        ++shown;
    }
    if (shown == 0) {
        add("  " + std::string(tui_tr("(none yet)",
                                      "（まだありま"
                                      "せん）")),
            kColorFaint);
    }
    while (static_cast<int>(lines.size()) < height) {
        add("");
    }
    if (!lines.empty()) {
        lines.back() = {truncate_width(
                            "  " + std::string(tui_tr(
                                      "ctrl+b focus",
                                      "ctrl+b フォーカス")),
                            width),
                        kColorFaint, kBgRaised};
    }
    if (static_cast<int>(lines.size()) > height) {
        lines.resize(static_cast<std::size_t>(height));
    }
    return lines;
}

std::string render_screen_state(const TuiRenderState& state,
                                const TuiRenderOptions& options)
{
    if (!options.screen) {
        return render_plain_state(state, options);
    }
    const int width = std::max(20, options.width);
    const int height = std::max(8, options.height);
    const bool fancy = options.color;
    const bool show_sidebar = state.sidebar_visible && width >= 120 &&
                              height >= 16;
    const int sidebar_width = show_sidebar ? 42 : 0;
    const int main_width = width - sidebar_width;
    const int content_width = std::max(24, std::min(main_width - 4, 160));
    const int left = 2;
    const std::string model = state.model.empty() ? "none" : state.model;
    const std::string backend =
        state.backend.empty() ? "N/A" : state.backend;
    const std::string prefix(static_cast<std::size_t>(left), ' ');

    std::vector<ScreenLine> header;
    const std::string title = state.session.empty()
                                  ? std::string(tui_tr("New session",
                                                       "\u65b0\u898f"
                                                       "\u30bb\u30c3"
                                                       "\u30b7\u30e7"
                                                       "\u30f3"))
                                  : state.session;
    std::string context_label;
    for (const auto& item : state.status_items) {
        if (item.rfind("Context:", 0) == 0) {
            context_label = item;
            break;
        }
    }
    std::string first_line = "NEXUS CLI  \xC2\xB7  # " + title;
    if (!context_label.empty() &&
        display_width(first_line) + display_width(context_label) + 2 <=
            content_width) {
        first_line += std::string(
            static_cast<std::size_t>(content_width -
                                     display_width(first_line) -
                                     display_width(context_label)), ' ');
        first_line += context_label;
    }
    header.push_back(
        {truncate_width(first_line, content_width), kColorText});
    if (height >= 18) {
        header.push_back(
            {truncate_width(
                 std::string(tui_tr("model: ", "\u30e2\u30c7\u30eb: ")) +
                     model + "  \xC2\xB7  " +
                     tui_tr("session: ", "\u30bb\u30c3\u30b7\u30e7\u30f3: ") +
                     state.session + "  \xC2\xB7  " +
                     tui_tr("backend: ", "\u30d0\u30c3\u30af\u30a8\u30f3"
                                         "\u30c9: ") +
                     backend + "  \xC2\xB7  " +
                     tui_tr("models: ", "\u30e2\u30c7\u30eb\u6570: ") +
                     std::to_string(state.model_count),
                 content_width),
             kColorMuted});
        std::string rule;
        for (int i = 0; i < content_width; ++i) {
            rule += "\xE2\x94\x80";
        }
        header.push_back({rule, kColorFaint});
    } else {
        header.push_back(
            {truncate_width(std::string(tui_tr("model: ", "\u30e2\u30c7"
                                                        "\u30eb: ")) +
                                model + "  \xC2\xB7  " + state.session,
                            content_width),
             kColorMuted});
    }

    if (height >= 18 && content_width < 108) {
        const std::string separator = "  \xC2\xB7  ";
        const auto position = header[1].text.rfind(separator);
        if (position != std::string::npos) {
            header[1].text.resize(position);
        }
    }
    std::vector<ScreenLine> input =
        make_input_lines(state, content_width, fancy);
    if (height < 14 && input.size() >= 4) {
        input.erase(input.begin() + 2);
    }
    std::vector<ScreenLine> status =
        make_status_lines(state, content_width);
    if (width < 40) {
        status.clear();
        status.push_back(
            {truncate_width(
                 tui_tr("Terminal is too narrow (40 columns minimum); "
                        "resize the window.",
                        "\u7aef\u672b\u5e45\u304c\u72ed\u3059\u304e\u307e\u3059"
                        "\uff0840\u6841\u4ee5\u4e0a\u5fc5\u8981\uff09\u3002"),
                 content_width),
             "\x1b[31m"});
    }
    if (height < 14 && status.size() > 1) {
        status.resize(1);
    }
    std::vector<ScreenLine> tabs =
        height >= 12 ? make_tabs_lines(state, content_width)
                     : std::vector<ScreenLine>{};

    // Runtime notices (model load, catalog guidance, errors) belong above the
    // composer, never inside the assistant's answer body.
    std::vector<ScreenLine> notices;
    {
        const int max_rows = height >= 20 ? 3 : (height >= 14 ? 2 : 1);
        for (const auto& message : state.notices) {
            if (message.role != TuiMessage::Role::info &&
                message.role != TuiMessage::Role::error) {
                continue;
            }
            const auto lines =
                render_screen_message_lines(message, content_width);
            notices.insert(notices.end(), lines.begin(), lines.end());
        }
        if (static_cast<int>(notices.size()) > max_rows) {
            notices.erase(notices.begin(),
                          notices.begin() +
                              static_cast<std::ptrdiff_t>(
                                  notices.size() - max_rows));
        }
    }


    const int fixed = static_cast<int>(header.size() + tabs.size() +
                                       notices.size() + input.size() +
                                       status.size());
    int suggestion_height = 0;
    if (state.suggestions_visible) {
        const int available = height - fixed;
        if (available >= 3) {
            suggestion_height = std::min(
                10, std::max(3, static_cast<int>(
                                     state.suggestions.size()) + 2));
            int limit = available;
            if (height >= 16) {
                limit = std::max(3, available - 5);
            }
            suggestion_height = std::min(suggestion_height, limit);
            suggestion_height = std::min(suggestion_height, available);
            if (suggestion_height < 3) {
                suggestion_height = 0;
            }
        }
    }
    const int body_height =
        std::max(0, height - fixed - suggestion_height);

    std::vector<ScreenLine> body;
    bool has_conversation = false;
    for (const auto& message : state.messages) {
        if (message.role == TuiMessage::Role::user ||
            message.role == TuiMessage::Role::assistant) {
            has_conversation = true;
            break;
        }
    }
    if (has_conversation) {
        for (const auto& message : state.messages) {
            if (message.role != TuiMessage::Role::user &&
                message.role != TuiMessage::Role::assistant) {
                continue;
            }
            const auto lines =
                render_screen_message_lines(message, content_width);
            body.insert(body.end(), lines.begin(), lines.end());
        }
    } else {
        body = make_empty_lines(state, content_width);
    }

    if (static_cast<int>(body.size()) > body_height) {
        const int max_first = std::max(
            0, static_cast<int>(body.size()) - body_height);
        const int first =
            std::max(0, max_first - static_cast<int>(std::min(
                                      state.scroll,
                                      static_cast<std::size_t>(max_first))));
        body.erase(body.begin(), body.begin() + first);
        if (static_cast<int>(body.size()) > body_height) {
            body.resize(static_cast<std::size_t>(body_height));
        }
    } else if (static_cast<int>(body.size()) < body_height) {
        const int missing = body_height - static_cast<int>(body.size());
        if (has_conversation) {
            body.insert(body.begin(), static_cast<std::size_t>(missing),
                        ScreenLine{"", nullptr});
        } else {
            const int top = std::min(1, missing);
            body.insert(body.begin(), static_cast<std::size_t>(top),
                        ScreenLine{"", nullptr});
            const int bottom = missing - top;
            body.insert(body.end(), static_cast<std::size_t>(bottom),
                        ScreenLine{"", nullptr});
        }
    }

    const auto suggestions = make_suggestion_lines(
        state, content_width, suggestion_height, fancy);

    std::ostringstream output;
    output << "\x1b[H\x1b[2J";
    std::vector<ScreenLine> rows;
    rows.reserve(header.size() + tabs.size() + body.size() +
                 suggestions.size() + notices.size() + input.size() +
                 status.size());
    rows.insert(rows.end(), header.begin(), header.end());
    rows.insert(rows.end(), tabs.begin(), tabs.end());
    rows.insert(rows.end(), body.begin(), body.end());
    rows.insert(rows.end(), suggestions.begin(), suggestions.end());
    rows.insert(rows.end(), notices.begin(), notices.end());
    rows.insert(rows.end(), input.begin(), input.end());
    rows.insert(rows.end(), status.begin(), status.end());
    const std::vector<ScreenLine> sidebar =
        show_sidebar
            ? make_sidebar_lines(state, static_cast<int>(rows.size()))
            : std::vector<ScreenLine>{};
    for (std::size_t index = 0; index < rows.size(); ++index) {
        if (show_sidebar) {
            const ScreenLine& side = sidebar[index];
            if (options.color && side.background != nullptr) {
                output << side.background;
            }
            if (options.color && side.color != nullptr) {
                output << side.color;
            }
            output << pad_to_width(side.text, sidebar_width);
            if (options.color &&
                (side.color != nullptr || side.background != nullptr)) {
                output << "\x1b[0m";
            }
        }
        const ScreenLine& line = rows[index];
        if (options.color && line.background != nullptr) {
            output << line.background;
        }
        if (options.color && line.color != nullptr) {
            output << line.color;
        }
        const std::string content =
            line.text.empty() ? std::string{} : prefix + line.text;
        output << truncate_width(content, main_width);
        if (options.color &&
            (line.color != nullptr || line.background != nullptr)) {
            output << "\x1b[0m";
        }
        output << "\x1b[K\r\n";
    }
    std::string result = output.str();
    if (result.size() >= 2 &&
        result.compare(result.size() - 2, 2, "\r\n") == 0) {
        result.resize(result.size() - 2);
    }
    return result;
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
            } else if (argument == "--no-prefix-cache") {
                options.prefix_cache = false;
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
        if (line.rfind("# name:", 0) == 0 && current == nullptr) {
            session.name = trim(line.substr(7));
            continue;
        }
        if (line.rfind("# created:", 0) == 0 && current == nullptr) {
            continue;
        }
        if (!line.empty() && line[0] == '#' && current == nullptr) {
            continue;
        }
        bool escaped = false;
        if (!line.empty() && line[0] == '\\') {
            line.erase(line.begin());
            escaped = true;
        }
        if (!escaped && line.rfind("You: ", 0) == 0) {
            session.messages.push_back(
                {TuiMessage::Role::user, line.substr(5)});
            current = &session.messages.back();
        } else if (!escaped && line.rfind("NEXUS: ", 0) == 0) {
            session.messages.push_back(
                {TuiMessage::Role::assistant, line.substr(7)});
            current = &session.messages.back();
        } else if (!escaped && line.rfind("Assistant: ", 0) == 0) {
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
    output << "# NEXUS CLI session\n"
           << "# name: " << sanitize_name(chosen) << "\n"
           << "# created: " << now_display() << "\n";
    for (const TuiMessage& message : session.messages) {
        const char* role_prefix = nullptr;
        if (message.role == TuiMessage::Role::user) {
            role_prefix = "You: ";
        } else if (message.role == TuiMessage::Role::assistant) {
            role_prefix = "NEXUS: ";
        }
        if (role_prefix == nullptr) {
            continue;
        }
        std::istringstream lines(message.text);
        std::string line;
        bool first_line = true;
        while (std::getline(lines, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (!first_line &&
                (line.rfind("You: ", 0) == 0 ||
                 line.rfind("NEXUS: ", 0) == 0 ||
                 line.rfind("Assistant: ", 0) == 0 ||
                 line.rfind("\\", 0) == 0)) {
                line.insert(line.begin(), '\\');
            }
            if (first_line) {
                output << role_prefix;
            }
            output << line << "\n";
            first_line = false;
        }
        if (first_line) {
            output << role_prefix << "\n";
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
    if (file != last) {
        fs::remove(last, ec);
        ec.clear();
        fs::copy_file(file, last, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "session saved, but last-chat copy failed: " +
                    ec.message();
            return false;
        }
    }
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
    } else if (name == "/new") {
        command.kind = TuiCommandKind::new_session;
    } else if (name == "/undo") {
        command.kind = TuiCommandKind::undo;
    } else if (name == "/redo") {
        command.kind = TuiCommandKind::redo;
    } else if (name == "/agent" || name == "/mode") {
        command.kind = TuiCommandKind::agent;
    } else if (name == "/attach" || name == "/file") {
        command.kind = TuiCommandKind::attach;
    } else if (name == "/write") {
        command.kind = TuiCommandKind::write;
    } else if (name == "/commands" || name == "/palette") {
        command.kind = TuiCommandKind::commands;
    } else if (name == "/session") {
        command.kind = TuiCommandKind::session;
    } else if (name == "/sessions") {
        command.kind = TuiCommandKind::sessions;
    } else if (name == "/clear") {
        command.kind = TuiCommandKind::clear;
    } else if (name == "/copy") {
        command.kind = TuiCommandKind::copy;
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
    } else if (name == "/lang" || name == "/language") {
        command.kind = TuiCommandKind::lang;
    } else if (name == "/catalog") {
        command.kind = TuiCommandKind::catalog;
    } else {
        command.kind = TuiCommandKind::unknown;
        command.error = "unknown command; run /help";
    }
    return command;
}

bool tui_fuzzy_match(std::string_view query, std::string_view text)
{
    const std::string needle = lower_ascii(std::string(query));
    const std::string haystack = lower_ascii(std::string(text));
    if (needle.empty()) {
        return true;
    }
    std::size_t position = 0;
    for (const char character : needle) {
        position = haystack.find(character, position);
        if (position == std::string::npos) {
            return false;
        }
        ++position;
    }
    return true;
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
        shift_tab,
        escape,
        ctrl_c,
        ctrl_d,
        ctrl_l,
        ctrl_j,
        ctrl_p,
        ctrl_b,
        ctrl_o,
        ctrl_r,
        ctrl_x,
        ctrl_n,
        scroll_up,
        scroll_down,
        resize,
    };
    Type type = Type::none;
    std::string text;
    bool ctrl = false;
    bool shift = false;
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
                           ENABLE_MOUSE_INPUT | ENABLE_QUICK_EDIT_MODE;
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

    void invalidate_frame() { last_lines_.clear(); }

    // Writes only rows that changed since the previous frame. The renderer
    // still produces a complete frame so resize, color mode, and tests keep a
    // single source of truth.
    void draw_frame(std::string_view frame, bool force_full = false)
    {
        constexpr std::string_view clear_prefix = "\x1b[H\x1b[2J";
        if (frame.substr(0, clear_prefix.size()) == clear_prefix) {
            frame.remove_prefix(clear_prefix.size());
        }
        std::vector<std::string> lines;
        std::size_t start = 0;
        while (start <= frame.size()) {
            const std::size_t separator = frame.find("\r\n", start);
            if (separator == std::string_view::npos) {
                lines.emplace_back(frame.substr(start));
                break;
            }
            lines.emplace_back(frame.substr(start, separator - start));
            start = separator + 2;
        }
        if (force_full || last_lines_.empty() ||
            last_lines_.size() != lines.size()) {
            std::string output(clear_prefix);
            for (std::size_t index = 0; index < lines.size(); ++index) {
                output += lines[index];
                output += "\x1b[K";
                if (index + 1 < lines.size()) {
                    output += "\r\n";
                }
            }
            write(output);
            last_lines_ = std::move(lines);
            return;
        }
        std::string output;
        for (std::size_t index = 0; index < lines.size(); ++index) {
            if (lines[index] == last_lines_[index]) {
                continue;
            }
            output += "\x1b[" + std::to_string(index + 1) + ";1H";
            output += lines[index];
            output += "\x1b[K";
        }
        if (!output.empty()) {
            write(output);
        }
        last_lines_ = std::move(lines);
    }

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
            if (record.EventType == MOUSE_EVENT) {
                const MOUSE_EVENT_RECORD& mouse = record.Event.MouseEvent;
                if ((mouse.dwEventFlags & MOUSE_WHEELED) != 0) {
                    const short delta = static_cast<short>(
                        HIWORD(mouse.dwButtonState));
                    if (delta != 0) {
                        pending_keys_.push_back(
                            {delta > 0 ? KeyEvent::Type::scroll_up
                                       : KeyEvent::Type::scroll_down,
                             {}});
                    }
                }
                continue;
            }
            if (record.EventType != KEY_EVENT ||
                !record.Event.KeyEvent.bKeyDown) {
                continue;
            }
            const KEY_EVENT_RECORD& key = record.Event.KeyEvent;
            if (key.wVirtualKeyCode == VK_PROCESSKEY) {
                continue;
            }
            const DWORD control = key.dwControlKeyState;
            const bool ctrl = (control & (LEFT_CTRL_PRESSED |
                                          RIGHT_CTRL_PRESSED)) != 0;
            const bool shift = (control & SHIFT_PRESSED) != 0;
            const wchar_t character = key.uChar.UnicodeChar;
            KeyEvent event;
            event.ctrl = ctrl;
            event.shift = shift;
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
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'P' || character == 16)) {
                event.type = KeyEvent::Type::ctrl_p;
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'B' || character == 2)) {
                event.type = KeyEvent::Type::ctrl_b;
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'O' || character == 15)) {
                event.type = KeyEvent::Type::ctrl_o;
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'X' || character == 24)) {
                event.type = KeyEvent::Type::ctrl_x;
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'N' || character == 14)) {
                event.type = KeyEvent::Type::ctrl_n;
            } else if (ctrl &&
                       (key.wVirtualKeyCode == 'R' || character == 18)) {
                event.type = KeyEvent::Type::ctrl_r;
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
                    event.type = shift ? KeyEvent::Type::shift_tab
                                       : KeyEvent::Type::tab;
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
        if (byte == 16) return {KeyEvent::Type::ctrl_p, {}};
        if (byte == 2) return {KeyEvent::Type::ctrl_b, {}};
        if (byte == 15) return {KeyEvent::Type::ctrl_o, {}};
        if (byte == 18) return {KeyEvent::Type::ctrl_r, {}};
        if (byte == 24) return {KeyEvent::Type::ctrl_x, {}};
        if (byte == 14) return {KeyEvent::Type::ctrl_n, {}};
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
            case 'Z': return {KeyEvent::Type::shift_tab, {}};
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
    std::vector<std::string> last_lines_;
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
    [[maybe_unused]] std::uint64_t last_kernel_ = 0;
    [[maybe_unused]] std::uint64_t last_user_ = 0;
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

std::vector<TuiSuggestion> slash_command_suggestions()
{
    return {
        {"/help", "Show categorized help and key bindings",
         "/help", "/help"},
        {"/new", "Start a new session (keeps the current tab)",
         "/new", "/new"},
        {"/model", "Select or change the active model",
         "/model [name|index|path]", "/model "},
        {"/copy", "Copy the last NEXUS reply to the clipboard", "/copy",
         "/copy"},
        {"/undo", "Undo the last conversation turn", "/undo", "/undo"},
        {"/redo", "Redo an undone conversation turn", "/redo", "/redo"},
        {"/agent", "Show or change the agent mode",
         "/agent <show|plan|build>", "/agent "},
        {"/attach", "Attach file contents to the next message",
         "/attach <path...|list|clear>", "/attach "},
        {"/write", "Create a file from the given text (Build mode)",
         "/write <path> <text>", "/write "},
        {"/commands", "List all commands and key bindings", "/commands",
         "/commands"},
        {"/session", "Manage saved sessions",
         "/session <list|new|save|open|rename|delete>", "/session "},
        {"/sessions", "List saved sessions", "/sessions", "/sessions"},
        {"/clear", "Clear the current conversation", "/clear", "/clear"},
        {"/history", "Show the current conversation", "/history",
         "/history"},
        {"/stats", "Show last generation and context stats", "/stats",
         "/stats"},
        {"/hardware", "Show CPU, RAM, GPU and Vulkan information",
         "/hardware", "/hardware"},
        {"/backend", "Show or change the backend preference",
         "/backend <auto|cpu|vulkan>", "/backend "},
        {"/lang", "Show or change the preferred answer language",
         "/lang <auto|ja|en|ko|zh|fr|de|es>", "/lang "},
        {"/catalog", "Search the verified reference model catalog",
         "/catalog <list|search|recommend|info|download>", "/catalog "},
        {"/settings", "Show or change settings",
         "/settings <threads|context|max-tokens|backend|agent|sidebar|welcome>",
         "/settings "},
        {"/benchmark", "Run a measured benchmark on the loaded model",
         "/benchmark", "/benchmark"},
        {"/cancel", "Cancel the running generation", "/cancel", "/cancel"},
        {"/exit", "Exit NEXUS (alias /quit)", "/exit", "/exit"},
    };
}

std::vector<TuiSuggestion> command_palette_suggestions()
{
    return slash_command_suggestions();
}

std::string session_display_name(const TuiSession& session)
{
    if (!session.name.empty()) {
        return session.name;
    }
    if (!session.path.empty()) {
        return path_to_utf8(session.path.stem());
    }
    return "unsaved";
}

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

struct TransientMessage {
    std::size_t anchor = 0;
    TuiMessage message;
};

enum class AgentMode { plan, build };

const char* agent_mode_name(AgentMode mode)
{
    return mode == AgentMode::plan ? "Plan" : "Build";
}

AgentMode agent_mode_from_text(std::string_view text)
{
    return lower_ascii(std::string(text)) == "plan" ? AgentMode::plan
                                                    : AgentMode::build;
}

struct TabState {
    TuiSession session;
    std::vector<TransientMessage> transient;
    shared::ResponseLanguage hint =
        shared::ResponseLanguage::automatic;
    std::vector<std::vector<TuiMessage>> undo;
    std::vector<std::vector<TuiMessage>> redo;
};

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
        , preferences_file_(data_directory_ / "preferences.ini")
    {
        load_settings();
        preferences_ = shared::load_preferences_from(preferences_file_);
        show_welcome_ = !welcome_shown_;
        tabs_.push_back(TabState{});
        if (!options_.models_directory.empty()) {
            models_directory_ = options_.models_directory;
        }
        if (models_directory_.empty()) {
            models_directory_ = data_directory_ / "models";
        }
        width_ = options_.width;
        height_ = options_.height;
        if (const auto custom = environment_path("NEXUS_CLI_LOG");
            !custom.empty()) {
            log_path_ = custom;
        } else if (const auto legacy = environment_path("NEXUS_TUI_LOG");
                   !legacy.empty()) {
            log_path_ = legacy;
        } else {
            std::error_code ec;
            log_path_ = fs::temp_directory_path(ec) / "nexus-cli.log";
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
                startup_error_ = "Model load failed; use /model to select a model.";
                log("startup model load failed");
                refresh_models();
                auto_select_model();
            }
        } else {
            refresh_models();
            auto_select_model();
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
        fs::path tui_file = data_directory_ / "cli-settings.ini";
        std::error_code settings_error;
        if (!fs::exists(tui_file, settings_error)) {
            tui_file = data_directory_ / "tui-settings.ini";
        }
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
            } else if (key == "welcome_shown") {
                welcome_shown_ = value == "1";
            } else if (key == "agent") {
                agent_mode_ = agent_mode_from_text(value);
            } else if (key == "sidebar") {
                sidebar_visible_ = value == "1";
            }
        }
        // Legacy settings are read-only here so the CLI does not rewrite the
        // previous GUI settings file.
        const fs::path legacy_file = data_directory_ / "settings.ini";
        std::ifstream legacy(legacy_file, std::ios::binary);
        while (std::getline(legacy, line)) {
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
        const fs::path file = data_directory_ / "cli-settings.ini";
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
               << "last_model=" << path_to_utf8(last_model_) << "\n"
               << "welcome_shown=" << (welcome_shown_ ? 1 : 0) << "\n"
               << "agent=" << agent_mode_name(agent_mode_) << "\n"
               << "sidebar=" << (sidebar_visible_ ? 1 : 0) << "\n";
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

    void auto_select_model()
    {
        if (engine_ != nullptr) {
            return;
        }
        std::error_code ec;
        if (!last_model_.empty() && fs::is_regular_file(last_model_, ec)) {
            log("auto-selecting last model " + path_to_utf8(last_model_));
            if (load_model(last_model_)) {
                return;
            }
            add_info("Last model could not be loaded; choosing another local "
                     "model.");
        }
        if (models_.empty()) {
            add_info("No local GGUF model found in " +
                     path_to_utf8(models_directory_) + ".");
            const auto candidates = catalog_candidates(true, true);
            if (!candidates.empty()) {
                add_info("Runtime-supported catalog candidates (not "
                         "downloaded):");
                std::size_t shown = 0;
                for (const auto& entry : candidates) {
                    if (shown >= 4) {
                        break;
                    }
                    const auto& model = *entry.second;
                    std::ostringstream line;
                    line << "  " << model.name << " | " << model.quantization
                         << " | " << human_bytes(model.file_size_bytes)
                         << " | /catalog info " << (entry.first + 1);
                    add_info(line.str());
                    ++shown;
                }
            }
            const std::string recommended = recommended_catalog_label();
            if (!recommended.empty()) {
                add_info("Recommended catalog model: " + recommended +
                         ". Run /catalog list and /catalog info <n> for the "
                         "source URL, then import the GGUF with 'nexus models "
                         "import <file.gguf>'.");
            }
            add_info("Use /model to see local and catalog candidates.");
            return;
        }
        const auto preferred = std::find_if(
            models_.begin(), models_.end(), [](const ModelEntry& model) {
                return lower_ascii(model.architecture) == "qwen2" &&
                       model.bytes <= 2ULL * 1024ULL * 1024ULL * 1024ULL;
            });
        if (preferred != models_.end() && load_model(preferred->path)) {
            return;
        }
        for (const ModelEntry& model : models_) {
            if (model.error.empty() && load_model(model.path)) {
                return;
            }
        }
        add_error("No local model could be loaded. Run /model for details.");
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
        engine_options.prefix_cache = options_.prefix_cache;
        try {
            auto engine = Engine::load(path, engine_options);
            engine_ = std::move(engine);
            info_ = engine_->info();
            model_path_ = path;
            last_model_ = path;
            status_ = "Ready";
            status_cache_.clear();
            refresh_context_usage();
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
            reset_context_tracking();
            add_error(std::string("Model load failed: ") + exception.what());
            log("model load failed " + path_to_utf8(path) + " error=" +
                exception.what());
            return false;
        }
    }

    std::string build_prompt(const std::string& prompt) const
    {
        std::vector<ChatTurn> turns;
        const std::string system_prompt = system_prompt_for(prompt);
        if (!system_prompt.empty()) {
            turns.push_back({ChatRole::system, system_prompt});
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

    struct PreparedPrompt {
        std::string text;
        shared::ContextPlan plan;
        double compression_ms = 0.0;
        bool fits = true;
    };

    std::string system_prompt_for(const std::string& prompt) const
    {
        const shared::ResponseLanguage language =
            shared::resolve_response_language(
                preferences_.response_language, conversation_language_hint_,
                prompt);
        std::string system_prompt = system_prompt_.empty()
                                        ? default_tui_system_prompt()
                                        : system_prompt_;
        if (language != shared::ResponseLanguage::automatic) {
            system_prompt =
                shared::apply_language_instruction(system_prompt, language);
        }
        if (agent_mode_ == AgentMode::plan) {
            system_prompt +=
                "\nAgent mode: Plan. Analyze the request and produce a "
                "step-by-step plan. Do not claim to modify files, run code, "
                "or execute tests.";
        } else {
            system_prompt +=
                "\nAgent mode: Build. Propose concrete edits and file "
                "contents. The user creates files with /write; NEXUS does "
                "not execute code or tests.";
        }
        return system_prompt;
    }

    std::string format_prepared_prompt(
        const std::string& system_prompt,
        const shared::ContextPlan& plan,
        const std::string& prompt,
        bool include_summary) const
    {
        std::vector<ChatTurn> turns;
        if (!system_prompt.empty()) {
            turns.push_back({ChatRole::system, system_prompt});
        }
        if (include_summary && !plan.summary.empty()) {
            turns.push_back({ChatRole::system, plan.summary});
        }
        for (const auto& message : plan.messages) {
            turns.push_back({message.role == "assistant"
                                 ? ChatRole::assistant
                                 : ChatRole::user,
                             message.text});
        }
        turns.push_back({ChatRole::user, prompt});
        const ChatTemplateKind kind =
            info_.chat_template == ChatTemplateKind::none
                ? ChatTemplateKind::none
                : info_.chat_template;
        return format_chat_messages(kind, turns, true);
    }

    PreparedPrompt prepare_prompt(const std::string& prompt) const
    {
        const auto started = std::chrono::steady_clock::now();
        PreparedPrompt prepared;
        const std::string system_prompt = system_prompt_for(prompt);
        const auto count_tokens = [this](std::string_view text) {
            if (engine_ != nullptr) {
                try {
                    const auto tokens = engine_->tokenizer().encode(
                        text, EncodeOptions{false, false});
                    return static_cast<std::uint32_t>(tokens.size());
                } catch (const std::exception&) {
                }
            }
            return static_cast<std::uint32_t>(text.size() / 4 + 1);
        };
        std::vector<shared::ContextMessage> history;
        for (const TuiMessage& message : session_.messages) {
            if (message.role == TuiMessage::Role::user) {
                history.push_back({"user", message.text});
            } else if (message.role == TuiMessage::Role::assistant) {
                history.push_back({"assistant", message.text});
            }
        }
        const std::uint32_t budget = info_.context_length;
        prepared.plan = shared::plan_context(
            system_prompt, {}, history, budget, count_tokens,
            max_tokens_ + count_tokens(prompt) + 16);
        prepared.text = format_prepared_prompt(
            system_prompt, prepared.plan, prompt, true);

        if (engine_ != nullptr && info_.context_length != 0) {
            const auto exact_count = [this](const std::string& text) {
                try {
                    const auto tokens = engine_->tokenizer().encode(
                        text, EncodeOptions{info_.add_bos, true});
                    return static_cast<std::uint32_t>(tokens.size());
                } catch (const std::exception&) {
                    return static_cast<std::uint32_t>(text.size() / 4 + 1);
                }
            };
            if (prepared.plan.action != shared::ContextAction::none) {
                shared::ContextPlan full_plan;
                full_plan.system_prompt = system_prompt;
                full_plan.messages = history;
                prepared.plan.original_tokens = exact_count(
                    format_prepared_prompt(system_prompt, full_plan, prompt,
                                           false));
            }
            std::uint32_t exact = exact_count(prepared.text);
            while (exact + max_tokens_ > info_.context_length &&
                   !prepared.plan.messages.empty()) {
                prepared.plan.messages.erase(
                    prepared.plan.messages.begin());
                ++prepared.plan.removed_messages;
                prepared.plan.action = shared::ContextAction::rebuild;
                prepared.text = format_prepared_prompt(
                    system_prompt, prepared.plan, prompt, true);
                exact = exact_count(prepared.text);
            }
            if (exact + max_tokens_ > info_.context_length &&
                !prepared.plan.summary.empty()) {
                prepared.plan.action = shared::ContextAction::rebuild;
                prepared.plan.summary.clear();
                prepared.plan.used_extractive_summary = false;
                prepared.text = format_prepared_prompt(
                    system_prompt, prepared.plan, prompt, false);
                exact = exact_count(prepared.text);
            }
            prepared.plan.planned_tokens = exact;
            prepared.fits = exact + max_tokens_ <= info_.context_length;
        } else {
            prepared.plan.planned_tokens = prepared.plan.original_tokens;
        }
        prepared.compression_ms =
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started)
                .count();
        return prepared;
    }

    std::string model_label() const
    {
        if (model_path_.empty()) {
            return "none";
        }
        return path_to_utf8(model_path_.filename());
    }

    std::string build_context_prompt() const
    {
        std::vector<ChatTurn> turns;
        const shared::ResponseLanguage language =
            shared::resolve_response_language(
                preferences_.response_language, conversation_language_hint_,
                "");
        std::string system_prompt = system_prompt_.empty()
                                        ? default_tui_system_prompt()
                                        : system_prompt_;
        if (language != shared::ResponseLanguage::automatic) {
            system_prompt =
                shared::apply_language_instruction(system_prompt, language);
        }
        if (!system_prompt.empty()) {
            turns.push_back({ChatRole::system, system_prompt});
        }
        for (const TuiMessage& message : session_.messages) {
            if (message.role == TuiMessage::Role::user) {
                turns.push_back({ChatRole::user, message.text});
            } else if (message.role == TuiMessage::Role::assistant) {
                turns.push_back({ChatRole::assistant, message.text});
            }
        }
        if (turns.empty()) {
            return {};
        }
        const ChatTemplateKind kind =
            info_.chat_template == ChatTemplateKind::none
                ? ChatTemplateKind::none
                : info_.chat_template;
        return format_chat_messages(kind, turns, true);
    }

    void reset_context_tracking()
    {
        context_used_ = 0;
        context_prompt_tokens_ = 0;
        streamed_tokens_ = 0;
        last_context_original_ = 0;
        last_context_planned_ = 0;
        last_context_removed_ = 0;
        last_context_action_ = shared::ContextAction::none;
        last_compression_ms_ = 0.0;
        has_stats_ = false;
        last_stats_ = GenerationStats{};
        status_cache_.clear();
    }

    void refresh_context_usage()
    {
        context_prompt_tokens_ = 0;
        streamed_tokens_ = 0;
        context_used_ = 0;
        status_cache_.clear();
        if (!engine_) {
            return;
        }
        try {
            const std::string history = build_context_prompt();
            if (history.empty()) {
                return;
            }
            const auto tokens = engine_->tokenizer().encode(
                history, EncodeOptions{info_.add_bos, true});
            context_used_ = static_cast<std::uint32_t>(tokens.size());
        } catch (const std::exception&) {
            context_used_ = 0;
        }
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
        const auto now = std::chrono::steady_clock::now();
        if (!status_cache_.empty() &&
            now - status_sampled_at_ < std::chrono::seconds(1)) {
            return status_cache_;
        }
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
        if (has_stats_ && last_stats_.prompt_tokens != 0) {
            const auto percent = static_cast<int>(
                static_cast<std::uint64_t>(
                    last_stats_.cached_prompt_tokens) *
                100 / last_stats_.prompt_tokens);
            items.push_back("Cache: " + std::to_string(percent) + "%");
        } else {
            items.push_back("Cache: N/A");
        }
        items.push_back(shared::format_context_compact(
            context_used_, info_.context_length));
        items.push_back("Lang: " +
                        std::string(shared::to_code(
                            preferences_.response_language)));
        items.push_back("Backend: " + backend_label());
        status_cache_ = items;
        status_sampled_at_ = now;
        return items;
    }

    std::string format_rate(double value) const
    {
        std::ostringstream stream;
        stream << std::fixed << std::setprecision(1) << value;
        return stream.str();
    }

    static std::string relative_time(std::filesystem::file_time_type time)
    {
        const auto now = std::filesystem::file_time_type::clock::now();
        if (time > now) {
            return "just now";
        }
        const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(
                                 now - time)
                                 .count();
        if (minutes < 1) {
            return "just now";
        }
        if (minutes < 60) {
            return std::to_string(minutes) + "m ago";
        }
        const auto hours = minutes / 60;
        if (hours < 24) {
            return std::to_string(hours) + "h ago";
        }
        return std::to_string(hours / 24) + "d ago";
    }

    static std::size_t count_session_messages(const fs::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        std::string line;
        std::size_t count = 0;
        while (std::getline(input, line)) {
            if (line.rfind("You:", 0) == 0 ||
                line.rfind("NEXUS:", 0) == 0 ||
                line.rfind("Assistant:", 0) == 0) {
                ++count;
            }
        }
        return count;
    }

    void refresh_session_choices()
    {
        session_choices_.clear();
        std::string error;
        const auto sessions = store_.list(error);
        if (!error.empty()) {
            return;
        }
        for (const auto& session : sessions) {
            TuiSuggestion item;
            item.label = session.name;
            item.description =
                std::to_string(count_session_messages(session.path)) +
                " messages | " + human_bytes(session.bytes) + " | " +
                relative_time(session.modified);
            session_choices_.push_back(std::move(item));
        }
    }

    void refresh_recent_sessions()
    {
        recent_sessions_.clear();
        std::string error;
        const auto sessions = store_.list(error);
        if (!error.empty()) {
            return;
        }
        for (const auto& session : sessions) {
            recent_sessions_.push_back(session.name);
            if (recent_sessions_.size() >= 4) {
                break;
            }
        }
        const std::size_t item_count = 7 + recent_sessions_.size();
        if (sidebar_selected_ >= item_count) {
            sidebar_selected_ = item_count == 0 ? 0 : item_count - 1;
        }
    }

    void move_sidebar(int delta)
    {
        const std::size_t item_count = 7 + recent_sessions_.size();
        if (item_count == 0) {
            sidebar_selected_ = 0;
            return;
        }
        if (delta < 0) {
            sidebar_selected_ =
                sidebar_selected_ == 0 ? item_count - 1
                                       : sidebar_selected_ - 1;
        } else {
            sidebar_selected_ =
                (sidebar_selected_ + 1) % item_count;
        }
    }

    void activate_sidebar_item()
    {
        const std::size_t index = sidebar_selected_;
        sidebar_focus_ = false;
        if (index == 0) {
            handle_command(parse_tui_command("/new"), nullptr);
        } else if (index == 1) {
            handle_command(parse_tui_command("/sessions"), nullptr);
        } else if (index == 2) {
            input_ = "/model ";
            suggestions_dismissed_ = false;
            suggestion_index_ = 0;
        } else if (index == 3) {
            input_ = "/agent ";
            suggestions_dismissed_ = false;
            suggestion_index_ = 0;
        } else if (index == 4) {
            handle_command(parse_tui_command("/commands"), nullptr);
        } else if (index == 5) {
            handle_command(parse_tui_command("/settings"), nullptr);
        } else if (index == 6) {
            handle_command(parse_tui_command("/help"), nullptr);
        } else {
            const std::size_t recent = index - 7;
            if (recent < recent_sessions_.size()) {
                handle_command(
                    parse_tui_command("/session open " +
                                      recent_sessions_[recent]),
                    nullptr);
            }
        }
        refresh_suggestions();
        refresh_recent_sessions();
    }

    bool catalog_local_match(const shared::CatalogModel& model) const
    {
        for (const ModelEntry& entry : models_) {
            if (shared::catalog_matches_local_name(model, entry.name)) {
                return true;
            }
        }
        return false;
    }

    bool catalog_has_local_file(const shared::CatalogModel& model) const
    {
        const std::string name = lower_ascii(model.name);
        const std::string id = lower_ascii(model.id);
        for (const ModelEntry& entry : models_) {
            const std::string local = lower_ascii(entry.name);
            if ((!name.empty() && local.find(name) != std::string::npos) ||
                (!id.empty() && local.find(id) != std::string::npos)) {
                return true;
            }
        }
        return false;
    }

    std::vector<std::pair<std::size_t, const shared::CatalogModel*>>
    catalog_candidates(bool supported_only, bool skip_local) const
    {
        std::vector<std::pair<std::size_t, const shared::CatalogModel*>>
            entries;
        const auto& catalog = shared::builtin_catalog();
        for (std::size_t index = 0; index < catalog.size(); ++index) {
            const auto& model = catalog[index];
            if (supported_only && !model.runtime_supported) {
                continue;
            }
            if (skip_local && catalog_has_local_file(model)) {
                continue;
            }
            entries.emplace_back(index, &model);
        }
        return entries;
    }

    std::size_t recommended_catalog_index() const
    {
        const auto candidates = catalog_candidates(true, false);
        if (candidates.empty()) {
            return 0;
        }
        const auto preferred = std::find_if(
            candidates.begin(), candidates.end(),
            [](const auto& entry) {
                return lower_ascii(entry.second->family) == "qwen" &&
                       entry.second->parameters_billion > 0.0 &&
                       entry.second->parameters_billion <= 2.0;
            });
        if (preferred != candidates.end()) {
            return preferred->first + 1;
        }
        const auto smallest = std::min_element(
            candidates.begin(), candidates.end(),
            [](const auto& left, const auto& right) {
                return left.second->file_size_bytes <
                       right.second->file_size_bytes;
            });
        return smallest->first + 1;
    }

    std::string recommended_catalog_label() const
    {
        const std::size_t index = recommended_catalog_index();
        if (index == 0) {
            return {};
        }
        const auto& model = shared::builtin_catalog()[index - 1];
        return model.name + " (" + human_bytes(model.file_size_bytes) + ", " +
               model.quantization + ")";
    }

    std::vector<TuiSuggestion> model_choices(
        const std::string& query) const
    {
        std::vector<TuiSuggestion> items;
        const std::string needle = lower_ascii(query);
        for (std::size_t index = 0; index < models_.size(); ++index) {
            const auto& model = models_[index];
            if (!needle.empty() &&
                lower_ascii(model.name).find(needle) == std::string::npos) {
                continue;
            }
            std::ostringstream description;
            description << (index + 1) << " | " << human_bytes(model.bytes);
            if (!model.quantization.empty()) {
                description << " | " << model.quantization;
            }
            if (!model.architecture.empty()) {
                description << " | " << model.architecture;
            }
            if (!model.error.empty()) {
                description << " | error";
            }
            if (!model_path_.empty()) {
                std::error_code equivalent_error;
                if (fs::equivalent(model.path, model_path_,
                                   equivalent_error) &&
                    !equivalent_error) {
                    description << " | current";
                }
            }
            TuiSuggestion item;
            item.label = model.name;
            item.description = description.str();
            item.usage = "/model <name|index|path>";
            item.completion = "/model " + std::to_string(index + 1);
            item.submit_on_accept = true;
            items.push_back(std::move(item));
        }
        for (const auto& entry : catalog_candidates(true, true)) {
            const std::size_t catalog_index = entry.first + 1;
            const auto& model = *entry.second;
            if (!needle.empty() &&
                lower_ascii(model.name).find(needle) == std::string::npos &&
                lower_ascii(model.family).find(needle) == std::string::npos) {
                continue;
            }
            std::ostringstream description;
            description << "catalog | " << model.family << " | "
                        << model.quantization << " | "
                        << human_bytes(model.file_size_bytes)
                        << " | not downloaded | runtime supported";
            TuiSuggestion item;
            item.label = model.name + " (not downloaded)";
            item.description = description.str();
            item.usage = "/catalog info <n>";
            item.completion = "/catalog info " +
                              std::to_string(catalog_index);
            item.submit_on_accept = true;
            items.push_back(std::move(item));
        }
        return items;
    }

    std::vector<TuiSuggestion> session_argument_choices(
        const std::string& query, const std::string& action) const
    {
        std::vector<TuiSuggestion> items;
        const std::string needle = lower_ascii(query);
        for (const auto& choice : session_choices_) {
            if (!needle.empty() &&
                lower_ascii(choice.label).find(needle) == std::string::npos) {
                continue;
            }
            TuiSuggestion item = choice;
            item.usage = "/session " + action + " <name>";
            item.completion = "/session " + action + " " + choice.label;
            items.push_back(std::move(item));
        }
        return items;
    }

    void refresh_suggestions()
    {
        suggestions_.clear();
        suggestions_visible_ = false;
        suggestions_empty_.clear();
        if (palette_open_) {
            suggestions_visible_ = true;
            suggestions_title_ = "Command Palette";
            const std::string query = lower_ascii(trim(palette_query_));
            for (const auto& item : command_palette_suggestions()) {
                if (query.empty() ||
                    tui_fuzzy_match(query, item.label) ||
                    tui_fuzzy_match(query, item.description)) {
                    suggestions_.push_back(item);
                }
            }
            suggestions_empty_ =
                "No matching commands (候補がありません).";
            if (suggestions_.empty()) {
                suggestion_index_ = 0;
            } else if (suggestion_index_ >= suggestions_.size()) {
                suggestion_index_ = suggestions_.size() - 1;
            }
            return;
        }
        if (suggestions_dismissed_ || input_.empty() || input_[0] != '/' ||
            input_.find('\n') != std::string::npos) {
            return;
        }
        suggestions_visible_ = true;
        const std::size_t space = input_.find(' ');
        const std::string command =
            lower_ascii(space == std::string::npos
                            ? input_
                            : input_.substr(0, space));
        const std::string rest =
            space == std::string::npos ? "" : trim(input_.substr(space + 1));
        const std::string needle = lower_ascii(rest);

        if (space == std::string::npos) {
            suggestions_title_ = "Commands";
            for (const auto& item : slash_command_suggestions()) {
                if (command == "/" ||
                    lower_ascii(item.label).find(command) == 0) {
                    suggestions_.push_back(item);
                }
            }
            suggestions_empty_ = "No matching commands (候補がありません).";
        } else if (command == "/model") {
            suggestions_title_ = "Models";
            suggestions_ = model_choices(rest);
            suggestions_empty_ = models_.empty()
                                     ? "No local models in " +
                                           path_to_utf8(models_directory_) +
                                           "; catalog candidates are not "
                                           "downloaded."
                                     : "No matching models (候補がありません).";
        } else if (command == "/backend") {
            suggestions_title_ = "Backends";
            std::vector<std::string> values{"auto"};
            for (const auto& backend : enumerate_backends()) {
                if (!backend.available) {
                    continue;
                }
                const std::string name(runtime::to_string(backend.kind));
                if (name == "cpu" || name == "vulkan") {
                    values.push_back(name);
                }
            }
            for (const auto& text : values) {
                if (!needle.empty() &&
                    text.find(needle) == std::string::npos) {
                    continue;
                }
                TuiSuggestion item;
                item.label = text;
                item.description =
                    text == "auto" ? "Choose GPU when it fits, otherwise CPU"
                                   : text + " backend preference";
                item.usage = "/backend <auto|cpu|vulkan>";
                item.completion = "/backend " + text;
                suggestions_.push_back(std::move(item));
            }
            suggestions_empty_ = "No matching backends.";
        } else if (command == "/lang") {
            suggestions_title_ = "Languages";
            const std::string query = lower_ascii(rest);
            const auto matches = [&](std::string_view text) {
                return query.empty() ||
                       lower_ascii(std::string(text)).find(query) !=
                           std::string::npos;
            };
            for (const auto& choice : shared::response_languages()) {
                if (!matches(choice.code) && !matches(choice.label)) {
                    continue;
                }
                TuiSuggestion item;
                item.label = std::string(choice.code);
                item.description = std::string(choice.label);
                item.usage = "/lang <auto|ja|en|ko|zh|fr|de|es>";
                item.completion = "/lang " + std::string(choice.code);
                suggestions_.push_back(std::move(item));
            }
            for (const char* extra : {"list", "help"}) {
                const std::string text = extra;
                if (!matches(text)) {
                    continue;
                }
                TuiSuggestion item;
                item.label = text;
                item.description =
                    text == "list" ? "Show all supported languages"
                                   : "Show /lang usage";
                item.usage = "/lang " + text;
                item.completion = "/lang " + text;
                suggestions_.push_back(std::move(item));
            }
            suggestions_empty_ = "No matching languages.";
        } else if (command == "/agent") {
            suggestions_title_ = "Agents";
            struct Action {
                const char* name;
                const char* description;
            };
            const Action actions[] = {
                {"show", "Show the current agent mode and its rules"},
                {"plan", "Plan mode: analysis and plans, read-only"},
                {"build", "Build mode: plans plus /write file creation"},
            };
            for (const auto& action : actions) {
                const std::string name = action.name;
                if (!needle.empty() && name.find(needle) != 0) {
                    continue;
                }
                suggestions_.push_back(
                    {name, action.description,
                     std::string("/agent ") + name,
                     std::string("/agent ") + name});
            }
            suggestions_empty_ = "No matching agent modes.";
        } else if (command == "/catalog") {
            suggestions_title_ = "Catalog";
            const std::string query = lower_ascii(rest);
            struct Action {
                const char* name;
                const char* description;
                bool argument;
            };
            const Action actions[] = {
                {"list", "List verified catalog references", false},
                {"search", "Search by name, family, license, or quantization",
                 true},
                {"recommend", "Estimate which entries fit this PC", false},
                {"info", "Show details for one catalog entry", true},
                {"download", "Show manual download/import commands", true},
                {"help", "Show /catalog usage", false},
            };
            for (const auto& action : actions) {
                const std::string name = action.name;
                if (!query.empty() && name.find(query) != 0) {
                    continue;
                }
                TuiSuggestion item;
                item.label = name;
                item.description = action.description;
                item.usage = std::string("/catalog ") + name +
                             (action.argument ? " <value>" : "");
                item.completion = std::string("/catalog ") + name;
                if (action.argument) {
                    item.completion += " ";
                }
                suggestions_.push_back(std::move(item));
            }
            suggestions_empty_ = "No matching catalog actions.";
        } else if (command == "/session") {
            suggestions_title_ = "Sessions";
            const std::size_t sub_space = rest.find(' ');
            const std::string sub =
                lower_ascii(sub_space == std::string::npos
                                ? rest
                                : rest.substr(0, sub_space));
            const std::string sub_query =
                sub_space == std::string::npos ? "" : trim(rest.substr(sub_space + 1));
            if (sub_space != std::string::npos && sub != "open" &&
                sub != "delete") {
                suggestions_visible_ = false;
                return;
            }
            if (sub == "open" || sub == "delete") {
                if (!sub_query.empty()) {
                    const auto stem = [](std::string value) {
                        if (value.size() > 4 &&
                            lower_ascii(value.substr(value.size() - 4)) ==
                                ".txt") {
                            value.resize(value.size() - 4);
                        }
                        return lower_ascii(value);
                    };
                    const std::string exact = stem(sub_query);
                    for (const auto& choice : session_choices_) {
                        if (stem(choice.label) == exact) {
                            suggestions_visible_ = false;
                            return;
                        }
                    }
                }
                suggestions_ = session_argument_choices(sub_query, sub);
                suggestions_empty_ = session_choices_.empty()
                                         ? "No saved sessions."
                                         : "No matching sessions.";
            } else {
                struct Subcommand {
                    const char* name;
                    const char* description;
                };
                const Subcommand subcommands[] = {
                    {"show", "Show the current session"},
                    {"list", "List saved sessions"},
                    {"new", "Start an unsaved session"},
                    {"save", "Save with an optional name"},
                    {"open", "Open a saved session"},
                    {"rename", "Rename the current session"},
                    {"delete", "Delete a saved session"},
                };
                for (const auto& item : subcommands) {
                    const std::string name = item.name;
                    if (!sub.empty() &&
                        name.find(sub) != 0) {
                        continue;
                    }
                    TuiSuggestion choice;
                    choice.label = "/session " + name;
                    choice.description = item.description;
                    choice.usage = std::string("/session ") + name +
                                   " [name]";
                    choice.completion = std::string("/session ") + name;
                    if (name == "save" || name == "open" ||
                        name == "rename" || name == "delete") {
                        choice.completion += " ";
                    }
                    suggestions_.push_back(std::move(choice));
                }
                suggestions_empty_ = "No matching session subcommands.";
            }
        } else if (command == "/settings") {
            suggestions_title_ = "Settings";
            const std::size_t sub_space = rest.find(' ');
            const std::string sub =
                lower_ascii(sub_space == std::string::npos
                                ? rest
                                : rest.substr(0, sub_space));
            const std::string sub_query =
                sub_space == std::string::npos ? "" : trim(rest.substr(sub_space + 1));
            if (sub == "backend") {
                if (sub_query == "auto" || sub_query == "cpu" ||
                    sub_query == "vulkan") {
                    suggestions_visible_ = false;
                    return;
                }
                for (const char* value : {"auto", "cpu", "vulkan"}) {
                    const std::string text = value;
                    if (!sub_query.empty() &&
                        text.find(sub_query) == std::string::npos) {
                        continue;
                    }
                    TuiSuggestion choice;
                    choice.label = text;
                    choice.description = text == "auto"
                                             ? "Choose GPU when it fits"
                                             : text + " backend preference";
                    choice.usage = "/settings backend <auto|cpu|vulkan>";
                    choice.completion = "/settings backend " + text;
                    suggestions_.push_back(std::move(choice));
                }
            } else if (sub == "welcome") {
                if (sub_query == "reset") {
                    suggestions_visible_ = false;
                    return;
                }
                if (sub_query.empty() ||
                    std::string("reset").find(sub_query) == 0) {
                    suggestions_.push_back(
                        {"reset", "Show the first-run guide again",
                         "/settings welcome reset",
                         "/settings welcome reset"});
                }
            } else {
                if (sub_space != std::string::npos) {
                    suggestions_visible_ = false;
                    return;
                }
                struct Setting {
                    const char* name;
                    const char* description;
                };
                const Setting settings[] = {
                    {"threads", "CPU thread count (0=auto)"},
                    {"context", "Context length (0=model)"},
                    {"max-tokens", "Generation limit"},
                    {"backend", "Backend preference"},
                    {"agent", "Agent mode (plan|build)"},
                    {"sidebar", "Sidebar visibility (on|off)"},
                    {"welcome", "Re-enable the first-run guide"},
                    {"save", "Write cli-settings.ini"},
                };
                for (const auto& item : settings) {
                    const std::string name = item.name;
                    if (!needle.empty() &&
                        name.find(needle) != 0) {
                        continue;
                    }
                    TuiSuggestion choice;
                    choice.label = "/settings " + name;
                    choice.description = item.description;
                    choice.usage = std::string("/settings ") + name + " [value]";
                    choice.completion = std::string("/settings ") + name;
                    if (name != "save" && name != "welcome") {
                        choice.completion += " ";
                    }
                    suggestions_.push_back(std::move(choice));
                }
            }
            suggestions_empty_ = "No matching settings.";
        } else {
            suggestions_title_ = "Arguments";
            suggestions_empty_ = "No argument suggestions for " + command + ".";
        }
        if (suggestions_.empty()) {
            suggestion_index_ = 0;
        } else if (suggestion_index_ >= suggestions_.size()) {
            suggestion_index_ = suggestions_.size() - 1;
        }
    }

    void accept_suggestion(bool commit)
    {
        if (suggestions_.empty() || suggestion_index_ >= suggestions_.size()) {
            return;
        }
        const std::string completion = suggestions_[suggestion_index_].completion;
        const bool submit_on_accept =
            suggestions_[suggestion_index_].submit_on_accept;
        const bool palette = palette_open_;
        const bool exact = !palette && commit && completion == input_;
        palette_open_ = false;
        palette_query_.clear();
        input_ = completion;
        suggestions_dismissed_ = false;
        if (!palette && !completion.empty() && completion.back() != ' ') {
            suggestions_dismissed_ = true;
        }
        refresh_suggestions();
        if ((palette || exact || (commit && submit_on_accept)) &&
            !completion.empty() && completion.back() != ' ') {
            submit_input();
        }
    }

    void open_palette()
    {
        palette_open_ = true;
        palette_query_.clear();
        suggestion_index_ = 0;
        suggestions_dismissed_ = false;
        refresh_suggestions();
    }

    void close_palette()
    {
        palette_open_ = false;
        palette_query_.clear();
        suggestion_index_ = 0;
        refresh_suggestions();
    }

    void move_suggestion(int delta)
    {
        if (!suggestions_visible_ || suggestions_.empty()) {
            return;
        }
        const int count = static_cast<int>(suggestions_.size());
        int index = static_cast<int>(suggestion_index_) + delta;
        if (index < 0) {
            index = count - 1;
        } else if (index >= count) {
            index = 0;
        }
        suggestion_index_ = static_cast<std::size_t>(index);
    }

    void add_info(std::string text)
    {
        transient_.push_back(
            {session_.messages.size(),
             {TuiMessage::Role::info, std::move(text)}});
        trim_transient();
    }

    void add_error(std::string text)
    {
        transient_.push_back(
            {session_.messages.size(),
             {TuiMessage::Role::error, std::move(text)}});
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
        if (worker_running_) {
            static const char* frames[] = {
                "\xE2\xA0\x8B", "\xE2\xA0\x99", "\xE2\xA0\xB9",
                "\xE2\xA0\xB8", "\xE2\xA0\xBC", "\xE2\xA0\xB4",
                "\xE2\xA0\xA6", "\xE2\xA0\xA7", "\xE2\xA0\x87",
                "\xE2\xA0\x8F"};
            const auto now = std::chrono::steady_clock::now()
                                 .time_since_epoch();
            const auto step = std::chrono::duration_cast<
                std::chrono::milliseconds>(now).count() / 100;
            state.spinner = frames[static_cast<std::size_t>(step %
                                                            std::size(frames))];
            state.status = state.spinner + " " + status_;
        }
        state.session = session_display_name(session_);
        state.model_state = engine_ != nullptr
                                ? "loaded"
                                : (status_ == "Load failed" ? "failed"
                                                            : "not loaded");
        state.models_directory = path_to_utf8(models_directory_);
        state.model_count = models_.size();
        state.catalog_count = catalog_candidates(true, true).size();
        state.recommended_model = recommended_catalog_label();
        std::error_code cwd_error;
        const fs::path cwd = fs::current_path(cwd_error);
        state.working_directory =
            cwd_error ? std::string("?") : path_to_utf8(cwd);
        state.welcome = show_welcome_ && session_.messages.empty() &&
                        input_.empty();
        state.messages = session_.messages;
        state.notices.clear();
        for (const TransientMessage& notice : transient_) {
            state.notices.push_back(notice.message);
        }
        if (worker_running_) {
            std::lock_guard lock(mutex_);
            TuiMessage message{TuiMessage::Role::assistant, streaming_};
            if (message.text.empty()) {
                message.text = "...";
            }
            state.messages.push_back(std::move(message));
        }
        state.status_items = const_cast<TuiApp*>(this)->status_items();
        state.input = palette_open_ ? palette_query_ : input_;
        state.scroll = scroll_;
        state.suggestions_visible = suggestions_visible_;
        state.suggestions_title = suggestions_title_;
        state.suggestions_empty = suggestions_empty_;
        state.suggestions_query = palette_open_ ? palette_query_ : "";
        state.suggestions = suggestions_;
        state.suggestion_selected = suggestion_index_;
        state.sidebar_recent_sessions = recent_sessions_;
        state.sidebar_selected = sidebar_selected_;
        state.sidebar_focus = sidebar_focus_;
        state.sidebar_visible = sidebar_visible_;
        state.agent_mode = agent_mode_name(agent_mode_);
        state.leader_active = leader_;
        state.active_tab = active_tab_;
        state.session_tabs.clear();
        for (std::size_t index = 0; index < tabs_.size(); ++index) {
            state.session_tabs.push_back(tab_label(index));
        }
        state.attached_files.clear();
        for (const fs::path& path : attached_) {
            state.attached_files.push_back(
                path_to_utf8(path.filename()));
        }
        state.queued_count = queued_prompts_.size();
        return state;
    }

    void print_plain_header(std::ostream& output)
    {
        TuiRenderState state = render_state();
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
            emit_error(&output, "No model loaded. Use /model to select a model.");
            return;
        }
        PreparedPrompt prepared = prepare_prompt(prompt);
        if (!prepared.fits) {
            emit_error(&output,
                       "Message plus max_tokens exceeds the model context; "
                       "shorten the message or raise the context.");
            return;
        }
        const std::string full_prompt = prepared.text;
        if (prepared.plan.action != shared::ContextAction::none) {
            output << "\n[i] Context "
                   << shared::to_string(prepared.plan.action) << ": "
                   << prepared.plan.original_tokens << " -> "
                   << prepared.plan.planned_tokens << " tokens\n";
        }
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
            if (tui_japanese()) {
                emit_info(output, "NEXUS CLI ヘルプ");
                emit_info(output,
                          "コマンド: /help /model /copy /session /sessions "
                          "/clear /history /stats /hardware /backend /lang "
                          "/catalog /settings /benchmark /cancel /exit");
                emit_info(output,
                          "入力: Enter 送信/選択 · Shift+Enter 改行 · "
                          "Tab 補完 · Shift+Tab 前候補 · Esc 閉じる");
                emit_info(output,
                          "キー: ↑/↓ 履歴/候補 · Ctrl+C 停止 · Ctrl+D 終了 · "
                          "Ctrl+L 再描画 · Ctrl+P コマンドパレット");
                emit_info(output,
                          "モデル: /model で選択 · /model <名前|番号> 読み込み · "
                          "/backend [auto|cpu|vulkan]");
                emit_info(output,
                          "セッション: /sessions 一覧 · /session "
                          "new|save|open|rename|delete");
                emit_info(output,
                          "実行環境: /hardware · /stats · /benchmark · "
                          "/settings · /lang <code>");
                break;
            }
            emit_info(output, "NEXUS CLI help");
            emit_info(output,
                      "Commands: /help /model /copy /session /sessions "
                      "/clear /new /undo /redo /agent /attach /write "
                      "/commands /history /stats /hardware /backend /lang "
                      "/catalog /settings /benchmark /cancel /exit");
            emit_info(output,
                      "Start: type a message and press Enter. Type / for "
                      "commands, Ctrl+P for the command palette.");
            emit_info(output,
                      "Input: Enter send | Shift+Enter newline | Tab complete | "
                      "Shift+Tab agent mode | Esc close panel");
            emit_info(output,
                      "Keys: Up/Down/Left/Right candidate or history | Ctrl+C stop | "
                      "Ctrl+D exit | Ctrl+L redraw | Ctrl+B sidebar | Ctrl+N new session");
            emit_info(output,
                      "Shortcuts: Ctrl+P palette | Ctrl+O recent sessions | "
                      "Ctrl+X chords: B sidebar, M model, L sessions, A agent, "
                      "T terminal status");
            emit_info(output,
                      "Sidebar: New Session, Sessions, Models, Agents, Commands, "
                      "Settings, Help, and recent sessions (Ctrl+B to focus)");
            emit_info(output,
                      "Sessions: tabs keep independent histories | /session "
                      "new|save|open|rename|delete | /undo /redo revert turns");
            emit_info(output,
                      "Agents: /agent plan is read-only planning; /agent build "
                      "adds /write file creation. NEXUS never executes code.");
            emit_info(output,
                      "Attach: /attach <path...> includes file contents in the "
                      "next message; /attach clear removes them.");
            emit_info(output,
                      "Models: /model opens the selector; /model <name|index> "
                      "loads directly | /backend [auto|cpu|vulkan]");
            emit_info(output,
                      "Runtime: /hardware | /stats | /benchmark | /settings");
            emit_info(output,
                      "Language: /lang [list|auto|ja|en|ko|zh|fr|de|es]");
            emit_info(output,
                      "Catalog: /catalog [list|search|recommend|info|download] "
                      "(verified references; no automatic download)");
            emit_info(output, "Other: /copy | /clear | /history | /cancel | /exit");
            break;
        case TuiCommandKind::exit:
            exit_requested_ = true;
            break;
        case TuiCommandKind::model:
            if (command.arguments.empty()) {
                if (plain_mode()) {
                    list_models(output);
                } else {
                    input_ = "/model ";
                    suggestions_dismissed_ = false;
                    suggestion_index_ = 0;
                    refresh_suggestions();
                    emit_info(output,
                              "Select a model with Up/Down/Left/Right and Enter; Esc cancels.");
                }
            } else {
                select_model(command.arguments[0], output);
            }
            break;
        case TuiCommandKind::copy:
            copy_last_reply(output);
            break;
        case TuiCommandKind::new_session:
            new_session_tab();
            emit_info(output, "New session started in a new tab.");
            break;
        case TuiCommandKind::undo:
            undo_turn(output);
            break;
        case TuiCommandKind::redo:
            redo_turn(output);
            break;
        case TuiCommandKind::agent:
            handle_agent(command, output);
            break;
        case TuiCommandKind::attach:
            handle_attach(command, output);
            break;
        case TuiCommandKind::write:
            handle_write(command, output);
            break;
        case TuiCommandKind::commands:
            handle_commands(output);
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
            undo_stack_.clear();
            redo_stack_.clear();
            status_ = "Ready";
            conversation_language_hint_ =
                shared::ResponseLanguage::automatic;
            reset_context_tracking();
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
        case TuiCommandKind::lang:
            handle_language(command, output);
            break;
        case TuiCommandKind::catalog:
            handle_catalog(command, output);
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
            if (!queued_prompts_.empty()) {
                const std::size_t dropped = queued_prompts_.size();
                queued_prompts_.clear();
                emit_info(output, "Dropped " + std::to_string(dropped) +
                                      " queued message(s).");
            }
            break;
        case TuiCommandKind::unknown:
            emit_error(output, command.error.empty()
                                   ? "Unknown command; run /help"
                                   : command.error);
            break;
        case TuiCommandKind::models:
            emit_error(output, "/models is not a command; use /model to "
                               "select a model.");
            break;
        case TuiCommandKind::none:
            break;
        }
    }

    void handle_agent(const TuiCommand& command, std::ostream* output)
    {
        if (command.arguments.empty() ||
            lower_ascii(command.arguments[0]) == "show") {
            emit_info(output, std::string("Agent mode: ") +
                                  agent_mode_name(agent_mode_));
            emit_info(output,
                      "Plan: analysis and step-by-step plans only; files are "
                      "not modified and /write is disabled.");
            emit_info(output,
                      "Build: plans plus file creation through /write. NEXUS "
                      "never executes code, tests, or shell commands by "
                      "itself.");
            emit_info(output, "Switch with /agent plan or /agent build, or "
                              "Shift+Tab.");
            return;
        }
        const std::string value = lower_ascii(command.arguments[0]);
        if (value == "plan") {
            agent_mode_ = AgentMode::plan;
        } else if (value == "build") {
            agent_mode_ = AgentMode::build;
        } else {
            emit_error(output, "Agent mode must be plan or build.");
            return;
        }
        save_settings();
        emit_info(output, std::string("Agent mode: ") +
                              agent_mode_name(agent_mode_) +
                              " (saved).");
    }

    void handle_attach(const TuiCommand& command, std::ostream* output)
    {
        if (command.arguments.empty() ||
            lower_ascii(command.arguments[0]) == "list") {
            if (attached_.empty()) {
                emit_info(output, "No files attached. Use /attach <path>.");
            } else {
                for (const fs::path& path : attached_) {
                    emit_info(output, "attached: " + path_to_utf8(path));
                }
            }
            return;
        }
        if (lower_ascii(command.arguments[0]) == "clear") {
            attached_.clear();
            emit_info(output, "Attachments cleared.");
            return;
        }
        std::size_t added = 0;
        for (const std::string& argument : command.arguments) {
            const fs::path path = path_from_utf8(argument);
            std::error_code ec;
            if (!fs::is_regular_file(path, ec)) {
                emit_error(output, "Not a readable file: " + argument);
                continue;
            }
            if (attached_.size() >= 8) {
                emit_error(output, "Attachment limit (8 files) reached.");
                break;
            }
            if (std::find(attached_.begin(), attached_.end(), path) !=
                attached_.end()) {
                emit_info(output, "Already attached: " + argument);
                continue;
            }
            attached_.push_back(path);
            ++added;
        }
        if (added != 0) {
            emit_info(output, "Attached " + std::to_string(added) +
                                  " file(s); contents are included in the "
                                  "next message.");
        }
    }

    void handle_write(const TuiCommand& command, std::ostream* output)
    {
        if (command.arguments.size() < 2) {
            emit_error(output, "Usage: /write <path> <text...>");
            return;
        }
        if (agent_mode_ == AgentMode::plan) {
            emit_error(output, "Plan mode is read-only. Use /agent build to "
                               "enable /write.");
            return;
        }
        fs::path target = path_from_utf8(command.arguments[0]);
        if (target.is_absolute() || target.has_root_path() ||
            (!target.empty() &&
             (target.string().find("..") != std::string::npos))) {
            emit_error(output, "/write only accepts relative paths inside the "
                               "current directory.");
            return;
        }
        std::string text;
        for (std::size_t index = 1; index < command.arguments.size();
             ++index) {
            if (index != 1) {
                text.push_back(' ');
            }
            text += command.arguments[index];
        }
        std::error_code ec;
        if (target.has_parent_path()) {
            fs::create_directories(target.parent_path(), ec);
            if (ec) {
                emit_error(output, "Cannot create directory: " +
                                       ec.message());
                return;
            }
        }
        {
            std::ofstream stream(target, std::ios::binary |
                                             std::ios::trunc);
            if (!stream) {
                emit_error(output, "Cannot write file: " +
                                       path_to_utf8(target));
                return;
            }
            stream << text << "\n";
        }
        emit_info(output, "Wrote " + path_to_utf8(target) + " (" +
                              std::to_string(text.size()) +
                              " bytes). The model does not execute this file.");
    }

    void handle_commands(std::ostream* output)
    {
        emit_info(output, "Commands:");
        for (const TuiSuggestion& item : slash_command_suggestions()) {
            emit_info(output, "  " + item.label + "  " + item.description);
        }
        emit_info(output, "Keys: Ctrl+P palette | Ctrl+X chords "
                          "(B sidebar, M model, L sessions, A agent, T "
                          "terminal status) | Ctrl+O recent sessions | "
                          "Ctrl+N new session | Shift+Tab agent | Tab "
                          "complete | Enter send | Shift+Enter newline | "
                          "Ctrl+C stop | Ctrl+D exit | Esc close.");
    }

    void list_models(std::ostream* output)
    {
        refresh_models();
        if (models_.empty()) {
            emit_info(output, "Local models: none in " +
                                  path_to_utf8(models_directory_));
        } else {
            emit_info(output, "Local models in " +
                                  path_to_utf8(models_directory_) + ":");
            for (std::size_t i = 0; i < models_.size(); ++i) {
                const ModelEntry& model = models_[i];
                std::ostringstream line;
                line << (i + 1) << ". " << model.name << " | "
                     << (model.architecture.empty() ? "?" : model.architecture)
                     << " | "
                     << (model.quantization.empty() ? "?" : model.quantization)
                     << " | " << human_bytes(model.bytes);
                if (!model_path_.empty()) {
                    std::error_code equivalent_error;
                    if (fs::equivalent(model.path, model_path_,
                                       equivalent_error) &&
                        !equivalent_error) {
                        line << " | current";
                    }
                }
                if (!model.error.empty()) {
                    line << " | error: " << model.error;
                }
                emit_info(output, line.str());
            }
        }
        const auto candidates = catalog_candidates(true, true);
        emit_info(output, "Catalog candidates (runtime-supported, not "
                          "downloaded):");
        if (candidates.empty()) {
            emit_info(output, "  none (local models already cover the "
                              "supported catalog)");
        } else {
            for (const auto& entry : candidates) {
                const std::size_t index = entry.first + 1;
                const auto& model = *entry.second;
                std::ostringstream line;
                line << "  " << model.name << " | " << model.family
                     << " | " << model.quantization << " | "
                     << human_bytes(model.file_size_bytes)
                     << " | /catalog info " << index;
                emit_info(output, line.str());
            }
        }
        emit_info(output, "Use /model <index|name|path> for a local model, or "
                          "/catalog info <n> for setup details.");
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
            emit_error(output, "Model not found. Run /model.");
            return;
        }
        emit_info(output, "Loading " + path_to_utf8(selected.filename()) + "...");
        if (load_model(selected)) {
            emit_info(output, "Model ready.");
        } else {
            emit_error(output, "Model load failed. Run /model for local "
                               "files and /catalog info <n> for setup.");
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
            line << session.name << " | "
                 << count_session_messages(session.path) << " messages | "
                 << human_bytes(session.bytes) << " | "
                 << relative_time(session.modified);
            if (!session_.path.empty() &&
                fs::equivalent(session.path, session_.path)) {
                line << " | current";
            }
            emit_info(output, line.str());
        }
        refresh_session_choices();
    }

    void delete_session_now(const std::string& name, std::ostream* output)
    {
        std::string error;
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
        confirm_delete_ = false;
        confirm_name_.clear();
        status_ = "Ready";
        refresh_session_choices();
        refresh_suggestions();
    }

    void request_session_delete(const std::string& name, std::ostream* output)
    {
        if (plain_mode()) {
            delete_session_now(name, output);
            return;
        }
        confirm_delete_ = true;
        confirm_name_ = name;
        status_ = "Confirm delete";
        add_info("Delete session \"" + name +
                 "\"? Press Enter or y to confirm, Esc or n to cancel.");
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
            conversation_language_hint_ =
                shared::ResponseLanguage::automatic;
            reset_context_tracking();
            emit_info(output, "New session.");
            refresh_suggestions();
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
                refresh_session_choices();
                refresh_suggestions();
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
                conversation_language_hint_ =
                    shared::ResponseLanguage::automatic;
                reset_context_tracking();
                refresh_context_usage();
                emit_info(output, "Opened " + session_.name);
                refresh_session_choices();
                refresh_suggestions();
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
                refresh_session_choices();
                refresh_suggestions();
            }
            return;
        }
        if (subcommand == "delete") {
            if (command.arguments.size() < 2) {
                emit_error(output, "Usage: /session delete <name>");
                return;
            }
            request_session_delete(command.arguments[1], output);
            return;
        }
        if (subcommand == "list") {
            list_sessions(output);
            return;
        }
        emit_error(output, "Unknown /session subcommand; use /help.");
    }

    void copy_last_reply(std::ostream* output)
    {
        for (auto it = session_.messages.rbegin();
             it != session_.messages.rend(); ++it) {
            if (it->role != TuiMessage::Role::assistant) {
                continue;
            }
            std::string error;
            if (!copy_text_to_clipboard(it->text, error)) {
                emit_error(output, "Copy failed: " + error);
                return;
            }
            emit_info(output, "Copied the last NEXUS reply to the clipboard (" +
                                  std::to_string(it->text.size()) +
                                  " bytes).");
            return;
        }
        emit_error(output, "No NEXUS reply to copy yet.");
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
        emit_info(output, "Language: " +
                              std::string(shared::english_name(
                                  preferences_.response_language)) +
                              " (" +
                              std::string(shared::to_code(
                                  preferences_.response_language)) +
                              ")");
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
        emit_info(output,
                  shared::format_context_meter(context_used_,
                                               info_.context_length) +
                      " | KV: " + human_bytes(info_.kv_cache_bytes));
        if (has_stats_ && last_stats_.prompt_tokens != 0) {
            const auto percent = static_cast<int>(
                static_cast<std::uint64_t>(
                    last_stats_.cached_prompt_tokens) *
                100 / last_stats_.prompt_tokens);
            emit_info(output,
                      "Prefix cache: reused " +
                          std::to_string(last_stats_.cached_prompt_tokens) +
                          " / prefill " +
                          std::to_string(last_stats_.prefill_tokens) + " (" +
                          std::to_string(percent) + "%)");
        } else {
            emit_info(output, "Prefix cache: N/A");
        }
        if (last_context_action_ != shared::ContextAction::none) {
            std::ostringstream compression;
            compression << "Context policy: "
                        << shared::to_string(last_context_action_)
                        << " | " << last_context_original_ << " -> "
                        << last_context_planned_ << " tokens | summarized "
                        << last_context_removed_ << " turns | "
                        << std::fixed << std::setprecision(1)
                        << last_compression_ms_ << " ms";
            emit_info(output, compression.str());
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
        if (engine_ && !model_path_.empty()) {
            std::error_code size_error;
            const std::uint64_t weights =
                fs::file_size(model_path_, size_error);
            if (!size_error) {
                shared::HardwareProfile profile;
                profile.logical_cores = cpu.logical_cores;
                profile.ram_bytes = memory.total_physical_bytes;
                profile.vram_bytes =
                    budget.available ? budget.local_budget_bytes : 0;
                shared::ModelFootprint footprint;
                footprint.weights_bytes = weights;
                footprint.context_length = info_.context_length;
                footprint.layer_count = info_.layer_count;
                footprint.kv_bytes_per_token =
                    info_.context_length != 0
                        ? info_.kv_cache_bytes / info_.context_length
                        : 0;
                const std::string backend =
                    backend_ == BackendPreference::cpu
                        ? "cpu"
                        : backend_ == BackendPreference::vulkan ? "vulkan"
                                                               : "auto";
                const auto plan = shared::plan_hardware(
                    profile, footprint, threads_, context_, backend, 0);
                std::ostringstream recommendation;
                recommendation
                    << "Recommendation (estimated): threads " << plan.threads
                    << " | backend " << plan.backend << " | context "
                    << plan.context_length << " | gpu layers "
                    << plan.gpu_layers << " | fits "
                    << (plan.fits ? "yes" : "no");
                emit_info(output, recommendation.str());
                for (const auto& note : plan.notes) {
                    emit_info(output, "  note: " + note);
                }
                emit_info(output,
                          "Auto plan is advisory; /settings and /backend "
                          "manual values are preserved.");
            }
        }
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

    void handle_language(const TuiCommand& command, std::ostream* output)
    {
        const auto show_current = [&]() {
            emit_info(output, "Preferred answer language: " +
                                  std::string(shared::english_name(
                                      preferences_.response_language)) +
                                  " (" +
                                  std::string(shared::to_code(
                                      preferences_.response_language)) +
                                  ")");
        };
        if (command.arguments.empty()) {
            show_current();
            emit_info(output, "Languages: auto, ja, en, ko, zh, fr, de, es");
            emit_info(output,
                      "Use /lang <code> to change; /lang list for details. "
                      "The preference is stored in preferences.ini.");
            return;
        }
        const std::string value = lower_ascii(command.arguments[0]);
        if (value == "list") {
            show_current();
            for (const auto& choice : shared::response_languages()) {
                std::ostringstream line;
                line << choice.code << "  " << choice.label;
                if (choice.value == preferences_.response_language) {
                    line << "  (current)";
                }
                emit_info(output, line.str());
            }
            return;
        }
        if (value == "help" || value == "-h" || value == "--help") {
            emit_info(output,
                      "Usage: /lang [list|auto|ja|en|ko|zh|fr|de|es]");
            emit_info(output,
                      "The latest explicit request in a message overrides "
                      "this preference for that reply.");
            return;
        }
        shared::ResponseLanguage selected = shared::ResponseLanguage::automatic;
        bool recognized = true;
        if (value == "auto" || value == "automatic") {
            selected = shared::ResponseLanguage::automatic;
        } else if (value == "ja" || value == "japanese" ||
                   value == "日本語") {
            selected = shared::ResponseLanguage::japanese;
        } else if (value == "en" || value == "english") {
            selected = shared::ResponseLanguage::english;
        } else if (value == "ko" || value == "korean" ||
                   value == "한국어") {
            selected = shared::ResponseLanguage::korean;
        } else if (value == "zh" || value == "chinese" ||
                   value == "中文") {
            selected = shared::ResponseLanguage::chinese;
        } else if (value == "fr" || value == "french" ||
                   value == "français" || value == "francais") {
            selected = shared::ResponseLanguage::french;
        } else if (value == "de" || value == "german" ||
                   value == "deutsch") {
            selected = shared::ResponseLanguage::german;
        } else if (value == "es" || value == "spanish" ||
                   value == "español" || value == "espanol") {
            selected = shared::ResponseLanguage::spanish;
        } else {
            recognized = false;
        }
        if (!recognized) {
            emit_error(output,
                       "Unknown language. Use auto, ja, en, ko, zh, fr, de, "
                       "or es; /lang list shows all.");
            return;
        }
        preferences_.response_language = selected;
        conversation_language_hint_ = shared::ResponseLanguage::automatic;
        std::string error;
        if (!shared::save_preferences_to(preferences_file_, preferences_,
                                         error)) {
            emit_error(output, "Language preference was not saved: " + error);
            return;
        }
        status_cache_.clear();
        emit_info(output,
                  "Preferred answer language: " +
                      std::string(shared::english_name(selected)) +
                      ". Saved for NEXUS CLI.");
        if (selected == shared::ResponseLanguage::automatic) {
            emit_info(output,
                      "Auto follows the language of each message unless the "
                      "message requests another language.");
        } else {
            emit_info(output,
                      "An explicit request in a message still takes priority. "
                      "Model compliance is not guaranteed.");
        }
    }

    void handle_catalog(const TuiCommand& command, std::ostream* output)
    {
        const auto& catalog = shared::builtin_catalog();
        const MemoryInfo memory = query_memory_info();
        const GpuMemoryBudgetInfo budget = query_gpu_memory_budget();
        const std::uint64_t vram =
            budget.available ? budget.local_budget_bytes : 0;
        const auto local_match = [&](const shared::CatalogModel& model) {
            for (const ModelEntry& entry : models_) {
                if (shared::catalog_matches_local_name(model, entry.name)) {
                    return true;
                }
            }
            return false;
        };
        refresh_models();
        const auto list_entries =
            [&](const std::vector<const shared::CatalogModel*>& entries) {
                for (std::size_t index = 0; index < entries.size(); ++index) {
                    const auto& model = *entries[index];
                    std::ostringstream line;
                    line << (index + 1) << ". " << model.name << " | "
                         << model.family << " | " << model.quantization
                         << " | " << human_bytes(model.file_size_bytes)
                         << " | " << model.license
                         << " | local: "
                         << (local_match(model) ? "possible" : "no")
                         << " | runtime: "
                         << (model.runtime_supported ? "supported"
                                                     : "not implemented")
                         << " | fit: "
                         << shared::to_string(shared::estimate_fit(
                                model, memory.total_physical_bytes, vram));
                    emit_info(output, line.str());
                    emit_info(output, "   " + model.source_url);
                }
            };

        if (command.arguments.empty() ||
            lower_ascii(command.arguments[0]) == "list") {
            emit_info(output,
                      "Verified catalog references (not downloads). "
                      "Runtime support is stated per entry.");
            std::vector<const shared::CatalogModel*> entries;
            entries.reserve(catalog.size());
            for (const auto& model : catalog) {
                entries.push_back(&model);
            }
            list_entries(entries);
            emit_info(output,
                      "Use /catalog info <n> for license/runtime details, "
                      "/catalog download <n> for copyable setup commands, "
                      "/catalog search <text>, or /catalog recommend. "
                      "No download starts without an explicit request.");
            return;
        }
        const std::string sub = lower_ascii(command.arguments[0]);
        if (sub == "help" || sub == "-h" || sub == "--help") {
            emit_info(output,
                      "Usage: /catalog [list|search <text>|recommend|"
                      "info <n>|download <n>]");
            emit_info(output,
                      "Recommendations use detected RAM/VRAM and are "
                      "estimates, not guarantees.");
            return;
        }
        if (sub == "search") {
            std::string query;
            for (std::size_t index = 1; index < command.arguments.size();
                 ++index) {
                if (!query.empty()) {
                    query.push_back(' ');
                }
                query += command.arguments[index];
            }
            const auto matches = shared::search_catalog(query);
            if (matches.empty()) {
                emit_info(output, "No catalog entries match \"" + query +
                                      "\".");
                return;
            }
            list_entries(matches);
            return;
        }
        if (sub == "recommend") {
            std::vector<const shared::CatalogModel*> candidates;
            for (const auto& model : catalog) {
                const shared::CatalogFit fit = shared::estimate_fit(
                    model, memory.total_physical_bytes, vram);
                if (fit == shared::CatalogFit::fits_ram ||
                    fit == shared::CatalogFit::offload_or_gpu) {
                    candidates.push_back(&model);
                }
            }
            std::sort(candidates.begin(), candidates.end(),
                      [](const shared::CatalogModel* left,
                         const shared::CatalogModel* right) {
                          return left->file_size_bytes <
                                 right->file_size_bytes;
                      });
            if (candidates.empty()) {
                emit_info(output,
                          "No catalog entry fits the detected RAM/VRAM. "
                          "This is an estimate; close other processes and "
                          "recheck /hardware.");
                return;
            }
            emit_info(output,
                      "Estimated fits for this PC (weights + 1 GiB "
                      "workspace; not a performance guarantee):");
            list_entries(candidates);
            return;
        }
        if (sub == "info") {
            if (command.arguments.size() < 2) {
                emit_error(output, "Usage: /catalog info <n>");
                return;
            }
            std::size_t index = 0;
            try {
                index = static_cast<std::size_t>(
                    std::stoul(command.arguments[1]));
            } catch (const std::exception&) {
                index = 0;
            }
            if (index == 0 || index > catalog.size()) {
                emit_error(output, "Catalog index out of range.");
                return;
            }
            const auto& model = catalog[index - 1];
            emit_info(output, model.name + " (" + model.id + ")");
            emit_info(output, "Developer: " + model.developer +
                                  " | Family: " + model.family);
            emit_info(output, "Parameters: " +
                                  format_rate(model.parameters_billion) +
                                  "B | Quantization: " + model.quantization);
            emit_info(output, "Size: " +
                                  human_bytes(model.file_size_bytes) +
                                  " | Context: " +
                                  std::to_string(model.context_length) +
                                  " tokens");
            emit_info(output, "License: " + model.license);
            emit_info(output, "Source: " + model.source_url);
            emit_info(output, "Runtime: " + model.runtime_status);
            emit_info(output, "Runtime support: " +
                                  std::string(model.runtime_supported
                                                  ? "supported"
                                                  : "not implemented"));
            emit_info(output, "Japanese quality: " + model.japanese_status);
            emit_info(output, "Local file: " +
                                  std::string(local_match(model)
                                                  ? "possible match"
                                                  : "not found"));
            emit_info(output,
                      "Setup: download the GGUF from Source, then run "
                      "'nexus models import <file.gguf>' and reload with "
                      "/model. NEXUS does not download it automatically.");
            return;
        }
        if (sub == "download" || sub == "setup") {
            if (command.arguments.size() < 2) {
                emit_error(output, "Usage: /catalog download <n>");
                return;
            }
            std::size_t index = 0;
            try {
                index = static_cast<std::size_t>(
                    std::stoul(command.arguments[1]));
            } catch (const std::exception&) {
                index = 0;
            }
            if (index == 0 || index > catalog.size()) {
                emit_error(output, "Catalog index out of range.");
                return;
            }
            const auto& model = catalog[index - 1];
            if (!model.runtime_supported) {
                emit_error(output,
                           "This catalog entry is not supported by the NEXUS "
                           "Runtime. It is listed for reference only.");
                return;
            }
            emit_info(output, "Download guidance for " + model.name + ":");
            emit_info(output, "  Source page: " + model.source_url);
            emit_info(output, "  Download the " + model.quantization +
                                  " GGUF for this repository.");
            emit_info(output, "  Target directory: " +
                                  path_to_utf8(models_directory_));
            emit_info(output, "  nexus models import \"<downloaded-file>.gguf\"");
            emit_info(output,
                      "NEXUS does not start a download or open a browser "
                      "automatically; the source page is not a direct file "
                      "URL.");
            return;
        }
        // Treat an unrecognised argument as a search query.
        std::string query;
        for (const auto& argument : command.arguments) {
            if (!query.empty()) {
                query.push_back(' ');
            }
            query += argument;
        }
        const auto matches = shared::search_catalog(query);
        if (matches.empty()) {
            emit_info(output, "No catalog entries match \"" + query + "\".");
            return;
        }
        list_entries(matches);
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
            emit_info(output, "agent: " +
                                  std::string(agent_mode_name(agent_mode_)) +
                                  " (plan|build)");
            emit_info(output, "sidebar: " +
                                  std::string(sidebar_visible_ ? "on" : "off"));
            emit_info(output, "theme: dark (light theme is not implemented)");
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
            } else if (key == "welcome") {
                welcome_shown_ = false;
                show_welcome_ = true;
                save_settings();
                emit_info(output,
                          "First-run guide re-enabled; clear or restart to see it.");
                return;
            } else if (key == "agent") {
                if (value != "plan" && value != "build") {
                    emit_error(output, "agent must be plan or build.");
                    return;
                }
                agent_mode_ = agent_mode_from_text(value);
                save_settings();
                emit_info(output,
                          "Agent mode: " +
                              std::string(agent_mode_name(agent_mode_)) +
                              ". Saved for NEXUS CLI.");
                return;
            } else if (key == "sidebar") {
                sidebar_visible_ = value != "0" && value != "off";
                save_settings();
                emit_info(output, std::string("Sidebar: ") +
                                      (sidebar_visible_ ? "on" : "off") +
                                      ". Saved for NEXUS CLI.");
                return;
            } else if (key == "theme") {
                emit_info(output,
                          "Theme: dark. NEXUS 1.0.0 ships the dark theme "
                          "only; a light theme is not implemented.");
                return;
            } else if (key == "save") {
                save_settings();
                emit_info(output, "Settings saved.");
                return;
            } else {
                emit_error(output, "Unknown setting. Use threads, context, "
                                   "max-tokens, backend, welcome, or save.");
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

    void snapshot_turn()
    {
        undo_stack_.push_back(session_.messages);
        if (undo_stack_.size() > 50) {
            undo_stack_.erase(undo_stack_.begin());
        }
        redo_stack_.clear();
    }

    bool undo_turn(std::ostream* output)
    {
        if (undo_stack_.empty()) {
            emit_info(output, "Nothing to undo in this session.");
            return false;
        }
        redo_stack_.push_back(session_.messages);
        session_.messages = std::move(undo_stack_.back());
        undo_stack_.pop_back();
        reset_context_tracking();
        refresh_context_usage();
        status_ = "Ready";
        emit_info(output, "Undid the last turn.");
        return true;
    }

    bool redo_turn(std::ostream* output)
    {
        if (redo_stack_.empty()) {
            emit_info(output, "Nothing to redo in this session.");
            return false;
        }
        undo_stack_.push_back(session_.messages);
        session_.messages = std::move(redo_stack_.back());
        redo_stack_.pop_back();
        reset_context_tracking();
        refresh_context_usage();
        status_ = "Ready";
        emit_info(output, "Redid the last turn.");
        return true;
    }

    std::string tab_label(std::size_t index) const
    {
        if (index == active_tab_) {
            if (!session_.name.empty()) {
                return session_.name;
            }
            return "new " + std::to_string(index + 1);
        }
        const std::string name = tabs_[index].session.name;
        if (!name.empty()) {
            return name;
        }
        return "new " + std::to_string(index + 1);
    }

    void save_active_tab()
    {
        if (active_tab_ >= tabs_.size()) {
            return;
        }
        TabState& tab = tabs_[active_tab_];
        tab.session = session_;
        tab.transient = transient_;
        tab.hint = conversation_language_hint_;
        tab.undo = undo_stack_;
        tab.redo = redo_stack_;
    }

    void switch_tab(std::size_t index)
    {
        if (index >= tabs_.size()) {
            return;
        }
        save_active_tab();
        active_tab_ = index;
        const TabState& tab = tabs_[active_tab_];
        session_ = tab.session;
        transient_ = tab.transient;
        conversation_language_hint_ = tab.hint;
        undo_stack_ = tab.undo;
        redo_stack_ = tab.redo;
        status_ = "Ready";
        reset_context_tracking();
        refresh_context_usage();
        scroll_ = 0;
        refresh_suggestions();
    }

    void new_session_tab()
    {
        save_active_tab();
        tabs_.push_back(TabState{});
        active_tab_ = tabs_.size() - 1;
        session_ = TuiSession{};
        transient_.clear();
        conversation_language_hint_ =
            shared::ResponseLanguage::automatic;
        undo_stack_.clear();
        redo_stack_.clear();
        reset_context_tracking();
        status_ = "Ready";
        scroll_ = 0;
        show_welcome_ = true;
    }

    void close_active_tab()
    {
        if (tabs_.size() <= 1) {
            session_ = TuiSession{};
            transient_.clear();
            undo_stack_.clear();
            redo_stack_.clear();
            reset_context_tracking();
            status_ = "Ready";
            return;
        }
        tabs_.erase(tabs_.begin() +
                    static_cast<std::ptrdiff_t>(active_tab_));
        if (active_tab_ >= tabs_.size()) {
            active_tab_ = tabs_.size() - 1;
        }
        const TabState& tab = tabs_[active_tab_];
        session_ = tab.session;
        transient_ = tab.transient;
        conversation_language_hint_ = tab.hint;
        undo_stack_ = tab.undo;
        redo_stack_ = tab.redo;
        status_ = "Ready";
        reset_context_tracking();
        refresh_context_usage();
    }

    std::string attach_block() const
    {
        std::ostringstream output;
        for (const fs::path& path : attached_) {
            std::ifstream input(path, std::ios::binary);
            if (!input) {
                continue;
            }
            std::ostringstream content;
            content << input.rdbuf();
            std::string text = content.str();
            constexpr std::size_t kMax = 8192;
            bool truncated = text.size() > kMax;
            if (truncated) {
                text.resize(kMax);
            }
            output << "[attached: " << path_to_utf8(path.filename()) << "]\n"
                   << "```\n"
                   << text;
            if (truncated) {
                output << "\n... (attachment truncated)";
            }
            output << "\n```\n\n";
        }
        return output.str();
    }

    void start_generation(const std::string& prompt)
    {
        if (!engine_ || worker_running_) {
            if (!engine_) {
                add_error("No model loaded. Use /model to select a model.");
            }
            return;
        }
        if (worker_.joinable()) {
            worker_.join();
        }
        PreparedPrompt prepared = prepare_prompt(prompt);
        if (!prepared.fits) {
            input_ = prompt;
            status_ = "Message too large";
            add_error("Message plus max_tokens exceeds the model context (" +
                      std::to_string(prepared.plan.planned_tokens) + " + " +
                      std::to_string(max_tokens_) + " > " +
                      std::to_string(info_.context_length) +
                      "). Shorten the message or raise the context.");
            suggestions_dismissed_ = false;
            refresh_suggestions();
            return;
        }
        const std::string full_prompt = prepared.text;
        context_prompt_tokens_ = prepared.plan.planned_tokens;
        context_used_ = context_prompt_tokens_;
        last_context_original_ = prepared.plan.original_tokens;
        last_context_planned_ = prepared.plan.planned_tokens;
        last_context_removed_ = prepared.plan.removed_messages;
        last_context_action_ = prepared.plan.action;
        last_compression_ms_ = prepared.compression_ms;
        if (prepared.plan.action != shared::ContextAction::none) {
            std::ostringstream notice;
            notice << "Context " << shared::to_string(prepared.plan.action)
                   << ": " << prepared.plan.original_tokens << " -> "
                   << prepared.plan.planned_tokens << " tokens"
                   << " | summarized " << prepared.plan.removed_messages
                   << " turns";
            if (prepared.plan.used_extractive_summary) {
                notice << " | extractive";
            }
            notice << " | " << std::fixed << std::setprecision(1)
                   << prepared.compression_ms << " ms";
            add_info(notice.str());
        }
        snapshot_turn();
        session_.messages.push_back({TuiMessage::Role::user, prompt});
        {
            std::lock_guard lock(mutex_);
            streaming_.clear();
            streamed_tokens_ = 0;
        }
        worker_done_ = false;
        worker_error_.clear();
        worker_result_ = GenerationResult{};
        worker_running_ = true;
        cancel_.store(false);
        status_ = "Generating...";
        status_cache_.clear();
        worker_ = std::thread([this, full_prompt]() {
            GenerationConfig config;
            config.max_new_tokens = max_tokens_;
            try {
                GenerationResult result = engine_->generate(
                    full_prompt, config,
                    [this](const GeneratedToken& token) {
                        {
                            std::lock_guard lock(mutex_);
                            if (!token.text.empty()) {
                                streaming_ += token.text;
                            }
                            streamed_tokens_ = std::max(
                                streamed_tokens_,
                                static_cast<std::uint32_t>(token.index + 1));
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
            context_prompt_tokens_ = 0;
            streamed_tokens_ = 0;
            add_error("Generation failed: " + error);
            status_ = "Error";
            continue_queued();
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
        context_used_ = result.stats.prompt_tokens + result.stats.generated_tokens;
        context_prompt_tokens_ = 0;
        streamed_tokens_ = 0;
        status_ = result.cancelled ? "Cancelled" : "Ready";
        status_cache_.clear();
        save_last_chat();
        std::ostringstream finish;
        finish << "finish: " << to_string(result.finish_reason)
               << " | generated " << result.stats.generated_tokens
               << " | "
               << format_rate(result.stats.generation_tokens_per_second)
               << " tok/s";
        log(finish.str());
        continue_queued();
    }

    void continue_queued()
    {
        if (queued_prompts_.empty()) {
            return;
        }
        std::string next = std::move(queued_prompts_.front());
        queued_prompts_.pop_front();
        add_info("Running queued message: " + next);
        start_generation(next);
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
        suggestions_dismissed_ = false;
        if (command.kind != TuiCommandKind::none) {
            handle_command(command, nullptr);
            refresh_suggestions();
            return;
        }
        if (const shared::ResponseLanguage explicit_language =
                shared::detect_explicit_language(submitted);
            explicit_language != shared::ResponseLanguage::automatic) {
            conversation_language_hint_ = explicit_language;
        }
        if (worker_running_) {
            queued_prompts_.push_back(std::move(submitted));
            add_info("Generation is running; the message was queued and will "
                     "run next. /cancel stops the current generation and the "
                     "queue.");
            refresh_suggestions();
            return;
        }
        if (!attached_.empty()) {
            submitted = attach_block() + submitted;
        }
        start_generation(submitted);
        refresh_suggestions();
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
            "/help", "/exit", "/quit", "/model", "/new", "/undo", "/redo",
            "/agent", "/attach", "/write", "/commands", "/session",
            "/sessions", "/clear", "/copy", "/history", "/stats",
            "/hardware", "/backend", "/lang", "/catalog", "/settings",
            "/benchmark", "/cancel"};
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
        refresh_session_choices();
        refresh_recent_sessions();
        refresh_suggestions();
        if (!welcome_shown_) {
            welcome_shown_ = true;
            save_settings();
        }
        terminal_.alternate_screen(true);
        terminal_.clear_screen();
        bool running = true;
        bool force_full = true;
        int previous_width = width_;
        int previous_height = height_;
        while (running) {
            drain_worker();
            width_ = options_.width > 0 ? options_.width : terminal_.width();
            height_ = options_.height > 0 ? options_.height : terminal_.height();
            if (width_ != previous_width || height_ != previous_height) {
                previous_width = width_;
                previous_height = height_;
                terminal_.invalidate_frame();
                force_full = true;
            }
            TuiRenderState state = render_state();
            terminal_.draw_frame(
                render_tui_screen(
                    state, {width_, height_, !options_.no_color, true}),
                force_full);
            force_full = false;
            const KeyEvent key = terminal_.read_key(50);
            if (confirm_delete_ && key.type != KeyEvent::Type::none) {
                const bool accept =
                    key.type == KeyEvent::Type::enter ||
                    (key.type == KeyEvent::Type::character &&
                     (key.text == "y" || key.text == "Y"));
                const bool cancel =
                    key.type == KeyEvent::Type::escape ||
                    key.type == KeyEvent::Type::ctrl_c ||
                    (key.type == KeyEvent::Type::character &&
                     (key.text == "n" || key.text == "N"));
                if (accept) {
                    const std::string name = confirm_name_;
                    delete_session_now(name, nullptr);
                } else if (cancel) {
                    confirm_delete_ = false;
                    confirm_name_.clear();
                    status_ = "Ready";
                    add_info("Delete cancelled.");
                    refresh_suggestions();
                }
                continue;
            }
            if (key.type == KeyEvent::Type::ctrl_b) {
                if (!sidebar_visible_) {
                    sidebar_visible_ = true;
                    sidebar_focus_ = true;
                } else {
                    sidebar_focus_ = !sidebar_focus_;
                }
                if (sidebar_focus_) {
                    refresh_recent_sessions();
                }
                force_full = true;
                continue;
            }
            if (leader_ && key.type != KeyEvent::Type::none &&
                key.type != KeyEvent::Type::resize) {
                leader_ = false;
                char chord = 0;
                if (key.type == KeyEvent::Type::character &&
                    !key.text.empty()) {
                    chord = static_cast<char>(
                        std::tolower(static_cast<unsigned char>(
                            key.text.front())));
                }
                bool handled = true;
                if (chord == 'b') {
                    sidebar_visible_ = !sidebar_visible_;
                } else if (chord == 'm') {
                    input_ = "/model ";
                    suggestions_dismissed_ = false;
                    suggestion_index_ = 0;
                } else if (chord == 'l') {
                    input_ = "/session open ";
                    suggestions_dismissed_ = false;
                    suggestion_index_ = 0;
                    refresh_session_choices();
                } else if (chord == 'a') {
                    input_ = "/agent ";
                    suggestions_dismissed_ = false;
                    suggestion_index_ = 0;
                } else if (chord == 't') {
                    add_info("Terminal tools are not part of NEXUS; file "
                             "changes happen through /write and the local "
                             "filesystem.");
                } else {
                    handled = false;
                }
                force_full = true;
                if (handled) {
                    continue;
                }
            }
            if (sidebar_focus_ && key.type != KeyEvent::Type::none &&
                key.type != KeyEvent::Type::resize) {
                if (key.type == KeyEvent::Type::up) {
                    move_sidebar(-1);
                } else if (key.type == KeyEvent::Type::down) {
                    move_sidebar(1);
                } else if (key.type == KeyEvent::Type::enter) {
                    activate_sidebar_item();
                } else if (key.type == KeyEvent::Type::escape ||
                           key.type == KeyEvent::Type::ctrl_c) {
                    sidebar_focus_ = false;
                }
                force_full = true;
                continue;
            }
            switch (key.type) {
            case KeyEvent::Type::character:
                if (palette_open_) {
                    if (palette_query_.size() < 1024) {
                        palette_query_ += key.text;
                        suggestion_index_ = 0;
                    }
                } else if (input_.size() < 8192) {
                    input_ += key.text;
                    suggestions_dismissed_ = false;
                    suggestion_index_ = 0;
                }
                break;
            case KeyEvent::Type::ctrl_b:
                break;
            case KeyEvent::Type::enter: {
                bool submit = false;
                if (palette_open_) {
                    accept_suggestion(true);
                } else if (suggestions_visible_ && !suggestions_.empty()) {
                    const bool exact_command = std::any_of(
                        suggestions_.begin(), suggestions_.end(),
                        [this](const TuiSuggestion& suggestion) {
                            return suggestion.label == input_;
                        });
                    if (exact_command) {
                        submit = true;
                    } else {
                        accept_suggestion(true);
                    }
                } else {
                    submit = true;
                }
                if (submit) {
                    if (!input_.empty()) {
                        input_history_.push_back(input_);
                        history_index_ = input_history_.size();
                    }
                    submit_input();
                }
                break;
            }
            case KeyEvent::Type::shift_enter:
            case KeyEvent::Type::ctrl_j:
                if (!palette_open_) {
                    input_ += "\n";
                    suggestions_dismissed_ = false;
                    suggestion_index_ = 0;
                }
                break;
            case KeyEvent::Type::backspace:
                if (palette_open_) {
                    pop_last_utf8(palette_query_);
                    suggestion_index_ = 0;
                } else {
                    pop_last_utf8(input_);
                    suggestions_dismissed_ = false;
                    suggestion_index_ = 0;
                }
                break;
            case KeyEvent::Type::up:
                if (suggestions_visible_ && !suggestions_.empty()) {
                    move_suggestion(-1);
                } else {
                    history_previous();
                }
                break;
            case KeyEvent::Type::down:
                if (suggestions_visible_ && !suggestions_.empty()) {
                    move_suggestion(1);
                } else {
                    history_next();
                }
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
            case KeyEvent::Type::scroll_up:
                scroll_ += 3;
                break;
            case KeyEvent::Type::scroll_down:
                scroll_ = scroll_ > 3 ? scroll_ - 3 : 0;
                break;
            case KeyEvent::Type::tab:
                if (suggestions_visible_ && !suggestions_.empty()) {
                    accept_suggestion(false);
                } else {
                    complete_input();
                }
                break;
            case KeyEvent::Type::escape:
                if (palette_open_) {
                    close_palette();
                } else if (suggestions_visible_) {
                    suggestions_dismissed_ = true;
                    suggestions_visible_ = false;
                } else {
                    transient_.clear();
                }
                break;
            case KeyEvent::Type::ctrl_p:
                if (palette_open_) {
                    close_palette();
                } else {
                    open_palette();
                }
                break;
            case KeyEvent::Type::ctrl_o:
                input_ = "/session open ";
                suggestions_dismissed_ = false;
                suggestion_index_ = 0;
                refresh_session_choices();
                break;
            case KeyEvent::Type::ctrl_n:
                new_session_tab();
                add_info("New session tab created.");
                break;
            case KeyEvent::Type::ctrl_x:
                leader_ = true;
                break;
            case KeyEvent::Type::shift_tab:
                if (suggestions_visible_ && !suggestions_.empty()) {
                    move_suggestion(-1);
                } else {
                    agent_mode_ = agent_mode_ == AgentMode::plan
                                      ? AgentMode::build
                                      : AgentMode::plan;
                    save_settings();
                    add_info(std::string("Agent mode: ") +
                             agent_mode_name(agent_mode_));
                }
                break;
            case KeyEvent::Type::ctrl_r:
                input_ = "/session open ";
                suggestions_dismissed_ = false;
                suggestion_index_ = 0;
                break;
            case KeyEvent::Type::ctrl_c:
                if (worker_running_) {
                    cancel_.store(true);
                    status_ = "Stopping...";
                } else {
                    if (palette_open_) {
                        close_palette();
                    }
                    input_.clear();
                    suggestions_dismissed_ = false;
                    suggestion_index_ = 0;
                }
                if (!queued_prompts_.empty()) {
                    queued_prompts_.clear();
                    add_info("Queued messages dropped.");
                }
                break;
            case KeyEvent::Type::ctrl_d:
                if (input_.empty() && !palette_open_) {
                    running = false;
                }
                break;
            case KeyEvent::Type::ctrl_l:
                terminal_.clear_screen();
                terminal_.invalidate_frame();
                force_full = true;
                break;
            case KeyEvent::Type::resize:
                break;
            case KeyEvent::Type::left:
                if (suggestions_visible_ && !suggestions_.empty()) {
                    move_suggestion(-1);
                }
                break;
            case KeyEvent::Type::right:
                if (suggestions_visible_ && !suggestions_.empty()) {
                    move_suggestion(1);
                }
                break;
            case KeyEvent::Type::delete_key:
            case KeyEvent::Type::home:
            case KeyEvent::Type::end:
            case KeyEvent::Type::none:
                break;
            }
            if (key.type != KeyEvent::Type::none &&
                key.type != KeyEvent::Type::resize) {
                refresh_suggestions();
                refresh_recent_sessions();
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
    std::vector<TabState> tabs_;
    std::size_t active_tab_ = 0;
    std::vector<TransientMessage> transient_;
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
    shared::Preferences preferences_;
    shared::ResponseLanguage conversation_language_hint_ =
        shared::ResponseLanguage::automatic;
    fs::path preferences_file_;
    std::uint32_t context_used_ = 0;
    std::uint32_t context_prompt_tokens_ = 0;
    std::uint32_t streamed_tokens_ = 0;
    std::uint32_t last_context_original_ = 0;
    std::uint32_t last_context_planned_ = 0;
    std::size_t last_context_removed_ = 0;
    shared::ContextAction last_context_action_ = shared::ContextAction::none;
    double last_compression_ms_ = 0.0;
    std::string status_ = "Ready";
    std::string input_;
    std::vector<std::string> input_history_;
    std::size_t history_index_ = 0;
    std::size_t scroll_ = 0;
    std::vector<TuiSuggestion> suggestions_;
    std::vector<TuiSuggestion> session_choices_;
    std::string suggestions_title_;
    std::string suggestions_empty_;
    std::size_t suggestion_index_ = 0;
    bool suggestions_visible_ = false;
    bool suggestions_dismissed_ = false;
    bool palette_open_ = false;
    std::string palette_query_;
    std::vector<std::string> recent_sessions_;
    std::size_t sidebar_selected_ = 0;
    bool sidebar_focus_ = false;
    bool confirm_delete_ = false;
    std::string confirm_name_;
    bool welcome_shown_ = false;
    bool show_welcome_ = true;
    AgentMode agent_mode_ = AgentMode::build;
    bool sidebar_visible_ = true;
    bool leader_ = false;
    std::vector<fs::path> attached_;
    std::deque<std::string> queued_prompts_;
    std::vector<std::vector<TuiMessage>> undo_stack_;
    std::vector<std::vector<TuiMessage>> redo_stack_;
    GenerationStats last_stats_;
    bool has_stats_ = false;
    std::vector<std::string> status_cache_;
    std::chrono::steady_clock::time_point status_sampled_at_{};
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
{    return
        "NEXUS Interactive CLI\n\n"
        "Usage: nexus [options]\n\n"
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
        "  --no-prefix-cache  disable CPU prompt-prefix reuse\n"
        "  --width N --height N\n"
        "  --help\n\n"
        "Commands:\n"
        "  /help /exit /quit /model /copy /new /undo /redo /agent\n"
        "  /attach /write /commands /session /sessions /clear\n"
        "  /history /stats /hardware /backend /lang /catalog /settings\n"
        "  /benchmark /cancel\n\n"
        "Keys:\n"
        "  Enter send/select; Shift+Enter newline (Ctrl+J fallback);\n"
        "  Tab complete; Shift+Tab agent mode; Up/Down/Left/Right history/candidate;\n"
        "  Ctrl+P command palette; Ctrl+O recent sessions; Ctrl+N new session;\n"
        "  Ctrl+X chords: B sidebar, M model, L sessions, A agent, T terminal status;\n"
        "  Ctrl+B sidebar focus; Ctrl+C stop; Ctrl+D exit; Ctrl+L clear; Esc close.\n";
}

} // namespace

std::string default_tui_system_prompt()
{
    return "You are NEXUS, a local AI assistant. Follow the user's request "
           "exactly and answer concisely. For greetings or very short inputs, "
           "give one short sentence or the conventional result; do not add "
           "examples, list multiple programming languages, or explain things "
           "the user did not ask for. When the user asks for code, return one "
           "correct fenced code block in the requested language. Prefer "
           "Japanese when the request language is ambiguous; otherwise match "
           "the user's language. Never claim to have run code or accessed the "
           "network.";
}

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
        std::cerr << "cli: " << error << '\n'
                  << "Run 'nexus --plain --help' for options.\n";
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
        const fs::path log = fs::temp_directory_path(ec) / "nexus-cli.log";
        std::ofstream output(log, std::ios::binary | std::ios::app);
        if (output) {
            output << now_display() << " fatal: " << exception.what() << "\n";
        }
        std::cerr << "tui: " << exception.what() << '\n';
        return 1;
    }
}

} // namespace nexus::cli

