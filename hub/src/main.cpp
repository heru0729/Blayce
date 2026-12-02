#include "download_manager.h"
#include "hub_messages.h"
#include "hub_settings.h"
#include "model_store.h"

#include "nexus/runtime/backends.h"
#include "nexus/runtime/benchmark.h"
#include "nexus/runtime/cpu.h"
#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/system.h"
#include "nexus/runtime/version.h"
#include "nexus/runtime/vulkan.h"

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <richedit.h>
#include <shlobj.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <uxtheme.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace nexus;
using namespace nexus::hub;
using namespace nexus::runtime;
namespace fs = std::filesystem;

constexpr int kTabCount = 6;
constexpr int kSidebarWidth = 184;
constexpr int kSidebarCollapsedWidth = 56;
constexpr COLORREF kColorBackground = RGB(17, 19, 24);
constexpr COLORREF kColorSurface = RGB(25, 28, 35);
constexpr COLORREF kColorSurfaceRaised = RGB(34, 38, 46);
constexpr COLORREF kColorBorder = RGB(55, 61, 72);
constexpr COLORREF kColorText = RGB(232, 235, 240);
constexpr COLORREF kColorMuted = RGB(148, 156, 168);
constexpr COLORREF kColorAccent = RGB(86, 156, 255);
constexpr COLORREF kColorAccentDim = RGB(37, 65, 105);
constexpr COLORREF kColorDanger = RGB(240, 100, 100);

int g_ui_percent = 100;

int ui_px(int value)
{
    return MulDiv(value, g_ui_percent, 100);
}

// Layout code is written in 96-DPI logical pixels. This maps every control
// placement to the system DPI after g_ui_percent is set at startup.
#define MoveWindow(hwnd, x, y, width, height, repaint) \
    ::MoveWindow((hwnd), ui_px(x), ui_px(y), ui_px(width), ui_px(height), \
                 (repaint))
enum TabIndex : int {
    tab_chat = 0,
    tab_models = 1,
    tab_hardware = 2,
    tab_benchmarks = 3,
    tab_settings = 4,
    tab_history = 5,
};

enum ControlId : int {
    id_tab = 100,

    id_chat_model,
    id_chat_browse,
    id_chat_load,
    id_chat_backend,
    id_chat_gpu_layers,
    id_chat_threads,
    id_chat_context,
    id_chat_temperature,
    id_chat_top_p,
    id_chat_max_tokens,
    id_chat_seed,
    id_chat_transcript,
    id_chat_prompt,
    id_chat_send,
    id_chat_stop,
    id_chat_clear,
    id_chat_status,

    id_models_list,
    id_models_refresh,
    id_models_import,
    id_models_delete,
    id_models_use,
    id_models_folder,
    id_models_details,
    id_models_status,

    id_download_url,
    id_download_hash,
    id_download_start,
    id_download_pause,
    id_download_cancel,
    id_download_progress,
    id_download_status,

    id_hardware_text,
    id_hardware_refresh,

    id_bench_model,
    id_bench_backend,
    id_bench_prompt,
    id_bench_tokens,
    id_bench_runs,
    id_bench_run,
    id_bench_cancel,
    id_bench_output,
    id_bench_history,
    id_bench_status,

    id_set_models,
    id_set_models_browse,
    id_set_download,
    id_set_download_browse,
    id_set_backend,
    id_set_threads,
    id_set_context,
    id_set_save,
    id_set_status,
    id_chat_save = 154,
    id_chat_template = 155,
    id_chat_system = 156,
    id_nav_chat = 157,
    id_nav_models = 158,
    id_nav_hardware = 159,
    id_nav_benchmarks = 160,
    id_nav_settings = 161,
    id_nav_history = 162,
    id_nav_toggle = 167,
    id_chat_copy = 163,
    id_chat_regenerate = 164,
    id_chat_edit = 165,
    id_chat_copy_code = 166,
    id_history_list = 168,
    id_history_refresh = 169,
    id_history_open = 170,
    id_history_delete = 171,
    id_history_new = 172,
    id_history_status = 173,
    id_history_export = 174,
};

std::wstring widen(const std::string& value)
{
    if (value.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, value.data(),
                                           static_cast<int>(value.size()),
                                           nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(),
                        static_cast<int>(value.size()), result.data(), length);
    return result;
}

std::string narrow(const std::wstring& value)
{
    if (value.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(CP_UTF8, 0, value.data(),
                                           static_cast<int>(value.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.data(),
                        static_cast<int>(value.size()), result.data(), length,
                        nullptr, nullptr);
    return result;
}

bool copy_text_to_clipboard(HWND owner, const std::wstring& text)
{    if (text.empty() || !OpenClipboard(owner)) {
        return false;
    }
    EmptyClipboard();
    const std::size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory == nullptr) {
        CloseClipboard();
        return false;
    }
    void* destination = GlobalLock(memory);
    if (destination == nullptr) {
        GlobalFree(memory);
        CloseClipboard();
        return false;
    }
    std::memcpy(destination, text.c_str(), bytes);
    GlobalUnlock(memory);
    if (SetClipboardData(CF_UNICODETEXT, memory) == nullptr) {
        GlobalFree(memory);
        CloseClipboard();
        return false;
    }
    CloseClipboard();
    return true;
}

std::wstring extract_fenced_code(const std::wstring& text)
{
    std::wstring result;
    std::size_t position = 0;
    while (true) {
        const std::size_t open = text.find(L"```", position);
        if (open == std::wstring::npos) {
            break;
        }
        std::size_t code = open + 3;
        const std::size_t line_end = text.find(L'\n', code);
        if (line_end == std::wstring::npos) {
            break;
        }
        code = line_end + 1;
        const std::size_t close = text.find(L"```", code);
        if (close == std::wstring::npos) {
            break;
        }
        if (!result.empty()) {
            result += L"\r\n\r\n";
        }
        result.append(text, code, close - code);
        position = close + 3;
    }
    return result;
}

bool g_rich_edit_loaded = false;

void set_range_format(HWND control, std::size_t begin, std::size_t end,
                      const CHARFORMAT2W& format)
{
    if (begin >= end) {
        return;
    }
    SendMessageW(control, EM_SETSEL, static_cast<WPARAM>(begin),
                 static_cast<LPARAM>(end));
    SendMessageW(control, EM_SETCHARFORMAT, SCF_SELECTION,
                 reinterpret_cast<LPARAM>(&format));
}

void set_transcript_base_format(HWND control)
{
    if (!g_rich_edit_loaded || control == nullptr) {
        return;
    }
    CHARFORMAT2W format{};
    format.cbSize = sizeof(format);
    format.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
    format.crTextColor = kColorText;
    format.yHeight = ui_px(210);
    wcsncpy(format.szFaceName, L"Segoe UI",
            std::size(format.szFaceName) - 1);
    SendMessageW(control, EM_SETCHARFORMAT, SCF_ALL,
                 reinterpret_cast<LPARAM>(&format));
}

void configure_transcript(HWND control)
{
    if (!g_rich_edit_loaded || control == nullptr) {
        return;
    }
    SendMessageW(control, EM_SETBKGNDCOLOR, 0,
                 static_cast<LPARAM>(kColorSurface));
    SendMessageW(control, EM_EXLIMITTEXT, 0, 4 * 1024 * 1024);
    set_transcript_base_format(control);
}

void format_markdown(HWND control)
{
    if (!g_rich_edit_loaded || control == nullptr) {
        return;
    }
    const int length = GetWindowTextLengthW(control);
    if (length <= 0) {
        return;
    }
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(control, text.data(), length + 1);
    text.resize(static_cast<std::size_t>(std::max(copied, 0)));

    SendMessageW(control, WM_SETREDRAW, FALSE, 0);
    set_transcript_base_format(control);

    CHARFORMAT2W code{};
    code.cbSize = sizeof(code);
    code.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE | CFM_BACKCOLOR;
    code.crTextColor = RGB(214, 222, 235);
    code.crBackColor = kColorSurfaceRaised;
    code.yHeight = ui_px(190);
    wcsncpy(code.szFaceName, L"Consolas", std::size(code.szFaceName) - 1);

    std::size_t position = 0;
    while (true) {
        const std::size_t open = text.find(L"```", position);
        if (open == std::wstring::npos) {
            break;
        }
        std::size_t code_begin = open + 3;
        const std::size_t line_end = text.find(L'\n', code_begin);
        if (line_end == std::wstring::npos) {
            break;
        }
        code_begin = line_end + 1;
        const std::size_t close = text.find(L"```", code_begin);
        if (close == std::wstring::npos) {
            break;
        }
        set_range_format(control, code_begin, close, code);
        position = close + 3;
    }

    std::size_t line_begin = 0;
    while (line_begin < text.size()) {
        std::size_t line_end = text.find(L'\n', line_begin);
        if (line_end == std::wstring::npos) {
            line_end = text.size();
        }
        std::size_t marker = line_begin;
        int level = 0;
        while (marker < line_end && text[marker] == L'#' && level < 6) {
            ++marker;
            ++level;
        }
        if (level > 0 && marker < line_end && text[marker] == L' ') {
            CHARFORMAT2W heading{};
            heading.cbSize = sizeof(heading);
            heading.dwMask = CFM_COLOR | CFM_SIZE | CFM_BOLD | CFM_WEIGHT;
            heading.crTextColor = kColorAccent;
            heading.yHeight = static_cast<LONG>(ui_px(
                level == 1 ? 300 : level == 2 ? 260 : 230));
            heading.dwEffects = CFE_BOLD;
            heading.wWeight = FW_BOLD;
            set_range_format(control, line_begin, line_end, heading);
        }
        line_begin = line_end + 1;
    }

    CHARFORMAT2W bold{};
    bold.cbSize = sizeof(bold);
    bold.dwMask = CFM_BOLD | CFM_WEIGHT;
    bold.dwEffects = CFE_BOLD;
    bold.wWeight = FW_BOLD;
    position = 0;
    while (true) {
        const std::size_t open = text.find(L"**", position);
        if (open == std::wstring::npos) {
            break;
        }
        const std::size_t close = text.find(L"**", open + 2);
        if (close == std::wstring::npos) {
            break;
        }
        set_range_format(control, open + 2, close, bold);
        position = close + 2;
    }

    CHARFORMAT2W inline_code{};
    inline_code.cbSize = sizeof(inline_code);
    inline_code.dwMask = CFM_FACE | CFM_SIZE;
    inline_code.yHeight = ui_px(190);
    wcsncpy(inline_code.szFaceName, L"Consolas",
            std::size(inline_code.szFaceName) - 1);
    position = 0;
    while (true) {
        const std::size_t open = text.find(L'`', position);
        if (open == std::wstring::npos) {
            break;
        }
        if (open + 1 < text.size() && text[open + 1] == L'`') {
            position = open + 2;
            continue;
        }
        const std::size_t close = text.find(L'`', open + 1);
        if (close == std::wstring::npos) {
            break;
        }
        set_range_format(control, open + 1, close, inline_code);
        position = close + 1;
    }

    CHARFORMAT2W italic{};
    italic.cbSize = sizeof(italic);
    italic.dwMask = CFM_ITALIC | CFM_COLOR;
    italic.dwEffects = CFE_ITALIC;
    italic.crTextColor = RGB(200, 210, 225);
    for (wchar_t marker : {L'*', L'_'}) {
        position = 0;
        while (true) {
            const std::size_t open = text.find(marker, position);
            if (open == std::wstring::npos) {
                break;
            }
            if ((open > 0 && text[open - 1] == marker) ||
                (open + 1 < text.size() && text[open + 1] == marker)) {
                position = open + 2;
                continue;
            }
            std::size_t close = text.find(marker, open + 1);
            while (close != std::wstring::npos &&
                   ((close > 0 && text[close - 1] == marker) ||
                    (close + 1 < text.size() && text[close + 1] == marker))) {
                close = text.find(marker, close + 1);
            }
            if (close == std::wstring::npos) {
                break;
            }
            set_range_format(control, open + 1, close, italic);
            position = close + 1;
        }
    }

    CHARFORMAT2W link{};
    link.cbSize = sizeof(link);
    link.dwMask = CFM_COLOR | CFM_UNDERLINE;
    link.dwEffects = CFE_UNDERLINE;
    link.crTextColor = kColorAccent;
    position = 0;
    while (true) {
        const std::size_t open = text.find(L'[', position);
        if (open == std::wstring::npos) {
            break;
        }
        const std::size_t text_end = text.find(L']', open + 1);
        if (text_end == std::wstring::npos) {
            break;
        }
        if (text.compare(text_end, 2, L"](") != 0) {
            position = open + 1;
            continue;
        }
        const std::size_t url_end = text.find(L')', text_end + 2);
        if (url_end == std::wstring::npos) {
            break;
        }
        set_range_format(control, open + 1, text_end, link);
        position = url_end + 1;
    }

    SendMessageW(control, EM_SETSEL, static_cast<WPARAM>(text.size()),
                 static_cast<LPARAM>(text.size()));
    SendMessageW(control, EM_SETCHARFORMAT, SCF_SELECTION,
                 reinterpret_cast<LPARAM>(&code));
    set_transcript_base_format(control);
    CHARFORMAT2W base{};
    base.cbSize = sizeof(base);
    base.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
    base.crTextColor = kColorText;
    base.yHeight = ui_px(210);
    wcsncpy(base.szFaceName, L"Segoe UI",
            std::size(base.szFaceName) - 1);
    SendMessageW(control, EM_SETSEL, static_cast<WPARAM>(text.size()),
                 static_cast<LPARAM>(text.size()));
    SendMessageW(control, EM_SETCHARFORMAT, SCF_SELECTION,
                 reinterpret_cast<LPARAM>(&base));
    SendMessageW(control, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(control, nullptr, TRUE);
    SendMessageW(control, EM_SETSEL, static_cast<WPARAM>(text.size()),
                 static_cast<LPARAM>(text.size()));
    SendMessageW(control, EM_SCROLLCARET, 0, 0);
}

std::wstring format_bytes(std::uint64_t bytes)
{
    constexpr double kKB = 1024.0;
    constexpr double kMB = kKB * 1024.0;
    constexpr double kGB = kMB * 1024.0;
    std::wostringstream stream;
    stream << std::fixed << std::setprecision(2);
    if (static_cast<double>(bytes) >= kGB) {
        stream << static_cast<double>(bytes) / kGB << L" GiB";
    } else if (static_cast<double>(bytes) >= kMB) {
        stream << static_cast<double>(bytes) / kMB << L" MiB";
    } else if (static_cast<double>(bytes) >= kKB) {
        stream << static_cast<double>(bytes) / kKB << L" KiB";
    } else {
        stream << bytes << L" B";
    }
    return stream.str();
}

std::wstring format_ms(double milliseconds)
{
    std::wostringstream stream;
    stream << std::fixed << std::setprecision(1) << milliseconds << L" ms";
    return stream.str();
}

std::wstring format_rate(double value)
{
    std::wostringstream stream;
    stream << std::fixed << std::setprecision(2) << value << L" tok/s";
    return stream.str();
}

std::wstring now_string()
{
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t buffer[64]{};
    swprintf(buffer, 64, L"%04u-%02u-%02u %02u:%02u", time.wYear, time.wMonth,
               time.wDay, time.wHour, time.wMinute);
    return buffer;
}
std::wstring now_file_string()
{
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t buffer[64]{};
    swprintf(buffer, 64, L"%04u%02u%02u-%02u%02u%02u", time.wYear,
             time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
    return buffer;
}

runtime::BackendPreference backend_from_combo(int index, bool allow_auto)
{
    (void)allow_auto;
    if (index == 1) {
        return runtime::BackendPreference::cpu;
    }
    if (index == 2) {
        return runtime::BackendPreference::vulkan;
    }
    return runtime::BackendPreference::automatic;
}

int combo_index_for_backend(runtime::BackendPreference backend)
{
    switch (backend) {
    case runtime::BackendPreference::cpu: return 1;
    case runtime::BackendPreference::vulkan: return 2;
    case runtime::BackendPreference::automatic: return 0;
    }
    return 0;
}

std::wstring get_window_text(HWND control)
{
    const int length = GetWindowTextLengthW(control);
    if (length <= 0) {
        return {};
    }
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    GetWindowTextW(control, text.data(), length + 1);
    text.resize(static_cast<std::size_t>(length));
    return text;
}

void set_window_text(HWND control, const std::wstring& text)
{
    SetWindowTextW(control, text.c_str());
}

void append_text(HWND edit, const std::wstring& text)
{
    const int length = GetWindowTextLengthW(edit);
    SendMessageW(edit, EM_SETSEL, static_cast<WPARAM>(length),
                 static_cast<LPARAM>(length));
    SendMessageW(edit, EM_REPLACESEL, FALSE,
                 reinterpret_cast<LPARAM>(text.c_str()));
}

std::wstring browse_for_folder(HWND owner, const std::wstring& title)
{
    BROWSEINFOW info{};
    info.hwndOwner = owner;
    info.lpszTitle = title.c_str();
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE item = SHBrowseForFolderW(&info);
    if (item == nullptr) {
        return {};
    }
    wchar_t path[MAX_PATH]{};
    const bool ok = SHGetPathFromIDListW(item, path) != FALSE;
    CoTaskMemFree(item);
    return ok ? std::wstring(path) : std::wstring{};
}

std::wstring browse_for_model(HWND owner)
{
    wchar_t file[MAX_PATH]{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter =
        L"GGUF models (*.gguf)\0*.gguf\0All files (*.*)\0*.*\0";
    dialog.lpstrFile = file;
    dialog.nMaxFile = MAX_PATH;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    dialog.lpstrTitle = L"Import a GGUF model";
    if (!GetOpenFileNameW(&dialog)) {
        return {};
    }
    return file;
}

std::uint64_t parse_u64(const std::wstring& text, std::uint64_t fallback)
{
    if (text.empty()) {
        return fallback;
    }
    wchar_t* end = nullptr;
    const unsigned long long value = _wcstoui64(text.c_str(), &end, 10);
    if (end == text.c_str()) {
        return fallback;
    }
    return static_cast<std::uint64_t>(value);
}

int parse_int(const std::wstring& text, int fallback)
{
    if (text.empty()) {
        return fallback;
    }
    wchar_t* end = nullptr;
    const long value = wcstol(text.c_str(), &end, 10);
    if (end == text.c_str()) {
        return fallback;
    }
    return static_cast<int>(value);
}

void startup_log(const std::wstring& message)
{
    if (std::getenv("NEXUS_HUB_DEBUG") == nullptr) {
        return;
    }
    std::error_code ec;
    fs::create_directories(hub::app_data_directory(), ec);
    std::ofstream output(hub::app_data_directory() / "hub-startup.log",
                         std::ios::binary | std::ios::app);
    if (output) {
        output << narrow(message) << "\n";
    }
}
class HubApp {
public:
    explicit HubApp(HINSTANCE instance)
        : instance_(instance)
        , settings_(hub::load_settings())
        , download_()
    {
    }

    ~HubApp()
    {
        cancel_.store(true);
        join_worker();
        download_.cancel();
        engine_.reset();
        if (font_ != nullptr) {
            DeleteObject(font_);
        }
        if (heading_font_ != nullptr) {
            DeleteObject(heading_font_);
        }
        if (mono_font_ != nullptr) {
            DeleteObject(mono_font_);
        }
        if (background_brush_ != nullptr) {
            DeleteObject(background_brush_);
        }
        if (surface_brush_ != nullptr) {
            DeleteObject(surface_brush_);
        }
    }

    bool create()
    {
        startup_log(L"create: begin");
        background_brush_ = CreateSolidBrush(kColorBackground);
        {
            HDC screen = GetDC(nullptr);
            if (screen != nullptr) {
                g_ui_percent = MulDiv(GetDeviceCaps(screen, LOGPIXELSX), 100,
                                      96);
                ReleaseDC(nullptr, screen);
            }
            if (g_ui_percent < 100) {
                g_ui_percent = 100;
            }
        }

        WNDCLASSEXW window_class{};
        window_class.cbSize = sizeof(window_class);
        window_class.style = CS_HREDRAW | CS_VREDRAW;
        window_class.lpfnWndProc = &HubApp::window_proc;
        window_class.hInstance = instance_;
        window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        window_class.hIcon = LoadIconW(instance_, MAKEINTRESOURCEW(1));
        window_class.hIconSm = LoadIconW(instance_, MAKEINTRESOURCEW(1));
        window_class.hbrBackground = background_brush_;
        window_class.lpszClassName = L"NEXUSHubWindow";
        g_rich_edit_loaded = LoadLibraryW(L"Msftedit.dll") != nullptr;
        startup_log(L"richedit: " +
                    std::wstring(g_rich_edit_loaded ? L"yes" : L"no"));
        if (!RegisterClassExW(&window_class)) {
            startup_log(L"RegisterClassExW failed: " +
                        std::to_wstring(GetLastError()));
            return false;
        }
        startup_log(L"register: ok");
        startup_log(L"instance=" +
                    std::to_wstring(reinterpret_cast<ULONG_PTR>(instance_)));
        const std::wstring window_title =
            L"NEXUS Hub " + widen(std::string(runtime::kVersionString));
        hwnd_ = CreateWindowExW(
            0, L"NEXUSHubWindow", window_title.c_str(), WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, ui_px(1180), ui_px(820),
            nullptr, nullptr, instance_, this);
        if (hwnd_ == nullptr) {
            startup_log(L"CreateWindowExW failed: " +
                        std::to_wstring(GetLastError()));
            return false;
        }
        startup_log(L"window: ok");
        BOOL dark_mode = TRUE;
        if (FAILED(DwmSetWindowAttribute(hwnd_, 20, &dark_mode,
                                         sizeof(dark_mode)))) {
            DwmSetWindowAttribute(hwnd_, 19, &dark_mode, sizeof(dark_mode));
        }
        create_controls();
        create_sidebar();
        load_last_chat();
        refresh_history();
        startup_log(L"controls: ok");
        refresh_models();
        startup_log(L"models: ok");
        refresh_benchmark_history();
        update_hardware();
        startup_log(L"hardware: ok");
        update_settings_fields();
        show_tab(tab_chat);
        ShowWindow(hwnd_, SW_SHOW);
        InvalidateRect(hwnd_, nullptr, TRUE);
        UpdateWindow(hwnd_);
        SetTimer(hwnd_, 1, 2000, nullptr);
        if (!settings_.first_run_complete &&
            std::getenv("NEXUS_HUB_SKIP_WELCOME") == nullptr) {
            MessageBoxW(
                hwnd_,
                L"Welcome to NEXUS Hub.\n\n"
                L"1. Set a models directory in Settings.\n"
                L"2. Import or download a GGUF model.\n"
                L"3. Load it in Chat and start generating.\n\n"
                L"Vulkan is used automatically when the GPU can hold the "
                L"model; otherwise NEXUS uses CPU or a hybrid split.\n\n"
                L"No model files are included with NEXUS.",
                (window_title + L" first run").c_str(),
                MB_OK | MB_ICONINFORMATION);
            show_tab(tab_settings);
        }
        return true;
    }

    int run()
    {
        MSG message{};
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return static_cast<int>(message.wParam);
    }

private:
    static LRESULT CALLBACK window_proc(HWND window, UINT message,
                                        WPARAM wparam, LPARAM lparam)
    {
        if (message == WM_NCCREATE) {
            startup_log(L"WM_NCCREATE");
            auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
            SetWindowLongPtrW(window, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        if (message == WM_CREATE) {
            startup_log(L"WM_CREATE");
        }
        auto* app = reinterpret_cast<HubApp*>(
            GetWindowLongPtrW(window, GWLP_USERDATA));
        if (app != nullptr) {
            if (app->hwnd_ == nullptr) {
                app->hwnd_ = window;
            }
            return app->handle_message(message, wparam, lparam);
        }
        return DefWindowProcW(window, message, wparam, lparam);
    }

    HWND make_control(int page, const wchar_t* class_name,
                      const wchar_t* text, DWORD style, int id,
                      DWORD extended_style = 0)
    {
        HWND control = CreateWindowExW(
            extended_style, class_name, text,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | style, 0, 0, 10, 10, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_,
            nullptr);
        if (control != nullptr) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(font_), TRUE);
            pages_[static_cast<std::size_t>(page)].push_back(control);
        }
        return control;
    }

    HWND make_label(int page, const wchar_t* text, int x, int y, int width)
    {
        HWND label = CreateWindowExW(0, L"STATIC", text,
                                     WS_CHILD | WS_VISIBLE | SS_LEFT, x, y,
                                     width, 20, hwnd_, nullptr, instance_,
                                     nullptr);
        SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        pages_[static_cast<std::size_t>(page)].push_back(label);
        return label;
    }

    void create_font()
    {
        HDC dc = GetDC(hwnd_);
        const int height = -MulDiv(9, GetDeviceCaps(dc, LOGPIXELSY), 72);
        const int heading_height =
            -MulDiv(12, GetDeviceCaps(dc, LOGPIXELSY), 72);
        const int mono_height =
            -MulDiv(9, GetDeviceCaps(dc, LOGPIXELSY), 72);
        ReleaseDC(hwnd_, dc);
        font_ = CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        heading_font_ = CreateFontW(
            heading_height, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        mono_font_ = CreateFontW(
            mono_height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
        surface_brush_ = CreateSolidBrush(kColorSurface);
    }

    void recreate_fonts()
    {
        if (font_ != nullptr) {
            DeleteObject(font_);
            font_ = nullptr;
        }
        if (heading_font_ != nullptr) {
            DeleteObject(heading_font_);
            heading_font_ = nullptr;
        }
        if (mono_font_ != nullptr) {
            DeleteObject(mono_font_);
            mono_font_ = nullptr;
        }
        if (surface_brush_ != nullptr) {
            DeleteObject(surface_brush_);
            surface_brush_ = nullptr;
        }
        create_font();
        if (tab_ != nullptr) {
            SendMessageW(tab_, WM_SETFONT, reinterpret_cast<WPARAM>(font_),
                         TRUE);
        }
        for (auto& page : pages_) {
            for (HWND control : page) {
                SendMessageW(control, WM_SETFONT,
                             reinterpret_cast<WPARAM>(font_), TRUE);
                wchar_t class_name[64]{};
                GetClassNameW(control, class_name, 64);
                if (_wcsicmp(class_name, WC_LISTVIEWW) == 0) {
                    HWND header = ListView_GetHeader(control);
                    if (header != nullptr) {
                        SendMessageW(header, WM_SETFONT,
                                     reinterpret_cast<WPARAM>(font_), TRUE);
                    }
                }
            }
        }
        for (HWND navigation : nav_) {
            SendMessageW(navigation, WM_SETFONT,
                         reinterpret_cast<WPARAM>(font_), TRUE);
        }
        SendMessageW(sidebar_brand_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(heading_font_), TRUE);
        SendMessageW(sidebar_toggle_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        format_markdown(chat_transcript_);
        layout();
        RedrawWindow(hwnd_, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }

    void create_sidebar()
    {
        sidebar_brand_ = CreateWindowExW(
            0, L"STATIC", L"NEXUS", WS_CHILD | WS_VISIBLE | SS_LEFT, 42, 18,
            kSidebarWidth - 58, 30, hwnd_, nullptr, instance_, nullptr);
        SendMessageW(sidebar_brand_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(heading_font_), TRUE);
        sidebar_toggle_ = CreateWindowExW(
            0, L"BUTTON", L"<<", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                     BS_PUSHBUTTON,
            8, 18, 28, 24, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id_nav_toggle)),
            instance_, nullptr);
        SendMessageW(sidebar_toggle_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);

        const wchar_t* labels[kTabCount] = {L"Chat", L"Models", L"Hardware",
                                            L"Benchmarks", L"Settings", L"History"};
        const int ids[kTabCount] = {id_nav_chat, id_nav_models, id_nav_hardware,
                                    id_nav_benchmarks, id_nav_settings,
                                    id_nav_history};
        for (int i = 0; i < kTabCount; ++i) {
            nav_[i] = CreateWindowExW(
                0, L"BUTTON", labels[i],
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 8,
                72 + i * 46, kSidebarWidth - 16, 38, hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(ids[i])),
                instance_, nullptr);
            SendMessageW(nav_[i], WM_SETFONT,
                         reinterpret_cast<WPARAM>(font_), TRUE);
        }

        SetWindowTheme(models_list_, L"DarkMode_Explorer", nullptr);
        SetWindowTheme(bench_history_, L"DarkMode_Explorer", nullptr);
        ListView_SetBkColor(models_list_, kColorSurface);
        ListView_SetTextBkColor(models_list_, kColorSurface);
        ListView_SetTextColor(models_list_, kColorText);
        ListView_SetBkColor(bench_history_, kColorSurface);
        ListView_SetTextBkColor(bench_history_, kColorSurface);
        ListView_SetTextColor(bench_history_, kColorText);
        SendMessageW(download_progress_, PBM_SETBKCOLOR, 0,
                     static_cast<LPARAM>(kColorSurfaceRaised));
        SendMessageW(download_progress_, PBM_SETBARCOLOR, 0,
                     static_cast<LPARAM>(kColorAccent));
        ShowWindow(tab_, SW_HIDE);
    }

    void create_controls()
    {
        create_font();
        tab_ = CreateWindowExW(
            0, WC_TABCONTROLW, L"",
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_HOTTRACK, 0, 0, 10,
            10, hwnd_, reinterpret_cast<HMENU>(id_tab), instance_, nullptr);
        SendMessageW(tab_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        const wchar_t* titles[kTabCount] = {L"Chat", L"Models", L"Hardware",
                                            L"Benchmarks", L"Settings", L"History"};
        for (int index = 0; index < kTabCount; ++index) {
            TCITEMW item{};
            item.mask = TCIF_TEXT;
            item.pszText = const_cast<wchar_t*>(titles[index]);
            TabCtrl_InsertItem(tab_, index, &item);
        }

        create_chat_controls();
        create_model_controls();
        create_hardware_controls();
        create_benchmark_controls();
        create_settings_controls();
        create_history_controls();
    }

    static LRESULT CALLBACK prompt_subclass(HWND window, UINT message,
                                             WPARAM wparam, LPARAM lparam,
                                             UINT_PTR subclass_id,
                                             DWORD_PTR reference)
    {
        (void)subclass_id;
        auto* app = reinterpret_cast<HubApp*>(reference);
        if (message == WM_KEYDOWN && app != nullptr) {
            if (wparam == VK_RETURN &&
                (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
                PostMessageW(app->hwnd_, WM_COMMAND,
                             MAKEWPARAM(id_chat_send, BN_CLICKED), 0);
                return 0;
            }
            if (wparam == VK_ESCAPE) {
                PostMessageW(app->hwnd_, WM_COMMAND,
                             MAKEWPARAM(id_chat_stop, BN_CLICKED), 0);
                return 0;
            }
        }
        return DefSubclassProc(window, message, wparam, lparam);
    }

    void create_chat_controls()
    {
        constexpr int page = tab_chat;
        chat_label_model_ = make_label(page, L"Model", 0, 0, 100);
        chat_model_ = make_control(page, L"COMBOBOX", L"",
                                   CBS_DROPDOWNLIST | WS_VSCROLL,
                                   id_chat_model);
        chat_browse_ = make_control(page, L"BUTTON", L"Browse...",
                                    BS_PUSHBUTTON, id_chat_browse);
        chat_load_ = make_control(page, L"BUTTON", L"Load",
                                  BS_PUSHBUTTON, id_chat_load);
        chat_label_backend_ = make_label(page, L"Backend", 0, 0, 100);
        chat_backend_ = make_control(page, L"COMBOBOX", L"",
                                     CBS_DROPDOWNLIST | WS_VSCROLL,
                                     id_chat_backend);
        SendMessageW(chat_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Auto (GPU if it fits)"));
        SendMessageW(chat_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"CPU only"));
        SendMessageW(chat_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Vulkan (require GPU)"));
        SendMessageW(chat_backend_, CB_SETCURSEL, 0, 0);

        chat_label_gpu_ = make_label(page, L"GPU layers (0=auto)", 0, 0, 140);
        chat_gpu_layers_ = make_control(page, L"EDIT", L"0",
                                        ES_AUTOHSCROLL, id_chat_gpu_layers,
                                        WS_EX_CLIENTEDGE);
        chat_label_threads_ = make_label(page, L"Threads", 0, 0, 70);
        chat_threads_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                     id_chat_threads, WS_EX_CLIENTEDGE);
        chat_label_context_ = make_label(page, L"Context (0=model)", 0, 0, 130);
        chat_context_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                     id_chat_context, WS_EX_CLIENTEDGE);
        chat_label_temperature_ = make_label(page, L"Temperature", 0, 0, 90);
        chat_temperature_ = make_control(page, L"EDIT", L"0.0",
                                         ES_AUTOHSCROLL, id_chat_temperature,
                                         WS_EX_CLIENTEDGE);
        chat_label_top_p_ = make_label(page, L"Top-p", 0, 0, 60);
        chat_top_p_ = make_control(page, L"EDIT", L"1.0", ES_AUTOHSCROLL,
                                   id_chat_top_p, WS_EX_CLIENTEDGE);
        chat_label_max_tokens_ = make_label(page, L"Max tokens", 0, 0, 90);
        chat_max_tokens_ = make_control(page, L"EDIT", L"256",
                                        ES_AUTOHSCROLL, id_chat_max_tokens,
                                        WS_EX_CLIENTEDGE);
        chat_label_seed_ = make_label(page, L"Seed", 0, 0, 50);
        chat_seed_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                  id_chat_seed, WS_EX_CLIENTEDGE);

        chat_label_template_ = make_label(page, L"Template", 0, 0, 70);
        chat_template_ = make_control(page, L"COMBOBOX", L"",
                                      CBS_DROPDOWNLIST | WS_VSCROLL,
                                      id_chat_template);
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Raw"));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Auto (model default)"));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Mistral"));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"ChatML"));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Llama 3"));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Gemma"));
        SendMessageW(chat_template_, CB_SETCURSEL, 1, 0);
        chat_label_system_ = make_label(page, L"System", 0, 0, 60);
        chat_system_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                    id_chat_system, WS_EX_CLIENTEDGE);

        chat_transcript_ = make_control(
            page, g_rich_edit_loaded ? MSFTEDIT_CLASS : L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
            id_chat_transcript, WS_EX_CLIENTEDGE);
        configure_transcript(chat_transcript_);
        chat_prompt_ = make_control(
            page, L"EDIT", L"Once upon a time",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL,
            id_chat_prompt, WS_EX_CLIENTEDGE);
        SetWindowSubclass(chat_prompt_, prompt_subclass, 1,
                          reinterpret_cast<DWORD_PTR>(this));
        chat_send_ = make_control(page, L"BUTTON", L"Send",
                                  BS_DEFPUSHBUTTON, id_chat_send);
        chat_stop_ = make_control(page, L"BUTTON", L"Stop", BS_PUSHBUTTON,
                                  id_chat_stop);
        chat_clear_ = make_control(page, L"BUTTON", L"Clear", BS_PUSHBUTTON,
                                   id_chat_clear);
        chat_save_ = make_control(page, L"BUTTON", L"Save Chat",
                                  BS_PUSHBUTTON, id_chat_save);
        chat_copy_ = make_control(page, L"BUTTON", L"Copy Reply",
                                  BS_PUSHBUTTON, id_chat_copy);
        chat_regenerate_ = make_control(page, L"BUTTON", L"Regenerate",
                                        BS_PUSHBUTTON, id_chat_regenerate);
        chat_edit_ = make_control(page, L"BUTTON", L"Edit Last",
                                  BS_PUSHBUTTON, id_chat_edit);
        chat_copy_code_ = make_control(page, L"BUTTON", L"Copy Code",
                                       BS_PUSHBUTTON, id_chat_copy_code);
        chat_status_ = make_control(page, L"STATIC", L"No model loaded",
                                    SS_LEFT, id_chat_status);
        EnableWindow(chat_send_, FALSE);
        EnableWindow(chat_stop_, FALSE);
        EnableWindow(chat_copy_, FALSE);
        EnableWindow(chat_regenerate_, FALSE);
        EnableWindow(chat_edit_, FALSE);
        EnableWindow(chat_copy_code_, FALSE);
    }

    void create_model_controls()
    {
        constexpr int page = tab_models;
        models_list_ = make_control(
            page, WC_LISTVIEWW, L"",
            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, id_models_list,
            WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(
            models_list_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        const wchar_t* columns[] = {L"Name", L"Size", L"Architecture",
                                    L"Quantization", L"Ready"};
        const int widths[] = {380, 100, 110, 190, 80};
        for (int index = 0; index < 5; ++index) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t*>(columns[index]);
            column.cx = widths[index];
            column.iSubItem = index;
            ListView_InsertColumn(models_list_, index, &column);
        }
        models_refresh_ = make_control(page, L"BUTTON", L"Refresh",
                                       BS_PUSHBUTTON, id_models_refresh);
        models_import_ = make_control(page, L"BUTTON", L"Import...",
                                      BS_PUSHBUTTON, id_models_import);
        models_delete_ = make_control(page, L"BUTTON", L"Delete",
                                      BS_PUSHBUTTON, id_models_delete);
        models_use_ = make_control(page, L"BUTTON", L"Use in Chat",
                                   BS_PUSHBUTTON, id_models_use);
        models_folder_ = make_control(page, L"BUTTON", L"Open Folder",
                                      BS_PUSHBUTTON, id_models_folder);

        models_details_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
            id_models_details, WS_EX_CLIENTEDGE);

        download_url_label_ = make_label(page, L"Download direct GGUF URL", 0, 0, 300);
        download_url_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                     id_download_url, WS_EX_CLIENTEDGE);
        download_hash_label_ = make_label(page, L"Expected SHA-256 (optional)", 0, 0, 220);
        download_hash_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                      id_download_hash, WS_EX_CLIENTEDGE);
        download_start_ = make_control(page, L"BUTTON", L"Start",
                                       BS_PUSHBUTTON, id_download_start);
        download_pause_ = make_control(page, L"BUTTON", L"Pause",
                                       BS_PUSHBUTTON, id_download_pause);
        download_cancel_ = make_control(page, L"BUTTON", L"Cancel",
                                        BS_PUSHBUTTON, id_download_cancel);
        download_progress_ = make_control(page, PROGRESS_CLASSW, L"",
                                          PBS_SMOOTH, id_download_progress);
        SendMessageW(download_progress_, PBM_SETRANGE32, 0, 1000);
        download_status_ = make_control(
            page, L"STATIC",
            L"Only download models you are licensed to use.",
            SS_LEFT, id_download_status);
        models_status_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                      id_models_status);
        EnableWindow(download_pause_, FALSE);
        EnableWindow(download_cancel_, FALSE);
    }

    void create_hardware_controls()
    {
        constexpr int page = tab_hardware;
        hardware_text_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
            id_hardware_text, WS_EX_CLIENTEDGE);
        hardware_refresh_ = make_control(page, L"BUTTON", L"Refresh",
                                         BS_PUSHBUTTON, id_hardware_refresh);
    }

    void create_benchmark_controls()
    {
        constexpr int page = tab_benchmarks;
        bench_label_model_ = make_label(page, L"Model", 0, 0, 80);
        bench_model_ = make_control(page, L"COMBOBOX", L"",
                                    CBS_DROPDOWNLIST | WS_VSCROLL,
                                    id_bench_model);
        bench_label_backend_ = make_label(page, L"Backend", 0, 0, 80);
        bench_backend_ = make_control(page, L"COMBOBOX", L"",
                                      CBS_DROPDOWNLIST | WS_VSCROLL,
                                      id_bench_backend);
        SendMessageW(bench_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Auto"));
        SendMessageW(bench_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"CPU only"));
        SendMessageW(bench_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Vulkan"));
        SendMessageW(bench_backend_, CB_SETCURSEL, 0, 0);
        InvalidateRect(bench_backend_, nullptr, TRUE);
        bench_label_tokens_ = make_label(page, L"Tokens", 0, 0, 60);
        bench_tokens_ = make_control(page, L"EDIT", L"64", ES_AUTOHSCROLL,
                                     id_bench_tokens, WS_EX_CLIENTEDGE);
        bench_label_runs_ = make_label(page, L"Runs", 0, 0, 45);
        bench_runs_ = make_control(page, L"EDIT", L"3", ES_AUTOHSCROLL,
                                   id_bench_runs, WS_EX_CLIENTEDGE);
        bench_run_ = make_control(page, L"BUTTON", L"Run Benchmark",
                                  BS_PUSHBUTTON, id_bench_run);
        bench_cancel_ = make_control(page, L"BUTTON", L"Cancel",
                                     BS_PUSHBUTTON, id_bench_cancel);
        EnableWindow(bench_cancel_, FALSE);
        bench_label_prompt_ = make_label(page, L"Prompt", 0, 0, 80);
        bench_prompt_ = make_control(page, L"EDIT",
                                     L"The quick brown fox jumps over the lazy dog.",
                                     ES_AUTOHSCROLL, id_bench_prompt,
                                     WS_EX_CLIENTEDGE);
        bench_output_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
            id_bench_output, WS_EX_CLIENTEDGE);
        bench_history_ = make_control(page, WC_LISTVIEWW, L"",
                                      LVS_REPORT | LVS_SINGLESEL,
                                      id_bench_history, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(
            bench_history_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        const wchar_t* columns[] = {L"Date", L"Model", L"Backend",
                                    L"GPU layers", L"TTFT", L"Prefill",
                                    L"Gen tok/s"};
        const int widths[] = {120, 220, 150, 80, 80, 80, 80};
        for (int index = 0; index < 7; ++index) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t*>(columns[index]);
            column.cx = widths[index];
            column.iSubItem = index;
            ListView_InsertColumn(bench_history_, index, &column);
        }
        bench_status_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                     id_bench_status);
    }

    void create_settings_controls()
    {
        constexpr int page = tab_settings;
        settings_label_models_ = make_label(page, L"Models directory", 0, 0, 140);
        settings_models_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                        id_set_models, WS_EX_CLIENTEDGE);
        settings_models_browse_ = make_control(page, L"BUTTON", L"Browse...",
                                               BS_PUSHBUTTON,
                                               id_set_models_browse);
        settings_label_download_ = make_label(page, L"Download directory", 0, 0, 160);
        settings_download_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                          id_set_download,
                                          WS_EX_CLIENTEDGE);
        settings_download_browse_ = make_control(
            page, L"BUTTON", L"Browse...", BS_PUSHBUTTON,
            id_set_download_browse);
        settings_label_backend_ = make_label(page, L"Default backend", 0, 0, 130);
        settings_backend_ = make_control(page, L"COMBOBOX", L"",
                                         CBS_DROPDOWNLIST | WS_VSCROLL,
                                         id_set_backend);
        SendMessageW(settings_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Auto"));
        SendMessageW(settings_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"CPU only"));
        SendMessageW(settings_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Vulkan"));
        SendMessageW(settings_backend_, CB_SETCURSEL, 0, 0);
        settings_label_threads_ = make_label(page, L"Threads (0=auto)", 0, 0, 150);
        settings_threads_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                         id_set_threads, WS_EX_CLIENTEDGE);
        settings_label_context_ = make_label(page, L"Context (0=model)", 0, 0, 150);
        settings_context_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                         id_set_context, WS_EX_CLIENTEDGE);
        settings_save_ = make_control(page, L"BUTTON", L"Save Settings",
                                      BS_PUSHBUTTON, id_set_save);
        settings_status_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                        id_set_status);
    }

    void create_history_controls()
    {
        constexpr int page = tab_history;
        history_list_ = make_control(
            page, WC_LISTVIEWW, L"",
            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, id_history_list,
            WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(
            history_list_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        const wchar_t* columns[] = {L"File", L"Modified", L"Size"};
        const int widths[] = {520, 190, 120};
        for (int index = 0; index < 3; ++index) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t*>(columns[index]);
            column.cx = widths[index];
            column.iSubItem = index;
            ListView_InsertColumn(history_list_, index, &column);
        }
        history_refresh_ = make_control(page, L"BUTTON", L"Refresh",
                                        BS_PUSHBUTTON, id_history_refresh);
        history_open_ = make_control(page, L"BUTTON", L"Open",
                                     BS_PUSHBUTTON, id_history_open);
        history_delete_ = make_control(page, L"BUTTON", L"Delete",
                                       BS_PUSHBUTTON, id_history_delete);
        history_new_ = make_control(page, L"BUTTON", L"New Chat",
                                    BS_PUSHBUTTON, id_history_new);
        history_export_ = make_control(page, L"BUTTON", L"Export...",
                                       BS_PUSHBUTTON, id_history_export);
        history_status_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                       id_history_status);
    }

    void layout()
    {
        if (tab_ == nullptr) {
            return;
        }
        RECT client{};
        GetClientRect(hwnd_, &client);
        const int client_width = MulDiv(client.right, 100, g_ui_percent);
        const int client_height = MulDiv(client.bottom, 100, g_ui_percent);
        const int sidebar = sidebar_collapsed_ ? kSidebarCollapsedWidth
                                               : kSidebarWidth;
        ShowWindow(sidebar_brand_, sidebar_collapsed_ ? SW_HIDE : SW_SHOW);
        MoveWindow(sidebar_brand_, 42, 18, sidebar - 58, 30, TRUE);
        SetWindowTextW(sidebar_toggle_, sidebar_collapsed_ ? L">>" : L"<<");
        const wchar_t* labels[kTabCount] = {L"Chat", L"Models", L"Hardware",
                                            L"Benchmarks", L"Settings", L"History"};
        const wchar_t* short_labels[kTabCount] = {L"C", L"M", L"H", L"B", L"S",
                                                  L"Y"};
        for (int i = 0; i < kTabCount; ++i) {
            MoveWindow(nav_[i], 8, 72 + i * 46, sidebar - 16, 38, TRUE);
            SetWindowTextW(nav_[i],
                           sidebar_collapsed_ ? short_labels[i] : labels[i]);
        }
        RECT page{sidebar + 16, 16,
                  std::max<LONG>(sidebar + 220, client_width - 16),
                  std::max<LONG>(240, client_height - 16)};
        const int width = page.right - page.left;
        const int height = page.bottom - page.top;
        layout_chat(page.left, page.top, width, height);
        layout_models(page.left, page.top, width, height);
        layout_hardware(page.left, page.top, width, height);
        layout_benchmarks(page.left, page.top, width, height);
        layout_settings(page.left, page.top, width, height);
        layout_history(page.left, page.top, width, height);
    }

    void layout_chat(int x, int y, int width, int height)
    {
        const int row = 26;
        int top = y;
        MoveWindow(chat_model_, x + 55, top, 300, 220, TRUE);
        MoveWindow(chat_browse_, x + 360, top, 80, row, TRUE);
        MoveWindow(chat_load_, x + 445, top, 65, row, TRUE);
        MoveWindow(chat_backend_, x + 595, top, 170, 220, TRUE);
        MoveWindow(chat_gpu_layers_, x + 900, top, 60, row, TRUE);
        MoveWindow(chat_label_model_, x, top + 4, 55, 20, TRUE);
        MoveWindow(chat_label_backend_, x + 520, top + 4, 70, 20, TRUE);
        MoveWindow(chat_label_gpu_, x + 770, top + 4, 120, 20, TRUE);
        top += row + 6;
        MoveWindow(chat_label_threads_, x, top + 4, 55, 20, TRUE);
        MoveWindow(chat_threads_, x + 55, top, 55, row, TRUE);
        MoveWindow(chat_label_context_, x + 120, top + 4, 105, 20, TRUE);
        MoveWindow(chat_context_, x + 230, top, 65, row, TRUE);
        MoveWindow(chat_label_temperature_, x + 305, top + 4, 85, 20, TRUE);
        MoveWindow(chat_temperature_, x + 395, top, 55, row, TRUE);
        MoveWindow(chat_label_top_p_, x + 460, top + 4, 42, 20, TRUE);
        MoveWindow(chat_top_p_, x + 505, top, 55, row, TRUE);
        MoveWindow(chat_label_max_tokens_, x + 570, top + 4, 80, 20, TRUE);
        MoveWindow(chat_max_tokens_, x + 655, top, 65, row, TRUE);
        MoveWindow(chat_label_seed_, x + 730, top + 4, 40, 20, TRUE);
        MoveWindow(chat_seed_, x + 775, top, 70, row, TRUE);

        top += row + 6;
        MoveWindow(chat_label_template_, x, top + 4, 70, 20, TRUE);
        MoveWindow(chat_template_, x + 75, top, 190, 200, TRUE);
        MoveWindow(chat_label_system_, x + 280, top + 4, 60, 20, TRUE);
        MoveWindow(chat_system_, x + 345, top, std::max(120, width - 345),
                   row, TRUE);

        top += row + 10;
        const int prompt_height = 82;
        const int transcript_height =
            std::max(80, height - (top - y) - prompt_height - 40);
        MoveWindow(chat_transcript_, x, top, width, transcript_height, TRUE);
        top += transcript_height + 8;
        MoveWindow(chat_prompt_, x, top, std::max(200, width - 350),
                   prompt_height, TRUE);
        MoveWindow(chat_send_, x + width - 340, top, 80, 28, TRUE);
        MoveWindow(chat_stop_, x + width - 255, top, 70, 28, TRUE);
        MoveWindow(chat_clear_, x + width - 180, top, 80, 28, TRUE);
        MoveWindow(chat_save_, x + width - 95, top, 90, 28, TRUE);
        MoveWindow(chat_copy_, x + width - 410, top + 34, 70, 26, TRUE);
        MoveWindow(chat_regenerate_, x + width - 335, top + 34, 85, 26, TRUE);
        MoveWindow(chat_edit_, x + width - 245, top + 34, 70, 26, TRUE);
        MoveWindow(chat_copy_code_, x + width - 170, top + 34, 75, 26, TRUE);
        MoveWindow(chat_status_, x, top + 34, std::max(120, width - 420), 42,
                   TRUE);
    }
    void layout_models(int x, int y, int width, int height)
    {
        const int button_row = 30;
        const int list_height = std::max(140, height / 2 - 40);
        MoveWindow(models_list_, x, y, width, list_height, TRUE);
        int top = y + list_height + 8;
        MoveWindow(models_refresh_, x, top, 80, 26, TRUE);
        MoveWindow(models_import_, x + 90, top, 90, 26, TRUE);
        MoveWindow(models_delete_, x + 190, top, 80, 26, TRUE);
        MoveWindow(models_use_, x + 280, top, 100, 26, TRUE);
        MoveWindow(models_folder_, x + 390, top, 100, 26, TRUE);
        MoveWindow(models_status_, x + 510, top + 3, width - 510, 22, TRUE);
        top += button_row + 4;
        const int download_height = 130;
        const int details_height =
            std::max(70, height - (top - y) - download_height - 10);
        MoveWindow(models_details_, x, top, width, details_height, TRUE);
        top += details_height + 8;
        MoveWindow(download_url_label_, x, top + 4, 190, 20, TRUE);
        MoveWindow(download_url_, x + 195, top, std::max(120, width - 590),
                   26, TRUE);
        MoveWindow(download_start_, x + width - 380, top, 80, 26, TRUE);
        MoveWindow(download_pause_, x + width - 290, top, 80, 26, TRUE);
        MoveWindow(download_cancel_, x + width - 200, top, 80, 26, TRUE);
        top += 32;
        MoveWindow(download_hash_label_, x, top + 4, 210, 20, TRUE);
        MoveWindow(download_hash_, x + 215, top, std::max(120, width - 225),
                   26, TRUE);
        top += 32;
        MoveWindow(download_progress_, x, top, width, 18, TRUE);
        top += 22;
        MoveWindow(download_status_, x, top, width, 24, TRUE);
    }
    void layout_hardware(int x, int y, int width, int height)
    {
        MoveWindow(hardware_text_, x, y, width, height - 36, TRUE);
        MoveWindow(hardware_refresh_, x, y + height - 30, 90, 26, TRUE);
    }

    void layout_benchmarks(int x, int y, int width, int height)
    {
        const int row = 26;
        int top = y;
        MoveWindow(bench_label_model_, x, y + 4, 50, 20, TRUE);
        MoveWindow(bench_model_, x + 55, top, 300, 200, TRUE);
        MoveWindow(bench_label_backend_, x + 370, y + 4, 60, 20, TRUE);
        MoveWindow(bench_backend_, x + 435, top, 110, 200, TRUE);
        MoveWindow(bench_label_tokens_, x + 560, y + 4, 48, 20, TRUE);
        MoveWindow(bench_tokens_, x + 610, top, 55, row, TRUE);
        MoveWindow(bench_label_runs_, x + 680, y + 4, 40, 20, TRUE);
        MoveWindow(bench_runs_, x + 720, top, 45, row, TRUE);
        MoveWindow(bench_run_, x + 785, top, 110, row, TRUE);
        MoveWindow(bench_cancel_, x + 905, top, 90, row, TRUE);
        top += row + 6;
        MoveWindow(bench_label_prompt_, x, top + 4, 50, 20, TRUE);
        MoveWindow(bench_prompt_, x + 55, top, std::max(120, width - 65), row,
                   TRUE);
        top += row + 8;
        const int output_height = std::max(120, (height - (top - y)) / 2);
        MoveWindow(bench_output_, x, top, width, output_height, TRUE);
        top += output_height + 6;
        MoveWindow(bench_history_, x, top, width,
                   std::max(80, height - (top - y) - 28), TRUE);
        MoveWindow(bench_status_, x, y + height - 24, width, 20, TRUE);
    }

    void layout_settings(int x, int y, int width, int height)
    {
        (void)height;
        const int row = 30;
        int top = y;
        MoveWindow(settings_models_, x + 170, top, width - 280, 26, TRUE);
        MoveWindow(settings_models_browse_, x + width - 100, top, 100, 26,
                   TRUE);
        top += row;
        MoveWindow(settings_download_, x + 170, top, width - 280, 26, TRUE);
        MoveWindow(settings_download_browse_, x + width - 100, top, 100, 26,
                   TRUE);
        top += row;
        MoveWindow(settings_backend_, x + 170, top, 160, 200, TRUE);
        top += row;
        MoveWindow(settings_threads_, x + 170, top, 80, 26, TRUE);
        top += row;
        MoveWindow(settings_context_, x + 170, top, 80, 26, TRUE);
        top += row + 10;
        MoveWindow(settings_save_, x + 170, top, 130, 30, TRUE);
        MoveWindow(settings_status_, x + 320, top + 5, width - 330, 24, TRUE);
        MoveWindow(settings_label_models_, x, y + 4, 160, 20, TRUE);
        MoveWindow(settings_label_download_, x, y + row + 4, 160, 20, TRUE);
        MoveWindow(settings_label_backend_, x, y + row * 2 + 4, 160, 20, TRUE);
        MoveWindow(settings_label_threads_, x, y + row * 3 + 4, 160, 20, TRUE);
        MoveWindow(settings_label_context_, x, y + row * 4 + 4, 160, 20, TRUE);
    }

    void layout_history(int x, int y, int width, int height)
    {
        const int list_height = std::max(160, height - 70);
        MoveWindow(history_list_, x, y, width, list_height, TRUE);
        int top = y + list_height + 8;
        MoveWindow(history_refresh_, x, top, 80, 26, TRUE);
        MoveWindow(history_open_, x + 90, top, 80, 26, TRUE);
        MoveWindow(history_delete_, x + 180, top, 80, 26, TRUE);
        MoveWindow(history_new_, x + 270, top, 90, 26, TRUE);
        MoveWindow(history_export_, x + 370, top, 90, 26, TRUE);
        MoveWindow(history_status_, x + 470, top + 3,
                   std::max(100, width - 475), 24, TRUE);
    }

    void show_tab(int tab)
    {
        current_tab_ = tab;
        TabCtrl_SetCurSel(tab_, tab);
        for (int page = 0; page < kTabCount; ++page) {
            const int command = page == tab ? SW_SHOW : SW_HIDE;
            for (HWND control : pages_[static_cast<std::size_t>(page)]) {
                ShowWindow(control, command);
                if (page == tab) {
                    InvalidateRect(control, nullptr, TRUE);
                }
            }
        }
        layout();
        for (HWND nav : nav_) {
            InvalidateRect(nav, nullptr, TRUE);
        }
        RedrawWindow(hwnd_, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        if (tab == tab_hardware) {
            update_hardware();
        }
    }

    void update_settings_fields()
    {
        set_window_text(settings_models_, settings_.models_directory.wstring());
        set_window_text(settings_download_,
                        settings_.download_directory.wstring());
        SendMessageW(settings_backend_, CB_SETCURSEL,
                     combo_index_for_backend(settings_.default_backend), 0);
        InvalidateRect(settings_backend_, nullptr, TRUE);
        set_window_text(settings_threads_,
                        std::to_wstring(settings_.threads));
        set_window_text(settings_context_,
                        std::to_wstring(settings_.context_length));
        set_window_text(chat_threads_, std::to_wstring(settings_.threads));
        set_window_text(chat_context_,
                        std::to_wstring(settings_.context_length));
        SendMessageW(chat_backend_, CB_SETCURSEL,
                     combo_index_for_backend(settings_.default_backend), 0);
        InvalidateRect(chat_backend_, nullptr, TRUE);
    }

    void refresh_models()
    {
        models_ = hub::scan_models(settings_.models_directory);
        SendMessageW(models_list_, WM_SETREDRAW, FALSE, 0);
        ListView_DeleteAllItems(models_list_);
        std::vector<std::wstring> display_names;
        display_names.reserve(models_.size());
        for (const auto& model : models_) {
            display_names.push_back(widen(model.name));
        }
        for (std::size_t index = 0; index < models_.size(); ++index) {
            const auto& model = models_[index];
            LVITEMW item{};
            item.mask = LVIF_TEXT | LVIF_PARAM;
            item.iItem = static_cast<int>(index);
            item.pszText = const_cast<wchar_t*>(display_names[index].c_str());
            item.lParam = static_cast<LPARAM>(index);
            const int row = ListView_InsertItem(models_list_, &item);
            const std::wstring size = format_bytes(model.file_size);
            const std::wstring arch = widen(model.architecture);
            const std::wstring quant = widen(model.quantization);
            const std::wstring ready = model.inference_ready ? L"Ready" : L"No";
            ListView_SetItemText(models_list_, row, 1,
                                 const_cast<wchar_t*>(size.c_str()));
            ListView_SetItemText(models_list_, row, 2,
                                 const_cast<wchar_t*>(arch.c_str()));
            ListView_SetItemText(models_list_, row, 3,
                                 const_cast<wchar_t*>(quant.c_str()));
            ListView_SetItemText(models_list_, row, 4,
                                 const_cast<wchar_t*>(ready.c_str()));
        }
        SendMessageW(models_list_, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(models_list_, nullptr, TRUE);
        if (!models_.empty()) {
            ListView_SetItemState(models_list_, 0,
                                  LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
        }
        set_window_text(models_status_,
                        std::to_wstring(models_.size()) + L" model(s) in " +
                            settings_.models_directory.wstring());
        populate_model_combos();
        show_selected_model_details();
    }

    void refresh_history()
    {
        if (history_list_ == nullptr) {
            return;
        }
        history_files_.clear();
        const fs::path directory = hub::app_data_directory() / "conversations";
        std::error_code ec;
        if (fs::exists(directory, ec)) {
            for (const auto& entry : fs::directory_iterator(directory, ec)) {
                if (!entry.is_regular_file(ec)) {
                    continue;
                }
                if (entry.path().extension() != L".txt") {
                    continue;
                }
                history_files_.push_back(entry.path());
            }
        }
        std::sort(history_files_.begin(), history_files_.end(),
                  [](const fs::path& left, const fs::path& right) {
                      std::error_code left_error;
                      std::error_code right_error;
                      return fs::last_write_time(left, left_error) >
                             fs::last_write_time(right, right_error);
                  });
        SendMessageW(history_list_, WM_SETREDRAW, FALSE, 0);
        ListView_DeleteAllItems(history_list_);
        for (std::size_t index = 0; index < history_files_.size(); ++index) {
            const fs::path& file = history_files_[index];
            const std::wstring name = file.filename().wstring();
            LVITEMW item{};
            item.mask = LVIF_TEXT | LVIF_PARAM;
            item.iItem = static_cast<int>(index);
            item.pszText = const_cast<wchar_t*>(name.c_str());
            item.lParam = static_cast<LPARAM>(index);
            const int row = ListView_InsertItem(history_list_, &item);
            std::error_code file_error;
            const auto modified = fs::last_write_time(file, file_error);
            std::wstring modified_text;
            if (!file_error) {
                const auto system_time = std::chrono::time_point_cast<
                    std::chrono::system_clock::duration>(
                    modified - fs::file_time_type::clock::now() +
                    std::chrono::system_clock::now());
                const std::time_t value =
                    std::chrono::system_clock::to_time_t(system_time);
                std::tm local{};
                localtime_s(&local, &value);
                std::wostringstream stream;
                stream << std::put_time(&local, L"%Y-%m-%d %H:%M");
                modified_text = stream.str();
            }
            const auto bytes = fs::file_size(file, file_error);
            const std::wstring size_text =
                file_error ? L"?" : format_bytes(bytes);
            ListView_SetItemText(history_list_, row, 1,
                                 const_cast<wchar_t*>(modified_text.c_str()));
            ListView_SetItemText(history_list_, row, 2,
                                 const_cast<wchar_t*>(size_text.c_str()));
        }
        SendMessageW(history_list_, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(history_list_, nullptr, TRUE);
        if (!history_files_.empty()) {
            ListView_SetItemState(history_list_, 0,
                                  LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
        }
        set_window_text(history_status_,
                        std::to_wstring(history_files_.size()) +
                            L" conversation(s)");
    }

    void open_history_file(const fs::path& file)
    {
        std::ifstream input(file, std::ios::binary);
        if (!input) {
            set_window_text(history_status_, L"Cannot open conversation.");
            return;
        }
        std::ostringstream buffer;
        buffer << input.rdbuf();
        set_window_text(chat_transcript_, widen(buffer.str()));
        format_markdown(chat_transcript_);
        current_chat_file_ = file;
        last_prompt_.clear();
        last_reply_.clear();
        set_chat_busy(false);
        set_window_text(chat_status_,
                        L"Opened " + file.filename().wstring());
        show_tab(tab_chat);
    }

    void open_selected_history()
    {
        const int index = selected_index(history_list_);
        if (index < 0 ||
            static_cast<std::size_t>(index) >= history_files_.size()) {
            set_window_text(history_status_, L"Select a conversation.");
            return;
        }
        open_history_file(history_files_[static_cast<std::size_t>(index)]);
    }

    void delete_selected_history()
    {
        const int index = selected_index(history_list_);
        if (index < 0 ||
            static_cast<std::size_t>(index) >= history_files_.size()) {
            set_window_text(history_status_, L"Select a conversation.");
            return;
        }
        const fs::path file = history_files_[static_cast<std::size_t>(index)];
        if (MessageBoxW(hwnd_, (L"Delete " + file.filename().wstring() + L"?").c_str(),
                        L"NEXUS Hub", MB_YESNO | MB_ICONWARNING) != IDYES) {
            return;
        }
        std::error_code ec;
        fs::remove(file, ec);
        if (ec) {
            set_window_text(history_status_, L"Delete failed.");
            return;
        }
        if (current_chat_file_ == file) {
            current_chat_file_.clear();
        }
        refresh_history();
    }

    void export_selected_history()
    {
        const int index = selected_index(history_list_);
        if (index < 0 ||
            static_cast<std::size_t>(index) >= history_files_.size()) {
            set_window_text(history_status_, L"Select a conversation.");
            return;
        }
        const fs::path source = history_files_[static_cast<std::size_t>(index)];
        wchar_t path[MAX_PATH * 4]{};
        const std::wstring name = source.filename().wstring();
        wcsncpy(path, name.c_str(), std::size(path) - 1);
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = hwnd_;
        dialog.lpstrFilter =
            L"Text files (*.txt)\0*.txt\0All files (*.*)\0*.*\0";
        dialog.lpstrFile = path;
        dialog.nMaxFile = static_cast<DWORD>(std::size(path));
        dialog.lpstrDefExt = L"txt";
        dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        if (!GetSaveFileNameW(&dialog)) {
            return;
        }
        std::error_code ec;
        fs::copy_file(source, path, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            set_window_text(history_status_, L"Export failed.");
            return;
        }
        set_window_text(history_status_, L"Exported conversation.");
    }

    void start_new_chat()
    {
        set_window_text(chat_transcript_, L"");
        set_window_text(chat_status_, L"New chat");
        current_chat_file_.clear();
        last_prompt_.clear();
        last_reply_.clear();
        set_chat_busy(false);
        show_tab(tab_chat);
        SetFocus(chat_prompt_);
    }

    void populate_model_combos()
    {
        for (HWND combo : {chat_model_, bench_model_}) {
            SendMessageW(combo, CB_RESETCONTENT, 0, 0);
            for (std::size_t index = 0; index < models_.size(); ++index) {
                const std::wstring display = widen(models_[index].name);
                SendMessageW(combo, CB_ADDSTRING, 0,
                             reinterpret_cast<LPARAM>(display.c_str()));
                SendMessageW(combo, CB_SETITEMDATA,
                             static_cast<WPARAM>(index),
                             static_cast<LPARAM>(index));
            }
            int selected = -1;
            if (!settings_.last_model.empty()) {
                for (std::size_t index = 0; index < models_.size(); ++index) {
                    if (models_[index].path == settings_.last_model) {
                        selected = static_cast<int>(index);
                        break;
                    }
                }
            }
            if (selected < 0 && !models_.empty()) {
                selected = 0;
            }
            if (selected >= 0) {
                SendMessageW(combo, CB_SETCURSEL, selected, 0);
            }
            InvalidateRect(combo, nullptr, TRUE);
        }
    }

    int selected_index(HWND list) const
    {
        const int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
        if (row < 0) {
            return -1;
        }
        LVITEMW item{};
        item.mask = LVIF_PARAM;
        item.iItem = row;
        if (!ListView_GetItem(list, &item)) {
            return -1;
        }
        return static_cast<int>(item.lParam);
    }

    void show_selected_model_details()
    {
        const int index = selected_index(models_list_);
        if (index < 0 || static_cast<std::size_t>(index) >= models_.size()) {
            set_window_text(models_details_, L"Select a model to inspect it.");
            return;
        }
        const auto& model = models_[static_cast<std::size_t>(index)];
        std::wostringstream text;
        text << L"Name: " << widen(model.name) << L"\r\n"
             << L"Path: " << model.path.wstring() << L"\r\n"
             << L"Size: " << format_bytes(model.file_size) << L"\r\n"
             << L"Architecture: " << widen(model.architecture) << L"\r\n"
             << L"Context: " << model.context_length << L"\r\n"
             << L"Layers: " << model.layer_count << L"\r\n"
             << L"Quantization: " << widen(model.quantization) << L"\r\n"
             << L"Inference: "
             << (model.inference_ready ? L"structurally ready" : L"not ready")
             << L"\r\n"
             << L"Reason: " << widen(model.reason);
        set_window_text(models_details_, text.str());
    }

    std::wstring model_path_for_combo(HWND combo) const
    {
        const int index = static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
        if (index < 0 || static_cast<std::size_t>(index) >= models_.size()) {
            return {};
        }
        return models_[static_cast<std::size_t>(index)].path.wstring();
    }

    runtime::EngineOptions engine_options_from_ui() const
    {
        runtime::EngineOptions options;
        options.threads = static_cast<std::size_t>(
            parse_int(get_window_text(chat_threads_), 0));
        options.context_length = static_cast<std::uint32_t>(
            parse_int(get_window_text(chat_context_), 0));
        options.backend = backend_from_combo(
            static_cast<int>(SendMessageW(chat_backend_, CB_GETCURSEL, 0, 0)),
            true);
        options.gpu_layers = static_cast<std::uint32_t>(
            parse_int(get_window_text(chat_gpu_layers_), 0));
        return options;
    }

    runtime::GenerationConfig generation_config_from_ui() const
    {
        runtime::GenerationConfig config;
        config.max_new_tokens = static_cast<std::uint32_t>(
            parse_int(get_window_text(chat_max_tokens_), 256));
        config.sampling.temperature = static_cast<float>(
            wcstod(get_window_text(chat_temperature_).c_str(), nullptr));
        config.sampling.top_p = static_cast<float>(
            wcstod(get_window_text(chat_top_p_).c_str(), nullptr));
        config.sampling.top_k = 0;
        config.sampling.seed = parse_u64(get_window_text(chat_seed_), 0);
        config.sampling.repetition_penalty = 1.0F;
        config.sampling.repetition_last_n = 0;
        return config;
    }

    void set_chat_busy(bool busy, bool generating = false)
    {
        chat_busy_ = busy;
        EnableWindow(chat_load_, !busy);
        EnableWindow(chat_browse_, !busy);
        EnableWindow(chat_model_, !busy);
        EnableWindow(chat_backend_, !busy);
        EnableWindow(chat_gpu_layers_, !busy);
        EnableWindow(chat_threads_, !busy);
        EnableWindow(chat_context_, !busy);
        EnableWindow(chat_temperature_, !busy);
        EnableWindow(chat_top_p_, !busy);
        EnableWindow(chat_max_tokens_, !busy);
        EnableWindow(chat_seed_, !busy);
        EnableWindow(chat_template_, !busy);
        EnableWindow(chat_system_, !busy);
        EnableWindow(chat_prompt_, !busy);
        EnableWindow(chat_send_, !busy && engine_ != nullptr);
        EnableWindow(chat_stop_, busy && generating);
        EnableWindow(chat_copy_, !busy && !last_reply_.empty());
        EnableWindow(chat_regenerate_,
                     !busy && engine_ != nullptr && !last_prompt_.empty());
        EnableWindow(chat_edit_,
                     !busy && engine_ != nullptr && !last_prompt_.empty());
        EnableWindow(chat_copy_code_, !busy && !last_reply_.empty());
    }

    void join_worker()
    {
        if (worker_.joinable()) {
            worker_.join();
        }
    }

    void start_load()
    {
        if (chat_busy_) {
            return;
        }
        const std::wstring path = model_path_for_combo(chat_model_);
        if (path.empty()) {
            MessageBoxW(hwnd_, L"Select a model first.", L"NEXUS Hub",
                        MB_OK | MB_ICONWARNING);
            return;
        }
        settings_.last_model = fs::path(path);
        std::string settings_error;
        (void)hub::save_settings(settings_, settings_error);
        const auto options = engine_options_from_ui();
        set_window_text(chat_status_, L"Loading model (weights may be copied "
                                      L"to the GPU)...");
        set_chat_busy(true);
        {
            std::lock_guard lock(engine_mutex_);
            engine_.reset();
        }
        cancel_.store(false);
        join_worker();
        worker_ = std::thread([this, path, options]() {
            try {
                auto loaded = runtime::Engine::load(path, options);
                const runtime::EngineInfo info = loaded->info();
                {
                    std::lock_guard lock(engine_mutex_);
                    engine_ = std::move(loaded);
                }
                std::wostringstream status;
                status << L"Loaded " << widen(info.architecture)
                       << L" | backend: " << widen(info.backend_name)
                       << L" | context: " << info.context_length
                       << L" | template: " << widen(info.chat_template_name);
                if (!info.gpu_name.empty()) {
                    status << L" | GPU: " << widen(info.gpu_name)
                           << L" | layers: " << info.gpu_layers << L"/"
                           << info.layer_count;
                }
                auto* payload = new std::wstring(status.str());
                if (!PostMessageW(hwnd_, WM_APP_LOAD_DONE, 0,
                                  reinterpret_cast<LPARAM>(payload))) {
                    delete payload;
                }
            } catch (const std::exception& exception) {
                auto* payload = new std::wstring(widen(exception.what()));
                if (!PostMessageW(hwnd_, WM_APP_LOAD_FAILED, 0,
                                  reinterpret_cast<LPARAM>(payload))) {
                    delete payload;
                }
            }
        });
    }

    void start_generation()
    {
        if (chat_busy_ || engine_ == nullptr) {
            return;
        }
        const std::wstring prompt = get_window_text(chat_prompt_);
        if (prompt.empty()) {
            return;
        }
        last_prompt_ = prompt;
        last_reply_.clear();
        const auto config = generation_config_from_ui();
        const int template_index = static_cast<int>(
            SendMessageW(chat_template_, CB_GETCURSEL, 0, 0));
        const std::wstring system_prompt = get_window_text(chat_system_);
        append_text(chat_transcript_,
                    L"\r\nYou: " + prompt + L"\r\nNEXUS: ");
        set_chat_busy(true, true);
        set_window_text(chat_status_, L"Generating...");
        cancel_.store(false);
        join_worker();
        worker_ = std::thread([this, prompt, config, template_index,
                              system_prompt]() {
            try {
                runtime::Engine* engine = nullptr;
                {
                    std::lock_guard lock(engine_mutex_);
                    engine = engine_.get();
                }
                if (engine == nullptr) {
                    throw runtime::Error(runtime::ErrorCode::invalid_state,
                                         "model is not loaded");
                }
                ChatTemplateKind kind = ChatTemplateKind::none;
                switch (template_index) {
                case 1: kind = engine->info().chat_template; break;
                case 2: kind = ChatTemplateKind::mistral; break;
                case 3: kind = ChatTemplateKind::chatml; break;
                case 4: kind = ChatTemplateKind::llama3; break;
                case 5: kind = ChatTemplateKind::gemma; break;
                default: kind = ChatTemplateKind::none; break;
                }
                const std::string framed = format_chat_prompt(
                    kind, narrow(system_prompt), narrow(prompt));
                const auto result = engine->generate(
                    framed, config,
                    [this](const runtime::GeneratedToken& token) {
                        if (cancel_.load()) {
                            return false;
                        }
                        if (!token.text.empty()) {
                            auto* text = new std::wstring(widen(token.text));
                            if (!PostMessageW(hwnd_, WM_APP_TOKEN, 0,
                                              reinterpret_cast<LPARAM>(text))) {
                                delete text;
                            }
                        }
                        return true;
                    },
                    &cancel_);
                std::wostringstream stats;
                stats << L"\r\n\r\nfinish: "
                      << widen(std::string(runtime::to_string(
                             result.finish_reason)))
                      << L" | prompt: " << result.stats.prompt_tokens
                      << L" | generated: " << result.stats.generated_tokens
                      << L"\r\nTTFT: " << format_ms(result.stats.ttft_ms)
                      << L" | prefill: " << format_ms(result.stats.prefill_ms)
                      << L" | decode: " << format_ms(result.stats.decode_ms)
                      << L"\r\nprompt: "
                      << format_rate(result.stats.prompt_tokens_per_second)
                      << L" | generation: "
                      << format_rate(result.stats.generation_tokens_per_second)
                      << L" | KV: "
                      << format_bytes(result.stats.kv_cache_bytes);
                auto* payload = new std::wstring(stats.str());
                if (!PostMessageW(hwnd_, WM_APP_GENERATION_DONE, 0,
                                  reinterpret_cast<LPARAM>(payload))) {
                    delete payload;
                }
            } catch (const std::exception& exception) {
                auto* payload = new std::wstring(widen(exception.what()));
                if (!PostMessageW(hwnd_, WM_APP_GENERATION_FAILED, 0,
                                  reinterpret_cast<LPARAM>(payload))) {
                    delete payload;
                }
            }
        });
    }

    void start_import()
    {
        if (chat_busy_) {
            return;
        }
        const std::wstring source = browse_for_model(hwnd_);
        if (source.empty()) {
            return;
        }
        set_window_text(models_status_, L"Importing...");
        set_chat_busy(true);
        join_worker();
        const fs::path directory = settings_.models_directory;
        worker_ = std::thread([this, source, directory]() {
            fs::path destination;
            std::string error;
            const bool ok = hub::import_model(source, directory, destination,
                                              error);
            std::wstring message;
            if (ok) {
                message = L"Imported " + destination.filename().wstring();
            } else {
                message = L"Import failed: " + widen(error);
            }
            auto* payload = new std::wstring(message);
            if (!PostMessageW(hwnd_, WM_APP_IMPORT_DONE, 0,
                              reinterpret_cast<LPARAM>(payload))) {
                delete payload;
            }
        });
    }

    void start_benchmark()
    {
        if (chat_busy_) {
            return;
        }
        const std::wstring path = model_path_for_combo(bench_model_);
        if (path.empty()) {
            MessageBoxW(hwnd_, L"Select a model first.", L"NEXUS Hub",
                        MB_OK | MB_ICONWARNING);
            return;
        }
        runtime::EngineOptions options;
        options.threads = static_cast<std::size_t>(settings_.threads);
        options.context_length =
            static_cast<std::uint32_t>(std::max(settings_.context_length, 0));
        const int backend_index = static_cast<int>(
            SendMessageW(bench_backend_, CB_GETCURSEL, 0, 0));
        options.backend = backend_index == 1
                              ? runtime::BackendPreference::cpu
                              : backend_index == 2
                                    ? runtime::BackendPreference::vulkan
                                    : runtime::BackendPreference::automatic;
        runtime::BenchmarkOptions benchmark;
        benchmark.prompt = narrow(get_window_text(bench_prompt_));
        benchmark.max_new_tokens = static_cast<std::uint32_t>(
            parse_int(get_window_text(bench_tokens_), 64));
        benchmark.runs = static_cast<std::uint32_t>(
            parse_int(get_window_text(bench_runs_), 3));
        {
            std::lock_guard lock(engine_mutex_);
            engine_.reset();
        }
        set_chat_busy(false);
        set_window_text(chat_status_,
                        L"Chat model unloaded to free memory for benchmark.");
        set_window_text(bench_output_,
                        L"Loading model and running measured benchmark...\r\n");
        set_window_text(bench_status_, L"Benchmark running...");
        EnableWindow(bench_run_, FALSE);
        EnableWindow(bench_cancel_, TRUE);
        chat_busy_ = true;
        cancel_.store(false);
        join_worker();
        worker_ = std::thread([this, path, options, benchmark]() {
            try {
                const auto summary = runtime::benchmark_model(
                    path, options, benchmark, &cancel_);
                std::wostringstream display;
                display << L"Model: " << widen(summary.model_path) << L"\r\n"
                        << L"Backend: " << widen(summary.backend_name)
                        << L"\r\n";
                if (!summary.gpu_name.empty()) {
                    display << L"GPU: " << widen(summary.gpu_name)
                            << L" | layers: " << summary.gpu_layers << L"/"
                            << summary.layer_count << L"\r\n";
                }
                display << L"Load: " << format_ms(summary.load_ms)
                        << L" | context: " << summary.context_length
                        << L" | runs: " << summary.runs.size() << L"\r\n\r\n";
                display << L"run  TTFT      prefill   decode    prompt      generation\r\n";
                for (std::size_t index = 0; index < summary.runs.size();
                     ++index) {
                    const auto& run = summary.runs[index];
                    display << index + 1 << L"    "
                            << format_ms(run.ttft_ms) << L"  "
                            << format_ms(run.prefill_ms) << L"  "
                            << format_ms(run.decode_ms) << L"  "
                            << format_rate(run.prompt_tokens_per_second)
                            << L"  "
                            << format_rate(run.generation_tokens_per_second)
                            << L"\r\n";
                }
                display << L"\r\nmean TTFT: "
                        << format_ms(summary.mean_ttft_ms)
                        << L" | mean generation: "
                        << format_rate(
                               summary.mean_generation_tokens_per_second)
                        << L" | max generation: "
                        << format_rate(
                               summary.max_generation_tokens_per_second)
                        << L"\r\n";
                std::string line = narrow(now_string());
                line += '\t';
                line += fs::path(summary.model_path).filename().string();
                line += '\t';
                line += summary.backend_name;
                line += '\t';
                line += std::to_string(summary.gpu_layers);
                line += '\t';
                line += std::to_string(summary.load_ms);
                line += '\t';
                line += std::to_string(summary.mean_ttft_ms);
                line += '\t';
                line += std::to_string(summary.mean_prefill_ms);
                line += '\t';
                line += std::to_string(summary.mean_decode_ms);
                line += '\t';
                line += std::to_string(
                    summary.mean_generation_tokens_per_second);
                line += '\t';
                line += std::to_string(
                    summary.max_generation_tokens_per_second);
                line += '\t';
                line += std::to_string(summary.runs.size());
                line += '\t';
                line += benchmark.prompt;
                line += '\t';
                line += std::to_string(benchmark.max_new_tokens);
                auto* payload = new hub::BenchmarkPayload{display.str(), line};
                if (!PostMessageW(hwnd_, WM_APP_BENCHMARK_DONE, 0,
                                  reinterpret_cast<LPARAM>(payload))) {
                    delete payload;
                }
            } catch (const std::exception& exception) {
                auto* payload = new std::wstring(widen(exception.what()));
                if (!PostMessageW(hwnd_, WM_APP_BENCHMARK_FAILED, 0,
                                  reinterpret_cast<LPARAM>(payload))) {
                    delete payload;
                }
            }
        });
    }

    void update_hardware()
    {
        if (hardware_text_ == nullptr) {
            return;
        }
        const runtime::CpuInfo cpu = runtime::CpuInfo::query();
        const runtime::MemoryInfo memory = runtime::query_memory_info();
        const runtime::ProcessMemoryInfo process =
            runtime::query_process_memory();
        const runtime::VulkanDeviceInfo gpu =
            runtime::query_preferred_vulkan_device();
        const runtime::GpuMemoryBudgetInfo gpu_budget =
            runtime::query_gpu_memory_budget();
        std::wostringstream text;
        text << L"NEXUS " << widen(std::string(runtime::kVersionString))
             << L"\r\n\r\nCPU: " << widen(cpu.brand) << L"\r\n"
             << L"  Logical cores: " << cpu.logical_cores << L"\r\n"
             << L"  Physical cores: " << cpu.physical_cores << L"\r\n"
             << L"  SIMD: " << widen(cpu.features.to_string()) << L"\r\n\r\n"
             << L"RAM total: " << format_bytes(memory.total_physical_bytes)
             << L"\r\nRAM available: "
             << format_bytes(memory.available_physical_bytes)
             << L"\r\n\r\nProcess working set: "
             << format_bytes(process.working_set_bytes)
             << L"\r\nProcess peak working set: "
             << format_bytes(process.peak_working_set_bytes) << L"\r\n\r\n";
        if (gpu.available) {
            text << L"GPU: " << widen(gpu.name) << L"\r\n"
                 << L"  Vulkan API: " << (gpu.api_version >> 22U) << L"."
                 << ((gpu.api_version >> 12U) & 0x3FFU) << L"\r\n"
                 << L"  Driver: " << widen(gpu.driver) << L"\r\n"
                 << L"  Device-local VRAM: "
                 << format_bytes(gpu.device_local_memory_bytes) << L"\r\n"
                 << L"  Compute queue: "
                 << (gpu.compute_queue ? L"yes" : L"no") << L"\r\n";
            if (gpu_budget.available) {
                text << L"  OS VRAM budget: "
                     << format_bytes(gpu_budget.local_budget_bytes)
                     << L" (process " << format_bytes(gpu_budget.local_usage_bytes)
                     << L")\r\n  Shared GPU budget: "
                     << format_bytes(gpu_budget.non_local_budget_bytes)
                     << L" (process "
                     << format_bytes(gpu_budget.non_local_usage_bytes)
                     << L")\r\n";
            }
        } else {
            text << L"GPU: unavailable (" << widen(gpu.error) << L")\r\n";
        }
        text << L"CPU temperature: unavailable (no supported sensor API)\r\n";
        text << L"\r\nBackends (compiled / available):\r\n";
        for (const auto& backend : runtime::enumerate_backends()) {
            text << L"  " << widen(std::string(runtime::to_string(backend.kind)))
                 << L": compiled=" << (backend.compiled ? L"yes" : L"no")
                 << L" available=" << (backend.available ? L"yes" : L"no")
                 << L" devices=" << backend.device_count << L"\r\n"
                 << L"    " << widen(backend.reason) << L"\r\n";
        }
        {
            std::lock_guard lock(engine_mutex_);
            if (engine_ != nullptr) {
                const auto& info = engine_->info();
                text << L"\r\nLoaded model: " << widen(info.model_path)
                     << L"\r\n  Backend: " << widen(info.backend_name)
                     << L"\r\n  Backend reason: "
                     << widen(info.backend_reason)
                     << L"\r\n  GPU layers: " << info.gpu_layers << L"/"
                     << info.layer_count << L"\r\n  Weights: "
                     << format_bytes(info.weight_bytes)
                     << L"\r\n  KV cache: "
                     << format_bytes(info.kv_cache_bytes) << L"\r\n";
            }
        }
        set_window_text(hardware_text_, text.str());
    }

    void save_settings_from_fields()
    {
        hub::Settings settings = settings_;
        const std::wstring models = get_window_text(settings_models_);
        const std::wstring downloads = get_window_text(settings_download_);
        if (!models.empty()) {
            settings.models_directory = fs::path(models);
        }
        if (!downloads.empty()) {
            settings.download_directory = fs::path(downloads);
        }
        settings.default_backend = backend_from_combo(
            static_cast<int>(SendMessageW(settings_backend_, CB_GETCURSEL, 0, 0)),
            true);
        settings.threads = std::clamp(
            parse_int(get_window_text(settings_threads_), 0), 0, 256);
        settings.context_length = std::clamp(
            parse_int(get_window_text(settings_context_), 0), 0, 1 << 20);
        settings.first_run_complete = true;
        std::error_code ec;
        fs::create_directories(settings.models_directory, ec);
        fs::create_directories(settings.download_directory, ec);
        std::string error;
        if (!hub::save_settings(settings, error)) {
            set_window_text(settings_status_, L"Save failed: " + widen(error));
            return;
        }
        settings_ = settings;
        set_window_text(settings_status_, L"Settings saved.");
        update_settings_fields();
        refresh_models();
    }

    void append_benchmark_history(const std::string& line)
    {
        const fs::path path = hub::app_data_directory() / "benchmarks.tsv";
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        const bool exists = fs::exists(path, ec);
        std::ofstream output(path, std::ios::binary | std::ios::app);
        if (!output) {
            return;
        }
        if (!exists) {
            output << "date\tmodel\tbackend\tgpu_layers\tload_ms\tmean_ttft_ms\t"
                      "mean_prefill_ms\tmean_decode_ms\tmean_gen_tps\tmax_gen_tps\t"
                      "runs\tprompt\ttokens\n";
        }
        output << line << '\n';
        output.close();
        refresh_benchmark_history();
    }

    void refresh_benchmark_history()
    {
        if (bench_history_ == nullptr) {
            return;
        }
        ListView_DeleteAllItems(bench_history_);
        const fs::path path = hub::app_data_directory() / "benchmarks.tsv";
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            return;
        }
        std::string line;
        bool header = true;
        int row = 0;
        while (std::getline(input, line)) {
            if (header) {
                header = false;
                continue;
            }
            if (line.empty()) {
                continue;
            }
            std::vector<std::string> fields;
            std::size_t start = 0;
            while (start <= line.size()) {
                const std::size_t next = line.find('\t', start);
                if (next == std::string::npos) {
                    fields.push_back(line.substr(start));
                    break;
                }
                fields.push_back(line.substr(start, next - start));
                start = next + 1;
            }
            if (fields.size() < 10) {
                continue;
            }
            LVITEMW item{};
            item.mask = LVIF_TEXT;
            item.iItem = row;
            const std::wstring first = widen(fields[0]);
            item.pszText = const_cast<wchar_t*>(first.c_str());
            const int inserted = ListView_InsertItem(bench_history_, &item);
            const int columns[] = {1, 2, 3, 5, 6, 8};
            for (int i = 0; i < 6; ++i) {
                const std::wstring text =
                    widen(fields[static_cast<std::size_t>(columns[i])]);
                ListView_SetItemText(bench_history_, inserted, i + 1,
                                     const_cast<wchar_t*>(text.c_str()));
            }
            ++row;
        }
    }

    void load_last_chat()
    {
        const fs::path file =
            hub::app_data_directory() / "conversations" / "last-chat.txt";
        std::ifstream input(file, std::ios::binary);
        if (!input) {
            return;
        }
        std::ostringstream buffer;
        buffer << input.rdbuf();
        const std::string utf8 = buffer.str();
        if (!utf8.empty()) {
            set_window_text(chat_transcript_, widen(utf8));
            format_markdown(chat_transcript_);
            current_chat_file_ = file;
        }
    }
    void save_chat_transcript(bool automatic)
    {
        const std::wstring text = get_window_text(chat_transcript_);
        if (text.empty()) {
            if (!automatic) {
                set_window_text(chat_status_, L"Nothing to save.");
            }
            return;
        }
        const fs::path directory = hub::app_data_directory() / "conversations";
        std::error_code ec;
        fs::create_directories(directory, ec);
        if (ec) {
            if (!automatic) {
                set_window_text(chat_status_,
                                L"Cannot create conversations directory.");
            }
            return;
        }
        const std::string utf8 = narrow(text);
        const auto write_file = [&](const fs::path& file) {
            const fs::path temporary = file.string() + ".tmp";
            {
                std::ofstream output(temporary,
                                     std::ios::binary | std::ios::trunc);
                if (!output) {
                    return false;
                }
                output.write(utf8.data(),
                             static_cast<std::streamsize>(utf8.size()));
                output.flush();
                if (!output) {
                    return false;
                }
            }
            fs::remove(file, ec);
            fs::rename(temporary, file, ec);
            return !ec;
        };
        const fs::path latest = directory / "last-chat.txt";
        const bool latest_ok = write_file(latest);
        bool saved = latest_ok;
        fs::path explicit_file;
        if (!automatic) {
            explicit_file = directory / (now_file_string() + L".txt");
            saved = write_file(explicit_file) && latest_ok;
        }
        if (!automatic) {
            if (saved) {
                current_chat_file_ = explicit_file;
                refresh_history();
                set_window_text(chat_status_,
                                L"Chat saved: " + explicit_file.filename().wstring());
            } else {
                set_window_text(chat_status_, L"Failed to save chat.");
            }
        }
    }
    void handle_load_done(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        set_window_text(chat_status_, *payload);
        append_text(chat_transcript_, L"\r\n" + *payload + L"\r\n");
        set_chat_busy(false);
    }

    void handle_load_failed(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        set_window_text(chat_status_, L"Load failed");
        set_chat_busy(false);
        MessageBoxW(hwnd_, payload->c_str(), L"NEXUS Hub - load failed",
                    MB_OK | MB_ICONERROR);
    }

    void handle_generation_failed(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        append_text(chat_transcript_, L"\r\n[error] " + *payload + L"\r\n");
        set_window_text(chat_status_, L"Generation failed");
        set_chat_busy(false);
    }

    void handle_benchmark_done(hub::BenchmarkPayload* payload)
    {
        std::unique_ptr<hub::BenchmarkPayload> value(payload);
        set_window_text(bench_output_, value->display);
        set_window_text(bench_status_, L"Benchmark complete.");
        append_benchmark_history(value->history_line);
        EnableWindow(bench_run_, TRUE);
        EnableWindow(bench_cancel_, FALSE);
        chat_busy_ = false;
    }

    void handle_benchmark_failed(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        set_window_text(bench_output_, *payload);
        set_window_text(bench_status_, L"Benchmark failed");
        EnableWindow(bench_run_, TRUE);
        EnableWindow(bench_cancel_, FALSE);
        chat_busy_ = false;
    }

    void handle_download_progress(hub::DownloadProgress* progress)
    {
        std::unique_ptr<hub::DownloadProgress> value(progress);
        set_window_text(download_status_, value->status);
        if (value->total > 0) {
            const int position = static_cast<int>(
                (value->downloaded * 1000ULL) / value->total);
            SendMessageW(download_progress_, PBM_SETPOS, position, 0);
        }
        EnableWindow(download_start_, FALSE);
        EnableWindow(download_pause_, TRUE);
        EnableWindow(download_cancel_, TRUE);
    }

    void handle_download_done(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        set_window_text(download_status_, *payload);
        EnableWindow(download_start_, TRUE);
        EnableWindow(download_pause_, FALSE);
        EnableWindow(download_cancel_, FALSE);
        refresh_models();
    }

    LRESULT handle_message(UINT message, WPARAM wparam, LPARAM lparam)
    {
        switch (message) {
        case WM_ERASEBKGND: {
            HDC dc = reinterpret_cast<HDC>(wparam);
            RECT client{};
            GetClientRect(hwnd_, &client);
            FillRect(dc, &client, background_brush_);
            const LONG sidebar_width = sidebar_collapsed_
                                           ? kSidebarCollapsedWidth
                                           : kSidebarWidth;
            RECT sidebar{0, 0, sidebar_width, client.bottom};
            FillRect(dc, &sidebar, surface_brush_);
            RECT divider{sidebar_width - 1, 0, sidebar_width, client.bottom};
            HBRUSH border = CreateSolidBrush(kColorBorder);
            FillRect(dc, &divider, border);
            DeleteObject(border);
            return 1;
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wparam);
            HWND control = reinterpret_cast<HWND>(lparam);
            const LONG style = GetWindowLongW(control, GWL_STYLE);
            SetTextColor(dc, kColorText);
            if ((style & ES_READONLY) != 0) {
                SetBkColor(dc, kColorSurface);
                return reinterpret_cast<LRESULT>(surface_brush_);
            }
            SetBkMode(dc, TRANSPARENT);
            SetBkColor(dc, kColorBackground);
            return reinterpret_cast<LRESULT>(background_brush_);
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = reinterpret_cast<HDC>(wparam);
            SetTextColor(dc, kColorText);
            SetBkColor(dc, kColorSurface);
            return reinterpret_cast<LRESULT>(surface_brush_);
        }
        case WM_DPICHANGED: {
            const int dpi = HIWORD(wparam);
            if (dpi > 0) {
                g_ui_percent = std::max(100, MulDiv(dpi, 100, 96));
            }
            const RECT* suggested = reinterpret_cast<const RECT*>(lparam);
            if (suggested != nullptr) {
                SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                             suggested->right - suggested->left,
                             suggested->bottom - suggested->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            recreate_fonts();
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
            info->ptMinTrackSize.x = ui_px(1100);
            info->ptMinTrackSize.y = ui_px(720);
            return 0;
        }
        case WM_DRAWITEM: {
            auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lparam);
            if (item == nullptr || item->CtlID < id_nav_chat ||
                item->CtlID > id_nav_history) {
                break;
            }
            const int index = item->CtlID - id_nav_chat;
            const bool active = index == current_tab_;
            HBRUSH fill = CreateSolidBrush(active ? kColorAccentDim
                                                  : kColorSurface);
            FillRect(item->hDC, &item->rcItem, fill);
            DeleteObject(fill);
            if (active) {
                RECT accent = item->rcItem;
                accent.right = accent.left + 3;
                HBRUSH accent_brush = CreateSolidBrush(kColorAccent);
                FillRect(item->hDC, &accent, accent_brush);
                DeleteObject(accent_brush);
            }
            wchar_t text[64]{};
            GetWindowTextW(item->hwndItem, text, 64);
            SetBkMode(item->hDC, TRANSPARENT);
            SetTextColor(item->hDC, active ? kColorText : kColorMuted);
            RECT text_rect = item->rcItem;
            text_rect.left += 16;
            DrawTextW(item->hDC, text, -1, &text_rect,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            if ((item->itemState & ODS_FOCUS) != 0) {
                DrawFocusRect(item->hDC, &item->rcItem);
            }
            return TRUE;
        }
        case WM_SIZE:
            if (wparam != SIZE_MINIMIZED) {
                layout();
            }
            return 0;
        case WM_TIMER:
            if (wparam == 1 && current_tab_ == tab_hardware) {
                update_hardware();
            }
            return 0;
        case WM_NOTIFY: {
            auto* header = reinterpret_cast<LPNMHDR>(lparam);
            if (header->idFrom == id_tab && header->code == TCN_SELCHANGE) {
                show_tab(TabCtrl_GetCurSel(tab_));
                return 0;
            }
            if (header->idFrom == id_models_list &&
                header->code == LVN_ITEMCHANGED) {
                show_selected_model_details();
                return 0;
            }
            if (header->idFrom == id_history_list &&
                header->code == NM_DBLCLK) {
                open_selected_history();
                return 0;
            }
            break;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wparam);
            const int code = HIWORD(wparam);
            if (code == BN_CLICKED) {
                switch (id) {
                case id_nav_toggle:
                    sidebar_collapsed_ = !sidebar_collapsed_;
                    layout();
                    RedrawWindow(hwnd_, nullptr, nullptr,
                                 RDW_INVALIDATE | RDW_ALLCHILDREN |
                                     RDW_UPDATENOW);
                    return 0;
                case id_nav_chat:
                    show_tab(tab_chat);
                    return 0;
                case id_nav_models:
                    show_tab(tab_models);
                    return 0;
                case id_nav_hardware:
                    show_tab(tab_hardware);
                    return 0;
                case id_nav_benchmarks:
                    show_tab(tab_benchmarks);
                    return 0;
                case id_nav_settings:
                    show_tab(tab_settings);
                    return 0;
                case id_nav_history:
                    refresh_history();
                    show_tab(tab_history);
                    return 0;
                case id_chat_browse:
                case id_models_import:
                    start_import();
                    return 0;
                case id_chat_load:
                    start_load();
                    return 0;
                case id_chat_send:
                    start_generation();
                    return 0;
                case id_chat_stop:
                    if (!chat_busy_) {
                        return 0;
                    }
                    cancel_.store(true);
                    set_window_text(chat_status_, L"Stopping...");
                    return 0;
                case id_chat_clear:
                    start_new_chat();
                    return 0;
                case id_history_refresh:
                    refresh_history();
                    return 0;
                case id_history_open:
                    open_selected_history();
                    return 0;
                case id_history_delete:
                    delete_selected_history();
                    return 0;
                case id_history_new:
                    start_new_chat();
                    return 0;
                case id_history_export:
                    export_selected_history();
                    return 0;
                case id_chat_save:
                    save_chat_transcript(false);
                    return 0;
                case id_chat_copy:
                    if (copy_text_to_clipboard(hwnd_, last_reply_)) {
                        set_window_text(chat_status_, L"Reply copied");
                    } else {
                        set_window_text(chat_status_, L"Nothing to copy");
                    }
                    return 0;
                case id_chat_regenerate:
                    if (chat_busy_ || last_prompt_.empty()) {
                        return 0;
                    }
                    set_window_text(chat_prompt_, last_prompt_);
                    start_generation();
                    return 0;
                case id_chat_edit:
                    if (chat_busy_ || last_prompt_.empty()) {
                        return 0;
                    }
                    set_window_text(chat_prompt_, last_prompt_);
                    SetFocus(chat_prompt_);
                    set_window_text(chat_status_, L"Editing last prompt");
                    return 0;
                case id_chat_copy_code: {
                    const std::wstring code_text =
                        extract_fenced_code(last_reply_);
                    if (code_text.empty()) {
                        set_window_text(chat_status_, L"No code block found");
                    } else if (copy_text_to_clipboard(hwnd_, code_text)) {
                        set_window_text(chat_status_, L"Code copied");
                    } else {
                        set_window_text(chat_status_, L"Copy failed");
                    }
                    return 0;
                }
                case id_models_refresh:
                    refresh_models();
                    return 0;
                case id_models_delete: {
                    const int index = selected_index(models_list_);
                    if (index < 0 ||
                        static_cast<std::size_t>(index) >= models_.size()) {
                        return 0;
                    }
                    const auto path = models_[static_cast<std::size_t>(index)].path;
                    if (MessageBoxW(hwnd_, L"Delete this model file?",
                                    L"NEXUS Hub", MB_YESNO | MB_ICONWARNING) !=
                        IDYES) {
                        return 0;
                    }
                    std::string error;
                    if (!hub::remove_model(path, error)) {
                        MessageBoxW(hwnd_, widen(error).c_str(),
                                    L"Delete failed", MB_OK | MB_ICONERROR);
                    }
                    refresh_models();
                    return 0;
                }
                case id_models_use: {
                    const int index = selected_index(models_list_);
                    if (index >= 0) {
                        SendMessageW(chat_model_, CB_SETCURSEL, index, 0);
                        show_tab(tab_chat);
                    }
                    return 0;
                }
                case id_models_folder:
                    ShellExecuteW(nullptr, L"open",
                                  settings_.models_directory.wstring().c_str(),
                                  nullptr, nullptr, SW_SHOWNORMAL);
                    return 0;
                case id_download_start: {
                    std::string error;
                    const std::string url =
                        narrow(get_window_text(download_url_));
                    if (!download_.start(
                            url, settings_.download_directory,
                            narrow(get_window_text(download_hash_)), hwnd_,
                            error)) {
                        set_window_text(download_status_, widen(error));
                    } else {
                        set_window_text(download_status_, L"Starting download...");
                        EnableWindow(download_start_, FALSE);
                        EnableWindow(download_pause_, TRUE);
                        EnableWindow(download_cancel_, TRUE);
                    }
                    return 0;
                }
                case id_download_pause:
                    download_.pause();
                    set_window_text(download_status_, L"Pausing...");
                    return 0;
                case id_download_cancel:
                    download_.cancel();
                    set_window_text(download_status_, L"Cancelling...");
                    return 0;
                case id_hardware_refresh:
                    update_hardware();
                    return 0;
                case id_bench_run:
                    start_benchmark();
                    return 0;
                case id_bench_cancel:
                    cancel_.store(true);
                    set_window_text(bench_status_, L"Cancelling...");
                    return 0;
                case id_set_models_browse: {
                    const std::wstring folder =
                        browse_for_folder(hwnd_, L"Select models directory");
                    if (!folder.empty()) {
                        set_window_text(settings_models_, folder);
                    }
                    return 0;
                }
                case id_set_download_browse: {
                    const std::wstring folder = browse_for_folder(
                        hwnd_, L"Select download directory");
                    if (!folder.empty()) {
                        set_window_text(settings_download_, folder);
                    }
                    return 0;
                }
                case id_set_save:
                    save_settings_from_fields();
                    return 0;
                default:
                    break;
                }
            }
            break;
        }
        case WM_APP_LOAD_DONE:
            handle_load_done(reinterpret_cast<std::wstring*>(lparam));
            return 0;
        case WM_APP_LOAD_FAILED:
            handle_load_failed(reinterpret_cast<std::wstring*>(lparam));
            return 0;
        case WM_APP_TOKEN: {
            std::unique_ptr<std::wstring> text(
                reinterpret_cast<std::wstring*>(lparam));
            last_reply_ += *text;
            append_text(chat_transcript_, *text);
            return 0;
        }
        case WM_APP_GENERATION_DONE: {
            std::unique_ptr<std::wstring> text(
                reinterpret_cast<std::wstring*>(lparam));
            append_text(chat_transcript_, *text);
            format_markdown(chat_transcript_);
            save_chat_transcript(true);
            set_window_text(chat_status_, L"Ready");
            set_chat_busy(false);
            return 0;
        }
        case WM_APP_GENERATION_FAILED:
            handle_generation_failed(reinterpret_cast<std::wstring*>(lparam));
            return 0;
        case WM_APP_BENCHMARK_DONE:
            handle_benchmark_done(
                reinterpret_cast<hub::BenchmarkPayload*>(lparam));
            return 0;
        case WM_APP_BENCHMARK_FAILED:
            handle_benchmark_failed(
                reinterpret_cast<std::wstring*>(lparam));
            return 0;
        case WM_APP_IMPORT_DONE: {
            std::unique_ptr<std::wstring> text(
                reinterpret_cast<std::wstring*>(lparam));
            set_window_text(models_status_, *text);
            set_chat_busy(false);
            refresh_models();
            return 0;
        }
        case WM_APP_DOWNLOAD_PROGRESS:
            handle_download_progress(
                reinterpret_cast<hub::DownloadProgress*>(lparam));
            return 0;
        case WM_APP_DOWNLOAD_DONE:
            handle_download_done(reinterpret_cast<std::wstring*>(lparam));
            return 0;
        case WM_CLOSE:
            if (chat_busy_ || download_.active()) {
                if (MessageBoxW(hwnd_,
                                L"Work is still running. Close anyway?",
                                L"NEXUS Hub",
                                MB_YESNO | MB_ICONWARNING) != IDYES) {
                    return 0;
                }
            }
            cancel_.store(true);
            join_worker();
            download_.cancel();
            DestroyWindow(hwnd_);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd_, 1);
            PostQuitMessage(0);
            return 0;
        default:
            break;
        }
        return DefWindowProcW(hwnd_, message, wparam, lparam);
    }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND tab_ = nullptr;
    HFONT font_ = nullptr;
    HFONT heading_font_ = nullptr;
    HFONT mono_font_ = nullptr;
    HBRUSH background_brush_ = nullptr;
    HBRUSH surface_brush_ = nullptr;
    HWND sidebar_brand_ = nullptr;
    HWND sidebar_toggle_ = nullptr;
    bool sidebar_collapsed_ = false;
    std::array<HWND, kTabCount> nav_{};
    hub::Settings settings_;
    std::vector<hub::ModelEntry> models_;
    std::array<std::vector<HWND>, kTabCount> pages_{};

    HWND chat_model_ = nullptr;
    HWND chat_browse_ = nullptr;
    HWND chat_load_ = nullptr;
    HWND chat_backend_ = nullptr;
    HWND chat_gpu_layers_ = nullptr;
    HWND chat_threads_ = nullptr;
    HWND chat_context_ = nullptr;
    HWND chat_temperature_ = nullptr;
    HWND chat_top_p_ = nullptr;
    HWND chat_max_tokens_ = nullptr;
    HWND chat_seed_ = nullptr;
    HWND chat_label_template_ = nullptr;
    HWND chat_template_ = nullptr;
    HWND chat_label_system_ = nullptr;
    HWND chat_system_ = nullptr;
    HWND chat_transcript_ = nullptr;
    HWND chat_prompt_ = nullptr;
    HWND chat_send_ = nullptr;
    HWND chat_stop_ = nullptr;
    HWND chat_clear_ = nullptr;
    HWND chat_status_ = nullptr;
    HWND chat_save_ = nullptr;
    HWND chat_copy_ = nullptr;
    HWND chat_regenerate_ = nullptr;
    HWND chat_edit_ = nullptr;
    HWND chat_copy_code_ = nullptr;
    std::wstring last_prompt_;
    std::wstring last_reply_;
    fs::path current_chat_file_;
    HWND chat_label_model_ = nullptr;
    HWND chat_label_backend_ = nullptr;
    HWND chat_label_gpu_ = nullptr;
    HWND chat_label_threads_ = nullptr;
    HWND chat_label_context_ = nullptr;
    HWND chat_label_temperature_ = nullptr;
    HWND chat_label_top_p_ = nullptr;
    HWND chat_label_max_tokens_ = nullptr;
    HWND chat_label_seed_ = nullptr;

    HWND history_list_ = nullptr;
    HWND history_refresh_ = nullptr;
    HWND history_open_ = nullptr;
    HWND history_delete_ = nullptr;
    HWND history_new_ = nullptr;
    HWND history_export_ = nullptr;
    HWND history_status_ = nullptr;
    std::vector<fs::path> history_files_;
    HWND models_list_ = nullptr;    HWND models_refresh_ = nullptr;
    HWND models_import_ = nullptr;
    HWND models_delete_ = nullptr;
    HWND models_use_ = nullptr;
    HWND models_folder_ = nullptr;
    HWND models_details_ = nullptr;
    HWND models_status_ = nullptr;
    HWND download_url_ = nullptr;
    HWND download_hash_ = nullptr;
    HWND download_start_ = nullptr;
    HWND download_pause_ = nullptr;
    HWND download_cancel_ = nullptr;
    HWND download_progress_ = nullptr;
    HWND download_status_ = nullptr;
    HWND download_url_label_ = nullptr;
    HWND download_hash_label_ = nullptr;

    HWND hardware_text_ = nullptr;
    HWND hardware_refresh_ = nullptr;

    HWND bench_label_model_ = nullptr;
    HWND bench_label_backend_ = nullptr;
    HWND bench_label_tokens_ = nullptr;
    HWND bench_label_runs_ = nullptr;
    HWND bench_label_prompt_ = nullptr;
    HWND bench_model_ = nullptr;
    HWND bench_backend_ = nullptr;
    HWND bench_prompt_ = nullptr;
    HWND bench_tokens_ = nullptr;
    HWND bench_runs_ = nullptr;
    HWND bench_run_ = nullptr;
    HWND bench_cancel_ = nullptr;
    HWND bench_output_ = nullptr;
    HWND bench_history_ = nullptr;
    HWND bench_status_ = nullptr;

    HWND settings_label_models_ = nullptr;
    HWND settings_label_download_ = nullptr;
    HWND settings_label_backend_ = nullptr;
    HWND settings_label_threads_ = nullptr;
    HWND settings_label_context_ = nullptr;
    HWND settings_models_ = nullptr;
    HWND settings_models_browse_ = nullptr;
    HWND settings_download_ = nullptr;
    HWND settings_download_browse_ = nullptr;
    HWND settings_backend_ = nullptr;
    HWND settings_threads_ = nullptr;
    HWND settings_context_ = nullptr;
    HWND settings_save_ = nullptr;
    HWND settings_status_ = nullptr;

    std::unique_ptr<runtime::Engine> engine_;
    std::mutex engine_mutex_;
    std::thread worker_;
    std::atomic<bool> cancel_{false};
    std::atomic<bool> chat_busy_{false};
    hub::DownloadManager download_;
    int current_tab_ = tab_chat;
};

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int)
{
    startup_log(L"wWinMain: begin");
    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES |
                     ICC_PROGRESS_CLASS | ICC_TAB_CLASSES |
                     ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int result = 1;
    try {
        HubApp app(instance);
        result = app.create() ? app.run() : 1;
    } catch (const std::exception& exception) {
        startup_log(L"exception: " + widen(exception.what()));
        result = 1;
    }
    startup_log(L"wWinMain: exit " + std::to_wstring(result));
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    return result;
}
