#if !defined(_WIN32_WINNT)
#define _WIN32_WINNT 0x0601
#endif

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
#include "nexus/shared/preferences.h"
#include "nexus/shared/model_catalog.h"
#include "nexus/shared/context.h"

#if defined(NEXUS_HUB_HAS_TOOLS)
#include "tool_calling.hpp"
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <imm.h>
#include <objbase.h>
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
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <iterator>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

using namespace nexus;
using namespace nexus::hub;
using namespace nexus::runtime;
namespace fs = std::filesystem;

constexpr int kTabCount = 11;
constexpr int kSidebarWidth = 244;
constexpr int kSidebarCollapsedWidth = 72;
constexpr int kContentMargin = 32;

struct Palette {
    COLORREF background;
    COLORREF sidebar;
    COLORREF surface;
    COLORREF surface_raised;
    COLORREF surface_hover;
    COLORREF border;
    COLORREF text;
    COLORREF muted;
    COLORREF accent;
    COLORREF accent_hover;
    COLORREF accent_dim;
    COLORREF danger;
    COLORREF success;
    COLORREF warning;
    COLORREF accent_alt;
};

Palette dark_palette()
{
    return {RGB(11, 13, 17),      RGB(11, 13, 17),
            RGB(15, 18, 24),      RGB(18, 22, 29),
            RGB(24, 28, 36),      RGB(31, 36, 45),
            RGB(236, 239, 244),   RGB(138, 146, 158),
            RGB(124, 140, 255),   RGB(150, 163, 255),
            RGB(30, 36, 62),      RGB(240, 113, 120),
            RGB(110, 211, 160),   RGB(232, 180, 90),
            RGB(169, 183, 255)};
}

Palette light_palette()
{
    return {RGB(246, 247, 249),   RGB(246, 247, 249),
            RGB(255, 255, 255),   RGB(240, 242, 245),
            RGB(232, 235, 240),   RGB(223, 227, 234),
            RGB(19, 23, 32),      RGB(100, 110, 126),
            RGB(79, 99, 232),     RGB(66, 84, 212),
            RGB(228, 232, 255),   RGB(190, 55, 78),
            RGB(22, 128, 61),     RGB(170, 80, 8),
            RGB(14, 145, 158)};
}

Palette g_palette = dark_palette();
bool g_dark_theme = true;

int g_ui_percent = 100;

int ui_px(int value)
{
    return MulDiv(value, g_ui_percent, 100);
}

void set_dark_theme(bool dark)
{
    g_dark_theme = dark;
    g_palette = dark ? dark_palette() : light_palette();
}

using SetPreferredAppModeFn = int(WINAPI*)(int);
using AllowDarkModeForWindowFn = BOOL(WINAPI*)(HWND, BOOL);

template <typename Function>
Function load_proc(HMODULE module, LPCSTR name)
{
    const FARPROC proc = GetProcAddress(module, name);
    Function function = nullptr;
    static_assert(sizeof(function) == sizeof(proc));
    std::memcpy(&function, &proc, sizeof(function));
    return function;
}

SetPreferredAppModeFn preferred_app_mode()
{
    static auto function = load_proc<SetPreferredAppModeFn>(
        GetModuleHandleW(L"uxtheme.dll"), MAKEINTRESOURCEA(135));
    return function;
}

AllowDarkModeForWindowFn allow_dark_mode()
{
    static auto function = load_proc<AllowDarkModeForWindowFn>(
        GetModuleHandleW(L"uxtheme.dll"), MAKEINTRESOURCEA(133));
    return function;
}

void apply_app_theme_mode(bool dark)
{
    if (auto set_mode = preferred_app_mode(); set_mode != nullptr) {
        set_mode(dark ? 2 : 3);
    }
}

void apply_control_theme(HWND control, bool dark)
{
    if (control == nullptr) {
        return;
    }
    if (auto allow = allow_dark_mode(); allow != nullptr) {
        allow(control, dark ? TRUE : FALSE);
    }
    SetWindowTheme(control, dark ? L"DarkMode_Explorer" : nullptr,
                   dark ? L"Explorer" : nullptr);
}

void draw_rounded_card(HDC dc, const RECT& rect, COLORREF fill,
                       COLORREF border, int radius)
{
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    const HGDIOBJ old_brush = SelectObject(dc, brush);
    const HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius,
              radius);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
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
    tab_api = 6,
    tab_dashboard = 7,
    tab_logs = 8,
    tab_about = 9,
    tab_tools = 10,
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
    id_set_theme = 175,
    id_models_header = 176,
    id_bench_header = 177,
    id_history_header = 178,
    id_chat_empty_title = 179,
    id_chat_empty_text = 180,
    id_nav_api = 181,
    id_api_model = 182,
    id_api_host = 183,
    id_api_port = 184,
    id_api_key = 185,
    id_api_backend = 186,
    id_api_generate = 187,
    id_api_copy_key = 188,
    id_api_start = 189,
    id_api_stop = 190,
    id_api_status = 191,
    id_api_info = 192,
    id_set_language = 193,
    id_hardware_unload = 194,
    id_chat_context_meter = 195,
    id_chat_model_filter = 196,
    id_set_response_language = 197,
    id_models_filter = 198,
    id_models_catalog = 199,
    id_dash_chat = 200,
    id_dash_models,
    id_dash_hardware,
    id_dash_api,
    id_dash_settings,
    id_dash_refresh,
    id_dash_status,
    id_dash_model,
    id_dash_gpu,
    id_dash_api_state,
    id_logs_text,
    id_logs_refresh,
    id_logs_open,
    id_logs_copy,
    id_logs_status,
    id_about_text,
    id_about_data,
    id_about_logs,
    id_about_license,
    id_about_status,
    id_dash_hint,
    id_nav_dashboard,
    id_nav_logs,
    id_nav_about,
    id_set_tools_enabled,
    id_set_tool_clock,
    id_set_tool_echo,
    id_set_tool_system,
    id_set_tool_rounds,
    id_set_tool_timeout,
    id_set_tool_note,
    id_tools_save,
    id_tools_status,
    id_nav_tools,
    id_chat_tool_panel,
    id_chat_tool_approve,
    id_chat_tool_deny,
    id_chat_tool_history,

    id_nav_new_chat = 240,
    id_sidebar_search,
    id_sidebar_model,
    id_header_local,
    id_chat_attach,
    id_chat_controls,
    id_chat_suggest_1,
    id_chat_suggest_2,
    id_chat_suggest_3,
    id_chat_empty_icon,
    id_sidebar_recent,
    id_chat_prompt_hint,
    id_chat_scroll,
    id_chat_model_button = 256,
    id_chat_model_menu = 257,
    id_chat_attachment_label = 258,
    id_chat_attachment_remove = 259,
};

enum class ButtonKind { secondary, primary, danger, ghost };

bool button_on_background(int id)
{
    switch (id) {
    case id_models_refresh:
    case id_models_import:
    case id_models_delete:
    case id_models_use:
    case id_models_folder:
    case id_history_refresh:
    case id_history_open:
    case id_history_delete:
    case id_history_new:
    case id_history_export:
    case id_hardware_refresh:
    case id_hardware_unload:
    case id_nav_new_chat:
    case id_chat_browse:
    case id_chat_load:
    case id_chat_send:
    case id_chat_stop:
    case id_chat_clear:
    case id_chat_save:
    case id_chat_attach:
    case id_chat_controls:
    case id_chat_copy:
    case id_chat_regenerate:
    case id_chat_edit:
    case id_chat_copy_code:
        return true;
    default:
        return false;
    }
}

ButtonKind button_kind(int id)
{
    switch (id) {
    case id_chat_send:
    case id_models_import:
    case id_models_use:
    case id_download_start:
    case id_bench_run:
    case id_set_save:
    case id_history_new:
    case id_history_export:
    case id_api_start:
    case id_nav_new_chat:
        return ButtonKind::primary;
    case id_chat_stop:
    case id_models_delete:
    case id_history_delete:
    case id_download_cancel:
    case id_api_stop:
        return ButtonKind::danger;
    case id_nav_toggle:
    case id_chat_copy:
    case id_chat_regenerate:
    case id_chat_edit:
    case id_chat_copy_code:
    case id_chat_attach:
    case id_chat_controls:
    case id_chat_browse:
    case id_chat_load:
    case id_chat_clear:
    case id_chat_save:
        return ButtonKind::ghost;
    default:
        return ButtonKind::secondary;
    }
}

bool is_checkbox_control(int id)
{
    return id == id_set_tools_enabled || id == id_set_tool_clock ||
           id == id_set_tool_echo || id == id_set_tool_system;
}

const wchar_t* control_glyph(int id)
{
    switch (id) {
    case id_chat_attach: return L"\xE710";
    case id_chat_controls: return L"\xE9E9";
    case id_chat_clear: return L"\xE894";
    case id_chat_save: return L"\xE74E";
    case id_chat_send: return L"\xE724";
    case id_chat_stop: return L"\xE71A";
    case id_chat_browse: return L"\xE838";
    case id_chat_attachment_remove: return L"\xE894";
    case id_nav_new_chat: return L"\xE710";
    default: return L"";
    }
}

bool icon_only_control(int id)
{
    return id == id_chat_attach || id == id_chat_controls ||
           id == id_chat_clear || id == id_chat_save ||
           id == id_chat_browse || id == id_chat_send ||
           id == id_chat_stop || id == id_chat_attachment_remove;
}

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

std::wstring lower_wide(std::wstring value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t character) {
                       return static_cast<wchar_t>(std::towlower(character));
                   });
    return value;
}

enum class UiLanguage { english, japanese };

UiLanguage g_ui_language = UiLanguage::english;

UiLanguage resolve_ui_language(const std::string& preference)
{
    wchar_t override_value[16]{};
    const DWORD length = GetEnvironmentVariableW(
        L"NEXUS_HUB_LANG", override_value,
        static_cast<DWORD>(std::size(override_value)));
    if (length > 0 && length < std::size(override_value)) {
        const std::wstring value(override_value, length);
        if (value == L"ja" || value == L"japanese") {
            return UiLanguage::japanese;
        }
        if (value == L"en" || value == L"english") {
            return UiLanguage::english;
        }
    }
    if (preference == "ja" || preference == "japanese") {
        return UiLanguage::japanese;
    }
    if (preference == "en" || preference == "english") {
        return UiLanguage::english;
    }
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_JAPANESE
               ? UiLanguage::japanese
               : UiLanguage::english;
}

bool japanese_ui()
{
    return g_ui_language == UiLanguage::japanese;
}

const wchar_t* tr(const wchar_t* english, const wchar_t* japanese)
{
    return japanese_ui() ? japanese : english;
}

[[maybe_unused]] std::wstring tr(const std::wstring& english,
                                const std::wstring& japanese)
{
    return japanese_ui() ? japanese : english;
}

constexpr int kNavOrder[kTabCount] = {
    tab_chat, tab_models, tab_history, tab_dashboard, tab_hardware,
    tab_benchmarks, tab_tools, tab_settings, tab_api, tab_logs, tab_about};

const wchar_t* tab_label(int tab)
{
    switch (tab) {
    case tab_dashboard: return tr(L"Dashboard", L"ダッシュボード");
    case tab_chat: return tr(L"Chat", L"チャット");
    case tab_models: return tr(L"Models", L"モデル");
    case tab_hardware: return tr(L"Hardware", L"ハードウェア");
    case tab_benchmarks: return tr(L"Performance", L"パフォーマンス");
    case tab_settings: return tr(L"Settings", L"設定");
    case tab_history: return tr(L"History", L"履歴");
    case tab_api: return tr(L"Developer API", L"開発者API");
    case tab_tools: return tr(L"Tools", L"ツール");
    case tab_logs: return tr(L"Logs", L"ログ");
    case tab_about: return tr(L"About", L"このアプリについて");
    default: return L"";
    }
}

const wchar_t* tab_subtitle(int tab)
{
    switch (tab) {
    case tab_dashboard:
        return tr(L"Local readiness, model state, and quick actions.",
                  L"ローカル実行の状態、モデル、クイック操作を確認します。");
    case tab_chat:
        return tr(L"Run a model locally and keep the conversation on this PC.",
                  L"モデルをローカルで実行し、会話をこのPC内に保ちます。");
    case tab_models:
        return tr(L"Browse, import, and manage local GGUF models.",
                  L"ローカルGGUFの参照、インポート、管理を行います。");
    case tab_hardware:
        return tr(L"Inspect CPU, memory, Vulkan, and shared GPU budgets.",
                  L"CPU、メモリ、Vulkan、共有GPUの使用状況を確認します。");
    case tab_benchmarks:
        return tr(L"Measure this machine with a reproducible local run.",
                  L"再現可能なローカル実行でこのマシンを計測します。");
    case tab_settings:
        return tr(L"Configure storage, runtime defaults, and appearance.",
                  L"保存先、ランタイム既定値、表示を設定します。");
    case tab_history:
        return tr(L"Open, export, or remove saved conversations.",
                  L"保存された会話を開く、エクスポート、削除します。");
    case tab_api:
        return tr(L"Expose and test the local OpenAI-compatible API.",
                  L"ローカルOpenAI互換APIを公開し、テストします。");
    case tab_tools:
        return tr(L"Approve tool permissions. Every call still needs approval.",
                  L"Toolの許可設定。各呼び出しには常に承認が必要です。");
    case tab_logs:
        return tr(L"Local startup and diagnostic log. Nothing is uploaded.",
                  L"ローカルの起動・診断ログです。外部送信はありません。");
    case tab_about:
        return tr(L"Version, principles, license, and local data locations.",
                  L"バージョン、開発方針、ライセンス、ローカルデータの場所。");
    default:
        return L"";
    }
}

const wchar_t* tab_glyph(int tab)
{
    switch (tab) {
    case tab_dashboard: return L"\xE80F";
    case tab_chat: return L"\xE8BD";
    case tab_models: return L"\xE8B7";
    case tab_hardware: return L"\xE950";
    case tab_benchmarks: return L"\xE9D9";
    case tab_settings: return L"\xE713";
    case tab_history: return L"\xE81C";
    case tab_api: return L"\xE943";
    case tab_tools: return L"\xE90F";
    case tab_logs: return L"\xE7C3";
    case tab_about: return L"\xE946";
    default: return L"";
    }
}

int tab_for_nav_id(int id)
{
    switch (id) {
    case id_nav_dashboard: return tab_dashboard;
    case id_nav_chat: return tab_chat;
    case id_nav_models: return tab_models;
    case id_nav_hardware: return tab_hardware;
    case id_nav_benchmarks: return tab_benchmarks;
    case id_nav_settings: return tab_settings;
    case id_nav_history: return tab_history;
    case id_nav_api: return tab_api;
    case id_nav_tools: return tab_tools;
    case id_nav_logs: return tab_logs;
    case id_nav_about: return tab_about;
    default: return -1;
    }
}

int nav_id_for_tab(int tab)
{
    switch (tab) {
    case tab_dashboard: return id_nav_dashboard;
    case tab_chat: return id_nav_chat;
    case tab_models: return id_nav_models;
    case tab_hardware: return id_nav_hardware;
    case tab_benchmarks: return id_nav_benchmarks;
    case tab_settings: return id_nav_settings;
    case tab_history: return id_nav_history;
    case tab_api: return id_nav_api;
    case tab_tools: return id_nav_tools;
    case tab_logs: return id_nav_logs;
    case tab_about: return id_nav_about;
    default: return -1;
    }
}

std::string language_preference_from_index(int index)
{
    switch (index) {
    case 1: return "en";
    case 2: return "ja";
    default: return "auto";
    }
}

shared::ResponseLanguage response_language_from_index(int index)
{
    const auto& languages = shared::response_languages();
    if (index < 0 || static_cast<std::size_t>(index) >= languages.size()) {
        return shared::ResponseLanguage::automatic;
    }
    return languages[static_cast<std::size_t>(index)].value;
}

int response_language_index(shared::ResponseLanguage language)
{
    const auto& languages = shared::response_languages();
    for (std::size_t index = 0; index < languages.size(); ++index) {
        if (languages[index].value == language) {
            return static_cast<int>(index);
        }
    }
    return 0;
}

int language_preference_index(const std::string& value)
{
    if (value == "en" || value == "english") {
        return 1;
    }
    if (value == "ja" || value == "japanese") {
        return 2;
    }
    return 0;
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
bool g_rich_edit20_loaded = false;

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
    format.crTextColor = g_palette.text;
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
                 static_cast<LPARAM>(g_palette.background));
    SendMessageW(control, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                 MAKELPARAM(ui_px(2), ui_px(2)));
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
    std::wstring raw(static_cast<std::size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(control, raw.data(), length + 1);
    raw.resize(static_cast<std::size_t>(std::max(copied, 0)));

    std::vector<std::wstring> lines;
    std::size_t line_start = 0;
    while (line_start <= raw.size()) {
        const std::size_t line_end =
            raw.find_first_of(L"\r\n", line_start);
        const std::size_t stop =
            line_end == std::wstring::npos ? raw.size() : line_end;
        lines.push_back(raw.substr(line_start, stop - line_start));
        if (line_end == std::wstring::npos) {
            break;
        }
        line_start = line_end + 1;
        if (raw[line_end] == L'\r' && line_start < raw.size() &&
            raw[line_start] == L'\n') {
            ++line_start;
        }
    }

    enum class SpanKind { heading, speaker, code, bold, link, panel, marker };
    struct Span {
        std::size_t begin;
        std::size_t end;
        SpanKind kind;
        bool user;
    };
    std::wstring out;
    std::vector<Span> spans;
    bool code_block = false;
    bool panel_open = false;
    bool current_user = false;
    std::size_t panel_begin = 0;

    const auto append_inline = [&](const std::wstring& line,
                                   bool user) {
        std::size_t index = 0;
        const auto add_marker = [&](std::size_t begin, std::size_t end) {
            if (begin < end) {
                spans.push_back({begin, end, SpanKind::marker, user});
            }
        };
        while (index < line.size()) {
            if (line[index] == L'`') {
                const std::size_t close = line.find(L'`', index + 1);
                if (close != std::wstring::npos) {
                    const std::size_t open_begin = out.size();
                    out.push_back(L'`');
                    add_marker(open_begin, open_begin + 1);
                    const std::size_t begin = out.size();
                    out.append(line, index + 1, close - index - 1);
                    spans.push_back({begin, out.size(), SpanKind::code,
                                     user});
                    const std::size_t close_begin = out.size();
                    out.push_back(L'`');
                    add_marker(close_begin, close_begin + 1);
                    index = close + 1;
                    continue;
                }
            }
            if (line[index] == L'*' && index + 1 < line.size() &&
                line[index + 1] == L'*') {
                const std::size_t close = line.find(L"**", index + 2);
                if (close != std::wstring::npos) {
                    const std::size_t open_begin = out.size();
                    out += L"**";
                    add_marker(open_begin, open_begin + 2);
                    const std::size_t begin = out.size();
                    out.append(line, index + 2, close - index - 2);
                    spans.push_back({begin, out.size(), SpanKind::bold,
                                     user});
                    const std::size_t close_begin = out.size();
                    out += L"**";
                    add_marker(close_begin, close_begin + 2);
                    index = close + 2;
                    continue;
                }
            }
            if (line[index] == L'[') {
                const std::size_t label_end = line.find(L"](", index + 1);
                if (label_end != std::wstring::npos) {
                    const std::size_t url_end =
                        line.find(L')', label_end + 2);
                    if (url_end != std::wstring::npos) {
                        const std::size_t open_begin = out.size();
                        out.push_back(L'[');
                        add_marker(open_begin, open_begin + 1);
                        const std::size_t begin = out.size();
                        out.append(line, index + 1, label_end - index - 1);
                        spans.push_back({begin, out.size(), SpanKind::link,
                                         user});
                        const std::size_t syntax_begin = out.size();
                        out.append(line, label_end, url_end - label_end + 1);
                        add_marker(syntax_begin, out.size());
                        index = url_end + 1;
                        continue;
                    }
                }
            }
            out.push_back(line[index]);
            ++index;
        }
    };

    for (std::size_t line_index = 0; line_index < lines.size();
         ++line_index) {
        const std::wstring& line = lines[line_index];
        if (line.rfind(L"```", 0) == 0) {
            const std::size_t begin = out.size();
            out += line;
            spans.push_back({begin, out.size(), SpanKind::marker,
                             current_user});
            code_block = !code_block;
            if (line_index + 1 < lines.size()) {
                out += L"\r";
            }
            continue;
        }
        if (code_block) {
            const std::size_t begin = out.size();
            out += line;
            spans.push_back({begin, out.size(), SpanKind::code, false});
            if (line_index + 1 < lines.size()) {
                out += L"\r";
            }
            continue;
        }

        bool speaker = false;
        bool user = current_user;
        std::wstring content = line;
        if (line.rfind(L"You:", 0) == 0) {
            speaker = true;
            user = true;
            content = line.substr(4);
        } else if (line.rfind(L"NEXUS:", 0) == 0) {
            speaker = true;
            user = false;
            content = line.substr(6);
        }
        if (speaker) {
            if (panel_open) {
                spans.push_back({panel_begin, out.size(),
                                 SpanKind::panel, current_user});
            }
            current_user = user;
            panel_begin = out.size();
            panel_open = true;
            const std::size_t label_begin = out.size();
            out += user ? L"You:" : L"NEXUS:";
            spans.push_back({label_begin, out.size(), SpanKind::speaker,
                             user});
            out += L" ";
            while (!content.empty() && content.front() == L' ') {
                content.erase(content.begin());
            }
        }

        bool heading = false;
        std::wstring heading_prefix;
        std::size_t hashes = 0;
        while (hashes < content.size() && content[hashes] == L'#' &&
               hashes < 6) {
            ++hashes;
        }
        if (hashes > 0 && hashes < content.size() &&
            content[hashes] == L' ') {
            heading = true;
            heading_prefix = content.substr(0, hashes + 1);
            content.erase(0, hashes + 1);
        }
        if (heading) {
            const std::size_t prefix_begin = out.size();
            out += heading_prefix;
            spans.push_back({prefix_begin, out.size(), SpanKind::marker,
                             current_user});
            const std::size_t begin = out.size();
            append_inline(content, current_user);
            spans.push_back({begin, out.size(), SpanKind::heading,
                             current_user});
        } else if (content.rfind(L"- ", 0) == 0 ||
                   content.rfind(L"* ", 0) == 0) {
            const std::wstring bullet = content.substr(0, 2);
            out += bullet;
            append_inline(content.substr(2), current_user);
        } else {
            append_inline(content, current_user);
        }
        if (line_index + 1 < lines.size()) {
            out += L"\r";
        }
    }
    if (panel_open) {
        spans.push_back({panel_begin, out.size(), SpanKind::panel,
                         current_user});
    }

    SendMessageW(control, WM_SETREDRAW, FALSE, 0);
    SetWindowTextW(control, out.c_str());
    set_transcript_base_format(control);

    for (const Span& span : spans) {
        if (span.kind != SpanKind::panel || span.begin >= span.end) {
            continue;
        }
        CHARFORMAT2W panel{};
        panel.cbSize = sizeof(panel);
        panel.dwMask = CFM_BACKCOLOR;
        panel.crBackColor = span.user ? g_palette.accent_dim
                                      : g_palette.surface;
        set_range_format(control, span.begin, span.end, panel);
    }

    for (const Span& span : spans) {
        if (span.kind == SpanKind::panel || span.kind == SpanKind::marker ||
            span.begin >= span.end) {
            continue;
        }
        CHARFORMAT2W format{};
        format.cbSize = sizeof(format);
        switch (span.kind) {
        case SpanKind::heading:
            format.dwMask = CFM_COLOR | CFM_SIZE | CFM_BOLD | CFM_WEIGHT |
                            CFM_BACKCOLOR;
            format.crTextColor = g_palette.accent;
            format.crBackColor = span.user ? g_palette.accent_dim
                                           : g_palette.surface;
            format.yHeight = ui_px(260);
            format.dwEffects = CFE_BOLD;
            format.wWeight = FW_BOLD;
            break;
        case SpanKind::speaker:
            format.dwMask = CFM_COLOR | CFM_BOLD | CFM_WEIGHT |
                            CFM_BACKCOLOR;
            format.crTextColor = g_palette.text;
            format.crBackColor = span.user ? g_palette.accent_dim
                                           : g_palette.surface;
            format.dwEffects = CFE_BOLD;
            format.wWeight = FW_BOLD;
            break;
        case SpanKind::code:
            format.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE | CFM_BACKCOLOR;
            format.crTextColor =
                g_dark_theme ? RGB(214, 222, 235) : RGB(35, 42, 54);
            format.crBackColor = g_palette.surface_raised;
            format.yHeight = ui_px(190);
            wcsncpy(format.szFaceName, L"Consolas",
                    std::size(format.szFaceName) - 1);
            break;
        case SpanKind::bold:
            format.dwMask = CFM_BOLD | CFM_WEIGHT;
            format.dwEffects = CFE_BOLD;
            format.wWeight = FW_BOLD;
            break;
        case SpanKind::link:
            format.dwMask = CFM_COLOR | CFM_UNDERLINE;
            format.dwEffects = CFE_UNDERLINE;
            format.crTextColor = g_palette.accent_alt;
            break;
        case SpanKind::panel:
        case SpanKind::marker:
            continue;
        }
        set_range_format(control, span.begin, span.end, format);
    }

    static const std::vector<std::wstring> kCodeKeywords = {
        L"auto",   L"bool",     L"break",  L"case",    L"catch",
        L"class",  L"const",    L"continue", L"def",   L"else",
        L"false",  L"for",      L"from",   L"function", L"if",
        L"import", L"include",  L"int",    L"let",     L"namespace",
        L"new",    L"None",     L"nullptr", L"return", L"static",
        L"struct", L"template", L"true",   L"True",    L"using",
        L"var",    L"void",     L"while"};
    for (const Span& span : spans) {
        if (span.kind != SpanKind::code ||
            span.end <= span.begin + 20) {
            continue;
        }
        const std::wstring code =
            out.substr(span.begin, span.end - span.begin);
        if (code.find(L'\n') == std::wstring::npos &&
            code.find(L'\r') == std::wstring::npos) {
            continue;
        }
        const auto paint = [&](std::size_t begin, std::size_t end,
                               COLORREF colour, bool italic = false) {
            if (begin >= end) {
                return;
            }
            CHARFORMAT2W token{};
            token.cbSize = sizeof(token);
            token.dwMask = CFM_COLOR;
            token.crTextColor = colour;
            if (italic) {
                token.dwMask |= CFM_ITALIC;
                token.dwEffects = CFE_ITALIC;
            }
            set_range_format(control, span.begin + begin,
                             span.begin + end, token);
        };
        const auto is_word = [](wchar_t character) {
            return iswalnum(character) != 0 || character == L'_';
        };
        std::size_t index = 0;
        while (index < code.size()) {
            const wchar_t character = code[index];
            if (character == L'/' && index + 1 < code.size() &&
                code[index + 1] == L'/') {
                std::size_t end = code.find_first_of(L"\r\n", index);
                if (end == std::wstring::npos) {
                    end = code.size();
                }
                paint(index, end, g_palette.muted, true);
                index = end;
                continue;
            }
            if (character == L'#' &&
                (index == 0 || code[index - 1] == L'\n' ||
                 code[index - 1] == L'\r')) {
                std::size_t end = code.find_first_of(L"\r\n", index);
                if (end == std::wstring::npos) {
                    end = code.size();
                }
                paint(index, end, g_palette.muted, true);
                index = end;
                continue;
            }
            if (character == L'"' || character == L'\'') {
                const wchar_t quote = character;
                std::size_t end = index + 1;
                while (end < code.size()) {
                    if (code[end] == L'\\' && end + 1 < code.size()) {
                        end += 2;
                        continue;
                    }
                    if (code[end] == quote) {
                        ++end;
                        break;
                    }
                    if (code[end] == L'\n' || code[end] == L'\r') {
                        break;
                    }
                    ++end;
                }
                paint(index, std::min(end, code.size()),
                      g_palette.success);
                index = std::max(end, index + 1);
                continue;
            }
            if (iswdigit(character) != 0) {
                std::size_t end = index + 1;
                while (end < code.size() &&
                       (iswalnum(code[end]) != 0 || code[end] == L'.')) {
                    ++end;
                }
                paint(index, end, g_palette.warning);
                index = end;
                continue;
            }
            if (is_word(character)) {
                std::size_t end = index + 1;
                while (end < code.size() && is_word(code[end])) {
                    ++end;
                }
                const std::wstring word = code.substr(index, end - index);
                if (std::find(kCodeKeywords.begin(), kCodeKeywords.end(),
                              word) != kCodeKeywords.end()) {
                    paint(index, end, g_palette.accent_alt);
                }
                index = end;
                continue;
            }
            ++index;
        }
    }

    for (const Span& span : spans) {
        if (span.kind != SpanKind::marker || span.begin >= span.end) {
            continue;
        }
        CHARFORMAT2W marker{};
        marker.cbSize = sizeof(marker);
        marker.dwMask = CFM_COLOR | CFM_SIZE;
        marker.crTextColor = span.user ? g_palette.accent_dim
                                       : g_palette.surface;
        marker.yHeight = ui_px(20);
        set_range_format(control, span.begin, span.end, marker);
    }

    CHARFORMAT2W base{};
    base.cbSize = sizeof(base);
    base.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
    base.crTextColor = g_palette.text;
    base.yHeight = ui_px(210);
    wcsncpy(base.szFaceName, L"Segoe UI",
            std::size(base.szFaceName) - 1);
    const int new_length = GetWindowTextLengthW(control);
    SendMessageW(control, EM_SETSEL, static_cast<WPARAM>(new_length),
                 static_cast<LPARAM>(new_length));
    SendMessageW(control, EM_SETCHARFORMAT, SCF_SELECTION,
                 reinterpret_cast<LPARAM>(&base));
    SendMessageW(control, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(control, nullptr, TRUE);
    SendMessageW(control, EM_SETSEL, static_cast<WPARAM>(new_length),
                 static_cast<LPARAM>(new_length));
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
struct ChatAttachment {
    fs::path path;
    std::wstring name;
    std::uint64_t size = 0;
    std::wstring content;
};

struct ChatBubble {
    HWND editor = nullptr;
    int role = 2;
    bool user = false;
    bool error = false;
    bool header = false;
    bool formatted = false;
    std::wstring text;
    RECT rect{};
    int height = 0;
};

class HubApp {
public:
    explicit HubApp(HINSTANCE instance)
        : instance_(instance)
        , settings_(hub::load_settings())
        , preferences_(shared::load_preferences())
        , download_()
    {
    }

    ~HubApp()
    {
        cancel_.store(true);
        join_worker();
        if (icon_big_ != nullptr) {
            DestroyIcon(icon_big_);
            icon_big_ = nullptr;
        }
        if (icon_small_ != nullptr) {
            DestroyIcon(icon_small_);
            icon_small_ = nullptr;
        }
        if (icon_mark_ != nullptr) {
            DestroyIcon(icon_mark_);
            icon_mark_ = nullptr;
        }
        download_.cancel();
        if (api_process_ != nullptr) {
            TerminateProcess(api_process_, 0);
            WaitForSingleObject(api_process_, 2000);
            CloseHandle(api_process_);
            api_process_ = nullptr;
        }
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
        for (HFONT font : {small_font_, title_font_, section_font_, icon_font_}) {
            if (font != nullptr) {
                DeleteObject(font);
            }
        }
        if (row_height_images_ != nullptr) {
            ImageList_Destroy(row_height_images_);
        }
        if (background_brush_ != nullptr) {
            DeleteObject(background_brush_);
        }
        if (sidebar_brush_ != nullptr) {
            DeleteObject(sidebar_brush_);
        }
        if (surface_brush_ != nullptr) {
            DeleteObject(surface_brush_);
        }
        if (field_brush_ != nullptr) {
            DeleteObject(field_brush_);
        }
    }

    bool create()
    {
        startup_log(L"create: begin");
        g_ui_language = resolve_ui_language(settings_.language);
        startup_log(std::wstring(L"language: ") +
                    (japanese_ui() ? L"ja" : L"en"));
        set_dark_theme(settings_.dark_theme);
        apply_app_theme_mode(g_dark_theme);
        background_brush_ = CreateSolidBrush(g_palette.background);
        sidebar_brush_ = CreateSolidBrush(g_palette.sidebar);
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
        g_rich_edit20_loaded = LoadLibraryW(L"Riched20.dll") != nullptr;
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
            WS_EX_CONTROLPARENT, L"NEXUSHubWindow", window_title.c_str(),
            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
            CW_USEDEFAULT, ui_px(1320), ui_px(860), nullptr, nullptr,
            instance_, this);
        if (hwnd_ == nullptr) {
            startup_log(L"CreateWindowExW failed: " +
                        std::to_wstring(GetLastError()));
            return false;
        }
        startup_log(L"window: ok");
        apply_window_theme();
        create_controls();
        create_sidebar();
        if (api_key_ != nullptr) {
            SetWindowTextW(api_key_, make_api_key().c_str());
        }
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
        icon_big_ = static_cast<HICON>(LoadImageW(
            instance_, MAKEINTRESOURCEW(1), IMAGE_ICON,
            GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
            LR_DEFAULTCOLOR));
        icon_small_ = static_cast<HICON>(LoadImageW(
            instance_, MAKEINTRESOURCEW(1), IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
            LR_DEFAULTCOLOR));
        icon_mark_ = static_cast<HICON>(LoadImageW(
            instance_, MAKEINTRESOURCEW(1), IMAGE_ICON, 64, 64,
            LR_DEFAULTCOLOR));
        if (icon_mark_ != nullptr && chat_empty_icon_ != nullptr) {
            SendMessageW(chat_empty_icon_, STM_SETICON,
                         reinterpret_cast<WPARAM>(icon_mark_), 0);
        }
        if (icon_big_ != nullptr) {
            SendMessageW(hwnd_, WM_SETICON, ICON_BIG,
                         reinterpret_cast<LPARAM>(icon_big_));
        }
        if (icon_small_ != nullptr) {
            SendMessageW(hwnd_, WM_SETICON, ICON_SMALL,
                         reinterpret_cast<LPARAM>(icon_small_));
        }
        ShowWindow(hwnd_, SW_SHOW);
        DragAcceptFiles(hwnd_, TRUE);
        InvalidateRect(hwnd_, nullptr, TRUE);
        UpdateWindow(hwnd_);
        SetTimer(hwnd_, 1, 2000, nullptr);
        if (!settings_.first_run_complete &&
            std::getenv("NEXUS_HUB_SKIP_WELCOME") == nullptr) {
            show_welcome();
        }
        return true;
    }

    int run()
    {
        MSG message{};
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            // The Hub is a custom top-level window, not a dialog. Process Tab
            // through the dialog manager so keyboard users can traverse the
            // WS_TABSTOP controls without changing Enter/Escape shortcuts.
            if (message.message == WM_KEYDOWN && message.wParam == VK_TAB &&
                IsDialogMessageW(hwnd_, &message)) {
                continue;
            }
            if (message.message == WM_KEYDOWN && message.wParam == L'N' &&
                (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
                PostMessageW(hwnd_, WM_COMMAND,
                             MAKEWPARAM(id_nav_new_chat, BN_CLICKED), 0);
                continue;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return static_cast<int>(message.wParam);
    }

private:
    void show_welcome()
    {
        TASKDIALOG_BUTTON buttons[] = {
            {1001, L"Start chatting\nLoad a GGUF model and begin a local "
                   L"conversation."},
            {1002, L"Choose model folders\nSet where NEXUS stores models and "
                   L"downloads first."},
        };
        TASKDIALOGCONFIG config{};
        config.cbSize = sizeof(config);
        config.hwndParent = hwnd_;
        config.hInstance = instance_;
        config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION |
                         TDF_USE_COMMAND_LINKS | TDF_SIZE_TO_CONTENT;
        config.pszWindowTitle = L"NEXUS Hub";
        config.pszMainIcon = TD_INFORMATION_ICON;
        config.pszMainInstruction = L"Run language models on this PC";
        config.pszContent =
            L"NEXUS keeps prompts, conversations, and model files local.\n\n"
            L"Vulkan is used automatically when the GPU can hold the model; "
            L"otherwise NEXUS uses CPU or a hybrid split.\n\n"
            L"Model files are not included.";
        config.pszFooter = L"You can change folders and appearance in "
                           L"Settings at any time.";
        config.pButtons = buttons;
        config.cButtons = static_cast<UINT>(std::size(buttons));
        config.nDefaultButton = 1001;
        int pressed = 0;
        const HRESULT result =
            TaskDialogIndirect(&config, &pressed, nullptr, nullptr);
        settings_.first_run_complete = true;
        std::string error;
        (void)hub::save_settings(settings_, error);
        if (FAILED(result)) {
            MessageBoxW(hwnd_,
                        L"Model files are not included. Import or download a "
                        L"GGUF model, then load it from Chat.",
                        L"Welcome to NEXUS Hub",
                        MB_OK | MB_ICONINFORMATION);
        }
        if (pressed == 1002) {
            show_tab(tab_settings);
        } else {
            show_tab(tab_chat);
            SetFocus(chat_prompt_);
        }
    }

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
        const DWORD tab_style =
            _wcsicmp(class_name, L"STATIC") == 0 ? 0 : WS_TABSTOP;
        HWND control = CreateWindowExW(
            extended_style, class_name, text,
            WS_CHILD | WS_VISIBLE | tab_style | style, 0, 0, 10, 10, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_,
            nullptr);
        if (control != nullptr) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(font_), TRUE);
            if (_wcsicmp(class_name, L"STATIC") == 0) {
                label_surfaces_[control] = 0;
            }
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
        label_surfaces_[label] = 0;
        pages_[static_cast<std::size_t>(page)].push_back(label);
        return label;
    }

    HWND make_section_label(int page, const wchar_t* text, int x, int y,
                            int width)
    {
        HWND label = CreateWindowExW(0, L"STATIC", text,
                                     WS_CHILD | WS_VISIBLE | SS_LEFT, x, y,
                                     width, 18, hwnd_, nullptr, instance_,
                                     nullptr);
        SendMessageW(label, WM_SETFONT,
                     reinterpret_cast<WPARAM>(section_font_), TRUE);
        muted_labels_.push_back(label);
        label_surfaces_[label] = 1;
        pages_[static_cast<std::size_t>(page)].push_back(label);
        return label;
    }

    void create_font()
    {
        HDC dc = GetDC(hwnd_);
        const int height = -MulDiv(10, GetDeviceCaps(dc, LOGPIXELSY), 72);
        const int small_height =
            -MulDiv(9, GetDeviceCaps(dc, LOGPIXELSY), 72);
        const int heading_height =
            -MulDiv(12, GetDeviceCaps(dc, LOGPIXELSY), 72);
        const int title_height =
            -MulDiv(22, GetDeviceCaps(dc, LOGPIXELSY), 72);
        const int section_height =
            -MulDiv(9, GetDeviceCaps(dc, LOGPIXELSY), 72);
        const int mono_height =
            -MulDiv(9, GetDeviceCaps(dc, LOGPIXELSY), 72);
        const int icon_height =
            -MulDiv(12, GetDeviceCaps(dc, LOGPIXELSY), 72);
        ReleaseDC(hwnd_, dc);
        font_ = CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        small_font_ = CreateFontW(
            small_height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        heading_font_ = CreateFontW(
            heading_height, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        title_font_ = CreateFontW(
            title_height, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        section_font_ = CreateFontW(
            section_height, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        mono_font_ = CreateFontW(
            mono_height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
        icon_font_ = CreateFontW(
            icon_height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
            L"Segoe MDL2 Assets");
        surface_brush_ = CreateSolidBrush(g_palette.surface);
        field_brush_ = CreateSolidBrush(g_palette.surface_raised);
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
        for (HFONT* font : {&small_font_, &title_font_, &section_font_,
                            &icon_font_}) {
            if (*font != nullptr) {
                DeleteObject(*font);
                *font = nullptr;
            }
        }
        if (surface_brush_ != nullptr) {
            DeleteObject(surface_brush_);
            surface_brush_ = nullptr;
        }
        if (field_brush_ != nullptr) {
            DeleteObject(field_brush_);
            field_brush_ = nullptr;
        }
        create_font();
        if (tab_ != nullptr) {
            SendMessageW(tab_, WM_SETFONT, reinterpret_cast<WPARAM>(font_),
                         TRUE);
        }
        for (auto& page : pages_) {
            for (HWND control : page) {
                const HFONT control_font =
                    (control == api_info_ || control == models_details_ ||
                     control == hardware_text_ || control == bench_output_)
                        ? mono_font_
                        : font_;
                SendMessageW(control, WM_SETFONT,
                             reinterpret_cast<WPARAM>(control_font), TRUE);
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
        SendMessageW(sidebar_subtitle_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        SendMessageW(sidebar_section_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        SendMessageW(sidebar_footer_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        SendMessageW(sidebar_version_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        SendMessageW(sidebar_toggle_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(icon_font_), TRUE);
        SendMessageW(sidebar_new_chat_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        SendMessageW(sidebar_search_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        SendMessageW(sidebar_recent_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        SendMessageW(sidebar_recent_empty_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        SendMessageW(sidebar_model_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        SendMessageW(header_local_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        for (HWND suggestion : chat_suggest_) {
            SendMessageW(suggestion, WM_SETFONT,
                         reinterpret_cast<WPARAM>(font_), TRUE);
        }
        SendMessageW(page_title_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(title_font_), TRUE);
        SendMessageW(page_subtitle_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        create_row_height_images();
        apply_theme_to_controls();
        format_markdown(chat_transcript_);
        sync_chat_bubbles(true);
        layout();
        RedrawWindow(hwnd_, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }

    LRESULT draw_list_row(NMLVCUSTOMDRAW* draw)
    {
        if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) {
            return CDRF_NOTIFYITEMDRAW;
        }
        if (draw->nmcd.dwDrawStage != CDDS_ITEMPREPAINT) {
            return CDRF_DODEFAULT;
        }
        HWND list = draw->nmcd.hdr.hwndFrom;
        const int row = static_cast<int>(draw->nmcd.dwItemSpec);
        const bool selected =
            (draw->nmcd.uItemState & CDIS_SELECTED) != 0;
        RECT row_rect = draw->nmcd.rc;
        RECT client{};
        GetClientRect(list, &client);
        row_rect.right = client.right;
        HBRUSH fill = CreateSolidBrush(selected ? g_palette.accent_dim
                                                : g_palette.surface);
        FillRect(draw->nmcd.hdc, &row_rect, fill);
        DeleteObject(fill);
        SetBkMode(draw->nmcd.hdc, TRANSPARENT);
        SetTextColor(draw->nmcd.hdc, g_palette.text);
        const HGDIOBJ old_font = SelectObject(draw->nmcd.hdc, font_);
        HWND header = ListView_GetHeader(list);
        const int count =
            header == nullptr ? 0 : Header_GetItemCount(header);
        int left = 0;
        for (int column = 0; column < count; ++column) {
            wchar_t text[512]{};
            LVITEMW item{};
            item.iSubItem = column;
            item.pszText = text;
            item.cchTextMax = static_cast<int>(std::size(text));
            SendMessageW(list, LVM_GETITEMTEXTW,
                         static_cast<WPARAM>(row),
                         reinterpret_cast<LPARAM>(&item));
            const int width = ListView_GetColumnWidth(list, column);
            RECT text_rect{left + ui_px(10), row_rect.top,
                           left + width - ui_px(6), row_rect.bottom};
            DrawTextW(draw->nmcd.hdc, text, -1, &text_rect,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                          DT_END_ELLIPSIS);
            left += width;
        }
        SelectObject(draw->nmcd.hdc, old_font);
        return CDRF_SKIPDEFAULT;
    }

    void draw_list_header(DRAWITEMSTRUCT* item)
    {
        HWND list = reinterpret_cast<HWND>(
            GetWindowLongPtrW(item->hwndItem, GWLP_USERDATA));
        if (list == nullptr) {
            return;
        }
        HBRUSH background = CreateSolidBrush(g_palette.surface_raised);
        FillRect(item->hDC, &item->rcItem, background);
        DeleteObject(background);
        HWND header = ListView_GetHeader(list);
        const int count =
            header == nullptr ? 0 : Header_GetItemCount(header);
        int left = item->rcItem.left;
        SetBkMode(item->hDC, TRANSPARENT);
        SetTextColor(item->hDC, g_palette.muted);
        const HGDIOBJ old_font = SelectObject(item->hDC, font_);
        for (int index = 0; index < count; ++index) {
            wchar_t text[256]{};
            HDITEMW column{};
            column.mask = HDI_TEXT;
            column.pszText = text;
            column.cchTextMax = static_cast<int>(std::size(text));
            SendMessageW(header, HDM_GETITEMW, static_cast<WPARAM>(index),
                         reinterpret_cast<LPARAM>(&column));
            const int width = ListView_GetColumnWidth(list, index);
            RECT cell{left, item->rcItem.top, left + width,
                      item->rcItem.bottom};
            RECT text_rect = cell;
            text_rect.left += ui_px(10);
            text_rect.right -= ui_px(6);
            DrawTextW(item->hDC, text, -1, &text_rect,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                          DT_END_ELLIPSIS);
            RECT separator = cell;
            separator.left = separator.right - 1;
            HBRUSH border = CreateSolidBrush(g_palette.border);
            FillRect(item->hDC, &separator, border);
            DeleteObject(border);
            left += width;
        }
        SelectObject(item->hDC, old_font);
    }

    void create_row_height_images()
    {
        if (row_height_images_ != nullptr) {
            ImageList_Destroy(row_height_images_);
        }
        row_height_images_ =
            ImageList_Create(1, std::max(1, ui_px(30)), ILC_COLOR32, 1, 1);
        if (row_height_images_ == nullptr) {
            return;
        }
        for (HWND list : {models_list_, bench_history_, history_list_}) {
            if (list != nullptr) {
                ListView_SetImageList(list, row_height_images_, LVSIL_SMALL);
            }
        }
    }

    void apply_window_theme()
    {
        BOOL dark = g_dark_theme ? TRUE : FALSE;
        if (FAILED(DwmSetWindowAttribute(hwnd_, 20, &dark, sizeof(dark)))) {
            DwmSetWindowAttribute(hwnd_, 19, &dark, sizeof(dark));
        }
        DWORD corner = 2;
        DwmSetWindowAttribute(hwnd_, 33, &corner, sizeof(corner));
    }

    void apply_theme_to_controls()
    {
        if (auto allow = allow_dark_mode(); allow != nullptr) {
            allow(hwnd_, g_dark_theme ? TRUE : FALSE);
        }
        for (auto& page : pages_) {
            for (HWND control : page) {
                wchar_t class_name[64]{};
                GetClassNameW(control, class_name, 64);
                if (_wcsicmp(class_name, L"BUTTON") == 0) {
                    const LONG button_style =
                        GetWindowLongW(control, GWL_STYLE);
                    const bool checkbox =
                        (button_style & 0x0F) == BS_AUTOCHECKBOX;
                    if (checkbox) {
                        apply_control_theme(control, g_dark_theme);
                    } else {
                        SetWindowTheme(control, L"", L"");
                    }
                } else if (_wcsicmp(class_name, WC_LISTVIEWW) == 0 ||
                           _wcsicmp(class_name, PROGRESS_CLASSW) == 0) {
                    apply_control_theme(control, g_dark_theme);
                } else if (_wcsicmp(class_name, L"COMBOBOX") == 0) {
                    apply_control_theme(control, g_dark_theme);
                    SetWindowTheme(control,
                                   g_dark_theme ? L"DarkMode_CFD" : nullptr,
                                   nullptr);
                    SetWindowPos(control, nullptr, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                     SWP_FRAMECHANGED);
                } else if (_wcsicmp(class_name, L"EDIT") == 0 ||
                           _wcsicmp(class_name, MSFTEDIT_CLASS) == 0) {
                    apply_control_theme(control, g_dark_theme);
                    SetWindowPos(control, nullptr, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                     SWP_FRAMECHANGED);
                }
            }
        }
        for (HWND navigation : nav_) {
            SetWindowTheme(navigation, L"", L"");
        }
        for (HWND button : {sidebar_toggle_, sidebar_new_chat_,
                            chat_attach_, chat_controls_,
                            chat_suggest_[0], chat_suggest_[1],
                            chat_suggest_[2]}) {
            if (button != nullptr) {
                SetWindowTheme(button, L"", L"");
            }
        }
        if (sidebar_search_ != nullptr) {
            apply_control_theme(sidebar_search_, g_dark_theme);
        }
        if (sidebar_recent_ != nullptr) {
            SetWindowTheme(sidebar_recent_, L"", L"");
            InvalidateRect(sidebar_recent_, nullptr, TRUE);
        }
        if (row_height_images_ != nullptr) {
            ListView_SetImageList(models_list_, row_height_images_, LVSIL_SMALL);
            ListView_SetImageList(bench_history_, row_height_images_, LVSIL_SMALL);
            ListView_SetImageList(history_list_, row_height_images_, LVSIL_SMALL);
        }
        const COLORREF surface = g_palette.surface;
        const COLORREF text = g_palette.text;
        for (HWND list : {models_list_, bench_history_, history_list_}) {
            if (list != nullptr) {
                ListView_SetBkColor(list, surface);
                ListView_SetTextBkColor(list, surface);
                ListView_SetTextColor(list, text);
                HWND header = ListView_GetHeader(list);
                if (header != nullptr) {
                    apply_control_theme(header, g_dark_theme);
                    SendMessageW(header, WM_SETFONT,
                                 reinterpret_cast<WPARAM>(font_), TRUE);
                }
            }
        }
        if (download_progress_ != nullptr) {
            SendMessageW(download_progress_, PBM_SETBKCOLOR, 0,
                         static_cast<LPARAM>(g_palette.surface_raised));
            SendMessageW(download_progress_, PBM_SETBARCOLOR, 0,
                         static_cast<LPARAM>(g_palette.accent));
        }
    }

    void apply_theme(bool dark, bool persist)
    {
        set_dark_theme(dark);
        apply_app_theme_mode(g_dark_theme);
        if (background_brush_ != nullptr) {
            DeleteObject(background_brush_);
        }
        if (surface_brush_ != nullptr) {
            DeleteObject(surface_brush_);
        }
        if (field_brush_ != nullptr) {
            DeleteObject(field_brush_);
        }
        if (sidebar_brush_ != nullptr) {
            DeleteObject(sidebar_brush_);
        }
        background_brush_ = CreateSolidBrush(g_palette.background);
        surface_brush_ = CreateSolidBrush(g_palette.surface);
        field_brush_ = CreateSolidBrush(g_palette.surface_raised);
        sidebar_brush_ = CreateSolidBrush(g_palette.sidebar);
        SetClassLongPtrW(hwnd_, GCLP_HBRBACKGROUND,
                         reinterpret_cast<LONG_PTR>(background_brush_));
        apply_window_theme();
        apply_theme_to_controls();
        configure_transcript(chat_transcript_);
        format_markdown(chat_transcript_);
        sync_chat_bubbles(true);
        if (persist) {
            settings_.dark_theme = dark;
        }
        InvalidateRect(hwnd_, nullptr, TRUE);
        RedrawWindow(hwnd_, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }

    void create_sidebar()
    {
        sidebar_brand_ = CreateWindowExW(
            0, L"STATIC", L"NEXUS", WS_CHILD | WS_VISIBLE | SS_LEFT, 64, 20,
            kSidebarWidth - 88, 30, hwnd_, nullptr, instance_, nullptr);
        SendMessageW(sidebar_brand_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(heading_font_), TRUE);
        sidebar_subtitle_ = CreateWindowExW(
            0, L"STATIC", tr(L"Local AI runtime", L"ローカルAIランタイム"),
            WS_CHILD | WS_VISIBLE | SS_LEFT, 24, 48, kSidebarWidth - 48, 20,
            hwnd_, nullptr, instance_, nullptr);
        SendMessageW(sidebar_subtitle_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        sidebar_section_ = CreateWindowExW(
            0, L"STATIC", tr(L"RECENT", L"\u6700\u8FD1"),
            WS_CHILD | WS_VISIBLE | SS_LEFT, 24, 160, kSidebarWidth - 48, 18,
            hwnd_, nullptr, instance_, nullptr);
        SendMessageW(sidebar_section_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(section_font_), TRUE);
        sidebar_recent_ = CreateWindowExW(
            0, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | LBS_NOTIFY |
                LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT |
                WS_VSCROLL,
            12, 184, kSidebarWidth - 24, 100, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id_sidebar_recent)),
            instance_, nullptr);
        SendMessageW(sidebar_recent_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        sidebar_recent_empty_ = CreateWindowExW(
            0, L"STATIC", tr(L"No conversations yet",
                             L"\u4F1A\u8A71\u306F\u307E\u3060\u3042\u308A\u307E\u305B\u3093"),
            WS_CHILD | WS_VISIBLE | SS_LEFT, 24, 192, kSidebarWidth - 48, 18,
            hwnd_, nullptr, instance_, nullptr);
        SendMessageW(sidebar_recent_empty_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        muted_labels_.push_back(sidebar_recent_empty_);
        label_surfaces_[sidebar_recent_empty_] = 2;
        sidebar_toggle_ = CreateWindowExW(
            0, L"BUTTON", L"\x2039", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                     BS_OWNERDRAW,
            kSidebarWidth - 46, 20, 28, 28, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id_nav_toggle)),
            instance_, nullptr);
        SendMessageW(sidebar_toggle_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(icon_font_), TRUE);

        sidebar_new_chat_ = CreateWindowExW(
            0, L"BUTTON", tr(L"+  New chat", L"\uFF0B  \u65B0\u898F\u30C1\u30E3\u30C3\u30C8"),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 16, 76,
            kSidebarWidth - 32, 40, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id_nav_new_chat)),
            instance_, nullptr);
        SendMessageW(sidebar_new_chat_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);

        sidebar_search_ = CreateWindowExW(
            0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                  ES_AUTOHSCROLL,
            16, 128, kSidebarWidth - 32, 34, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id_sidebar_search)),
            instance_, nullptr);
        SendMessageW(sidebar_search_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        SendMessageW(sidebar_search_, EM_SETCUEBANNER, TRUE,
                     reinterpret_cast<LPARAM>(
                         tr(L"Search chats", L"会話を検索")));

        sidebar_model_ = CreateWindowExW(
            0, L"STATIC", tr(L"No model loaded", L"モデル未ロード"),
            WS_CHILD | WS_VISIBLE | SS_LEFT | SS_ENDELLIPSIS, 16, 0,
            kSidebarWidth - 32, 20, hwnd_, nullptr, instance_, nullptr);
        SendMessageW(sidebar_model_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        muted_labels_.push_back(sidebar_model_);

        for (int order = 0; order < kTabCount; ++order) {
            const int tab = kNavOrder[order];
            nav_[static_cast<std::size_t>(tab)] = CreateWindowExW(
                0, L"BUTTON", tab_label(tab),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 12,
                112 + order * 46, kSidebarWidth - 24, 40, hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(
                    nav_id_for_tab(tab))),
                instance_, nullptr);
            SendMessageW(nav_[static_cast<std::size_t>(tab)], WM_SETFONT,
                         reinterpret_cast<WPARAM>(font_), TRUE);
        }

        nav_tooltip_ = CreateWindowExW(
            WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
            WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT,
            CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd_, nullptr,
            instance_, nullptr);
        if (nav_tooltip_ != nullptr) {
            SetWindowPos(nav_tooltip_, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            SendMessageW(nav_tooltip_, TTM_SETMAXTIPWIDTH, 0, ui_px(420));
            for (int order = 0; order < kTabCount; ++order) {
                const int tab = kNavOrder[order];
                nav_tooltips_[static_cast<std::size_t>(tab)] =
                    tab_label(tab);
                TTTOOLINFOW tool{};
                tool.cbSize = sizeof(tool);
                tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
                tool.hwnd = hwnd_;
                tool.uId = reinterpret_cast<UINT_PTR>(
                    nav_[static_cast<std::size_t>(tab)]);
                tool.lpszText =
                    nav_tooltips_[static_cast<std::size_t>(tab)].data();
                SendMessageW(nav_tooltip_, TTM_ADDTOOLW, 0,
                             reinterpret_cast<LPARAM>(&tool));
            }
            nav_toggle_tooltip_ =
                tr(L"Collapse sidebar", L"サイドバーを縮小");
            TTTOOLINFOW toggle{};
            toggle.cbSize = sizeof(toggle);
            toggle.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
            toggle.hwnd = hwnd_;
            toggle.uId = reinterpret_cast<UINT_PTR>(sidebar_toggle_);
            toggle.lpszText = nav_toggle_tooltip_.data();
            SendMessageW(nav_tooltip_, TTM_ADDTOOLW, 0,
                         reinterpret_cast<LPARAM>(&toggle));

            const auto add_tip = [&](HWND control, const wchar_t* text) {
                if (control == nullptr) {
                    return;
                }
                TTTOOLINFOW tip{};
                tip.cbSize = sizeof(tip);
                tip.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
                tip.hwnd = hwnd_;
                tip.uId = reinterpret_cast<UINT_PTR>(control);
                tip.lpszText = const_cast<wchar_t*>(text);
                SendMessageW(nav_tooltip_, TTM_ADDTOOLW, 0,
                             reinterpret_cast<LPARAM>(&tip));
            };
            add_tip(sidebar_new_chat_,
                    tr(L"New chat  (Ctrl+N)", L"新規チャット  (Ctrl+N)"));
            add_tip(sidebar_search_,
                    tr(L"Search conversations", L"会話を検索"));
            add_tip(chat_attach_,
                    tr(L"Attach a text file", L"テキストファイルを添付"));
            add_tip(chat_controls_,
                    tr(L"Generation settings", L"生成設定"));
            add_tip(chat_clear_,
                    tr(L"Clear conversation", L"会話をクリア"));
            add_tip(chat_save_,
                    tr(L"Save conversation", L"会話を保存"));
        }

        sidebar_footer_ = CreateWindowExW(
            0, L"STATIC", tr(L"LOCAL RUNTIME", L"ローカルランタイム"),
            WS_CHILD | WS_VISIBLE | SS_LEFT, 24, 0, kSidebarWidth - 48, 18,
            hwnd_, nullptr, instance_, nullptr);
        SendMessageW(sidebar_footer_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        sidebar_version_ = CreateWindowExW(
            0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT, 24, 0,
            kSidebarWidth - 48, 18, hwnd_, nullptr, instance_, nullptr);
        SendMessageW(sidebar_version_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        SetWindowTextW(
            sidebar_version_,
            (L"v" + widen(std::string(runtime::kVersionString)) + L"  •  CPU/GPU")
                .c_str());

        page_title_ = CreateWindowExW(
            0, L"STATIC", tr(L"Chat", L"チャット"),
            WS_CHILD | WS_VISIBLE | SS_LEFT | SS_ENDELLIPSIS, 0, 0, 400, 34,
            hwnd_, nullptr, instance_, nullptr);
        SendMessageW(page_title_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(title_font_), TRUE);
        page_subtitle_ = CreateWindowExW(
            0, L"STATIC",
            tr(L"Run a model locally and keep the conversation on this PC.",
               L"モデルをローカルで実行し、会話をこのPC内に保ちます。"),
            WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 720, 22, hwnd_, nullptr,
            instance_, nullptr);
        SendMessageW(page_subtitle_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        header_local_ = CreateWindowExW(
            0, L"STATIC", tr(L"\x25CF  Local only", L"\x25CF  ローカルのみ"),
            WS_CHILD | WS_VISIBLE | SS_RIGHT, 0, 0, 160, 22, hwnd_, nullptr,
            instance_, nullptr);
        SendMessageW(header_local_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        status_colors_[header_local_] = g_palette.accent_alt;
        for (HWND label : {sidebar_brand_, sidebar_subtitle_, sidebar_section_,
                           sidebar_footer_, sidebar_version_, sidebar_model_,
                           header_local_}) {
            label_surfaces_[label] = 2;
        }
        label_surfaces_[header_local_] = 1;
        label_surfaces_[page_title_] = 1;
        label_surfaces_[page_subtitle_] = 1;
        label_surfaces_[models_status_] = 1;
        label_surfaces_[history_status_] = 1;

        for (HWND control :
             {models_details_, hardware_text_, bench_output_, api_info_}) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(mono_font_), TRUE);
        }
        create_row_height_images();
        apply_theme_to_controls();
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
        const wchar_t* titles[kTabCount] = {
            tab_label(0), tab_label(1), tab_label(2), tab_label(3),
            tab_label(4), tab_label(5), tab_label(6), tab_label(7),
            tab_label(8), tab_label(9), tab_label(10)};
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
        create_api_controls();
        create_dashboard_controls();
        create_logs_controls();
        create_about_controls();
        create_tools_controls();
    }

    static bool ime_is_composing(HWND window)
    {
        HIMC context = ImmGetContext(window);
        if (context == nullptr) {
            return false;
        }
        const LONG length =
            ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
        ImmReleaseContext(window, context);
        return length > 0;
    }

    static std::wstring trim_prompt(std::wstring value)
    {
        const auto is_space = [](wchar_t character) {
            return iswspace(character) != 0;
        };
        while (!value.empty() && is_space(value.back())) {
            value.pop_back();
        }
        std::size_t start = 0;
        while (start < value.size() && is_space(value[start])) {
            ++start;
        }
        return value.substr(start);
    }

    static LRESULT CALLBACK prompt_subclass(HWND window, UINT message,
                                             WPARAM wparam, LPARAM lparam,
                                             UINT_PTR subclass_id,
                                             DWORD_PTR reference)
    {
        (void)subclass_id;
        auto* app = reinterpret_cast<HubApp*>(reference);
        if (message == WM_KEYDOWN && app != nullptr) {
            if (wparam == VK_PROCESSKEY || ime_is_composing(window)) {
                return DefSubclassProc(window, message, wparam, lparam);
            }
            if (wparam == VK_RETURN) {
                if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) {
                    return DefSubclassProc(window, message, wparam, lparam);
                }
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

    static LRESULT CALLBACK checkbox_subclass(HWND window, UINT message,
                                              WPARAM wparam, LPARAM lparam,
                                              UINT_PTR subclass_id,
                                              DWORD_PTR reference)
    {
        (void)subclass_id;
        (void)reference;
        if (message == BM_SETCHECK) {
            const bool checked = wparam == BST_CHECKED;
            SetPropW(window, L"NEXUS_CHECKBOX",
                     reinterpret_cast<HANDLE>(checked ? 1 : 0));
            InvalidateRect(window, nullptr, TRUE);
            return 0;
        }
        if (message == BM_GETCHECK) {
            return GetPropW(window, L"NEXUS_CHECKBOX") != nullptr
                       ? BST_CHECKED
                       : BST_UNCHECKED;
        }
        if (message == WM_NCDESTROY) {
            RemovePropW(window, L"NEXUS_CHECKBOX");
        }
        return DefSubclassProc(window, message, wparam, lparam);
    }

    static LRESULT CALLBACK prompt_hint_subclass(HWND window, UINT message,
                                                 WPARAM wparam, LPARAM lparam,
                                                 UINT_PTR subclass_id,
                                                 DWORD_PTR reference)
    {
        (void)subclass_id;
        (void)reference;
        if (message == WM_NCHITTEST) {
            return HTTRANSPARENT;
        }
        return DefSubclassProc(window, message, wparam, lparam);
    }

    struct ParsedChatMessage {
        int role = 2;
        bool error = false;
        std::wstring text;
    };

    std::vector<ParsedChatMessage> parse_chat_text(
        const std::wstring& raw) const
    {
        std::vector<ParsedChatMessage> messages;
        ParsedChatMessage current;
        bool has_current = false;
        bool code_block = false;
        const auto flush = [&]() {
            while (!current.text.empty() &&
                   (current.text.back() == L'\n' ||
                    current.text.back() == L'\r')) {
                current.text.pop_back();
            }
            if (!current.text.empty()) {
                messages.push_back(current);
            }
            current = {};
            has_current = false;
        };
        std::size_t position = 0;
        while (position <= raw.size()) {
            const std::size_t next = raw.find(L'\n', position);
            std::wstring line = raw.substr(
                position, next == std::wstring::npos
                              ? std::wstring::npos
                              : next - position);
            if (!line.empty() && line.back() == L'\r') {
                line.pop_back();
            }
            const bool fence = line.rfind(L"```", 0) == 0;
            if (fence) {
                code_block = !code_block;
            }
            if (!code_block &&
                (line.rfind(L"Loaded ", 0) == 0 ||
                 line.rfind(L"finish: ", 0) == 0 ||
                 line.rfind(L"TTFT: ", 0) == 0 ||
                 line.rfind(L"prompt: ", 0) == 0 ||
                 line.rfind(L"cache: ", 0) == 0)) {
                if (next == std::wstring::npos) {
                    break;
                }
                position = next + 1;
                continue;
            }
            if (!code_block && line.rfind(L"You: ", 0) == 0) {
                flush();
                current.role = 0;
                current.text = line.substr(5);
                has_current = true;
            } else if (!code_block &&
                       line.rfind(L"NEXUS: ", 0) == 0) {
                flush();
                current.role = 1;
                current.text = line.substr(7);
                has_current = true;
            } else if (!code_block &&
                       line.rfind(L"Assistant: ", 0) == 0) {
                flush();
                current.role = 1;
                current.text = line.substr(11);
                has_current = true;
            } else {
                if (!has_current) {
                    current.role = 2;
                    current.text = line;
                    has_current = true;
                } else {
                    if (!current.text.empty()) {
                        current.text.push_back(L'\n');
                    }
                    current.text += line;
                }
                if (line.rfind(L"[error]", 0) == 0 ||
                    line.rfind(L"[tool error]", 0) == 0) {
                    current.error = true;
                }
            }
            if (next == std::wstring::npos) {
                break;
            }
            position = next + 1;
        }
        flush();
        return messages;
    }

    static LRESULT CALLBACK bubble_subclass(HWND window, UINT message,
                                            WPARAM wparam, LPARAM lparam,
                                            UINT_PTR subclass_id,
                                            DWORD_PTR reference)
    {
        (void)subclass_id;
        (void)reference;
        if (message == WM_MOUSEWHEEL) {
            SendMessageW(GetParent(window), WM_MOUSEWHEEL, wparam,
                         lparam);
            return 0;
        }
        return DefSubclassProc(window, message, wparam, lparam);
    }

    static LRESULT CALLBACK chat_scroll_subclass(
        HWND window, UINT message, WPARAM wparam, LPARAM lparam,
        UINT_PTR subclass_id, DWORD_PTR reference)
    {
        (void)subclass_id;
        auto* app = reinterpret_cast<HubApp*>(reference);
        if (app == nullptr) {
            return DefSubclassProc(window, message, wparam, lparam);
        }
        switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            app->paint_chat_scroll(window);
            return 0;
        case WM_MOUSEWHEEL: {
            const int delta = GET_WHEEL_DELTA_WPARAM(wparam);
            app->scroll_chat_by(-(delta / WHEEL_DELTA) * 72);
            return 0;
        }
        case WM_KEYDOWN:
            if (wparam == VK_PRIOR) {
                app->scroll_chat_by(-600);
                return 0;
            }
            if (wparam == VK_NEXT) {
                app->scroll_chat_by(600);
                return 0;
            }
            if (wparam == VK_HOME) {
                app->scroll_chat_by(-1000000);
                return 0;
            }
            if (wparam == VK_END) {
                app->scroll_chat_by(1000000);
                return 0;
            }
            break;
        case WM_LBUTTONDOWN: {
            const POINT point{static_cast<short>(LOWORD(lparam)),
                              static_cast<short>(HIWORD(lparam))};
            if (app->chat_attach_menu_open_ &&
                PtInRect(&app->chat_attach_menu_rect_, point)) {
                const int row =
                    (point.y - app->chat_attach_menu_rect_.top -
                     ui_px(5)) /
                    std::max(1, ui_px(30));
                app->select_chat_attach_menu_row(row);
                return 0;
            }
            if (app->chat_model_menu_open_ &&
                PtInRect(&app->chat_model_menu_rect_, point)) {
                const int row =
                    (point.y - app->chat_model_menu_rect_.top -
                     ui_px(35)) /
                    std::max(1, ui_px(30));
                app->select_chat_model_menu_row(row);
                return 0;
            }
            app->show_chat_model_menu(false);
            app->show_chat_attach_menu(false);
            SetFocus(window);
            return 0;
        }
        case WM_MOUSEMOVE: {
            const POINT point{static_cast<short>(LOWORD(lparam)),
                              static_cast<short>(HIWORD(lparam))};
            if (app->chat_attach_menu_open_) {
                int next = -1;
                if (PtInRect(&app->chat_attach_menu_rect_, point)) {
                    next = (point.y - app->chat_attach_menu_rect_.top -
                            ui_px(5)) /
                           std::max(1, ui_px(30));
                }
                if (next != app->chat_attach_menu_hover_) {
                    app->chat_attach_menu_hover_ = next;
                    InvalidateRect(window, nullptr, FALSE);
                }
            }
            if (app->chat_model_menu_open_) {
                int next = -1;
                if (PtInRect(&app->chat_model_menu_rect_, point)) {
                    next = (point.y - app->chat_model_menu_rect_.top -
                            ui_px(35)) /
                           std::max(1, ui_px(30));
                }
                if (next != app->chat_model_menu_hover_) {
                    app->chat_model_menu_hover_ = next;
                    InvalidateRect(window, nullptr, FALSE);
                }
            }
            break;
        }
        case WM_CHAR:
            if (app->chat_model_menu_open_) {
                if (wparam == VK_ESCAPE) {
                    app->show_chat_model_menu(false);
                    return 0;
                }
                if (wparam == VK_BACK) {
                    if (!app->chat_model_search_.empty()) {
                        app->chat_model_search_.pop_back();
                        app->refresh_chat_model_menu();
                    }
                    return 0;
                }
                if (wparam >= 32 && wparam != 127) {
                    app->chat_model_search_.push_back(
                        static_cast<wchar_t>(wparam));
                    app->refresh_chat_model_menu();
                    return 0;
                }
                return 0;
            }
            break;
        default:
            break;
        }
        return DefSubclassProc(window, message, wparam, lparam);
    }

    HWND create_bubble_editor(const ChatBubble& bubble)
    {
        const wchar_t* class_name =
            g_rich_edit20_loaded ? L"RICHEDIT20W" : L"EDIT";
        HWND editor = CreateWindowExW(
            0, class_name, L"",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY |
                ES_NOHIDESEL,
            0, 0, 20, 20, chat_scroll_, nullptr, instance_, nullptr);
        if (editor == nullptr) {
            return nullptr;
        }
        SendMessageW(editor, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        SendMessageW(editor, EM_SETBKGNDCOLOR, 0,
                     static_cast<LPARAM>(bubble.user
                                             ? g_palette.accent_dim
                                             : g_palette.background));
        const int inset = bubble.user ? 12 : 0;
        SendMessageW(editor, EM_SETMARGINS,
                     EC_LEFTMARGIN | EC_RIGHTMARGIN,
                     MAKELPARAM(ui_px(inset), ui_px(inset)));
        SetWindowSubclass(editor, bubble_subclass, 6,
                          reinterpret_cast<DWORD_PTR>(this));
        return editor;
    }

    void set_bubble_text(ChatBubble& bubble, bool streaming)
    {
        if (bubble.editor == nullptr) {
            return;
        }
        set_window_text(bubble.editor, bubble.text);
        if (!g_rich_edit20_loaded) {
            return;
        }
        set_transcript_base_format(bubble.editor);
        if (!streaming || bubble.user) {
            format_markdown(bubble.editor);
        }
        CHARFORMAT2W colour{};
        colour.cbSize = sizeof(colour);
        colour.dwMask = CFM_COLOR;
        if (bubble.error) {
            colour.crTextColor = g_palette.danger;
            SendMessageW(bubble.editor, EM_SETCHARFORMAT, SCF_ALL,
                         reinterpret_cast<LPARAM>(&colour));
        } else if (bubble.role == 2) {
            colour.crTextColor = g_palette.muted;
            SendMessageW(bubble.editor, EM_SETCHARFORMAT, SCF_ALL,
                         reinterpret_cast<LPARAM>(&colour));
        } else if (!bubble.user && !bubble.header) {
            colour.crTextColor = g_palette.text;
            SendMessageW(bubble.editor, EM_SETCHARFORMAT, SCF_ALL,
                         reinterpret_cast<LPARAM>(&colour));
        }
    }

    int measure_bubble_height(HWND editor, int width, bool user) const
    {
        if (editor == nullptr) {
            return 24;
        }
        const int content_width = std::max(40, width - (user ? 24 : 8));
        HDC dc = GetDC(editor);
        if (dc == nullptr) {
            return 26;
        }
        const std::wstring text = get_window_text(editor);
        RECT rc{0, 0, content_width, 0};
        const HGDIOBJ old_font = SelectObject(dc, font_);
        DrawTextW(dc, text.c_str(), -1, &rc,
                  DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX |
                      DT_EDITCONTROL);
        SelectObject(dc, old_font);
        ReleaseDC(editor, dc);
        return std::max(26, static_cast<int>(rc.bottom - rc.top) +
                                (user ? 26 : 10));
    }

    int measure_user_width(const std::wstring& text, int maximum) const
    {
        HDC dc = GetDC(chat_scroll_);
        if (dc == nullptr) {
            return 180;
        }
        const HGDIOBJ old_font = SelectObject(dc, font_);
        int widest = 0;
        std::size_t start = 0;
        while (start <= text.size()) {
            const std::size_t next = text.find(L'\n', start);
            const std::wstring line = text.substr(
                start, next == std::wstring::npos
                           ? std::wstring::npos
                           : next - start);
            SIZE size{};
            if (!line.empty()) {
                GetTextExtentPoint32W(
                    dc, line.c_str(), static_cast<int>(line.size()),
                    &size);
                widest = std::max(widest, static_cast<int>(size.cx));
            }
            if (next == std::wstring::npos) {
                break;
            }
            start = next + 1;
        }
        SelectObject(dc, old_font);
        ReleaseDC(chat_scroll_, dc);
        return std::clamp(widest + 52, 140, maximum);
    }

    void destroy_chat_bubbles()
    {
        for (ChatBubble& bubble : chat_bubbles_) {
            if (bubble.editor != nullptr) {
                DestroyWindow(bubble.editor);
                bubble.editor = nullptr;
            }
        }
        chat_bubbles_.clear();
        chat_content_height_ = 0;
        chat_scroll_offset_ = 0;
        chat_synced_text_.clear();
    }

    void sync_chat_bubbles(bool rebuild = false,
                           bool reset_scroll = false)
    {
        if (chat_scroll_ == nullptr || chat_transcript_ == nullptr) {
            return;
        }
        const std::wstring raw = get_window_text(chat_transcript_);
        if (!rebuild && raw == chat_synced_text_) {
            return;
        }
        const auto messages = parse_chat_text(raw);
        const bool structure_changed =
            messages.size() != chat_bubbles_.size();
        const bool streaming = chat_generating_;
        if (rebuild || structure_changed) {
            for (ChatBubble& bubble : chat_bubbles_) {
                if (bubble.editor != nullptr) {
                    DestroyWindow(bubble.editor);
                }
            }
            chat_bubbles_.clear();
            bool previous_assistant = false;
            for (std::size_t index = 0; index < messages.size();
                 ++index) {
                ChatBubble bubble;
                const ParsedChatMessage& message = messages[index];
                bubble.role = message.role;
                bubble.user = message.role == 0;
                bubble.error = message.error;
                bubble.header =
                    message.role == 1 && !previous_assistant;
                bubble.text = message.text;
                bubble.editor = create_bubble_editor(bubble);
                set_bubble_text(
                    bubble, streaming && index + 1 == messages.size() &&
                                message.role == 1);
                chat_bubbles_.push_back(std::move(bubble));
                previous_assistant = message.role == 1;
            }
        } else {
            bool previous_assistant = false;
            for (std::size_t index = 0; index < messages.size();
                 ++index) {
                ChatBubble& bubble = chat_bubbles_[index];
                const ParsedChatMessage& message = messages[index];
                bubble.role = message.role;
                bubble.user = message.role == 0;
                bubble.error = message.error;
                bubble.header =
                    message.role == 1 && !previous_assistant;
                if (bubble.text != message.text) {
                    bubble.text = message.text;
                    set_bubble_text(
                        bubble, streaming &&
                                    index + 1 == messages.size() &&
                                    message.role == 1);
                }
                previous_assistant = message.role == 1;
            }
        }
        chat_synced_text_ = raw;
        if (structure_changed) {
            chat_auto_scroll_ = true;
        }
        layout_chat_bubbles(reset_scroll || structure_changed);
    }

    void position_chat_bubbles()
    {
        if (chat_scroll_ == nullptr) {
            return;
        }
        RECT client{};
        GetClientRect(chat_scroll_, &client);
        for (ChatBubble& bubble : chat_bubbles_) {
            if (bubble.editor == nullptr) {
                continue;
            }
            const int x = bubble.rect.left;
            const int y = bubble.rect.top - chat_scroll_offset_;
            const int width = bubble.rect.right - bubble.rect.left;
            const int height = bubble.height;
            MoveWindow(bubble.editor, x, y, width, height, TRUE);
            const bool visible =
                y + height > 0 && y < client.bottom;
            ShowWindow(bubble.editor,
                       visible ? SW_SHOW : SW_HIDE);
            if (bubble.user) {
                HRGN region = CreateRoundRectRgn(
                    0, 0, width + 1, height + 1, ui_px(14),
                    ui_px(14));
                SetWindowRgn(bubble.editor, region, TRUE);
            } else {
                SetWindowRgn(bubble.editor, nullptr, TRUE);
            }
            if (g_rich_edit20_loaded && visible) {
                RECT format_rect = bubble.user
                                       ? RECT{ui_px(12), ui_px(8),
                                              width - ui_px(12),
                                              height - ui_px(8)}
                                       : RECT{0, 0, width, height};
                SendMessageW(bubble.editor, EM_SETRECT, 0,
                             reinterpret_cast<LPARAM>(&format_rect));
            }
        }
        InvalidateRect(chat_scroll_, nullptr, FALSE);
    }

    void layout_chat_bubbles(bool reset_scroll = false)
    {
        if (chat_scroll_ == nullptr) {
            return;
        }
        RECT client{};
        GetClientRect(chat_scroll_, &client);
        const int viewport_width =
            std::max(160, static_cast<int>(client.right) - 10);
        const int maximum_user = std::min(620, (viewport_width * 72) / 100);
        const int maximum_assistant =
            std::min(780, viewport_width - 40);
        int y = 6;
        bool previous_assistant = false;
        for (std::size_t index = 0; index < chat_bubbles_.size();
             ++index) {
            ChatBubble& bubble = chat_bubbles_[index];
            if (index > 0) {
                y += bubble.user ? 18
                                 : (bubble.header ? 24 : 10);
            }
            if (bubble.header) {
                y += 22;
            }
            int width = maximum_assistant;
            int x = 0;
            if (bubble.user) {
                width = measure_user_width(bubble.text, maximum_user);
                x = std::max(0, viewport_width - width);
            }
            const int height = measure_bubble_height(
                bubble.editor, width, bubble.user);
            bubble.rect = {x, y, x + width, y + height};
            bubble.height = height;
            y += height;
            previous_assistant = !bubble.user;
        }
        chat_content_height_ = y + (chat_generating_ ? 26 : 0);
        const int maximum_scroll =
            std::max(0, chat_content_height_ -
                            static_cast<int>(client.bottom));
        if (reset_scroll || chat_auto_scroll_) {
            chat_scroll_offset_ = maximum_scroll;
        } else {
            chat_scroll_offset_ =
                std::clamp(chat_scroll_offset_, 0, maximum_scroll);
        }
        chat_auto_scroll_ =
            chat_scroll_offset_ >= maximum_scroll;
        position_chat_bubbles();
        (void)previous_assistant;
    }

    void scroll_chat_by(int delta)
    {
        if (chat_scroll_ == nullptr) {
            return;
        }
        RECT client{};
        GetClientRect(chat_scroll_, &client);
        const int maximum_scroll =
            std::max(0, chat_content_height_ -
                            static_cast<int>(client.bottom));
        chat_scroll_offset_ = std::clamp(
            chat_scroll_offset_ + delta, 0, maximum_scroll);
        chat_auto_scroll_ =
            chat_scroll_offset_ >= maximum_scroll;
        position_chat_bubbles();
    }

    void paint_chat_scroll(HWND window)
    {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        RECT client{};
        GetClientRect(window, &client);
        FillRect(dc, &client, background_brush_);
        SetBkMode(dc, TRANSPARENT);
        for (const ChatBubble& bubble : chat_bubbles_) {
            if (!bubble.header) {
                continue;
            }
            const int top = bubble.rect.top - chat_scroll_offset_ - 22;
            if (top + 22 <= 0 || top >= client.bottom) {
                continue;
            }
            if (icon_small_ != nullptr) {
                DrawIconEx(dc, bubble.rect.left, top, icon_small_,
                           ui_px(16), ui_px(16), 0, nullptr, DI_NORMAL);
            } else {
                RECT logo{bubble.rect.left, top,
                          bubble.rect.left + ui_px(16),
                          top + ui_px(16)};
                HBRUSH logo_brush =
                    CreateSolidBrush(g_palette.accent);
                FillRect(dc, &logo, logo_brush);
                DeleteObject(logo_brush);
                RECT letter = logo;
                const HGDIOBJ old_font =
                    SelectObject(dc, small_font_);
                SetTextColor(dc, RGB(255, 255, 255));
                DrawTextW(dc, L"N", -1, &letter,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE |
                              DT_NOPREFIX);
                SelectObject(dc, old_font);
            }
            RECT label{bubble.rect.left + ui_px(22), top,
                       bubble.rect.left + ui_px(160),
                       top + ui_px(20)};
            const HGDIOBJ old_font = SelectObject(dc, small_font_);
            SetTextColor(dc, g_palette.muted);
            DrawTextW(dc, L"NEXUS", -1, &label,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                          DT_NOPREFIX);
            SelectObject(dc, old_font);
        }
        if (chat_generating_) {
            const int top =
                chat_content_height_ - chat_scroll_offset_ - 22;
            if (top + 22 > 0 && top < client.bottom) {
                RECT label{0, top, client.right - ui_px(14),
                           top + ui_px(20)};
                const HGDIOBJ old_font =
                    SelectObject(dc, small_font_);
                SetTextColor(dc, g_palette.muted);
                DrawTextW(dc, tr(L"NEXUS is generating...",
                                 L"NEXUS\u304C\u751F\u6210\u4E2D..."),
                          -1, &label,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_NOPREFIX);
                SelectObject(dc, old_font);
            }
        }
        if (chat_model_menu_open_) {
            draw_chat_model_menu(dc);
        }
        if (chat_attach_menu_open_) {
            draw_chat_attach_menu(dc);
        }
        if (chat_content_height_ >
            static_cast<int>(client.bottom)) {
            const int track_width = ui_px(3);
            const int x = client.right - track_width - ui_px(2);
            RECT track{x, 0, x + track_width, client.bottom};
            HBRUSH track_brush = CreateSolidBrush(g_palette.surface);
            FillRect(dc, &track, track_brush);
            DeleteObject(track_brush);
            const int thumb_height = std::max(
                ui_px(24),
                MulDiv(static_cast<int>(client.bottom),
                       static_cast<int>(client.bottom),
                       chat_content_height_));
            const int travel =
                std::max(0, static_cast<int>(client.bottom) - thumb_height);
            const int thumb_top =
                chat_content_height_ > static_cast<int>(client.bottom)
                    ? MulDiv(chat_scroll_offset_, travel,
                             chat_content_height_ -
                                 static_cast<int>(client.bottom))
                    : 0;
            RECT thumb{x, thumb_top, x + track_width,
                       thumb_top + thumb_height};
            HBRUSH thumb_brush =
                CreateSolidBrush(g_palette.accent_dim);
            FillRect(dc, &thumb, thumb_brush);
            DeleteObject(thumb_brush);
        }
        EndPaint(window, &paint);
    }

    void append_chat_text(const std::wstring& text)
    {
        append_text(chat_transcript_, text);
        sync_chat_bubbles();
    }

    void create_chat_controls()
    {
        constexpr int page = tab_chat;
        chat_section_model_ = make_section_label(
            page, tr(L"MODEL && RUNTIME", L"モデルとランタイム"), 0, 0, 300);
        label_surfaces_[chat_section_model_] = 0;
        chat_label_model_ =
            make_label(page, tr(L"Model", L"モデル"), 0, 0, 100);
        chat_model_ = make_control(page, L"COMBOBOX", L"",
                                   CBS_DROPDOWNLIST | WS_VSCROLL,
                                   id_chat_model);
        SetWindowLongW(chat_model_, GWL_STYLE,
                       GetWindowLongW(chat_model_, GWL_STYLE) &
                           ~WS_TABSTOP);
        chat_model_button_ = make_control(
            page, L"BUTTON", tr(L"No model", L"\u30E2\u30C7\u30EB\u306A\u3057"),
            BS_OWNERDRAW, id_chat_model_button);
        chat_model_filter_ = make_control(
            page, L"EDIT", L"", ES_AUTOHSCROLL, id_chat_model_filter,
            0);
        SendMessageW(chat_model_filter_, EM_SETCUEBANNER, TRUE,
                     reinterpret_cast<LPARAM>(
                         L"Search models by name, family, or quantization"));
        chat_browse_ = make_control(
            page, L"BUTTON", tr(L"Browse", L"参照"),
            BS_OWNERDRAW, id_chat_browse);
        chat_load_ = make_control(page, L"BUTTON",
                                  tr(L"Load", L"ロード"),
                                  BS_OWNERDRAW, id_chat_load);
        chat_label_backend_ =
            make_label(page, tr(L"Backend", L"バックエンド"), 0, 0, 100);
        chat_backend_ = make_control(page, L"COMBOBOX", L"",
                                     CBS_DROPDOWNLIST | WS_VSCROLL,
                                     id_chat_backend);
        SendMessageW(chat_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(
                         tr(L"Auto (GPU if it fits)",
                            L"自動（GPU優先）")));
        SendMessageW(chat_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"CPU only", L"CPUのみ")));
        SendMessageW(chat_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(
                         tr(L"Vulkan (require GPU)",
                            L"Vulkan（GPU必須）")));
        SendMessageW(chat_backend_, CB_SETCURSEL, 0, 0);

        chat_label_gpu_ = make_label(
            page, tr(L"GPU layers (0=auto)", L"GPUレイヤー（0=自動）"),
            0, 0, 140);
        chat_gpu_layers_ = make_control(page, L"EDIT", L"0",
                                        ES_AUTOHSCROLL, id_chat_gpu_layers,
                                        0);
        chat_label_threads_ =
            make_label(page, tr(L"Threads", L"スレッド"), 0, 0, 70);
        chat_threads_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                     id_chat_threads, 0);
        chat_label_context_ = make_label(
            page, tr(L"Context (0=model)", L"コンテキスト"),
            0, 0, 130);
        chat_context_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                     id_chat_context, 0);
        chat_label_temperature_ = make_label(
            page, tr(L"Temperature", L"温度"), 0, 0, 90);
        chat_temperature_ = make_control(page, L"EDIT", L"0.0",
                                         ES_AUTOHSCROLL, id_chat_temperature,
                                         0);
        chat_label_top_p_ = make_label(page, tr(L"Top-p", L"Top-p"), 0, 0, 60);
        chat_top_p_ = make_control(page, L"EDIT", L"1.0", ES_AUTOHSCROLL,
                                   id_chat_top_p, 0);
        chat_label_max_tokens_ =
            make_label(page, tr(L"Max tokens", L"最大トークン"), 0, 0, 90);
        chat_max_tokens_ = make_control(page, L"EDIT", L"256",
                                        ES_AUTOHSCROLL, id_chat_max_tokens,
                                        0);
        chat_label_seed_ =
            make_label(page, tr(L"Seed", L"シード"), 0, 0, 50);
        chat_seed_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                  id_chat_seed, 0);

        chat_label_template_ =
            make_label(page, tr(L"Template", L"テンプレート"), 0, 0, 70);
        chat_template_ = make_control(page, L"COMBOBOX", L"",
                                      CBS_DROPDOWNLIST | WS_VSCROLL,
                                      id_chat_template);
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"Raw", L"Raw")));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(
                         tr(L"Auto (model default)",
                            L"自動（モデル既定）")));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Mistral"));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"ChatML"));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Llama 3"));
        SendMessageW(chat_template_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Gemma"));
        SendMessageW(chat_template_, CB_SETCURSEL, 1, 0);
        chat_section_generation_ =
            make_section_label(page, tr(L"GENERATION", L"生成設定"), 0, 0, 300);
        label_surfaces_[chat_section_generation_] = 0;
        chat_label_system_ =
            make_label(page, tr(L"System", L"システム"), 0, 0, 60);
        chat_system_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
            id_chat_system, 0);

        chat_section_conversation_ = make_section_label(
            page, tr(L"CONVERSATION", L"会話"), 0, 0, 300);
        label_surfaces_[chat_section_conversation_] = 0;
        chat_transcript_ = make_control(
            page, g_rich_edit_loaded ? MSFTEDIT_CLASS : L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL |
                ES_NOHIDESEL,
            id_chat_transcript);
        configure_transcript(chat_transcript_);
        chat_scroll_ = make_control(
            page, L"STATIC", L"",
            WS_CLIPCHILDREN | SS_NOTIFY, id_chat_scroll);
        SendMessageW(chat_scroll_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        SetWindowSubclass(chat_scroll_, chat_scroll_subclass, 4,
                          reinterpret_cast<DWORD_PTR>(this));
        chat_empty_icon_ = make_control(
            page, L"STATIC", L"", SS_ICON | SS_CENTER,
            id_chat_empty_icon);
        chat_empty_title_ = make_control(
            page, L"STATIC",
            tr(L"What should we work on?",
               L"\u4F55\u306B\u53D6\u308A\u7D44\u307F\u307E\u3059\u304B\uFF1F"),
            SS_CENTER, id_chat_empty_title);
        chat_empty_text_ = make_control(
            page, L"STATIC",
            tr(L"Ask anything. Everything stays on this PC.",
               L"\u4F55\u3067\u3082\u8CEA\u554F\u3057\u3066\u304F\u3060\u3055\u3044\u3002"
               L"\u30C7\u30FC\u30BF\u306F\u3053\u306EPC\u5185\u306B"
               L"\u7559\u307E\u308A\u307E\u3059\u3002"),
            SS_CENTER, id_chat_empty_text);
        SendMessageW(chat_empty_title_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(title_font_), TRUE);
        label_surfaces_[chat_empty_title_] = 0;
        label_surfaces_[chat_empty_text_] = 0;
        label_surfaces_[chat_empty_icon_] = 0;
        chat_prompt_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
            id_chat_prompt);
        SetWindowSubclass(chat_prompt_, prompt_subclass, 1,
                          reinterpret_cast<DWORD_PTR>(this));
        chat_prompt_hint_ = make_control(
            page, L"STATIC",
            tr(L"Message NEXUS...",
               L"NEXUS\u3078\u30E1\u30C3\u30BB\u30FC\u30B8..."),
            SS_LEFT | SS_NOPREFIX, id_chat_prompt_hint,
            WS_EX_TRANSPARENT);
        SetWindowSubclass(chat_prompt_hint_, prompt_hint_subclass, 2,
                          reinterpret_cast<DWORD_PTR>(this));
        muted_labels_.push_back(chat_prompt_hint_);
        label_surfaces_[chat_prompt_hint_] = 0;
        chat_attachment_label_ = make_control(
            page, L"STATIC", L"",
            SS_LEFT | SS_ENDELLIPSIS | SS_NOPREFIX,
            id_chat_attachment_label);
        SendMessageW(chat_attachment_label_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(small_font_), TRUE);
        muted_labels_.push_back(chat_attachment_label_);
        label_surfaces_[chat_attachment_label_] = 0;
        chat_attachment_remove_ = make_control(
            page, L"BUTTON",
            tr(L"Remove attachment", L"\u6DFB\u4ED8\u3092\u524A\u9664"),
            BS_OWNERDRAW, id_chat_attachment_remove);
        ShowWindow(chat_attachment_label_, SW_HIDE);
        ShowWindow(chat_attachment_remove_, SW_HIDE);
        SendMessageW(
            chat_prompt_, EM_SETCUEBANNER, TRUE,
            reinterpret_cast<LPARAM>(
                tr(L"Message NEXUS...",
                   L"NEXUSへメッセージ… Enterで送信、Shift+Enterで改行")));
        chat_send_ = make_control(page, L"BUTTON", tr(L"Send", L"送信"),
                                  BS_OWNERDRAW, id_chat_send);
        chat_stop_ = make_control(page, L"BUTTON", tr(L"Stop", L"停止"),
                                  BS_OWNERDRAW, id_chat_stop);
        chat_clear_ = make_control(page, L"BUTTON", tr(L"Clear", L"クリア"),
                                   BS_OWNERDRAW, id_chat_clear);
        chat_save_ = make_control(page, L"BUTTON",
                                  tr(L"Save Chat", L"会話を保存"),
                                  BS_OWNERDRAW, id_chat_save);
        chat_attach_ = make_control(page, L"BUTTON",
                                    tr(L"Attach", L"添付"),
                                    BS_OWNERDRAW, id_chat_attach);
        chat_controls_ = make_control(page, L"BUTTON",
                                      tr(L"Controls", L"生成設定"),
                                      BS_OWNERDRAW, id_chat_controls);
        chat_suggest_[0] = make_control(
            page, L"BUTTON", tr(L"Summarize a document", L"文書を要約"),
            BS_OWNERDRAW, id_chat_suggest_1);
        chat_suggest_[1] = make_control(
            page, L"BUTTON", tr(L"Explain code", L"コードを説明"),
            BS_OWNERDRAW, id_chat_suggest_2);
        chat_suggest_[2] = make_control(
            page, L"BUTTON", tr(L"Plan a project", L"プロジェクトを計画"),
            BS_OWNERDRAW, id_chat_suggest_3);
        for (HWND suggestion : chat_suggest_) {
            SendMessageW(suggestion, WM_SETFONT,
                         reinterpret_cast<WPARAM>(font_), TRUE);
        }
        chat_copy_ = make_control(page, L"BUTTON",
                                  tr(L"Copy Reply", L"コピー"),
                                  BS_OWNERDRAW, id_chat_copy);
        chat_regenerate_ = make_control(page, L"BUTTON",
                                        tr(L"Regenerate", L"再生成"),
                                        BS_OWNERDRAW, id_chat_regenerate);
        chat_edit_ = make_control(page, L"BUTTON",
                                  tr(L"Edit Last", L"編集"),
                                  BS_OWNERDRAW, id_chat_edit);
        chat_copy_code_ = make_control(page, L"BUTTON",
                                       tr(L"Copy Code", L"コード"),
                                       BS_OWNERDRAW, id_chat_copy_code);
        chat_status_ = make_control(page, L"STATIC",
                                    tr(L"No model loaded",
                                       L"モデル未ロード"),
                                    SS_LEFT | SS_ENDELLIPSIS,
                                    id_chat_status);
        chat_context_meter_ = make_control(
            page, L"STATIC", tr(L"Context: N/A", L"コンテキスト: N/A"),
            SS_LEFT | SS_ENDELLIPSIS, id_chat_context_meter);
        label_surfaces_[chat_context_meter_] = 0;
        muted_labels_.push_back(chat_context_meter_);
        chat_tool_panel_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            id_chat_tool_panel, 0);
        SendMessageW(chat_tool_panel_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(mono_font_), TRUE);
        chat_tool_approve_ = make_control(
            page, L"BUTTON", tr(L"Approve && Run", L"承認して実行"),
            BS_OWNERDRAW, id_chat_tool_approve);
        chat_tool_deny_ = make_control(
            page, L"BUTTON", tr(L"Deny", L"拒否"), BS_OWNERDRAW,
            id_chat_tool_deny);
        chat_tool_history_ = make_control(
            page, L"STATIC", L"", SS_LEFT, id_chat_tool_history);
        label_surfaces_[chat_tool_history_] = 0;
        muted_labels_.push_back(chat_tool_history_);
        for (HWND control : {chat_tool_panel_, chat_tool_approve_,
                             chat_tool_deny_, chat_tool_history_}) {
            ShowWindow(control, SW_HIDE);
        }
        EnableWindow(chat_tool_approve_, FALSE);
        EnableWindow(chat_tool_deny_, FALSE);
        EnableWindow(chat_send_, FALSE);
        EnableWindow(chat_stop_, FALSE);
        EnableWindow(chat_copy_, FALSE);
        EnableWindow(chat_regenerate_, FALSE);
        EnableWindow(chat_edit_, FALSE);
        EnableWindow(chat_copy_code_, FALSE);
        ShowWindow(chat_section_model_, SW_HIDE);
        ShowWindow(chat_model_filter_, SW_HIDE);
        for (HWND control : {
                 chat_section_generation_, chat_label_backend_,
                 chat_backend_, chat_label_gpu_, chat_gpu_layers_,
                 chat_label_threads_, chat_threads_, chat_label_context_,
                 chat_context_, chat_label_temperature_, chat_temperature_,
                 chat_label_top_p_, chat_top_p_, chat_label_max_tokens_,
                 chat_max_tokens_, chat_label_seed_, chat_seed_,
                 chat_label_template_, chat_template_, chat_label_system_,
                 chat_system_}) {
            ShowWindow(control, SW_HIDE);
        }
        for (HWND action : {chat_copy_, chat_regenerate_, chat_edit_,
                            chat_copy_code_}) {
            ShowWindow(action, SW_HIDE);
        }
    }

    void create_model_controls()
    {
        constexpr int page = tab_models;
        models_section_list_ = make_section_label(
            page, tr(L"INSTALLED MODELS", L"インストール済みモデル"), 0, 0,
            300);
        models_filter_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                      id_models_filter, 0);
        SendMessageW(models_filter_, EM_SETCUEBANNER, TRUE,
                     reinterpret_cast<LPARAM>(
                         L"Search by name, architecture, or quantization"));
        models_list_ = make_control(
            page, WC_LISTVIEWW, L"",
            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
                LVS_NOCOLUMNHEADER,
            id_models_list, 0);        models_header_ = make_control(page, L"STATIC", L"", SS_OWNERDRAW,
                                      id_models_header);
        SetWindowLongPtrW(models_header_, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(models_list_));
        ListView_SetExtendedListViewStyle(
            models_list_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        const wchar_t* columns[] = {
            tr(L"Name", L"名前"), tr(L"Size", L"サイズ"),
            tr(L"Architecture", L"アーキテクチャ"),
            tr(L"Quantization", L"量子化"), tr(L"Ready", L"準備完了")};
        const int widths[] = {380, 100, 110, 190, 80};
        for (int index = 0; index < 5; ++index) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t*>(columns[index]);
            column.cx = widths[index];
            column.iSubItem = index;
            ListView_InsertColumn(models_list_, index, &column);
        }
        models_refresh_ = make_control(
            page, L"BUTTON", tr(L"Refresh", L"更新"), BS_OWNERDRAW,
            id_models_refresh);
        models_import_ = make_control(
            page, L"BUTTON", tr(L"Import...", L"インポート..."),
            BS_OWNERDRAW, id_models_import);
        models_delete_ = make_control(
            page, L"BUTTON", tr(L"Delete", L"削除"), BS_OWNERDRAW,
            id_models_delete);
        models_use_ = make_control(
            page, L"BUTTON", tr(L"Use in Chat", L"チャットで使用"),
            BS_OWNERDRAW, id_models_use);
        models_folder_ = make_control(
            page, L"BUTTON", tr(L"Open Folder", L"フォルダーを開く"),
            BS_OWNERDRAW, id_models_folder);
        models_catalog_ = make_control(
            page, L"BUTTON", tr(L"Catalog", L"カタログ"),
            BS_OWNERDRAW, id_models_catalog);

        models_section_details_ = make_section_label(
            page, tr(L"MODEL DETAILS", L"モデル詳細"), 0, 0, 300);
        models_details_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            id_models_details);
        models_section_download_ = make_section_label(
            page, tr(L"DOWNLOAD MODEL", L"モデルをダウンロード"), 0, 0, 300);
        label_surfaces_[models_section_download_] = 0;

        download_url_label_ = make_label(
            page, tr(L"Direct GGUF URL", L"GGUF直接URL"), 0, 0, 300);
        download_url_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                     id_download_url, 0);
        download_hash_label_ = make_label(
            page, tr(L"SHA-256 (optional)", L"SHA-256（任意）"), 0, 0, 220);
        download_hash_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                      id_download_hash, 0);
        download_start_ = make_control(
            page, L"BUTTON", tr(L"Start", L"開始"), BS_OWNERDRAW,
            id_download_start);
        download_pause_ = make_control(
            page, L"BUTTON", tr(L"Pause", L"一時停止"), BS_OWNERDRAW,
            id_download_pause);
        download_cancel_ = make_control(
            page, L"BUTTON", tr(L"Cancel", L"キャンセル"), BS_OWNERDRAW,
            id_download_cancel);
        download_progress_ = make_control(page, PROGRESS_CLASSW, L"",
                                          PBS_SMOOTH, id_download_progress);
        SendMessageW(download_progress_, PBM_SETRANGE32, 0, 1000);
        download_status_ = make_control(
            page, L"STATIC",
            tr(L"Only download models you are licensed to use.",
               L"ライセンス上利用が許可されたモデルだけをダウンロードしてください。"),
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
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            id_hardware_text, 0);
        hardware_refresh_ = make_control(
            page, L"BUTTON", tr(L"Refresh", L"更新"), BS_OWNERDRAW,
            id_hardware_refresh);
        hardware_unload_ = make_control(
            page, L"BUTTON", tr(L"Unload Model", L"モデルを解放"),
            BS_OWNERDRAW, id_hardware_unload);
        EnableWindow(hardware_unload_, FALSE);
    }

    void create_benchmark_controls()
    {
        constexpr int page = tab_benchmarks;
        bench_section_form_ = make_section_label(
            page, tr(L"BENCHMARK SETTINGS", L"ベンチマーク設定"), 0, 0, 300);
        label_surfaces_[bench_section_form_] = 0;
        bench_label_model_ =
            make_label(page, tr(L"Model", L"モデル"), 0, 0, 80);
        bench_model_ = make_control(page, L"COMBOBOX", L"",
                                    CBS_DROPDOWNLIST | WS_VSCROLL,
                                    id_bench_model);
        bench_label_backend_ =
            make_label(page, tr(L"Backend", L"バックエンド"), 0, 0, 80);
        bench_backend_ = make_control(page, L"COMBOBOX", L"",
                                      CBS_DROPDOWNLIST | WS_VSCROLL,
                                      id_bench_backend);
        SendMessageW(bench_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"Auto", L"自動")));
        SendMessageW(bench_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"CPU only", L"CPUのみ")));
        SendMessageW(bench_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Vulkan"));
        SendMessageW(bench_backend_, CB_SETCURSEL, 0, 0);
        InvalidateRect(bench_backend_, nullptr, TRUE);
        bench_label_tokens_ =
            make_label(page, tr(L"Tokens", L"トークン"), 0, 0, 60);
        bench_tokens_ = make_control(page, L"EDIT", L"64", ES_AUTOHSCROLL,
                                     id_bench_tokens, 0);
        bench_label_runs_ =
            make_label(page, tr(L"Runs", L"回数"), 0, 0, 45);
        bench_runs_ = make_control(page, L"EDIT", L"3", ES_AUTOHSCROLL,
                                   id_bench_runs, 0);
        bench_run_ = make_control(page, L"BUTTON",
                                  tr(L"Run Benchmark", L"ベンチマーク実行"),
                                  BS_OWNERDRAW, id_bench_run);
        bench_cancel_ = make_control(
            page, L"BUTTON", tr(L"Cancel", L"キャンセル"), BS_OWNERDRAW,
            id_bench_cancel);
        EnableWindow(bench_cancel_, FALSE);
        bench_label_prompt_ =
            make_label(page, tr(L"Prompt", L"プロンプト"), 0, 0, 80);
        bench_prompt_ = make_control(
            page, L"EDIT",
            tr(L"The quick brown fox jumps over the lazy dog.",
               L"いろはにほへと ちりぬるを"),
            ES_AUTOHSCROLL, id_bench_prompt, 0);
        bench_section_result_ =
            make_section_label(page, tr(L"RESULT", L"結果"), 0, 0, 300);
        bench_output_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            id_bench_output);
        bench_section_history_ = make_section_label(
            page, tr(L"RECENT RUNS", L"最近の実行"), 0, 0, 300);
        bench_history_ = make_control(page, WC_LISTVIEWW, L"",
                                      LVS_REPORT | LVS_SINGLESEL |
                                          LVS_NOCOLUMNHEADER,
                                      id_bench_history);
        bench_header_ = make_control(page, L"STATIC", L"", SS_OWNERDRAW,
                                     id_bench_header);
        SetWindowLongPtrW(bench_header_, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(bench_history_));
        ListView_SetExtendedListViewStyle(
            bench_history_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        const wchar_t* columns[] = {
            tr(L"Date", L"日時"), tr(L"Model", L"モデル"),
            tr(L"Backend", L"バックエンド"),
            tr(L"GPU layers", L"GPUレイヤー"), L"TTFT",
            tr(L"Prefill", L"プリフィル"), tr(L"Gen tok/s", L"生成 tok/s")};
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
        settings_section_storage_ =
            make_section_label(page, tr(L"STORAGE", L"ストレージ"), 0, 0, 300);
        settings_section_runtime_ =
            make_section_label(page, tr(L"RUNTIME", L"ランタイム"), 0, 0, 300);
        settings_section_appearance_ = make_section_label(
            page, tr(L"APPEARANCE", L"表示"), 0, 0, 300);
        for (HWND section : {settings_section_storage_,
                             settings_section_runtime_,
                             settings_section_appearance_}) {
            label_surfaces_[section] = 0;
        }
        settings_label_models_ = make_label(
            page, tr(L"Models directory", L"モデルフォルダー"), 0, 0, 140);
        settings_models_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                        id_set_models, 0);
        settings_models_browse_ = make_control(
            page, L"BUTTON", tr(L"Browse...", L"参照..."), BS_OWNERDRAW,
            id_set_models_browse);
        settings_label_download_ = make_label(
            page, tr(L"Download directory", L"ダウンロード先"), 0, 0, 160);
        settings_download_ = make_control(page, L"EDIT", L"", ES_AUTOHSCROLL,
                                          id_set_download,
                                          0);
        settings_download_browse_ = make_control(
            page, L"BUTTON", tr(L"Browse...", L"参照..."), BS_OWNERDRAW,
            id_set_download_browse);
        settings_label_backend_ =
            make_label(page, tr(L"Default backend", L"既定のバックエンド"),
                       0, 0, 130);
        settings_backend_ = make_control(page, L"COMBOBOX", L"",
                                         CBS_DROPDOWNLIST | WS_VSCROLL,
                                         id_set_backend);
        SendMessageW(settings_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"Auto", L"自動")));
        SendMessageW(settings_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"CPU only", L"CPUのみ")));
        SendMessageW(settings_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Vulkan"));
        SendMessageW(settings_backend_, CB_SETCURSEL, 0, 0);
        settings_label_threads_ = make_label(
            page, tr(L"Threads (0=auto)", L"スレッド（0=自動）"), 0, 0, 150);
        settings_threads_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                         id_set_threads, 0);
        settings_label_context_ = make_label(
            page, tr(L"Context (0=model)", L"コンテキスト（0=自動）"),
            0, 0, 170);
        settings_context_ = make_control(page, L"EDIT", L"0", ES_AUTOHSCROLL,
                                         id_set_context, 0);
        settings_label_theme_ =
            make_label(page, tr(L"Theme", L"テーマ"), 0, 0, 130);
        settings_theme_ = make_control(page, L"COMBOBOX", L"",
                                        CBS_DROPDOWNLIST | WS_VSCROLL,
                                        id_set_theme);
        SendMessageW(settings_theme_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"Dark", L"ダーク")));
        SendMessageW(settings_theme_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"Light", L"ライト")));
        SendMessageW(settings_theme_, CB_SETCURSEL, 0, 0);
        settings_label_language_ =
            make_label(page, tr(L"Language", L"言語"), 0, 0, 130);
        settings_language_ = make_control(page, L"COMBOBOX", L"",
                                           CBS_DROPDOWNLIST | WS_VSCROLL,
                                           id_set_language);
        SendMessageW(settings_language_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"Auto", L"自動")));
        SendMessageW(settings_language_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"English"));
        SendMessageW(settings_language_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"日本語"));
        SendMessageW(settings_language_, CB_SETCURSEL, 0, 0);
        settings_label_response_language_ = make_label(
            page, tr(L"Answer language", L"回答言語"), 0, 0, 150);
        settings_response_language_ = make_control(
            page, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL,
            id_set_response_language);
        for (const auto& choice : shared::response_languages()) {
            const std::wstring label = widen(std::string(choice.label));
            SendMessageW(settings_response_language_, CB_ADDSTRING, 0,
                         reinterpret_cast<LPARAM>(label.c_str()));
        }
        SendMessageW(settings_response_language_, CB_SETCURSEL, 0, 0);
        settings_save_ = make_control(page, L"BUTTON",
                                      tr(L"Save Settings", L"設定を保存"),
                                      BS_OWNERDRAW, id_set_save);
        settings_status_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                        id_set_status);
    }

    void create_history_controls()
    {
        constexpr int page = tab_history;
        history_section_list_ = make_section_label(
            page, tr(L"SAVED CONVERSATIONS", L"保存された会話"), 0, 0, 300);
        history_list_ = make_control(
            page, WC_LISTVIEWW, L"",
            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
                LVS_NOCOLUMNHEADER,
            id_history_list, 0);
        history_header_ = make_control(page, L"STATIC", L"", SS_OWNERDRAW,
                                       id_history_header);
        SetWindowLongPtrW(history_header_, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(history_list_));
        ListView_SetExtendedListViewStyle(
            history_list_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        const wchar_t* columns[] = {tr(L"File", L"ファイル"),
                                    tr(L"Modified", L"更新日時"),
                                    tr(L"Size", L"サイズ")};
        const int widths[] = {520, 190, 120};
        for (int index = 0; index < 3; ++index) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t*>(columns[index]);
            column.cx = widths[index];
            column.iSubItem = index;
            ListView_InsertColumn(history_list_, index, &column);
        }
        history_refresh_ = make_control(
            page, L"BUTTON", tr(L"Refresh", L"更新"), BS_OWNERDRAW,
            id_history_refresh);
        history_open_ = make_control(
            page, L"BUTTON", tr(L"Open", L"開く"), BS_OWNERDRAW,
            id_history_open);
        history_delete_ = make_control(
            page, L"BUTTON", tr(L"Delete", L"削除"), BS_OWNERDRAW,
            id_history_delete);
        history_new_ = make_control(
            page, L"BUTTON", tr(L"New Chat", L"新しい会話"),
            BS_OWNERDRAW, id_history_new);
        history_export_ = make_control(
            page, L"BUTTON", tr(L"Export...", L"エクスポート..."),
            BS_OWNERDRAW, id_history_export);
        history_status_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                       id_history_status);
    }

    std::wstring make_api_key() const
    {
        GUID guid{};
        if (FAILED(CoCreateGuid(&guid))) {
            return {};
        }
        wchar_t text[64]{};
        if (StringFromGUID2(guid, text, static_cast<int>(std::size(text))) <=
            0) {
            return {};
        }
        std::wstring key;
        for (const wchar_t character : text) {
            if ((character >= L'0' && character <= L'9') ||
                (character >= L'a' && character <= L'f') ||
                (character >= L'A' && character <= L'F')) {
                key.push_back(character);
            }
        }
        return key;
    }

    void create_api_controls()
    {
        constexpr int page = tab_api;
        api_section_settings_ = make_section_label(
            page, tr(L"SERVER SETTINGS", L"サーバー設定"), 0, 0, 300);
        label_surfaces_[api_section_settings_] = 0;
        api_label_model_ =
            make_label(page, tr(L"Model", L"モデル"), 0, 0, 80);
        api_model_ = make_control(page, L"COMBOBOX", L"",
                                  CBS_DROPDOWNLIST | WS_VSCROLL,
                                  id_api_model);
        api_label_host_ =
            make_label(page, tr(L"Bind", L"バインド"), 0, 0, 80);
        api_host_ = make_control(page, L"COMBOBOX", L"",
                                 CBS_DROPDOWNLIST | WS_VSCROLL, id_api_host);
        SendMessageW(api_host_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(
                         tr(L"Loopback (safe)", L"ループバック（安全）")));
        SendMessageW(api_host_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(
                         tr(L"LAN (key required)", L"LAN（キー必須）")));
        SendMessageW(api_host_, CB_SETCURSEL, 0, 0);
        api_label_port_ =
            make_label(page, tr(L"Port", L"ポート"), 0, 0, 80);
        api_port_ = make_control(page, L"EDIT", L"8080", ES_AUTOHSCROLL,
                                 id_api_port, 0);
        api_label_key_ =
            make_label(page, tr(L"API key", L"APIキー"), 0, 0, 80);
        api_key_ = make_control(page, L"EDIT", L"",
                                ES_AUTOHSCROLL | ES_PASSWORD, id_api_key,
                                0);
        api_label_backend_ =
            make_label(page, tr(L"Backend", L"バックエンド"), 0, 0, 80);
        api_backend_ = make_control(page, L"COMBOBOX", L"",
                                    CBS_DROPDOWNLIST | WS_VSCROLL,
                                    id_api_backend);
        SendMessageW(api_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"Auto", L"自動")));
        SendMessageW(api_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(tr(L"CPU only", L"CPUのみ")));
        SendMessageW(api_backend_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"Vulkan"));
        SendMessageW(api_backend_, CB_SETCURSEL, 0, 0);
        api_generate_ = make_control(
            page, L"BUTTON", tr(L"Generate Key", L"キーを生成"),
            BS_OWNERDRAW, id_api_generate);
        api_copy_key_ = make_control(
            page, L"BUTTON", tr(L"Copy Key", L"キーをコピー"),
            BS_OWNERDRAW, id_api_copy_key);
        api_start_ = make_control(
            page, L"BUTTON", tr(L"Start Server", L"サーバー開始"),
            BS_OWNERDRAW, id_api_start);
        api_stop_ = make_control(
            page, L"BUTTON", tr(L"Stop Server", L"サーバー停止"),
            BS_OWNERDRAW, id_api_stop);
        EnableWindow(api_stop_, FALSE);
        api_status_ = make_control(
            page, L"STATIC", tr(L"Server stopped", L"サーバー停止中"),
            SS_LEFT, id_api_status);
        api_section_endpoints_ = make_section_label(
            page, tr(L"ENDPOINTS", L"エンドポイント"), 0, 0, 300);
        api_info_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            id_api_info);
        SendMessageW(api_info_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(mono_font_), TRUE);
        set_window_text(
            api_info_,
            tr(L"Start the local API server to expose the local endpoints.\r\n\r\n"
               L"health:     GET  /health\r\n"
               L"models:     GET  /v1/models\r\n"
               L"status:     GET  /v1/models/{id}/status\r\n"
               L"completion: POST /v1/completions\r\n"
               L"chat:       POST /v1/chat/completions\r\n"
               L"sessions:   /v1/sessions\r\n"
               L"embeddings: POST /v1/embeddings (--embeddings pooled)\r\n"
               L"tool calls: tools[] in chat; caller executes after approval",
               L"ローカルAPIサーバーを開始すると、ローカルエンドポイントを"
               L"公開します。\r\n\r\n"
               L"health:     GET  /health\r\n"
               L"models:     GET  /v1/models\r\n"
               L"status:     GET  /v1/models/{id}/status\r\n"
               L"completion: POST /v1/completions\r\n"
               L"chat:       POST /v1/chat/completions\r\n"
               L"sessions:   /v1/sessions\r\n"
               L"embeddings: POST /v1/embeddings（--embeddings pooled）\r\n"
               L"tool calls: chatのtools[]。承認後に呼び出し側が実行"));
    }

    void create_dashboard_controls()
    {
        constexpr int page = tab_dashboard;
        dash_section_status_ = make_section_label(
            page, tr(L"SYSTEM STATUS", L"システム状態"), 0, 0, 300);
        dash_status_ = make_control(
            page, L"STATIC", tr(L"Starting...", L"起動中..."),
            SS_LEFT, id_dash_status);
        dash_section_model_ = make_section_label(
            page, tr(L"MODEL", L"モデル"), 0, 0, 300);
        dash_model_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                   id_dash_model);
        dash_section_gpu_ = make_section_label(
            page, tr(L"BACKEND", L"バックエンド"), 0, 0, 300);
        dash_gpu_ = make_control(page, L"STATIC", L"", SS_LEFT, id_dash_gpu);
        dash_section_api_ = make_section_label(
            page, tr(L"DEVELOPER API", L"開発者API"), 0, 0, 300);
        dash_api_state_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                       id_dash_api_state);
        dash_section_actions_ = make_section_label(
            page, tr(L"QUICK ACTIONS", L"クイック操作"), 0, 0, 300);
        dash_chat_ = make_control(
            page, L"BUTTON", tr(L"Open Chat", L"チャットを開く"),
            BS_OWNERDRAW, id_dash_chat);
        dash_models_ = make_control(
            page, L"BUTTON", tr(L"Manage Models", L"モデル管理"),
            BS_OWNERDRAW, id_dash_models);
        dash_hardware_ = make_control(
            page, L"BUTTON", tr(L"Hardware", L"ハードウェア"),
            BS_OWNERDRAW, id_dash_hardware);
        dash_api_ = make_control(
            page, L"BUTTON", tr(L"Developer API", L"開発者API"),
            BS_OWNERDRAW, id_dash_api);
        dash_settings_ = make_control(
            page, L"BUTTON", tr(L"Settings", L"設定"),
            BS_OWNERDRAW, id_dash_settings);
        dash_refresh_ = make_control(
            page, L"BUTTON", tr(L"Refresh", L"更新"),
            BS_OWNERDRAW, id_dash_refresh);
        dash_hint_ = make_control(
            page, L"STATIC",
            tr(L"All status is measured locally. No telemetry is sent.",
               L"すべての状態はローカルで取得します。テレメトリは送信しません。"),
            SS_LEFT, id_dash_hint);
    }

    void create_tools_controls()
    {
        constexpr int page = tab_tools;
        tools_section_ = make_section_label(
            page, tr(L"TOOL PERMISSIONS", L"Toolの許可設定"), 0, 0, 300);
        tools_enabled_ = make_control(
            page, L"BUTTON",
            tr(L"Enable tool definitions in Chat", L"ChatでTool定義を有効化"),
            BS_OWNERDRAW, id_set_tools_enabled);
        tools_clock_ = make_control(
            page, L"BUTTON", tr(L"Allow clock tool", L"Clock Toolを許可"),
            BS_OWNERDRAW, id_set_tool_clock);
        tools_echo_ = make_control(
            page, L"BUTTON", tr(L"Allow echo tool", L"Echo Toolを許可"),
            BS_OWNERDRAW, id_set_tool_echo);
        tools_system_ = make_control(
            page, L"BUTTON",
            tr(L"Allow system-info tool", L"System Info Toolを許可"),
            BS_OWNERDRAW, id_set_tool_system);
        for (HWND checkbox : {tools_enabled_, tools_clock_, tools_echo_,
                              tools_system_}) {
            SetWindowSubclass(checkbox, checkbox_subclass, 3,
                              reinterpret_cast<DWORD_PTR>(this));
        }
        tools_label_rounds_ = make_label(
            page, tr(L"Max tool rounds", L"最大Tool回数"), 0, 0, 160);
        tools_rounds_ = make_control(
            page, L"EDIT", L"3", ES_AUTOHSCROLL, id_set_tool_rounds,
            0);
        tools_label_timeout_ = make_label(
            page, tr(L"Tool timeout (s)", L"Tool Timeout（秒）"), 0, 0, 160);
        tools_timeout_ = make_control(
            page, L"EDIT", L"5", ES_AUTOHSCROLL, id_set_tool_timeout,
            0);
        tools_note_ = make_control(
            page, L"STATIC",
            tr(L"Tools are never executed without a per-call approval. "
               L"Initial permissions are off. Only the three local safe tools "
               L"below are registered; no shell or file tools exist.",
               L"Toolは呼び出しごとの承認なしに実行しません。初期許可はすべて"
               L"オフです。以下3つのローカル安全Toolのみ登録され、Shellや"
               L"ファイル操作Toolは存在しません。"),
            SS_LEFT, id_set_tool_note);
        label_surfaces_[tools_note_] = 0;
        tools_save_ = make_control(
            page, L"BUTTON", tr(L"Save Tool Settings", L"Tool設定を保存"),
            BS_OWNERDRAW, id_tools_save);
        tools_status_ = make_control(page, L"STATIC", L"", SS_LEFT,
                                     id_tools_status);
        update_tools_fields();
    }

    void create_logs_controls()
    {
        constexpr int page = tab_logs;
        logs_section_ = make_section_label(
            page, tr(L"LOCAL LOG", L"ローカルログ"), 0, 0, 300);
        logs_text_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            id_logs_text, 0);
        SendMessageW(logs_text_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(mono_font_), TRUE);
        logs_refresh_ = make_control(
            page, L"BUTTON", tr(L"Refresh", L"更新"), BS_OWNERDRAW,
            id_logs_refresh);
        logs_open_ = make_control(
            page, L"BUTTON", tr(L"Open Data Folder", L"データフォルダーを開く"),
            BS_OWNERDRAW, id_logs_open);
        logs_copy_ = make_control(
            page, L"BUTTON", tr(L"Copy Log", L"ログをコピー"), BS_OWNERDRAW,
            id_logs_copy);
        logs_status_ = make_control(
            page, L"STATIC", L"", SS_LEFT, id_logs_status);
        refresh_logs();
    }

    void create_about_controls()
    {
        constexpr int page = tab_about;
        about_section_ = make_section_label(
            page, tr(L"ABOUT NEXUS", L"NEXUSについて"), 0, 0, 300);
        about_text_ = make_control(
            page, L"EDIT", L"",
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            id_about_text, 0);
        SendMessageW(about_text_, WM_SETFONT,
                     reinterpret_cast<WPARAM>(font_), TRUE);
        about_data_ = make_control(
            page, L"BUTTON", tr(L"Open Data Folder", L"データフォルダーを開く"),
            BS_OWNERDRAW, id_about_data);
        about_logs_ = make_control(
            page, L"BUTTON", tr(L"Open Logs", L"ログを開く"),
            BS_OWNERDRAW, id_about_logs);
        about_license_ = make_control(
            page, L"BUTTON", tr(L"Open License", L"ライセンスを開く"),
            BS_OWNERDRAW, id_about_license);
        about_status_ = make_control(
            page, L"STATIC", L"", SS_LEFT, id_about_status);
        refresh_about();
    }

    void update_api_info(const std::wstring& base, bool lan)
    {
        std::wostringstream text;
        text << L"Base URL: " << base << L"\r\n"
             << L"health:     GET  " << base << L"/health\r\n"
             << L"models:     GET  " << base << L"/v1/models\r\n"
             << L"status:     GET  " << base << L"/v1/models/{id}/status\r\n"
             << L"completion: POST " << base << L"/v1/completions\r\n"
             << L"chat:       POST " << base << L"/v1/chat/completions\r\n"
             << L"sessions:       " << base << L"/v1/sessions\r\n"
             << L"embeddings: POST " << base << L"/v1/embeddings\r\n"
             << L"tool calls: chat tools[] (caller executes after approval)\r\n\r\n"
             << L"Authorization: Bearer <API key>\r\n";
        if (lan) {
            text << L"\r\nLAN exposure requires the key and a TLS-terminating "
                    L"reverse proxy (ADR 0004). Do not forward the plain HTTP "
                    L"port to the internet.\r\n";
        } else {
            text << L"\r\nThis server is bound to loopback only.";
        }
        set_window_text(api_info_, text.str());
    }

    void set_api_running(bool running)
    {
        EnableWindow(api_start_, !running);
        EnableWindow(api_stop_, running);
        for (HWND control : {api_model_, api_host_, api_port_, api_key_,
                             api_backend_, api_generate_, api_copy_key_}) {
            EnableWindow(control, !running);
        }
    }

    void start_api_server()
    {
        if (api_process_ != nullptr) {
            return;
        }
        const std::wstring model = model_path_for_combo(api_model_);
        if (model.empty()) {
            set_status(api_status_,
                       tr(L"Select a model first",
                          L"先にモデルを選択してください"),
                       g_palette.danger);
            return;
        }
        const int host_index = static_cast<int>(
            SendMessageW(api_host_, CB_GETCURSEL, 0, 0));
        const bool lan = host_index == 1;
        const std::wstring key = get_window_text(api_key_);
        if (lan && key.empty()) {
            set_status(api_status_,
                       tr(L"LAN requires an API key",
                          L"LANではAPIキーが必要です"),
                       g_palette.danger);
            return;
        }
        const int port = std::clamp(
            parse_int(get_window_text(api_port_), 8080), 1, 65535);
        if (port < 1024) {
            set_status(api_status_,
                       tr(L"Use a port of 1024 or higher",
                          L"1024以上のポートを使用してください"),
                       g_palette.danger);
            return;
        }
        wchar_t module[MAX_PATH]{};
        GetModuleFileNameW(nullptr, module, MAX_PATH);
        fs::path server = fs::path(module).parent_path() / L"nexus-server.exe";
        if (!fs::exists(server)) {
            set_status(api_status_,
                       tr(L"nexus-server.exe is missing",
                          L"nexus-server.exeが見つかりません"),
                       g_palette.danger);
            return;
        }
        const int backend_index = static_cast<int>(
            SendMessageW(api_backend_, CB_GETCURSEL, 0, 0));
        const wchar_t* backend = backend_index == 1
                                     ? L"cpu"
                                     : backend_index == 2 ? L"vulkan" : L"auto";
        const std::wstring host = lan ? L"0.0.0.0" : L"127.0.0.1";
        std::wostringstream command;
        command << L"\"" << server.wstring() << L"\" --model \"" << model
                << L"\" --host " << host << L" --port " << port
                << L" --backend " << backend
                << L" --threads " << std::max(settings_.threads, 0)
                << L" --rate-limit 100 --request-timeout-ms 120000";
        std::wstring command_line = command.str();
        wchar_t previous_key[32768]{};
        const DWORD previous_length =
            GetEnvironmentVariableW(L"NEXUS_API_KEY", previous_key, 32768);
        if (!key.empty()) {
            SetEnvironmentVariableW(L"NEXUS_API_KEY", key.c_str());
        } else {
            SetEnvironmentVariableW(L"NEXUS_API_KEY", nullptr);
        }
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        const BOOL started =
            CreateProcessW(server.c_str(), command_line.data(), nullptr,
                           nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                           &startup, &process);
        const DWORD create_error = started ? 0 : GetLastError();
        if (previous_length == 0) {
            SetEnvironmentVariableW(L"NEXUS_API_KEY", nullptr);
        } else {
            SetEnvironmentVariableW(L"NEXUS_API_KEY", previous_key);
        }
        if (!started) {
            set_status(api_status_,
                       tr(L"Start failed (error ",
                          L"開始に失敗しました（エラー ") +
                           std::to_wstring(create_error) + L")",
                       g_palette.danger);
            return;
        }
        CloseHandle(process.hThread);
        api_process_ = process.hProcess;
        api_process_id_ = process.dwProcessId;
        set_api_running(true);
        const std::wstring base =
            L"http://127.0.0.1:" + std::to_wstring(port);
        api_base_ = base;
        api_lan_ = lan;
        api_reported_running_ = false;
        api_started_at_ = std::chrono::steady_clock::now();
        set_status(api_status_,
                   tr(L"Starting on ", L"開始中: ") + base +
                       (lan ? tr(L" (LAN bind)", L"（LANバインド）")
                            : tr(L" (loopback)", L"（ループバック）")),
                   g_palette.warning);
        update_api_info(base, lan);
    }

    void stop_api_server()
    {
        if (api_process_ == nullptr) {
            return;
        }
        TerminateProcess(api_process_, 0);
        WaitForSingleObject(api_process_, 2000);
        CloseHandle(api_process_);
        api_process_ = nullptr;
        api_process_id_ = 0;
        api_reported_running_ = false;
        set_api_running(false);
        set_status(api_status_, tr(L"Server stopped", L"サーバー停止中"),
                   g_palette.muted);
        update_api_info(L"http://127.0.0.1:8080", false);
    }

    void check_api_process()
    {
        if (api_process_ == nullptr) {
            return;
        }
        if (!api_reported_running_ &&
            std::chrono::steady_clock::now() - api_started_at_ >=
                std::chrono::seconds(3)) {
            api_reported_running_ = true;
            set_status(api_status_,
                       tr(L"Running on ", L"実行中: ") + api_base_ +
                           (api_lan_ ? tr(L" (LAN bind)", L"（LANバインド）")
                                     : tr(L" (loopback)", L"（ループバック）")),
                       g_palette.success);
        }
        if (WaitForSingleObject(api_process_, 0) != WAIT_OBJECT_0) {
            return;
        }
        DWORD exit_code = 0;
        GetExitCodeProcess(api_process_, &exit_code);
        CloseHandle(api_process_);
        api_process_ = nullptr;
        api_process_id_ = 0;
        api_reported_running_ = false;
        set_api_running(false);
        set_status(api_status_,
                   L"Server exited (" + std::to_wstring(exit_code) + L")",
                   exit_code == 0 ? g_palette.muted : g_palette.danger);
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
        const bool expanded = !sidebar_collapsed_;
        const int nav_rows = kTabCount - 1;
        const int nav_row_height = 30;
        const int footer_height = 62;
        const int max_nav_top =
            client_height - footer_height - nav_rows * nav_row_height - 6;
        const int recent_top = 184;
        const int desired_recent =
            static_cast<int>(std::min<std::size_t>(recent_files_.size(), 6)) *
            30;
        const int nav_top =
            sidebar_collapsed_
                ? 110
                : std::clamp(184 + desired_recent +
                                 (desired_recent > 0 ? 14 : 66),
                             250, max_nav_top);
        const int recent_height =
            sidebar_collapsed_
                ? 0
                : std::max(0, std::min(recent_top + desired_recent,
                                       nav_top - 14) -
                                   recent_top);
        ShowWindow(sidebar_brand_, expanded ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_subtitle_, expanded ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_section_, expanded ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_footer_, expanded ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_version_, expanded ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_new_chat_, expanded ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_search_, expanded ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_recent_,
                   expanded && recent_height >= 30 ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_recent_empty_,
                   expanded && recent_files_.empty() ? SW_SHOW : SW_HIDE);
        ShowWindow(sidebar_model_, SW_HIDE);
        MoveWindow(sidebar_brand_, 68, 16, std::max(80, sidebar - 88), 28,
                   TRUE);
        MoveWindow(sidebar_subtitle_, 68, 43, std::max(80, sidebar - 88), 18,
                   TRUE);
        MoveWindow(sidebar_new_chat_, 16, 78, sidebar - 32, 34, TRUE);
        MoveWindow(sidebar_search_, 26, 124, sidebar - 52, 22, TRUE);
        sidebar_search_card_ = {14, 119, sidebar - 14, 149};
        MoveWindow(sidebar_section_, 24, 160, std::max(80, sidebar - 48), 18,
                   TRUE);
        MoveWindow(sidebar_recent_, 12, recent_top, sidebar - 24,
                   recent_height, TRUE);
        MoveWindow(sidebar_recent_empty_, 24, recent_top + 6,
                   std::max(80, sidebar - 48), 18, TRUE);
        MoveWindow(sidebar_toggle_, sidebar_collapsed_ ? 22 : sidebar - 44,
                   sidebar_collapsed_ ? 58 : 18, 28, 28, TRUE);
        SetWindowTextW(sidebar_toggle_, sidebar_collapsed_ ? L"\x203A"
                                                           : L"\x2039");
        nav_toggle_tooltip_ =
            sidebar_collapsed_ ? tr(L"Expand sidebar", L"サイドバーを展開")
                               : tr(L"Collapse sidebar", L"サイドバーを縮小");
        if (nav_tooltip_ != nullptr) {
            TTTOOLINFOW toggle{};
            toggle.cbSize = sizeof(toggle);
            toggle.uFlags = TTF_IDISHWND;
            toggle.hwnd = hwnd_;
            toggle.uId = reinterpret_cast<UINT_PTR>(sidebar_toggle_);
            toggle.lpszText = nav_toggle_tooltip_.data();
            SendMessageW(nav_tooltip_, TTM_UPDATETIPTEXTW, 0,
                         reinterpret_cast<LPARAM>(&toggle));
        }
        const int settings_width = 108;
        const int settings_x =
            client_width - kContentMargin - settings_width;
        int nav_order = 0;
        for (int order = 0; order < kTabCount; ++order) {
            const int tab = kNavOrder[order];
            HWND button = nav_[static_cast<std::size_t>(tab)];
            if (tab == tab_settings) {
                MoveWindow(button, settings_x, 16, settings_width, 30, TRUE);
            } else if (sidebar_collapsed_) {
                MoveWindow(button, 14, 110 + nav_order * 42, sidebar - 28,
                           38, TRUE);
                ++nav_order;
            } else {
                MoveWindow(button, 12, nav_top + nav_order * nav_row_height,
                           sidebar - 24, nav_row_height - 2, TRUE);
                ++nav_order;
            }
            SetWindowTextW(button, tab_label(tab));
        }
        MoveWindow(sidebar_model_, 24, client_height - 78,
                   std::max(80, sidebar - 48), 18, TRUE);
        MoveWindow(sidebar_footer_, 24, client_height - 58,
                   std::max(80, sidebar - 48), 18, TRUE);
        MoveWindow(sidebar_version_, 24, client_height - 41,
                   std::max(80, sidebar - 48), 18, TRUE);

        const int x = sidebar + kContentMargin;
        const int width = std::max(320, client_width - x - kContentMargin);
        int title_x = x;
        if (current_tab_ == tab_chat) {
            const int panel = chat_advanced_open_ ? 320 : 0;
            const int available = width - panel;
            title_x = x + (available - std::min(available, 1000)) / 2;
        }
        const int title_width = std::max(200, settings_x - title_x - 16);
        MoveWindow(page_title_, title_x, 12, title_width, 36, TRUE);
        MoveWindow(page_subtitle_, title_x, 46, title_width, 20, TRUE);
        ShowWindow(page_subtitle_,
                   current_tab_ == tab_chat ? SW_HIDE : SW_SHOW);
        MoveWindow(header_local_, settings_x - 118, 22, 108, 20, TRUE);
        ShowWindow(header_local_,
                   current_tab_ == tab_chat ? SW_HIDE : SW_SHOW);
        const int content_y = current_tab_ == tab_chat ? 62 : 82;
        const int content_height =
            std::max(400, client_height - content_y - 14);
        layout_chat(x, content_y, width, content_height);
        layout_models(x, content_y, width, content_height);
        layout_hardware(x, content_y, width, content_height);
        layout_benchmarks(x, content_y, width, content_height);
        layout_settings(x, content_y, width, content_height);
        layout_history(x, content_y, width, content_height);
        layout_api(x, content_y, width, content_height);
        layout_dashboard(x, content_y, width, content_height);
        layout_logs(x, content_y, width, content_height);
        layout_about(x, content_y, width, content_height);
        layout_tools(x, content_y, width, content_height);
        InvalidateRect(hwnd_, nullptr, TRUE);
    }

    void layout_chat(int x, int y, int width, int height)
    {
        if (current_tab_ != tab_chat) {
            return;
        }
        const int body_top = y;
        const int body_bottom = y + height;
        const int panel_width = chat_advanced_open_ ? 300 : 0;
        const int panel_gap = chat_advanced_open_ ? 20 : 0;
        const int available = width - panel_width - panel_gap;
        const int main_width = std::min(available, 1000);
        const int main_x = x + (available - main_width) / 2;
        const int main_right = main_x + main_width;
        const int runtime_height = 22;
        const int runtime_top = body_bottom - runtime_height;
        const int composer_height = 118;
        const int composer_bottom = runtime_top - 8;
        const int composer_top = composer_bottom - composer_height;
        const bool conversation =
            GetWindowTextLengthW(chat_transcript_) > 0;
        (void)conversation;
        const int tool_height = tool_pending_ ? 118 : 0;
        const int transcript_bottom =
            composer_top -
            (tool_pending_ ? tool_height + 22 : 14);
        const int transcript_top = body_top;

        chat_model_card_ = {0, 0, 0, 0};
        chat_conversation_card_ = {0, 0, 0, 0};
        for (HWND control : {chat_section_model_, chat_label_model_,
                             chat_model_filter_, chat_section_conversation_,
                             chat_empty_icon_}) {
            ShowWindow(control, SW_HIDE);
        }
        for (HWND suggestion : chat_suggest_) {
            ShowWindow(suggestion, SW_HIDE);
        }
        for (HWND action : {chat_edit_, chat_copy_code_}) {
            ShowWindow(action, SW_HIDE);
        }

        if (chat_advanced_open_) {
            chat_advanced_card_ = {x + available + panel_gap, body_top,
                                   x + width, runtime_top};
            const int panel_x = chat_advanced_card_.left + 18;
            MoveWindow(chat_section_generation_, panel_x, body_top + 8, 220,
                       18, TRUE);
            const int label_width = 92;
            const int control_x = panel_x + label_width;
            const int control_width =
                panel_width - 36 - label_width;
            int field_y = body_top + 34;
            HWND panel_labels[] = {
                chat_label_backend_, chat_label_gpu_, chat_label_threads_,
                chat_label_context_, chat_label_temperature_,
                chat_label_top_p_, chat_label_max_tokens_, chat_label_seed_,
                chat_label_template_};
            HWND panel_fields[] = {
                chat_backend_, chat_gpu_layers_, chat_threads_, chat_context_,
                chat_temperature_, chat_top_p_, chat_max_tokens_, chat_seed_,
                chat_template_};
            for (int i = 0; i < 9; ++i) {
                MoveWindow(panel_labels[i], panel_x, field_y + 3,
                           label_width, 16, TRUE);
                MoveWindow(panel_fields[i], control_x, field_y,
                           control_width, 24, TRUE);
                field_y += 30;
            }
            MoveWindow(chat_label_system_, panel_x, field_y + 2,
                       label_width, 16, TRUE);
            MoveWindow(chat_system_, panel_x, field_y + 18,
                       panel_width - 36, 64, TRUE);
            for (HWND control : {
                     chat_section_generation_, chat_label_backend_,
                     chat_backend_, chat_label_gpu_, chat_gpu_layers_,
                     chat_label_threads_, chat_threads_, chat_label_context_,
                     chat_context_, chat_label_temperature_,
                     chat_temperature_, chat_label_top_p_, chat_top_p_,
                     chat_label_max_tokens_, chat_max_tokens_,
                     chat_label_seed_, chat_seed_, chat_label_template_,
                     chat_template_, chat_label_system_, chat_system_}) {
                ShowWindow(control, SW_SHOW);
            }
        } else {
            chat_advanced_card_ = {0, 0, 0, 0};
            for (HWND control : {
                     chat_section_generation_, chat_label_backend_,
                     chat_backend_, chat_label_gpu_, chat_gpu_layers_,
                     chat_label_threads_, chat_threads_, chat_label_context_,
                     chat_context_, chat_label_temperature_,
                     chat_temperature_, chat_label_top_p_, chat_top_p_,
                     chat_label_max_tokens_, chat_max_tokens_,
                     chat_label_seed_, chat_seed_, chat_label_template_,
                     chat_template_, chat_label_system_, chat_system_}) {
                ShowWindow(control, SW_HIDE);
            }
        }

        const bool can_act = !tool_pending_ && !last_reply_.empty();
        const bool show_code =
            can_act && last_reply_.find(L"```") != std::wstring::npos;
        const int action_height = can_act ? 28 : 0;
        const int view_bottom = transcript_bottom - action_height;
        const int transcript_height =
            std::max(100, view_bottom - transcript_top - 4);
        ShowWindow(chat_transcript_, SW_SHOW);
        MoveWindow(chat_transcript_, main_x, transcript_top, 1, 1, TRUE);
        ShowWindow(chat_scroll_, SW_SHOW);
        MoveWindow(chat_scroll_, main_x, transcript_top, main_width,
                   transcript_height, TRUE);
        sync_chat_bubbles();
        layout_chat_bubbles(false);
        int action_right = main_right;
        if (can_act) {
            MoveWindow(chat_copy_, action_right - 86, view_bottom + 2, 86,
                       24, TRUE);
            ShowWindow(chat_copy_, SW_SHOW);
            action_right -= 90;
            MoveWindow(chat_regenerate_, action_right - 92,
                       view_bottom + 2, 92, 24, TRUE);
            ShowWindow(chat_regenerate_, SW_SHOW);
            action_right -= 96;
            if (show_code) {
                MoveWindow(chat_copy_code_, action_right - 84,
                           view_bottom + 2, 84, 24, TRUE);
                ShowWindow(chat_copy_code_, SW_SHOW);
            } else {
                ShowWindow(chat_copy_code_, SW_HIDE);
            }
            ShowWindow(chat_edit_, SW_HIDE);
        }
        const int center_width = std::max(160, main_width - 40);
        const int empty_center =
            transcript_top +
            std::max(30, (transcript_height - 110) / 2);
        chat_empty_icon_rect_ = {0, 0, 0, 0};
        MoveWindow(chat_empty_title_, main_x + 20, empty_center,
                   center_width, 40, TRUE);
        MoveWindow(chat_empty_text_, main_x + 20, empty_center + 44,
                   center_width, 24, TRUE);

        if (tool_pending_) {
            const int tool_top = transcript_bottom + 10;
            chat_tool_card_ = {main_x, tool_top, main_right,
                               tool_top + tool_height};
            MoveWindow(chat_tool_panel_, main_x + 10, tool_top + 8,
                       main_width - 20, 52, TRUE);
            MoveWindow(chat_tool_approve_, main_x + 10, tool_top + 72, 132,
                       28, TRUE);
            MoveWindow(chat_tool_deny_, main_x + 150, tool_top + 72, 78, 28,
                       TRUE);
            MoveWindow(chat_tool_history_, main_x + 238, tool_top + 77,
                       std::max(80, main_width - 248), 18, TRUE);
            for (HWND control : {chat_tool_panel_, chat_tool_approve_,
                                 chat_tool_deny_, chat_tool_history_}) {
                ShowWindow(control, SW_SHOW);
            }
            EnableWindow(chat_tool_approve_, TRUE);
            EnableWindow(chat_tool_deny_, TRUE);
        } else {
            chat_tool_card_ = {0, 0, 0, 0};
            for (HWND control : {chat_tool_panel_, chat_tool_approve_,
                                 chat_tool_deny_, chat_tool_history_}) {
                ShowWindow(control, SW_HIDE);
            }
            EnableWindow(chat_tool_approve_, FALSE);
            EnableWindow(chat_tool_deny_, FALSE);
        }

        chat_composer_rule_ = {main_x, composer_top, main_right,
                               composer_top + 1};
        chat_composer_card_ = {main_x, composer_top, main_right,
                               composer_bottom};
        const bool has_attachments = !chat_attachments_.empty();
        const int prompt_top = composer_top + (has_attachments ? 26 : 10);
        const int prompt_height = has_attachments ? 42 : 58;
        MoveWindow(chat_attachment_label_, main_x + 14, composer_top + 4,
                   std::max(120, main_width - 48), 18, TRUE);
        MoveWindow(chat_attachment_remove_,
                   main_right - 12 - 20, composer_top + 3, 20, 20, TRUE);
        ShowWindow(chat_attachment_label_,
                   has_attachments ? SW_SHOW : SW_HIDE);
        ShowWindow(chat_attachment_remove_,
                   has_attachments ? SW_SHOW : SW_HIDE);
        MoveWindow(chat_prompt_, main_x + 10, prompt_top,
                   std::max(160, main_width - 20), prompt_height, TRUE);
        MoveWindow(chat_prompt_hint_, main_x + 13, prompt_top + 2,
                   std::max(120, main_width - 28), 20, TRUE);
        ShowWindow(chat_prompt_hint_,
                   GetWindowTextLengthW(chat_prompt_) == 0 &&
                           GetFocus() != chat_prompt_
                       ? SW_SHOW
                       : SW_HIDE);

        const int footer_y = composer_top + 76;
        const int send_width = 36;
        const int right_limit = main_right - 12 - send_width - 8;
        int footer_x = main_x + 12;
        MoveWindow(chat_attach_, footer_x, footer_y + 1, 28, 28, TRUE);
        ShowWindow(chat_attach_, SW_SHOW);
        footer_x += 32;
        const bool narrow = main_width < 520;
        int cursor = right_limit;
        if (!narrow) {
            cursor -= 28;
            MoveWindow(chat_controls_, cursor, footer_y + 1, 28, 28,
                       TRUE);
            ShowWindow(chat_controls_, SW_SHOW);
            cursor -= 4;
        } else {
            ShowWindow(chat_controls_, SW_HIDE);
        }
        cursor -= 8;
        const int model_width = std::clamp(
            cursor - footer_x - 8, 140, 300);
        cursor -= model_width;
        MoveWindow(chat_model_button_, cursor, footer_y + 1, model_width,
                   28, TRUE);
        ShowWindow(chat_model_button_, SW_SHOW);
        MoveWindow(chat_model_, main_x, transcript_top, 1, 1, TRUE);
        ShowWindow(chat_model_, SW_SHOW);
        MoveWindow(chat_browse_, main_x, prompt_top, 1, 1, TRUE);
        ShowWindow(chat_browse_, SW_SHOW);
        MoveWindow(chat_clear_, main_x + 1, prompt_top, 1, 1, TRUE);
        ShowWindow(chat_clear_, SW_SHOW);
        MoveWindow(chat_send_, main_right - 12 - send_width,
                   footer_y, send_width, 30, TRUE);
        MoveWindow(chat_stop_, main_right - 12 - send_width,
                   footer_y, send_width, 30, TRUE);
        ShowWindow(chat_stop_,
                   IsWindowEnabled(chat_stop_) ? SW_SHOW : SW_HIDE);
        ShowWindow(chat_load_, SW_HIDE);
        ShowWindow(chat_save_, SW_HIDE);

        MoveWindow(chat_status_, main_x, runtime_top + 4,
                   std::max(120, main_width - 210), 16, TRUE);
        MoveWindow(chat_context_meter_, main_right - 200, runtime_top + 4,
                   200, 16, TRUE);
    }

    void layout_models(int x, int y, int width, int height)
    {
        const int pad = 16;
        const int download_height = 142;
        const int download_top = y + height - 8 - download_height;
        const int top_area_bottom = download_top - 12;
        MoveWindow(models_section_list_, x, y, 300, 18, TRUE);
        MoveWindow(models_filter_, x, y + 22, std::min(420, width), 28,
                   TRUE);
        const int list_top = y + 58;
        const int available = top_area_bottom - list_top;
        const int list_height = std::max(120, (available * 52) / 100 - 34);
        models_list_card_ = {x, list_top, x + width, list_top + list_height};
        MoveWindow(models_header_, x + 1, list_top + 1, width - 2, 28, TRUE);
        MoveWindow(models_list_, x + 1, list_top + 29, width - 2,
                   std::max(60, list_height - 31), TRUE);
        const int model_name_width = std::max(160, (width * 42) / 100);
        ListView_SetColumnWidth(models_list_, 0, model_name_width);
        ListView_SetColumnWidth(models_list_, 1, 86);
        ListView_SetColumnWidth(models_list_, 2, 96);
        ListView_SetColumnWidth(models_list_, 3,
                                std::max(100, width - model_name_width - 86 -
                                                  96 - 76 - 24));
        ListView_SetColumnWidth(models_list_, 4, 70);
        const int actions_y = list_top + list_height + 8;
        MoveWindow(models_refresh_, x, actions_y, 82, 30, TRUE);
        MoveWindow(models_import_, x + 90, actions_y, 92, 30, TRUE);
        MoveWindow(models_delete_, x + 190, actions_y, 82, 30, TRUE);
        MoveWindow(models_use_, x + 280, actions_y, 104, 30, TRUE);
        MoveWindow(models_folder_, x + 392, actions_y, 104, 30, TRUE);
        MoveWindow(models_catalog_, x + 504, actions_y, 96, 30, TRUE);
        MoveWindow(models_status_, x + 608, actions_y + 5,
                   std::max(80, width - 608), 22, TRUE);

        const int details_label_y = actions_y + 42;
        MoveWindow(models_section_details_, x, details_label_y, 300, 18, TRUE);
        const int details_top = details_label_y + 22;
        const int details_height =
            std::max(80, top_area_bottom - details_top);
        models_details_card_ = {x, details_top, x + width,
                                details_top + details_height};
        MoveWindow(models_details_, x + 12, details_top + 8, width - 24,
                   details_height - 16, TRUE);

        models_download_card_ = {x, download_top, x + width,
                                 download_top + download_height};
        MoveWindow(models_section_download_, x + pad, download_top + 8, 300,
                   18, TRUE);
        const int url_y = download_top + 28;
        MoveWindow(download_url_label_, x + pad, url_y + 4, 121, 18, TRUE);
        const int buttons_x = x + width - pad - 250;
        MoveWindow(download_url_, x + pad + 127, url_y,
                   std::max(140, buttons_x - (x + pad + 127) - 12), 26, TRUE);
        MoveWindow(download_start_, buttons_x, url_y, 78, 26, TRUE);
        MoveWindow(download_pause_, buttons_x + 84, url_y, 78, 26, TRUE);
        MoveWindow(download_cancel_, buttons_x + 168, url_y, 78, 26, TRUE);
        const int hash_y = url_y + 30;
        MoveWindow(download_hash_label_, x + pad, hash_y + 4, 121, 18, TRUE);
        MoveWindow(download_hash_, x + pad + 127, hash_y,
                   std::max(140, width - pad * 2 - 127), 26, TRUE);
        const int progress_y = hash_y + 30;
        MoveWindow(download_progress_, x + pad, progress_y, width - pad * 2,
                   14, TRUE);
        MoveWindow(download_status_, x + pad, progress_y + 16,
                   width - pad * 2, 20, TRUE);
    }
    void layout_hardware(int x, int y, int width, int height)
    {
        hardware_card_ = {x, y, x + width, y + height - 40};
        MoveWindow(hardware_text_, x + 12, y + 10, width - 24,
                   std::max(80, height - 60), TRUE);
        MoveWindow(hardware_refresh_, x, y + height - 30, 92, 30, TRUE);
        MoveWindow(hardware_unload_, x + 100, y + height - 30, 128, 30,
                   TRUE);
    }

    void layout_benchmarks(int x, int y, int width, int height)
    {
        const int pad = 16;
        const int form_height = 132;
        bench_form_card_ = {x, y, x + width, y + form_height};
        MoveWindow(bench_section_form_, x + pad, y + 10, 300, 18, TRUE);
        const int label_y = y + 34;
        const int control_y = y + 52;
        int left = x + pad;
        MoveWindow(bench_label_model_, left, label_y, 50, 18, TRUE);
        MoveWindow(bench_model_, left, control_y, 260, 26, TRUE);
        left += 268;
        MoveWindow(bench_label_backend_, left, label_y, 60, 18, TRUE);
        MoveWindow(bench_backend_, left, control_y, 120, 26, TRUE);
        left += 132;
        MoveWindow(bench_label_tokens_, left, label_y, 50, 18, TRUE);
        MoveWindow(bench_tokens_, left, control_y, 62, 26, TRUE);
        left += 74;
        MoveWindow(bench_label_runs_, left, label_y, 42, 18, TRUE);
        MoveWindow(bench_runs_, left, control_y, 52, 26, TRUE);
        left += 64;
        MoveWindow(bench_run_, left, control_y, 120, 30, TRUE);
        MoveWindow(bench_cancel_, left + 128, control_y, 88, 30, TRUE);
        MoveWindow(bench_status_, x + width - pad - 260, y + 12, 260, 20,
                   TRUE);
        const int prompt_label_y = y + 84;
        const int prompt_y = y + 100;
        MoveWindow(bench_label_prompt_, x + pad, prompt_label_y, 60, 18, TRUE);
        MoveWindow(bench_prompt_, x + pad + 64, prompt_y,
                   width - pad * 2 - 64, 26, TRUE);

        const int content_y = y + form_height + 14;
        const int remaining = y + height - content_y;
        const int output_height = std::max(110, (remaining * 44) / 100);
        MoveWindow(bench_section_result_, x, content_y, 300, 18, TRUE);
        bench_result_card_ = {x, content_y + 22, x + width,
                              content_y + 22 + output_height};
        MoveWindow(bench_output_, x + 12, content_y + 30, width - 24,
                   std::max(60, output_height - 16), TRUE);
        const int history_y = content_y + 22 + output_height + 22;
        MoveWindow(bench_section_history_, x, history_y - 22, 300, 18, TRUE);
        bench_history_card_ = {x, history_y, x + width,
                               y + height};
        MoveWindow(bench_header_, x + 1, history_y + 1, width - 2, 28, TRUE);
        MoveWindow(bench_history_, x + 1, history_y + 29, width - 2,
                   std::max(60, y + height - history_y - 31), TRUE);
        ListView_SetColumnWidth(bench_history_, 0, 112);
        ListView_SetColumnWidth(bench_history_, 1,
                                std::max(120, (width * 30) / 100));
        ListView_SetColumnWidth(bench_history_, 2, 120);
        ListView_SetColumnWidth(bench_history_, 3, 76);
        ListView_SetColumnWidth(bench_history_, 4, 64);
        ListView_SetColumnWidth(bench_history_, 5, 64);
        ListView_SetColumnWidth(bench_history_, 6, 70);
        ShowScrollBar(bench_history_, SB_HORZ, FALSE);
        ShowScrollBar(bench_history_, SB_VERT,
                      ListView_GetItemCount(bench_history_) > 0 ? TRUE
                                                               : FALSE);
    }

    void layout_settings(int x, int y, int width, int height)
    {
        (void)height;
        const int pad = 24;
        const int card_width = std::min(920, width);
        x += (width - card_width) / 2;
        const int card_height = 508;
        settings_card_ = {x, y, x + card_width, y + card_height};
        const int label_width = 170;
        int left = x + pad;
        int top = y + 18;
        MoveWindow(settings_section_storage_, left, top, 300, 18, TRUE);
        top += 28;
        MoveWindow(settings_label_models_, left, top + 4, label_width, 18,
                   TRUE);
        MoveWindow(settings_models_, left + label_width, top,
                   card_width - pad * 2 - label_width - 112, 28, TRUE);
        MoveWindow(settings_models_browse_, x + card_width - pad - 104, top,
                   104, 28, TRUE);
        top += 38;
        MoveWindow(settings_label_download_, left, top + 4, label_width, 18,
                   TRUE);
        MoveWindow(settings_download_, left + label_width, top,
                   card_width - pad * 2 - label_width - 112, 28, TRUE);
        MoveWindow(settings_download_browse_, x + card_width - pad - 104, top,
                   104, 28, TRUE);

        top += 52;
        MoveWindow(settings_section_runtime_, left, top, 300, 18, TRUE);
        top += 28;
        MoveWindow(settings_label_backend_, left, top + 4, label_width, 18,
                   TRUE);
        MoveWindow(settings_backend_, left + label_width, top, 180, 26, TRUE);
        top += 38;
        MoveWindow(settings_label_threads_, left, top + 4, label_width, 18,
                   TRUE);
        MoveWindow(settings_threads_, left + label_width, top, 90, 28, TRUE);
        top += 38;
        MoveWindow(settings_label_context_, left, top + 4, label_width, 18,
                   TRUE);
        MoveWindow(settings_context_, left + label_width, top, 90, 28, TRUE);

        top += 52;
        MoveWindow(settings_section_appearance_, left, top, 300, 18, TRUE);
        top += 28;
        MoveWindow(settings_label_theme_, left, top + 4, label_width, 18,
                   TRUE);
        MoveWindow(settings_theme_, left + label_width, top, 180, 26, TRUE);
        top += 38;
        MoveWindow(settings_label_language_, left, top + 4, label_width, 18,
                   TRUE);
        MoveWindow(settings_language_, left + label_width, top, 180, 26,
                   TRUE);
        top += 38;
        MoveWindow(settings_label_response_language_, left, top + 4,
                   label_width, 18, TRUE);
        MoveWindow(settings_response_language_, left + label_width, top,
                   220, 26, TRUE);

        top += 48;
        MoveWindow(settings_save_, left + label_width, top, 130, 32, TRUE);
        MoveWindow(settings_status_, left + label_width + 142, top + 6,
                   std::max(100, card_width - pad * 2 - label_width - 142),
                   22, TRUE);
    }

    void layout_api(int x, int y, int width, int height)
    {
        const int pad = 16;
        const int card_height = 194;
        api_settings_card_ = {x, y, x + width, y + card_height};
        MoveWindow(api_section_settings_, x + pad, y + 10, 260, 18, TRUE);
        MoveWindow(api_status_, x + width - pad - 280, y + 10, 280, 20,
                   TRUE);
        const int label_y = y + 34;
        const int control_y = y + 52;
        int left = x + pad;
        MoveWindow(api_label_model_, left, label_y, 300, 18, TRUE);
        MoveWindow(api_model_, left, control_y, 300, 26, TRUE);
        left += 308;
        MoveWindow(api_label_host_, left, label_y, 160, 18, TRUE);
        MoveWindow(api_host_, left, control_y, 170, 26, TRUE);
        left += 178;
        MoveWindow(api_label_port_, left, label_y, 80, 18, TRUE);
        MoveWindow(api_port_, left, control_y, 80, 26, TRUE);
        const int key_y = y + 88;
        MoveWindow(api_label_key_, x + pad, key_y + 4, 70, 18, TRUE);
        MoveWindow(api_key_, x + pad + 76, key_y,
                   std::max(160, width - pad * 2 - 76 - 220), 26, TRUE);
        MoveWindow(api_generate_, x + width - pad - 212, key_y, 100, 28,
                   TRUE);
        MoveWindow(api_copy_key_, x + width - pad - 104, key_y, 104, 28,
                   TRUE);
        const int runtime_y = y + 132;
        MoveWindow(api_label_backend_, x + pad, runtime_y + 4, 70, 18, TRUE);
        MoveWindow(api_backend_, x + pad + 76, runtime_y, 160, 26, TRUE);
        MoveWindow(api_start_, x + width - pad - 250, runtime_y, 120, 30,
                   TRUE);
        MoveWindow(api_stop_, x + width - pad - 122, runtime_y, 122, 30,
                   TRUE);

        const int info_label_y = y + card_height + 14;
        MoveWindow(api_section_endpoints_, x, info_label_y, 260, 18, TRUE);
        const int info_top = info_label_y + 22;
        api_info_card_ = {x, info_top, x + width,
                          y + height};
        MoveWindow(api_info_, x + 12, info_top + 10, width - 24,
                   std::max(80, y + height - info_top - 20), TRUE);
    }

    void layout_dashboard(int x, int y, int width, int height)
    {
        const int gap = 14;
        const int card_width = std::max(180, (width - gap * 2) / 3);
        const int card_height = 104;
        dash_status_card_ = {x, y, x + card_width, y + card_height};
        dash_model_card_ = {x + card_width + gap, y,
                            x + card_width * 2 + gap, y + card_height};
        dash_gpu_card_ = {x + (card_width + gap) * 2, y,
                          x + card_width * 3 + gap * 2, y + card_height};
        MoveWindow(dash_section_status_, x + 14, y + 10, card_width - 28, 18,
                   TRUE);
        MoveWindow(dash_status_, x + 14, y + 34, card_width - 28, 22, TRUE);
        MoveWindow(dash_section_model_, x + card_width + gap + 14, y + 10,
                   card_width - 28, 18, TRUE);
        MoveWindow(dash_model_, x + card_width + gap + 14, y + 32,
                   card_width - 28, 54, TRUE);
        MoveWindow(dash_section_gpu_, x + (card_width + gap) * 2 + 14, y + 10,
                   card_width - 28, 18, TRUE);
        MoveWindow(dash_gpu_, x + (card_width + gap) * 2 + 14, y + 32,
                   card_width - 28, 54, TRUE);

        const int api_top = y + card_height + 16;
        dash_api_card_ = {x, api_top, x + width, api_top + 82};
        MoveWindow(dash_section_api_, x + 14, api_top + 10, width - 28, 18,
                   TRUE);
        MoveWindow(dash_api_state_, x + 14, api_top + 34, width - 28, 22,
                   TRUE);

        const int actions_top = api_top + 98;
        dash_actions_card_ = {x, actions_top, x + width, y + height};
        MoveWindow(dash_section_actions_, x + 14, actions_top + 10,
                   width - 28, 18, TRUE);
        int left = x + 14;
        const int button_y = actions_top + 36;
        MoveWindow(dash_chat_, left, button_y, 122, 32, TRUE);
        left += 130;
        MoveWindow(dash_models_, left, button_y, 132, 32, TRUE);
        left += 140;
        MoveWindow(dash_hardware_, left, button_y, 104, 32, TRUE);
        left += 112;
        MoveWindow(dash_api_, left, button_y, 132, 32, TRUE);
        left += 140;
        MoveWindow(dash_settings_, left, button_y, 92, 32, TRUE);
        left += 100;
        MoveWindow(dash_refresh_, left, button_y, 84, 32, TRUE);
        MoveWindow(dash_hint_, x + 14, button_y + 46,
                   std::max(100, width - 28), 22, TRUE);
    }

    void layout_logs(int x, int y, int width, int height)
    {
        MoveWindow(logs_section_, x, y, width, 18, TRUE);
        const int text_top = y + 22;
        const int text_height = std::max(160, height - 74);
        logs_card_ = {x, text_top, x + width, text_top + text_height};
        MoveWindow(logs_text_, x + 10, text_top + 10, width - 20,
                   std::max(80, text_height - 20), TRUE);
        const int buttons_y = text_top + text_height + 10;
        MoveWindow(logs_refresh_, x, buttons_y, 90, 30, TRUE);
        MoveWindow(logs_open_, x + 98, buttons_y, 150, 30, TRUE);
        MoveWindow(logs_copy_, x + 256, buttons_y, 100, 30, TRUE);
        MoveWindow(logs_status_, x + 366, buttons_y + 5,
                   std::max(100, width - 366), 22, TRUE);
    }

    void layout_about(int x, int y, int width, int height)
    {
        MoveWindow(about_section_, x, y, width, 18, TRUE);
        const int text_top = y + 22;
        const int text_height = std::max(160, height - 74);
        about_card_ = {x, text_top, x + width, text_top + text_height};
        MoveWindow(about_text_, x + 10, text_top + 10, width - 20,
                   std::max(80, text_height - 20), TRUE);
        const int buttons_y = text_top + text_height + 10;
        MoveWindow(about_data_, x, buttons_y, 150, 30, TRUE);
        MoveWindow(about_logs_, x + 158, buttons_y, 110, 30, TRUE);
        MoveWindow(about_license_, x + 276, buttons_y, 125, 30, TRUE);
        MoveWindow(about_status_, x + 410, buttons_y + 5,
                   std::max(100, width - 410), 22, TRUE);
    }

    void layout_tools(int x, int y, int width, int height)
    {
        (void)height;
        const int pad = 20;
        const int card_width = std::min(860, width);
        x += (width - card_width) / 2;
        tools_card_ = {x, y, x + card_width, y + 430};
        MoveWindow(tools_section_, x + pad, y + 16, 300, 18, TRUE);
        MoveWindow(tools_enabled_, x + pad, y + 48, card_width - pad * 2, 28,
                   TRUE);
        MoveWindow(tools_clock_, x + pad, y + 86, 200, 28, TRUE);
        MoveWindow(tools_echo_, x + pad + 210, y + 86, 200, 28, TRUE);
        MoveWindow(tools_system_, x + pad + 420, y + 86, 220, 28, TRUE);
        MoveWindow(tools_label_rounds_, x + pad, y + 132, 160, 20, TRUE);
        MoveWindow(tools_rounds_, x + pad + 160, y + 128, 80, 28, TRUE);
        MoveWindow(tools_label_timeout_, x + pad + 270, y + 132, 160, 20,
                   TRUE);
        MoveWindow(tools_timeout_, x + pad + 430, y + 128, 80, 28, TRUE);
        MoveWindow(tools_note_, x + pad, y + 176, card_width - pad * 2, 70,
                   TRUE);
        MoveWindow(tools_save_, x + pad, y + 262, 170, 32, TRUE);
        MoveWindow(tools_status_, x + pad + 184, y + 268,
                   std::max(120, card_width - pad * 2 - 184), 22, TRUE);
    }

    void layout_history(int x, int y, int width, int height)
    {
        MoveWindow(history_section_list_, x, y, 300, 18, TRUE);
        const int list_top = y + 22;
        const int list_height = std::max(160, height - 58);
        history_list_card_ = {x, list_top, x + width,
                              list_top + list_height};
        MoveWindow(history_header_, x + 1, list_top + 1, width - 2, 28, TRUE);
        MoveWindow(history_list_, x + 1, list_top + 29, width - 2,
                   std::max(60, list_height - 31), TRUE);
        ListView_SetColumnWidth(history_list_, 0,
                                std::max(180, (width * 58) / 100));
        ListView_SetColumnWidth(history_list_, 1, 170);
        ListView_SetColumnWidth(history_list_, 2, 100);
        const int top = list_top + list_height + 6;
        MoveWindow(history_refresh_, x, top, 84, 30, TRUE);
        MoveWindow(history_open_, x + 92, top, 84, 30, TRUE);
        MoveWindow(history_delete_, x + 184, top, 84, 30, TRUE);
        MoveWindow(history_new_, x + 276, top, 96, 30, TRUE);
        MoveWindow(history_export_, x + 380, top, 96, 30, TRUE);
        MoveWindow(history_status_, x + 488, top + 5,
                   std::max(100, width - 488), 22, TRUE);
    }

    std::wstring chat_title() const
    {
        return tr(L"Chat", L"\u30C1\u30E3\u30C3\u30C8");
    }

    void show_tab(int tab)
    {
        SendMessageW(hwnd_, WM_SETREDRAW, FALSE, 0);
        current_tab_ = tab;
        show_chat_model_menu(false);
        show_chat_attach_menu(false);
        TabCtrl_SetCurSel(tab_, tab);
        apply_theme_to_controls();
        if (tab == tab_api) {
            for (HWND combo : {api_model_, api_host_, api_backend_}) {
                if (auto allow = allow_dark_mode(); allow != nullptr) {
                    allow(combo, g_dark_theme ? TRUE : FALSE);
                }
                SetWindowTheme(combo,
                               g_dark_theme ? L"DarkMode_CFD" : nullptr,
                               g_dark_theme ? L"CFD" : nullptr);
                SetWindowPos(combo, nullptr, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                 SWP_FRAMECHANGED);
            }
        }
        const wchar_t* titles[kTabCount] = {
            tab_label(0), tab_label(1), tab_label(2), tab_label(3),
            tab_label(4), tab_label(5), tab_label(6), tab_label(7),
            tab_label(8), tab_label(9), tab_label(10)};
        const wchar_t* subtitles[kTabCount] = {
            tab_subtitle(0), tab_subtitle(1), tab_subtitle(2),
            tab_subtitle(3), tab_subtitle(4), tab_subtitle(5),
            tab_subtitle(6), tab_subtitle(7), tab_subtitle(8),
            tab_subtitle(9), tab_subtitle(10)};
        if (tab == tab_chat) {
            SetWindowTextW(page_title_, chat_title().c_str());
            SetWindowTextW(page_subtitle_, L"");
        } else {
            SetWindowTextW(page_title_, titles[tab]);
            SetWindowTextW(page_subtitle_, subtitles[tab]);
        }
        for (int page = 0; page < kTabCount; ++page) {
            if (page == tab) {
                continue;
            }
            for (HWND control : pages_[static_cast<std::size_t>(page)]) {
                ShowWindow(control, SW_HIDE);
            }
        }
        for (HWND control : pages_[static_cast<std::size_t>(tab)]) {
            ShowWindow(control, SW_SHOW);
        }
        apply_theme_to_controls();
        layout();
        update_chat_empty_state();
        show_chat_model_menu(false);
        if (tab == tab_dashboard) {
            refresh_dashboard();
        } else if (tab == tab_logs) {
            refresh_logs();
        } else if (tab == tab_about) {
            refresh_about();
        } else if (tab == tab_tools) {
            update_tools_fields();
        }
        for (HWND nav : nav_) {
            SendMessageW(nav, BM_SETSTATE, FALSE, 0);
            InvalidateRect(nav, nullptr, TRUE);
        }
        SendMessageW(hwnd_, WM_SETREDRAW, TRUE, 0);
        RedrawWindow(hwnd_, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        for (HWND nav : nav_) {
            UpdateWindow(nav);
        }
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
        SendMessageW(settings_theme_, CB_SETCURSEL,
                     settings_.dark_theme ? 0 : 1, 0);
        SendMessageW(settings_language_, CB_SETCURSEL,
                     language_preference_index(settings_.language), 0);
        SendMessageW(settings_response_language_, CB_SETCURSEL,
                     response_language_index(
                         preferences_.response_language),
                     0);
        InvalidateRect(settings_backend_, nullptr, TRUE);
        InvalidateRect(settings_theme_, nullptr, TRUE);
        InvalidateRect(settings_language_, nullptr, TRUE);
        InvalidateRect(settings_response_language_, nullptr, TRUE);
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
        update_context_meter();
        update_tools_fields();
    }

    void update_tools_fields()
    {
        if (tools_enabled_ == nullptr) {
            return;
        }
        SendMessageW(tools_enabled_, BM_SETCHECK,
                     settings_.tools_enabled ? BST_CHECKED : BST_UNCHECKED,
                     0);
        SendMessageW(tools_clock_, BM_SETCHECK,
                     settings_.allow_clock_tool ? BST_CHECKED : BST_UNCHECKED,
                     0);
        SendMessageW(tools_echo_, BM_SETCHECK,
                     settings_.allow_echo_tool ? BST_CHECKED : BST_UNCHECKED,
                     0);
        SendMessageW(tools_system_, BM_SETCHECK,
                     settings_.allow_system_tool ? BST_CHECKED : BST_UNCHECKED,
                     0);
        set_window_text(tools_rounds_,
                        std::to_wstring(settings_.tool_max_rounds));
        set_window_text(tools_timeout_,
                        std::to_wstring(settings_.tool_timeout_seconds));
    }

    void update_models_view_controls()
    {
        if (models_catalog_ != nullptr) {
            SetWindowTextW(models_catalog_,
                           models_catalog_view_
                               ? tr(L"Installed", L"インストール済み")
                               : tr(L"Catalog", L"カタログ"));
        }
        if (models_import_ != nullptr) {
            EnableWindow(models_import_, !models_catalog_view_);
        }
        if (models_delete_ != nullptr) {
            EnableWindow(models_delete_, !models_catalog_view_);
        }
    }

    void populate_models_list()
    {
        const int previous = selected_index(models_list_);
        const std::wstring filter = control_filter_text(models_filter_);
        if (models_catalog_view_) {
            const auto& catalog = shared::builtin_catalog();
            const MemoryInfo memory = query_memory_info();
            const GpuMemoryBudgetInfo budget = query_gpu_memory_budget();
            const std::uint64_t vram =
                budget.available ? budget.local_budget_bytes : 0;
            SendMessageW(models_list_, WM_SETREDRAW, FALSE, 0);
            ListView_DeleteAllItems(models_list_);
            int visible = 0;
            int select_row = -1;
            for (std::size_t index = 0; index < catalog.size(); ++index) {
                const auto& model = catalog[index];
                if (!shared::catalog_matches_query(model,
                                                   narrow(filter))) {
                    continue;
                }
                const auto local = std::find_if(
                    models_.begin(), models_.end(),
                    [&](const hub::ModelEntry& entry) {
                        return shared::catalog_matches_local_name(
                            model, entry.name);
                    });
                const std::wstring name = widen(model.name);
                LVITEMW item{};
                item.mask = LVIF_TEXT | LVIF_PARAM;
                item.iItem = visible;
                item.pszText = const_cast<wchar_t*>(name.c_str());
                item.lParam = static_cast<LPARAM>(index);
                const int row = ListView_InsertItem(models_list_, &item);
                const std::wstring size =
                    format_bytes(model.file_size_bytes);
                const std::wstring family = widen(model.family + " " +
                                                  model.quantization);
                const std::wstring status =
                    local != models_.end()
                        ? tr(L"local possible", L"ローカル候補")
                        : tr(L"reference", L"参照のみ");
                ListView_SetItemText(models_list_, row, 1,
                                     const_cast<wchar_t*>(size.c_str()));
                ListView_SetItemText(models_list_, row, 2,
                                     const_cast<wchar_t*>(family.c_str()));
                ListView_SetItemText(models_list_, row, 3,
                                     const_cast<wchar_t*>(status.c_str()));
                const std::wstring fit = widen(std::string(
                    shared::to_string(shared::estimate_fit(
                        model, memory.total_physical_bytes, vram))));
                ListView_SetItemText(models_list_, row, 4,
                                     const_cast<wchar_t*>(fit.c_str()));
                if (static_cast<int>(index) == previous) {
                    select_row = row;
                }
                ++visible;
            }
            if (select_row < 0 && visible > 0) {
                select_row = 0;
            }
            if (select_row >= 0) {
                ListView_SetItemState(models_list_, select_row,
                                      LVIS_SELECTED | LVIS_FOCUSED,
                                      LVIS_SELECTED | LVIS_FOCUSED);
            }
            SendMessageW(models_list_, WM_SETREDRAW, TRUE, 0);
        ShowScrollBar(models_list_, SB_VERT,
                      ListView_GetItemCount(models_list_) > 0 ? TRUE : FALSE);
            InvalidateRect(models_list_, nullptr, TRUE);
            set_window_text(
                models_status_,
                tr(std::to_wstring(visible) + L" of " +
                       std::to_wstring(catalog.size()) +
                       L" catalog reference(s); not downloaded",
                   std::to_wstring(visible) + L" / " +
                       std::to_wstring(catalog.size()) +
                       L" 件のカタログ参照（未ダウンロード）"));
            show_selected_model_details();
            update_models_view_controls();
            return;
        }
        SendMessageW(models_list_, WM_SETREDRAW, FALSE, 0);
        ListView_DeleteAllItems(models_list_);
        int visible = 0;
        int select_row = -1;
        for (std::size_t index = 0; index < models_.size(); ++index) {
            const auto& model = models_[index];
            if (!model_matches_filter(model, filter)) {
                continue;
            }
            const std::wstring display = widen(model.name);
            LVITEMW item{};
            item.mask = LVIF_TEXT | LVIF_PARAM;
            item.iItem = visible;
            item.pszText = const_cast<wchar_t*>(display.c_str());
            item.lParam = static_cast<LPARAM>(index);
            const int row = ListView_InsertItem(models_list_, &item);
            const std::wstring size = format_bytes(model.file_size);
            const std::wstring arch = widen(model.architecture);
            const std::wstring quant = widen(model.quantization);
            const std::wstring ready = model.inference_ready
                                           ? tr(L"Ready", L"可")
                                           : tr(L"No", L"不可");
            ListView_SetItemText(models_list_, row, 1,
                                 const_cast<wchar_t*>(size.c_str()));
            ListView_SetItemText(models_list_, row, 2,
                                 const_cast<wchar_t*>(arch.c_str()));
            ListView_SetItemText(models_list_, row, 3,
                                 const_cast<wchar_t*>(quant.c_str()));
            ListView_SetItemText(models_list_, row, 4,
                                 const_cast<wchar_t*>(ready.c_str()));
            if (static_cast<int>(index) == previous) {
                select_row = row;
            }
            ++visible;
        }
        if (select_row < 0 && visible > 0) {
            select_row = 0;
        }
        if (select_row >= 0) {
            ListView_SetItemState(models_list_, select_row,
                                  LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
        }
        SendMessageW(models_list_, WM_SETREDRAW, TRUE, 0);
        ShowScrollBar(models_list_, SB_VERT,
                      ListView_GetItemCount(models_list_) > 0 ? TRUE : FALSE);
        InvalidateRect(models_list_, nullptr, TRUE);
        set_window_text(
            models_status_,
            tr(std::to_wstring(visible) + L" of " +
                   std::to_wstring(models_.size()) + L" local model(s)",
               std::to_wstring(visible) + L" / " +
                   std::to_wstring(models_.size()) + L" ローカルモデル"));
        show_selected_model_details();
        update_models_view_controls();
    }

    void refresh_dashboard()
    {
        bool loaded = false;
        runtime::EngineInfo info;
        {
            std::lock_guard lock(engine_mutex_);
            if (engine_) {
                loaded = true;
                info = engine_->info();
            }
        }
        set_status(dash_status_,
                   loaded ? tr(L"Runtime ready", L"ランタイム準備完了")
                          : tr(L"Runtime idle - no model loaded",
                               L"ランタイム待機 - モデル未ロード"),
                   loaded ? g_palette.success : g_palette.muted);
        if (loaded) {
            const std::wstring model =
                widen(fs::path(info.model_path).filename().string());
            set_window_text(
                dash_model_,
                model + L"\n" + std::to_wstring(info.context_length) +
                    L" context  •  " + std::to_wstring(info.layer_count) +
                    L" layers");
            std::wstring backend = widen(info.backend_name);
            if (!info.gpu_name.empty()) {
                backend += L"\n" + widen(info.gpu_name) + L"  •  " +
                           std::to_wstring(info.gpu_layers) + L"/" +
                           std::to_wstring(info.layer_count) + L" GPU layers";
            } else {
                backend += L"\n";
                backend += tr(L"CPU backend", L"CPUバックエンド");
            }
            set_window_text(dash_gpu_, backend);
        } else {
            set_window_text(
                dash_model_,
                tr(L"No model loaded.\nOpen Chat or Models to load a local "
                   L"GGUF.",
                   L"モデル未ロード。\nチャットまたはモデル画面でローカルGGUFを"
                   L"ロードしてください。"));
            set_window_text(
                dash_gpu_,
                tr(L"CPU/GPU placement appears after loading a model.",
                   L"CPU/GPUの配置はモデルロード後に表示されます。"));
        }
        if (api_reported_running_) {
            set_status(dash_api_state_,
                       tr(L"Server running at ", L"サーバー実行中: ") +
                           api_base_,
                       g_palette.success);
        } else {
            set_status(dash_api_state_,
                       tr(L"Server stopped. Start it from Developer API.",
                          L"サーバー停止中。開発者APIから開始してください。"),
                       g_palette.muted);
        }
        if (dash_hint_ != nullptr) {
            InvalidateRect(dash_hint_, nullptr, TRUE);
        }
    }

    void refresh_logs()
    {
        if (logs_text_ == nullptr) {
            return;
        }
        const fs::path path = hub::app_data_directory() / "hub-startup.log";
        std::ifstream input(path, std::ios::binary);
        std::ostringstream buffer;
        if (input) {
            buffer << input.rdbuf();
        }
        std::wstring text = widen(buffer.str());
        if (text.empty()) {
            text = tr(
                L"No startup log is present yet.\r\n\r\n"
                L"Set NEXUS_HUB_DEBUG=1 before launching NEXUS Hub to record "
                L"startup diagnostics. Logs stay in the local data folder and "
                L"are never uploaded.",
                L"起動ログはまだありません。\r\n\r\n"
                L"起動時に NEXUS_HUB_DEBUG=1 を設定すると、起動診断を記録"
                L"します。ログはローカルのデータフォルダーに保存され、外部へ"
                L"送信されません。");
        }
        set_window_text(logs_text_, text);
        if (logs_status_ != nullptr) {
            set_status(logs_status_, path.wstring(), g_palette.muted);
        }
    }

    void refresh_about()
    {
        if (about_text_ == nullptr) {
            return;
        }
        std::wostringstream text;
        text << L"NEXUS Hub\r\n"
             << L"Version: " << widen(std::string(runtime::kVersionString))
             << L"\r\n"
             << L"Runtime: " << widen(std::string(runtime::kVersionString))
             << L"\r\n"
             << L"License: MIT (see repository LICENSE)\r\n"
             << L"Data folder: " << hub::app_data_directory().wstring()
             << L"\r\n"
             << L"Models folder: " << settings_.models_directory.wstring()
             << L"\r\n\r\n"
             << tr(L"NEXUS is a local AI platform built around an independent "
                    L"C++ inference runtime. The Hub does not wrap Ollama or "
                    L"llama.cpp. Prompts and conversations stay on this PC by "
                    L"default, and no telemetry is sent.",
                    L"NEXUSは独自C++推論ランタイムを中心としたローカルAI"
                    L"プラットフォームです。HubはOllamaやllama.cppをラップ"
                    L"しません。プロンプトと会話は既定でこのPC内に保持され、"
                    L"テレメトリは送信しません。")
             << L"\r\n\r\n"
             << tr(L"Public release status: development build, no public "
                    L"download is claimed.",
                    L"公開状況: 開発ビルド。公開ダウンロードは主張しません。")
             << L"\r\n";
        set_window_text(about_text_, text.str());
        if (about_status_ != nullptr) {
            set_status(about_status_,
                       tr(L"Local-only information", L"ローカル情報のみ"),
                       g_palette.muted);
        }
    }

    void update_sidebar_model()
    {
        std::wstring status;
        if (engine_ != nullptr) {
            status = tr(L"Loaded \x00B7 ", L"ロード済み \x00B7 ");
            status += get_window_text(chat_model_);
        } else if (!models_.empty()) {
            status = std::to_wstring(models_.size());
            status += tr(L" model(s) \x00B7 none loaded",
                         L" モデル \x00B7 未ロード");
        } else {
            status = tr(L"No model loaded", L"モデル未ロード");
        }
        set_window_text(sidebar_model_, status);
    }

    void refresh_models()
    {
        models_ = hub::scan_models(settings_.models_directory);
        populate_models_list();
        populate_model_combos();
        if (!chat_busy_) {
            set_chat_busy(false);
        }
        if (models_.empty() && engine_ == nullptr) {
            set_window_text(
                chat_status_,
                tr(L"No model loaded \x00B7 import or choose a model",
                   L"モデル未ロード \x00B7 インポートまたは選択"));
        }
        update_sidebar_model();
    }

    std::wstring recent_label(const fs::path& file) const
    {
        std::wstring label = file.stem().wstring();
        if (label.size() == 15 && label[8] == L'-') {
            label = label.substr(0, 4) + L"-" + label.substr(4, 2) +
                    L"-" + label.substr(6, 2) + L" " +
                    label.substr(9, 2) + L":" + label.substr(11, 2);
        }
        return label;
    }

    void populate_recent_list()
    {
        if (sidebar_recent_ == nullptr) {
            return;
        }
        recent_files_.clear();
        SendMessageW(sidebar_recent_, WM_SETREDRAW, FALSE, 0);
        SendMessageW(sidebar_recent_, LB_RESETCONTENT, 0, 0);
        constexpr std::size_t kRecentLimit = 6;
        for (const fs::path& file : history_files_) {
            if (file.stem().wstring() == L"last-chat") {
                continue;
            }
            recent_files_.push_back(file);
            const std::wstring label = recent_label(file);
            SendMessageW(sidebar_recent_, LB_ADDSTRING, 0,
                         reinterpret_cast<LPARAM>(label.c_str()));
            if (recent_files_.size() >= kRecentLimit) {
                break;
            }
        }
        SendMessageW(sidebar_recent_, WM_SETREDRAW, TRUE, 0);
        if (!sidebar_collapsed_) {
            ShowWindow(sidebar_recent_,
                       recent_files_.empty() ? SW_HIDE : SW_SHOW);
            ShowWindow(sidebar_recent_empty_,
                       recent_files_.empty() ? SW_SHOW : SW_HIDE);
        }
        InvalidateRect(sidebar_recent_, nullptr, TRUE);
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
                if (history_filter_active_ &&
                    lower_wide(entry.path().filename().wstring()).find(
                        history_filter_) == std::wstring::npos) {
                    continue;
                }
                history_files_.push_back(entry.path());
            }
        }
        std::sort(history_files_.begin(), history_files_.end(),
                  [](const fs::path& left, const fs::path& right) {
                      std::error_code left_error;
                      std::error_code right_error;
                      const auto left_time =
                          fs::last_write_time(left, left_error);
                      const auto right_time =
                          fs::last_write_time(right, right_error);
                      if (left_time != right_time) {
                          return left_time > right_time;
                      }
                      return left.filename().wstring() >
                             right.filename().wstring();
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
        ShowScrollBar(history_list_, SB_VERT,
                      ListView_GetItemCount(history_list_) > 0 ? TRUE : FALSE);
        InvalidateRect(history_list_, nullptr, TRUE);
        if (!history_files_.empty()) {
            ListView_SetItemState(history_list_, 0,
                                  LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
        }
        set_window_text(
            history_status_,
            tr(std::to_wstring(history_files_.size()) + L" conversation(s)",
               std::to_wstring(history_files_.size()) + L" 件の会話"));
        populate_recent_list();
    }

    void open_history_file(const fs::path& file)
    {
        std::ifstream input(file, std::ios::binary);
        if (!input) {
            set_window_text(history_status_,
                            tr(L"Cannot open conversation.",
                               L"会話を開けません。"));
            return;
        }
        std::ostringstream buffer;
        buffer << input.rdbuf();
        set_window_text(chat_transcript_, widen(buffer.str()));
        format_markdown(chat_transcript_);
        sync_chat_bubbles(true);
        SendMessageW(chat_transcript_, EM_SETSEL, 0, 0);
        SendMessageW(chat_transcript_, EM_SCROLLCARET, 0, 0);
        current_chat_file_ = file;
        last_prompt_.clear();
        last_reply_.clear();
        chat_history_.clear();
        {
            std::string role;
            std::string text;
            const auto flush = [&]() {
                if (!role.empty() && !text.empty()) {
                    chat_history_.push_back({role, text});
                }
                role.clear();
                text.clear();
            };
            std::istringstream lines(buffer.str());
            std::string line;
            while (std::getline(lines, line)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (line.rfind("You: ", 0) == 0) {
                    flush();
                    role = "user";
                    text = line.substr(5);
                } else if (line.rfind("NEXUS: ", 0) == 0) {
                    flush();
                    role = "assistant";
                    text = line.substr(7);
                } else if (line.rfind("Assistant: ", 0) == 0) {
                    flush();
                    role = "assistant";
                    text = line.substr(11);
                } else if (!line.empty() && line[0] != '#') {
                    if (!role.empty()) {
                        if (!text.empty()) {
                            text.push_back('\n');
                        }
                        text += line;
                    }
                }
            }
            flush();
        }
        chat_context_used_ = 0;
        chat_prompt_tokens_ = 0;
        chat_stream_tokens_ = 0;
        {
            std::lock_guard lock(engine_mutex_);
            chat_context_max_ = engine_ != nullptr
                                    ? engine_->info().context_length
                                    : 0;
        }
        update_context_meter();
        set_chat_busy(false);
        set_window_text(chat_status_,
                        tr(L"Opened ", L"開きました: ") +
                            file.filename().wstring());
        show_tab(tab_chat);
    }

    void open_selected_history()
    {
        const int index = selected_index(history_list_);
        if (index < 0 ||
            static_cast<std::size_t>(index) >= history_files_.size()) {
            set_window_text(history_status_,
                            tr(L"Select a conversation.",
                               L"会話を選択してください。"));
            return;
        }
        open_history_file(history_files_[static_cast<std::size_t>(index)]);
    }

    void delete_selected_history()
    {
        const int index = selected_index(history_list_);
        if (index < 0 ||
            static_cast<std::size_t>(index) >= history_files_.size()) {
            set_window_text(history_status_,
                            tr(L"Select a conversation.",
                               L"会話を選択してください。"));
            return;
        }
        const fs::path file = history_files_[static_cast<std::size_t>(index)];
        if (MessageBoxW(
                hwnd_,
                (tr(L"Delete ", L"削除しますか: ") +
                 file.filename().wstring() + L"?")
                    .c_str(),
                L"NEXUS Hub", MB_YESNO | MB_ICONWARNING) != IDYES) {
            return;
        }
        std::error_code ec;
        fs::remove(file, ec);
        if (ec) {
            set_window_text(history_status_,
                            tr(L"Delete failed.", L"削除に失敗しました。"));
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
            set_window_text(history_status_,
                            tr(L"Select a conversation.",
                               L"会話を選択してください。"));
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
            set_window_text(history_status_,
                            tr(L"Export failed.", L"エクスポートに失敗しました。"));
            return;
        }
        set_window_text(history_status_,
                        tr(L"Exported conversation.",
                           L"会話をエクスポートしました。"));
    }

    void drop_last_exchange()
    {
        if (!chat_history_.empty() &&
            chat_history_.back().role == "assistant") {
            chat_history_.pop_back();
        }
        if (!chat_history_.empty() &&
            chat_history_.back().role == "user") {
            chat_history_.pop_back();
        }
    }

    void start_new_chat()
    {
        set_window_text(chat_transcript_, L"");
        sync_chat_bubbles(true);
        chat_auto_scroll_ = true;
        set_window_text(chat_status_,
                        tr(L"New chat", L"新しい会話"));
        update_chat_empty_state();
        current_chat_file_.clear();
        chat_history_.clear();
        last_prompt_.clear();
        last_reply_.clear();
        chat_language_hint_ = shared::ResponseLanguage::automatic;
        chat_context_used_ = 0;
        chat_prompt_tokens_ = 0;
        chat_stream_tokens_ = 0;
#if defined(NEXUS_HUB_HAS_TOOLS)
        tool_pending_ = false;
        pending_tool_calls_.clear();
        pending_tool_prompt_.clear();
        tool_rounds_used_ = 0;
        tool_history_.clear();
        active_tool_request_ = {};
        update_tool_history_label();
#endif
        {
            std::lock_guard lock(engine_mutex_);
            chat_context_max_ = engine_ != nullptr
                                    ? engine_->info().context_length
                                    : 0;
        }
        update_context_meter();
        set_chat_busy(false);
        show_tab(tab_chat);
        SetFocus(chat_prompt_);
    }

    std::wstring control_filter_text(HWND control) const
    {
        return control == nullptr ? std::wstring{}
                                  : lower_wide(get_window_text(control));
    }

    bool model_matches_filter(const hub::ModelEntry& model,
                              const std::wstring& filter) const
    {
        return hub::model_matches_query(model, narrow(filter));
    }

    int combo_model_index(HWND combo) const
    {
        const int row =
            static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
        if (row < 0) {
            return -1;
        }
        const LRESULT data =
            SendMessageW(combo, CB_GETITEMDATA, static_cast<WPARAM>(row), 0);
        if (data == CB_ERR || data < 0 ||
            static_cast<std::size_t>(data) >= models_.size()) {
            return -1;
        }
        return static_cast<int>(data);
    }

    void populate_combo(HWND combo, const std::wstring& filter,
                        int preferred_model)
    {
        suppress_model_change_ = true;
        SendMessageW(combo, CB_RESETCONTENT, 0, 0);
        int first_row = -1;
        int selected_row = -1;
        for (std::size_t index = 0; index < models_.size(); ++index) {
            if (!model_matches_filter(models_[index], filter)) {
                continue;
            }
            const std::wstring display = widen(models_[index].name);
            const int row = static_cast<int>(SendMessageW(
                combo, CB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(display.c_str())));
            if (row < 0) {
                continue;
            }
            SendMessageW(combo, CB_SETITEMDATA, static_cast<WPARAM>(row),
                         static_cast<LPARAM>(index));
            if (first_row < 0) {
                first_row = row;
            }
            if (static_cast<int>(index) == preferred_model) {
                selected_row = row;
            }
        }
        if (selected_row < 0) {
            selected_row = first_row;
        }
        if (selected_row >= 0) {
            SendMessageW(combo, CB_SETCURSEL,
                         static_cast<WPARAM>(selected_row), 0);
        }
        suppress_model_change_ = false;
        InvalidateRect(combo, nullptr, TRUE);
    }

    void populate_chat_model_combo()
    {
        int preferred = combo_model_index(chat_model_);
        if (preferred < 0 && !settings_.last_model.empty()) {
            for (std::size_t index = 0; index < models_.size(); ++index) {
                if (models_[index].path == settings_.last_model) {
                    preferred = static_cast<int>(index);
                    break;
                }
            }
        }
        populate_combo(chat_model_, control_filter_text(chat_model_filter_),
                       preferred);
        update_chat_model_button();
    }

    void update_chat_model_button()
    {
        if (chat_model_button_ == nullptr) {
            return;
        }
        const int index = combo_model_index(chat_model_);
        const std::wstring label =
            index >= 0 && static_cast<std::size_t>(index) < models_.size()
                ? widen(models_[static_cast<std::size_t>(index)].name)
                : tr(L"No model", L"\u30E2\u30C7\u30EB\u306A\u3057");
        SetWindowTextW(chat_model_button_, label.c_str());
        InvalidateRect(chat_model_button_, nullptr, TRUE);
    }

    void populate_chat_model_menu()
    {
        chat_model_menu_items_.clear();
        chat_model_menu_hover_ = -1;
        const int count =
            static_cast<int>(SendMessageW(chat_model_, CB_GETCOUNT, 0, 0));
        if (count <= 0) {
            chat_model_menu_items_.push_back(
                {tr(L"No models available",
                    L"\u30E2\u30C7\u30EB\u304C\u3042\u308A\u307E\u305B\u3093"),
                 -1});
        } else {
            const std::wstring query = lower_wide(chat_model_search_);
            for (int row = 0; row < count; ++row) {
                wchar_t label[512]{};
                SendMessageW(chat_model_, CB_GETLBTEXT,
                             static_cast<WPARAM>(row),
                             reinterpret_cast<LPARAM>(label));
                if (!query.empty() &&
                    lower_wide(label).find(query) ==
                        std::wstring::npos) {
                    continue;
                }
                chat_model_menu_items_.push_back({label, row});
            }
            if (chat_model_menu_items_.empty()) {
                chat_model_menu_items_.push_back(
                    {tr(L"No matching models",
                        L"\u4E00\u81F4\u3059\u308B\u30E2\u30C7\u30EB\u306A\u3057"),
                     -1});
            }
            chat_model_menu_items_.push_back(
                {tr(L"Import model...",
                    L"\u30E2\u30C7\u30EB\u3092\u30A4\u30F3\u30DD\u30FC\u30C8..."),
                 -2});
        }
    }

    void select_chat_model_menu_row(int row)
    {
        if (row < 0 ||
            row >= static_cast<int>(chat_model_menu_items_.size())) {
            show_chat_model_menu(false);
            return;
        }
        const int combo_row = chat_model_menu_items_[
            static_cast<std::size_t>(row)].second;
        show_chat_model_menu(false);
        if (combo_row == -2) {
            start_import();
            return;
        }
        if (combo_row < 0) {
            return;
        }
        SendMessageW(chat_model_, CB_SETCURSEL,
                     static_cast<WPARAM>(combo_row), 0);
        SendMessageW(hwnd_, WM_COMMAND,
                     MAKEWPARAM(id_chat_model, CBN_SELCHANGE), 0);
        update_chat_model_button();
    }

    void draw_chat_model_menu(HDC dc)
    {
        RECT panel = chat_model_menu_rect_;
        if (panel.right <= panel.left || panel.bottom <= panel.top) {
            return;
        }
        FillRect(dc, &panel, surface_brush_);
        HBRUSH border_brush = CreateSolidBrush(g_palette.border);
        FrameRect(dc, &panel, border_brush);
        DeleteObject(border_brush);
        SetBkMode(dc, TRANSPARENT);
        const int selected = static_cast<int>(
            SendMessageW(chat_model_, CB_GETCURSEL, 0, 0));
        const int row_height = ui_px(30);
        const int top_padding = ui_px(5);
        const int search_height = ui_px(30);
        RECT search_rect{panel.left + ui_px(8), panel.top + ui_px(4),
                         panel.right - ui_px(8),
                         panel.top + search_height};
        SetTextColor(dc, chat_model_search_.empty() ? g_palette.muted
                                                    : g_palette.text);
        const std::wstring search_text =
            chat_model_search_.empty()
                ? tr(L"Search models...", L"\u30E2\u30C7\u30EB\u3092\u691C\u7D22...")
                : tr(L"Search: ", L"\u691C\u7D22: ") + chat_model_search_;
        const HGDIOBJ search_font = SelectObject(dc, small_font_);
        DrawTextW(dc, search_text.c_str(), -1, &search_rect,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                      DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, search_font);
        for (std::size_t index = 0;
             index < chat_model_menu_items_.size(); ++index) {
            RECT row{panel.left + ui_px(4),
                     panel.top + search_height + top_padding +
                         static_cast<int>(index) * row_height,
                     panel.right - ui_px(4),
                     panel.top + search_height + top_padding +
                         static_cast<int>(index + 1) * row_height -
                         ui_px(2)};
            if (row.top >= panel.bottom) {
                break;
            }
            const int combo_row = chat_model_menu_items_[index].second;
            const bool active = combo_row >= 0 &&
                                combo_row == selected;
            const bool hover =
                static_cast<int>(index) == chat_model_menu_hover_;
            if (active || hover) {
                HBRUSH row_brush = CreateSolidBrush(
                    active ? g_palette.accent_dim
                           : g_palette.surface_hover);
                FillRect(dc, &row, row_brush);
                DeleteObject(row_brush);
            }
            SetTextColor(dc, active ? g_palette.text : g_palette.muted);
            RECT text_rect = row;
            text_rect.left += ui_px(8);
            text_rect.right -= ui_px(6);
            const HGDIOBJ old_font = SelectObject(dc, small_font_);
            DrawTextW(
                dc,
                chat_model_menu_items_[index].first.c_str(), -1,
                &text_rect,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                    DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(dc, old_font);
        }
    }

    void show_chat_model_menu(bool show)
    {
        if (chat_model_button_ == nullptr || chat_scroll_ == nullptr) {
            return;
        }
        if (!show) {
            if (chat_model_menu_open_) {
                chat_model_menu_open_ = false;
                chat_model_menu_hover_ = -1;
                InvalidateRect(chat_scroll_, nullptr, FALSE);
            }
            return;
        }
        show_chat_attach_menu(false);
        chat_model_search_.clear();
        populate_chat_model_menu();
        const int count = static_cast<int>(
            chat_model_menu_items_.size());
        if (count <= 0) {
            return;
        }
        RECT client{};
        GetClientRect(chat_scroll_, &client);
        const int width = std::min(
            ui_px(360), std::max(ui_px(200),
                                 static_cast<int>(client.right) -
                                     ui_px(24)));
        const int rows = std::min(8, count);
        const int height = (rows + 1) * ui_px(30) + ui_px(10);
        const int x = std::max(ui_px(8),
                               static_cast<int>(client.right) - width -
                                   ui_px(10));
        const int y = std::max(ui_px(8),
                               static_cast<int>(client.bottom) - height -
                                   ui_px(10));
        chat_model_menu_rect_ = {x, y, x + width, y + height};
        chat_model_menu_open_ = true;
        chat_model_menu_hover_ = -1;
        SetFocus(chat_scroll_);
        InvalidateRect(chat_scroll_, nullptr, FALSE);
    }

    void refresh_chat_model_menu()
    {
        if (!chat_model_menu_open_) {
            return;
        }
        populate_chat_model_menu();
        const int count = static_cast<int>(
            chat_model_menu_items_.size());
        RECT client{};
        GetClientRect(chat_scroll_, &client);
        const int width = std::min(
            ui_px(360), std::max(ui_px(200),
                                 static_cast<int>(client.right) -
                                     ui_px(24)));
        const int rows = std::min(8, std::max(1, count));
        const int height = (rows + 1) * ui_px(30) + ui_px(10);
        const int x = std::max(ui_px(8),
                               static_cast<int>(client.right) - width -
                                   ui_px(10));
        const int y = std::max(ui_px(8),
                               static_cast<int>(client.bottom) - height -
                                   ui_px(10));
        chat_model_menu_rect_ = {x, y, x + width, y + height};
        chat_model_menu_hover_ = -1;
        InvalidateRect(chat_scroll_, nullptr, FALSE);
    }

    void populate_model_combos()
    {
        populate_chat_model_combo();
        int preferred = -1;
        if (!settings_.last_model.empty()) {
            for (std::size_t index = 0; index < models_.size(); ++index) {
                if (models_[index].path == settings_.last_model) {
                    preferred = static_cast<int>(index);
                    break;
                }
            }
        }
        for (HWND combo : {bench_model_, api_model_}) {
            populate_combo(combo, {}, preferred);
        }
    }

    bool select_combo_model(HWND combo, int model_index)
    {
        const int count =
            static_cast<int>(SendMessageW(combo, CB_GETCOUNT, 0, 0));
        for (int row = 0; row < count; ++row) {
            const LRESULT data = SendMessageW(combo, CB_GETITEMDATA,
                                             static_cast<WPARAM>(row), 0);
            if (data == model_index) {
                suppress_model_change_ = true;
                SendMessageW(combo, CB_SETCURSEL, static_cast<WPARAM>(row),
                             0);
                suppress_model_change_ = false;
                return true;
            }
        }
        return false;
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
        if (models_catalog_view_) {
            const auto& catalog = shared::builtin_catalog();
            if (index < 0 ||
                static_cast<std::size_t>(index) >= catalog.size()) {
                set_window_text(models_details_,
                                L"Select a catalog entry to inspect it.");
                return;
            }
            const auto& model = catalog[static_cast<std::size_t>(index)];
            const MemoryInfo memory = query_memory_info();
            const GpuMemoryBudgetInfo budget = query_gpu_memory_budget();
            const std::uint64_t vram =
                budget.available ? budget.local_budget_bytes : 0;
            const auto local = std::find_if(
                models_.begin(), models_.end(),
                [&](const hub::ModelEntry& entry) {
                    return shared::catalog_matches_local_name(model,
                                                              entry.name);
                });
            std::wostringstream text;
            text << L"Name: " << widen(model.name) << L"\r\n"
                 << L"Developer: " << widen(model.developer) << L"\r\n"
                 << L"Family: " << widen(model.family) << L"\r\n"
                 << L"Parameters: " << std::fixed << std::setprecision(2)
                 << model.parameters_billion << L"B\r\n"
                 << L"Quantization: " << widen(model.quantization) << L"\r\n"
                 << L"Size: " << format_bytes(model.file_size_bytes) << L"\r\n"
                 << L"Context: " << model.context_length << L"\r\n"
                 << L"License: " << widen(model.license) << L"\r\n"
                 << L"Source: " << widen(model.source_url) << L"\r\n"
                 << L"Runtime: " << widen(model.runtime_status) << L"\r\n"
                 << L"Japanese: " << widen(model.japanese_status) << L"\r\n"
                 << L"Local: "
                 << (local != models_.end() ? L"possible match"
                                            : L"not downloaded")
                 << L"\r\n"
                 << L"Fit: "
                 << widen(std::string(shared::to_string(
                        shared::estimate_fit(
                            model, memory.total_physical_bytes, vram))));
            set_window_text(models_details_, text.str());
            return;
        }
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
        const int index = combo_model_index(combo);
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

    void update_context_meter()
    {
        if (chat_context_meter_ == nullptr) {
            return;
        }
        std::wstring text;
        if (chat_context_max_ == 0) {
            text = tr(L"Context N/A", L"コンテキスト N/A");
        } else {
            text = widen(shared::format_context_compact(
                chat_context_used_, chat_context_max_));
            if (shared::context_near_limit(chat_context_used_,
                                           chat_context_max_)) {
                text += tr(L" / near limit", L" / 上限間近");
            }
        }
        text += L"  \x00B7  ";
        switch (preferences_.response_language) {
        case shared::ResponseLanguage::english: text += L"EN"; break;
        case shared::ResponseLanguage::japanese: text += L"JA"; break;
        default: text += tr(L"AUTO", L"自動"); break;
        }
        set_status(chat_context_meter_, text,
                   shared::context_near_limit(chat_context_used_,
                                              chat_context_max_)
                       ? g_palette.danger
                       : g_palette.muted);
    }

    void update_chat_empty_state()
    {
        const bool chat = current_tab_ == tab_chat;
        const bool empty = chat &&
                           GetWindowTextLengthW(chat_transcript_) == 0;
        ShowWindow(chat_empty_title_, SW_HIDE);
        ShowWindow(chat_empty_text_, SW_HIDE);
        ShowWindow(chat_empty_icon_, SW_HIDE);
        for (HWND suggestion : chat_suggest_) {
            ShowWindow(suggestion, SW_HIDE);
        }
        const bool conversation = chat && !empty;
        const bool can_act =
            conversation && !tool_pending_ && !last_reply_.empty();
        const bool show_code =
            can_act && last_reply_.find(L"```") != std::wstring::npos;
        for (HWND action : {chat_copy_, chat_regenerate_}) {
            ShowWindow(action, can_act ? SW_SHOW : SW_HIDE);
        }
        ShowWindow(chat_copy_code_, show_code ? SW_SHOW : SW_HIDE);
        ShowWindow(chat_edit_, SW_HIDE);
        const bool state_changed =
            empty != chat_empty_state_ ||
            can_act != chat_actions_state_;
        chat_empty_state_ = empty;
        chat_actions_state_ = can_act;
        if (chat) {
            sync_chat_bubbles();
            if (state_changed) {
                layout();
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }

    void set_status(HWND control, const std::wstring& text, COLORREF color)
    {
        if (control == nullptr) {
            return;
        }
        status_colors_[control] = color;
        set_window_text(control, text);
        InvalidateRect(control, nullptr, TRUE);
    }

    void set_neutral_status(HWND control, const std::wstring& text)
    {
        if (control == nullptr) {
            return;
        }
        status_colors_.erase(control);
        set_window_text(control, text);
        InvalidateRect(control, nullptr, TRUE);
    }

    void set_chat_busy(bool busy, bool generating = false)
    {
        chat_busy_ = busy;
        chat_generating_ = busy && generating;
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
        const bool has_model = !model_path_for_combo(chat_model_).empty();
        EnableWindow(chat_send_, !busy && has_model);
        EnableWindow(chat_stop_, busy && generating);
        ShowWindow(chat_send_, busy ? SW_HIDE : SW_SHOW);
        ShowWindow(chat_stop_,
                   busy && generating ? SW_SHOW : SW_HIDE);
        EnableWindow(chat_clear_, !busy);
        EnableWindow(chat_save_, !busy);
        EnableWindow(chat_copy_, !busy && !last_reply_.empty());
        EnableWindow(chat_regenerate_,
                     !busy && has_model && !last_prompt_.empty());
        EnableWindow(chat_edit_,
                     !busy && has_model && !last_prompt_.empty());
        EnableWindow(chat_copy_code_, !busy && !last_reply_.empty());
        EnableWindow(chat_tool_approve_, !busy && tool_pending_);
        EnableWindow(chat_tool_deny_, !busy && tool_pending_);
        if (current_tab_ == tab_chat && chat_scroll_ != nullptr) {
            layout_chat_bubbles(false);
        }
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
        set_window_text(
            chat_status_,
            tr(L"Loading model (weights may be copied to the GPU)...",
               L"モデルをロード中（重みをGPUへコピーする場合があります）..."));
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

    void request_send()
    {
        if (chat_busy_) {
            return;
        }
        const std::wstring prompt =
            trim_prompt(get_window_text(chat_prompt_));
        if (prompt.empty()) {
            return;
        }
        if (engine_ == nullptr) {
            pending_prompt_ = prompt;
            send_after_load_ = true;
            set_window_text(
                chat_status_,
                tr(L"Loading the selected model for the first message...",
                   L"最初のメッセージのためにモデルをロードしています..."));
            start_load();
            return;
        }
        set_window_text(chat_prompt_, prompt);
        start_generation();
    }

#if defined(NEXUS_HUB_HAS_TOOLS)
    server::ToolRequest build_hub_tool_request() const
    {
        server::ToolRequest request;
        if (!settings_.tools_enabled) {
            return request;
        }
        const auto object_schema = []() {
            server::JsonValue schema = server::JsonValue::make_object();
            schema.object["type"] = server::JsonValue::make_string("object");
            schema.object["properties"] = server::JsonValue::make_object();
            return schema;
        };
        if (settings_.allow_clock_tool) {
            server::ToolDefinition tool;
            tool.name = "hub_clock";
            tool.description =
                "Read the local system clock. Read-only and side-effect free.";
            tool.parameters = object_schema();
            request.definitions.push_back(std::move(tool));
        }
        if (settings_.allow_echo_tool) {
            server::ToolDefinition tool;
            tool.name = "hub_echo";
            tool.description =
                "Echo back the exact text only when the user explicitly asks "
                "to echo it. Never use this tool to answer a general question.";
            tool.parameters = object_schema();
            server::JsonValue text = server::JsonValue::make_object();
            text.object["type"] = server::JsonValue::make_string("string");
            text.object["minLength"] = server::JsonValue::make_number(1);
            tool.parameters.object["properties"].object["text"] =
                std::move(text);
            server::JsonValue required = server::JsonValue::make_array();
            required.array.push_back(
                server::JsonValue::make_string("text"));
            tool.parameters.object["required"] = std::move(required);
            request.definitions.push_back(std::move(tool));
        }
        if (settings_.allow_system_tool) {
            server::ToolDefinition tool;
            tool.name = "hub_system_info";
            tool.description =
                "Read measured CPU, RAM, and GPU information. Read-only.";
            tool.parameters = object_schema();
            request.definitions.push_back(std::move(tool));
        }
        request.enabled = !request.definitions.empty();
        request.selection.mode = server::ToolChoiceMode::automatic;
        request.selection.parallel = true;
        request.selection.max_calls = 4;
        return request;
    }

    std::string execute_hub_tool(const server::ToolCall& call) const
    {
        if (call.name == "hub_clock") {
            SYSTEMTIME time{};
            GetLocalTime(&time);
            wchar_t buffer[64]{};
            swprintf_s(buffer, L"%04u-%02u-%02uT%02u:%02u:%02u",
                       time.wYear, time.wMonth, time.wDay, time.wHour,
                       time.wMinute, time.wSecond);
            server::JsonValue root = server::JsonValue::make_object();
            root.object["time"] = server::JsonValue::make_string(
                narrow(buffer));
            root.object["timezone"] =
                server::JsonValue::make_string("local");
            root.object["source"] =
                server::JsonValue::make_string("GetLocalTime");
            return root.dump();
        }
        if (call.name == "hub_echo") {
            const auto* text = call.arguments.find("text");
            if (text == nullptr || !text->is_string()) {
                throw std::runtime_error("hub_echo requires a string text");
            }
            server::JsonValue root = server::JsonValue::make_object();
            root.object["text"] =
                server::JsonValue::make_string(text->string);
            return root.dump();
        }
        if (call.name == "hub_system_info") {
            const runtime::CpuInfo cpu = runtime::CpuInfo::query();
            const runtime::MemoryInfo memory = runtime::query_memory_info();
            const runtime::VulkanDeviceInfo gpu =
                runtime::query_preferred_vulkan_device();
            server::JsonValue root = server::JsonValue::make_object();
            root.object["cpu"] =
                server::JsonValue::make_string(cpu.brand);
            root.object["logical_cores"] =
                server::JsonValue::make_number(cpu.logical_cores);
            root.object["physical_cores"] =
                server::JsonValue::make_number(cpu.physical_cores);
            root.object["ram_total_bytes"] = server::JsonValue::make_number(
                static_cast<double>(memory.total_physical_bytes));
            root.object["ram_available_bytes"] =
                server::JsonValue::make_number(
                    static_cast<double>(memory.available_physical_bytes));
            root.object["gpu_available"] =
                server::JsonValue::make_bool(gpu.available);
            if (gpu.available) {
                root.object["gpu"] =
                    server::JsonValue::make_string(gpu.name);
                root.object["vram_bytes"] =
                    server::JsonValue::make_number(
                        static_cast<double>(gpu.device_local_memory_bytes));
            }
            root.object["source"] =
                server::JsonValue::make_string("NEXUS measured system info");
            return root.dump();
        }
        throw std::runtime_error("unknown Hub tool: " + call.name);
    }

    std::string execute_hub_tool_with_timeout(const server::ToolCall& call,
                                              int timeout_seconds) const
    {
        auto future = std::async(std::launch::async, [this, call]() {
            return execute_hub_tool(call);
        });
        const auto deadline =
            std::chrono::steady_clock::now() +
            std::chrono::seconds(timeout_seconds);
        while (future.wait_for(std::chrono::milliseconds(50)) !=
               std::future_status::ready) {
            if (cancel_.load()) {
                throw std::runtime_error("tool cancelled");
            }
            if (std::chrono::steady_clock::now() >= deadline) {
                throw std::runtime_error(
                    "tool timed out after " +
                    std::to_string(timeout_seconds) + " seconds");
            }
        }
        return future.get();
    }

    void update_tool_history_label()
    {
        if (chat_tool_history_ == nullptr) {
            return;
        }
        std::wstring text = tr(L"Tool calls this chat: ",
                                L"この会話のTool呼び出し: ") +
                            std::to_wstring(tool_history_.size());
        if (!tool_history_.empty()) {
            text += L"  |  " + tool_history_.back();
        }
        set_window_text(chat_tool_history_, text);
    }

    void present_tool_calls(const server::ParsedToolResponse& parsed)
    {
        pending_tool_calls_ = parsed.calls;
        tool_pending_ = true;
        ++tool_rounds_used_;
        std::wostringstream display;
        display << tr(L"Tool approval required", L"Toolの承認が必要です")
                << L"  (" << tool_rounds_used_ << L"/"
                << settings_.tool_max_rounds << L")\r\n";
        for (std::size_t index = 0; index < parsed.calls.size(); ++index) {
            display << (index + 1) << L". "
                    << widen(parsed.calls[index].name) << L"\r\n"
                    << widen(parsed.calls[index].arguments.dump())
                    << L"\r\n";
        }
        display << tr(L"No tool has been executed. Review the name and "
                       L"arguments, then approve or deny.",
                      L"Toolはまだ実行されていません。名前と引数を確認し、"
                      L"承認または拒否してください。");
        set_window_text(chat_tool_panel_, display.str());
        update_tool_history_label();
        set_status(chat_status_,
                   tr(L"Tool approval required. Nothing was executed.",
                      L"Toolの承認待ちです。何も実行していません。"),
                   g_palette.warning);
        set_chat_busy(false);
        EnableWindow(chat_send_, FALSE);
        layout();
        RedrawWindow(hwnd_, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }

    void deny_tool_calls()
    {
        if (!tool_pending_) {
            return;
        }
        for (const auto& call : pending_tool_calls_) {
            tool_history_.push_back(widen(call.name) + L": denied");
        }
        tool_pending_ = false;
        pending_tool_calls_.clear();
        append_chat_text(
                    L"\r\n[tool] Denied by user. No tool was executed.\r\n");
        if (!chat_history_.empty() &&
            chat_history_.back().role == "assistant") {
            chat_history_.push_back(
                {"user", "The user denied the tool call. Do not execute it."});
        }
        set_status(chat_status_,
                   tr(L"Tool call denied. No tool was executed.",
                      L"Tool呼び出しを拒否しました。何も実行していません。"),
                   g_palette.muted);
        update_tool_history_label();
        set_chat_busy(false);
        layout();
    }

    void approve_tool_calls()
    {
        if (!tool_pending_) {
            return;
        }
        const auto calls = pending_tool_calls_;
        const int timeout = settings_.tool_timeout_seconds;
        const int max_rounds = settings_.tool_max_rounds;
        const int rounds = tool_rounds_used_;
        tool_pending_ = false;
        pending_tool_calls_.clear();
        set_chat_busy(true, true);
        set_status(chat_status_,
                   tr(L"Executing approved tool...",
                      L"承認済みToolを実行中..."),
                   g_palette.warning);
        layout();
        join_worker();
        worker_ = std::thread([this, calls, timeout, max_rounds, rounds]() {
            std::wostringstream display;
            std::wostringstream prompt;
            std::vector<std::wstring> names;
            bool error = false;
            display << L"\r\n[tool] Executing " << calls.size()
                    << L" approved call(s)\r\n";
            prompt << L"Real tool results from the application. Use only these "
                      L"results; do not invent tool output.\r\n";
            for (const auto& call : calls) {
                names.push_back(widen(call.name));
                display << L"- " << widen(call.name) << L"("
                        << widen(call.arguments.dump()) << L")\r\n";
                try {
                    if (cancel_.load()) {
                        throw std::runtime_error("cancelled");
                    }
                    const std::string value =
                        execute_hub_tool_with_timeout(call, timeout);
                    display << L"  result: " << widen(value) << L"\r\n";
                    prompt << L"call_id=" << widen(call.id)
                           << L" name=" << widen(call.name)
                           << L" result=" << widen(value) << L"\r\n";
                } catch (const std::exception& exception) {
                    error = true;
                    const std::string message = exception.what();
                    display << L"  error: " << widen(message) << L"\r\n";
                    prompt << L"call_id=" << widen(call.id)
                           << L" name=" << widen(call.name)
                           << L" error=" << widen(message) << L"\r\n";
                }
            }
            prompt << L"Continue the answer using the real results above. "
                      L"Do not claim to have executed any other tool.";
            auto* payload = new hub::ToolExecutionPayload{
                prompt.str(), display.str(), std::move(names), error,
                rounds >= max_rounds};
            if (!PostMessageW(hwnd_, WM_APP_TOOL_DONE, 0,
                              reinterpret_cast<LPARAM>(payload))) {
                delete payload;
            }
        });
    }

    void handle_tool_done(hub::ToolExecutionPayload* payload)
    {
        std::unique_ptr<hub::ToolExecutionPayload> value(payload);
        append_chat_text( value->display);
        for (const auto& name : value->tool_names) {
            tool_history_.push_back(name + L": executed");
        }
        tool_history_.push_back(value->error ? L"tool error" : L"tool ok");
        update_tool_history_label();
        save_chat_transcript(true);
        if (value->limit_reached) {
            chat_history_.push_back({"user", narrow(value->prompt)});
            set_status(chat_status_,
                       tr(L"Tool round limit reached. Review the results and "
                          L"send a new message.",
                          L"Tool回数上限に達しました。結果を確認し、新しい"
                          L"メッセージを送信してください。"),
                       g_palette.warning);
            set_chat_busy(false);
            return;
        }
        pending_tool_prompt_ = value->prompt;
        set_chat_busy(false);
        start_generation();
    }

    void handle_tool_failed(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        append_chat_text( L"\r\n[tool error] " + *payload +
                                          L"\r\n");
        set_status(chat_status_, tr(L"Tool execution failed",
                                    L"Tool実行に失敗しました"),
                   g_palette.danger);
        tool_history_.push_back(L"tool failure");
        update_tool_history_label();
        set_chat_busy(false);
    }
#endif

    void start_generation()
    {
        if (chat_busy_ || engine_ == nullptr) {
            return;
        }
        const bool tool_followup = !pending_tool_prompt_.empty();
        std::wstring prompt =
            tool_followup ? pending_tool_prompt_
                          : trim_prompt(get_window_text(chat_prompt_));
        if (prompt.empty()) {
            return;
        }
        std::wstring display_prompt =
            tool_followup ? std::wstring{} : prompt;
        if (!tool_followup) {
            for (const ChatAttachment& attachment : chat_attachments_) {
                display_prompt += L"\n[Attached: " + attachment.name + L"]";
                prompt += L"\n\n[Attached: " + attachment.name + L"]\n" +
                          attachment.content;
            }
        }
        pending_tool_prompt_.clear();
        if (!tool_followup) {
            tool_rounds_used_ = 0;
        }
        const auto config = generation_config_from_ui();
        const int template_index = static_cast<int>(
            SendMessageW(chat_template_, CB_GETCURSEL, 0, 0));
        const std::wstring system_prompt = get_window_text(chat_system_);
        if (const shared::ResponseLanguage explicit_language =
                shared::detect_explicit_language(narrow(prompt));
            explicit_language != shared::ResponseLanguage::automatic) {
            chat_language_hint_ = explicit_language;
        }
        const shared::ResponseLanguage answer_language =
            shared::resolve_response_language(
                preferences_.response_language, chat_language_hint_,
                narrow(prompt));
        std::string system_text = narrow(system_prompt);
        if (answer_language != shared::ResponseLanguage::automatic) {
            system_text =
                shared::apply_language_instruction(system_text,
                                                   answer_language);
        }
#if defined(NEXUS_HUB_HAS_TOOLS)
        active_tool_request_ = build_hub_tool_request();
        if (active_tool_request_.enabled) {
            if (!system_text.empty()) {
                system_text += "\n\n";
            }
            system_text +=
                server::build_tool_instructions(active_tool_request_);
        }
#endif

        std::string framed;
        bool context_compressed = false;
        {
            std::lock_guard lock(engine_mutex_);
            runtime::Engine* engine = engine_.get();
            if (engine == nullptr) {
                return;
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
            const auto count_tokens = [&](std::string_view text) {
                try {
                    return static_cast<std::uint32_t>(
                        engine->tokenizer()
                            .encode(text,
                                    runtime::EncodeOptions{false, false})
                            .size());
                } catch (const std::exception&) {
                    return static_cast<std::uint32_t>(text.size() / 4 + 1);
                }
            };
            const auto format = [&](const shared::ContextPlan& value,
                                    bool include_summary) {
                std::vector<ChatTurn> turns;
                if (!system_text.empty()) {
                    turns.push_back({ChatRole::system, system_text});
                }
                if (include_summary && !value.summary.empty()) {
                    turns.push_back({ChatRole::system, value.summary});
                }
                for (const auto& message : value.messages) {
                    turns.push_back({message.role == "assistant"
                                         ? ChatRole::assistant
                                         : ChatRole::user,
                                     message.text});
                }
                turns.push_back({ChatRole::user, narrow(prompt)});
                return format_chat_messages(kind, turns, true);
            };
            const auto exact_tokens = [&](const std::string& text) {
                try {
                    return static_cast<std::uint32_t>(
                        engine->tokenizer()
                            .encode(text, runtime::EncodeOptions{
                                              engine->info().add_bos, true})
                            .size());
                } catch (const std::exception&) {
                    return static_cast<std::uint32_t>(text.size() / 4 + 1);
                }
            };
            const std::uint32_t context = engine->info().context_length;
            shared::ContextPlan plan =
                shared::plan_context(system_text, {}, chat_history_,
                                     context, count_tokens,
                                     config.max_new_tokens +
                                         count_tokens(narrow(prompt)) + 16);
            framed = format(plan, true);
            std::uint32_t exact = exact_tokens(framed);
            if (plan.action != shared::ContextAction::none) {
                shared::ContextPlan full;
                full.system_prompt = system_text;
                full.messages = chat_history_;
                plan.original_tokens = exact_tokens(format(full, false));
            }
            while (exact + config.max_new_tokens > context &&
                   !plan.messages.empty()) {
                plan.messages.erase(plan.messages.begin());
                ++plan.removed_messages;
                plan.action = shared::ContextAction::rebuild;
                framed = format(plan, true);
                exact = exact_tokens(framed);
            }
            if (exact + config.max_new_tokens > context &&
                !plan.summary.empty()) {
                plan.action = shared::ContextAction::rebuild;
                plan.summary.clear();
                plan.used_extractive_summary = false;
                framed = format(plan, true);
                exact = exact_tokens(framed);
            }
            if (exact + config.max_new_tokens > context) {
                set_window_text(chat_prompt_, display_prompt);
                chat_context_used_ = exact;
                chat_context_max_ = context;
                update_context_meter();
                set_status(chat_status_,
                           tr(L"Message exceeds the model context; shorten it "
                              L"or raise the context.",
                              L"メッセージがコンテキストを超えています。短くする"
                              L"か、コンテキストを増やしてください。"),
                           g_palette.danger);
                return;
            }
            context_compressed =
                plan.action != shared::ContextAction::none &&
                plan.removed_messages > 0;
            chat_prompt_tokens_ = exact;
            chat_stream_tokens_ = 0;
            chat_context_max_ = context;
            chat_context_used_ = exact;
            update_context_meter();
        }

        set_window_text(chat_prompt_, L"");
        SetFocus(chat_prompt_);
        last_prompt_ = display_prompt;
        last_reply_.clear();
        chat_auto_scroll_ = true;
        chat_history_.push_back({"user", narrow(prompt)});
        if (tool_followup) {
            append_chat_text(
                        L"\r\nTool results sent to model.\r\nNEXUS: ");
        } else {
            append_chat_text(
                        L"\r\nYou: " + display_prompt + L"\r\nNEXUS: ");
            chat_attachments_.clear();
            update_chat_attachment_label();
        }
        update_chat_empty_state();
        set_chat_busy(true, true);
        set_window_text(
            chat_status_,
            context_compressed
                ? tr(L"Generating (context compressed)...",
                     L"生成中（コンテキスト圧縮）...")
                : tr(L"Generating...", L"生成中..."));
        cancel_.store(false);
        join_worker();
        worker_ = std::thread([this, framed, config]() {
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
                      << format_bytes(result.stats.kv_cache_bytes)
                      << L"\r\ncache: "
                      << result.stats.cached_prompt_tokens
                      << L" reused / " << result.stats.prefill_tokens
                      << L" prefill tokens";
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

    void update_chat_attachment_label()
    {
        if (chat_attachment_label_ == nullptr) {
            return;
        }
        std::wstring text;
        for (const ChatAttachment& attachment : chat_attachments_) {
            if (!text.empty()) {
                text += L"  \xC2\xB7  ";
            }
            text += attachment.name;
            text += L" (" + format_bytes(attachment.size) + L")";
        }
        set_window_text(chat_attachment_label_, text);
        const bool has = !chat_attachments_.empty();
        ShowWindow(chat_attachment_label_,
                   has && current_tab_ == tab_chat ? SW_SHOW : SW_HIDE);
        ShowWindow(chat_attachment_remove_,
                   has && current_tab_ == tab_chat ? SW_SHOW : SW_HIDE);
        if (current_tab_ == tab_chat) {
            layout();
        }
    }

    bool attach_path(const fs::path& path)
    {
        std::wstring extension = lower_wide(path.extension().wstring());
        const bool image = extension == L".png" || extension == L".jpg" ||
                           extension == L".jpeg" || extension == L".gif" ||
                           extension == L".webp" || extension == L".bmp";
        if (image) {
            set_status(
                chat_status_,
                tr(L"Image attachments are not supported by the current "
                   L"local runtime yet. Choose a text or code file.",
                   L"現在のローカルランタイムは画像添付に未対応です。"
                   L"テキストまたはコードファイルを選んでください。"),
                g_palette.warning);
            return false;
        }
        std::error_code error;
        const std::uint64_t size = fs::file_size(path, error);
        constexpr std::uint64_t kMaxAttachment = 1024 * 1024;
        if (error || size > kMaxAttachment) {
            set_status(chat_status_,
                       tr(L"Attachments must be readable and at most 1 MiB.",
                          L"添付は読み取り可能かつ1 MiB以下にしてください。"),
                       g_palette.warning);
            return false;
        }
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            set_status(chat_status_,
                       tr(L"Could not read the attached file.",
                          L"添付ファイルを読み込めませんでした。"),
                       g_palette.danger);
            return false;
        }
        std::string data(static_cast<std::size_t>(size), '\0');
        if (size > 0) {
            input.read(data.data(), static_cast<std::streamsize>(size));
        }
        ChatAttachment attachment;
        attachment.path = path;
        attachment.name = path.filename().wstring();
        attachment.size = size;
        attachment.content = widen(data);
        chat_attachments_.push_back(std::move(attachment));
        update_chat_attachment_label();
        set_status(chat_status_,
                   tr(L"Attached ", L"添付しました: ") +
                       path.filename().wstring(),
                   g_palette.success);
        SetFocus(chat_prompt_);
        return true;
    }

    void attach_file_to_prompt(bool image_only = false)
    {
        wchar_t file[MAX_PATH]{};
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = hwnd_;
        dialog.lpstrFile = file;
        dialog.nMaxFile = MAX_PATH;
        dialog.lpstrTitle =
            image_only ? tr(L"Attach an image", L"画像を添付")
                       : tr(L"Attach a file", L"ファイルを添付");
        dialog.lpstrFilter =
            image_only
                ? L"Images (*.png;*.jpg;*.jpeg;*.gif;*.webp;*.bmp)\0"
                  L"*.png;*.jpg;*.jpeg;*.gif;*.webp;*.bmp\0"
                : L"Text and data (*.txt;*.md;*.json;*.csv;*.cpp;*.h;"
                  L"*.py;*.js;*.ts)\0"
                  L"*.txt;*.md;*.json;*.csv;*.cpp;*.h;*.py;*.js;*.ts\0"
                  L"All files (*.*)\0*.*\0";
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
                       OFN_HIDEREADONLY | OFN_ALLOWMULTISELECT;
        if (!GetOpenFileNameW(&dialog)) {
            return;
        }
        std::wstring first(file);
        const std::wstring directory = first;
        std::size_t position = first.size() + 1;
        bool multiple = false;
        while (position < MAX_PATH && file[position] != L'\0') {
            attach_path(fs::path(directory) / &file[position]);
            multiple = true;
            position += wcslen(&file[position]) + 1;
        }
        if (!multiple) {
            attach_path(fs::path(first));
        }
    }

    void remove_chat_attachments()
    {
        chat_attachments_.clear();
        update_chat_attachment_label();
    }

    void show_chat_attach_menu(bool show)
    {
        if (chat_scroll_ == nullptr) {
            return;
        }
        if (show) {
            show_chat_model_menu(false);
        }
        if (!show) {
            if (chat_attach_menu_open_) {
                chat_attach_menu_open_ = false;
                chat_attach_menu_hover_ = -1;
                InvalidateRect(chat_scroll_, nullptr, FALSE);
            }
            return;
        }
        RECT client{};
        GetClientRect(chat_scroll_, &client);
        const int width = std::min(
            ui_px(320), std::max(ui_px(220),
                                 static_cast<int>(client.right) -
                                     ui_px(24)));
        const int height = ui_px(3 * 30 + 10);
        const int x = ui_px(10);
        const int y = std::max(
            ui_px(8), static_cast<int>(client.bottom) - height - ui_px(10));
        chat_attach_menu_rect_ = {x, y, x + width, y + height};
        chat_attach_menu_open_ = true;
        chat_attach_menu_hover_ = -1;
        InvalidateRect(chat_scroll_, nullptr, FALSE);
    }

    void draw_chat_attach_menu(HDC dc)
    {
        RECT panel = chat_attach_menu_rect_;
        if (panel.right <= panel.left || panel.bottom <= panel.top) {
            return;
        }
        FillRect(dc, &panel, surface_brush_);
        HBRUSH border_brush = CreateSolidBrush(g_palette.border);
        FrameRect(dc, &panel, border_brush);
        DeleteObject(border_brush);
        SetBkMode(dc, TRANSPARENT);
        const std::wstring rows[] = {
            tr(L"Choose file...", L"ファイルを選択..."),
            tr(L"Choose image...", L"画像を選択..."),
            tr(L"Drop files on the window",
               L"ウィンドウにファイルをドロップ")};
        const int row_height = ui_px(30);
        for (int index = 0; index < 3; ++index) {
            RECT row{panel.left + ui_px(4),
                     panel.top + ui_px(5) + index * row_height,
                     panel.right - ui_px(4),
                     panel.top + ui_px(5) + (index + 1) * row_height -
                         ui_px(2)};
            if (index == chat_attach_menu_hover_) {
                HBRUSH row_brush =
                    CreateSolidBrush(g_palette.surface_hover);
                FillRect(dc, &row, row_brush);
                DeleteObject(row_brush);
            }
            SetTextColor(dc, g_palette.text);
            RECT text_rect = row;
            text_rect.left += ui_px(8);
            const HGDIOBJ old_font = SelectObject(dc, small_font_);
            DrawTextW(dc, rows[index].c_str(), -1, &text_rect,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                          DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(dc, old_font);
        }
    }

    void select_chat_attach_menu_row(int row)
    {
        show_chat_attach_menu(false);
        if (row == 0) {
            attach_file_to_prompt(false);
        } else if (row == 1) {
            attach_file_to_prompt(true);
        }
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
        bool model_loaded = false;
        {
            std::lock_guard lock(engine_mutex_);
            model_loaded = engine_ != nullptr;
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
        EnableWindow(hardware_unload_, model_loaded ? TRUE : FALSE);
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
        settings.dark_theme =
            SendMessageW(settings_theme_, CB_GETCURSEL, 0, 0) != 1;
        const std::string previous_language = settings_.language;
        settings.language = language_preference_from_index(
            static_cast<int>(SendMessageW(settings_language_,
                                          CB_GETCURSEL, 0, 0)));
        const bool language_change_pending =
            settings.language != previous_language;
        shared::Preferences preferences = preferences_;
        preferences.response_language = response_language_from_index(
            static_cast<int>(SendMessageW(settings_response_language_,
                                          CB_GETCURSEL, 0, 0)));
        settings.first_run_complete = true;
        std::error_code ec;
        fs::create_directories(settings.models_directory, ec);
        fs::create_directories(settings.download_directory, ec);
        std::string error;
        if (!hub::save_settings(settings, error)) {
            set_status(settings_status_, L"Save failed: " + widen(error),
                       g_palette.danger);
            return;
        }
        if (!shared::save_preferences(preferences, error)) {
            set_status(settings_status_,
                       L"Settings saved, but answer language failed: " +
                           widen(error),
                       g_palette.danger);
            return;
        }
        preferences_ = preferences;
        const bool theme_changed = settings.dark_theme != settings_.dark_theme;
        settings_ = settings;
        if (theme_changed) {
            apply_theme(settings_.dark_theme, false);
        }
        set_status(settings_status_,
                   language_change_pending
                       ? tr(L"Settings saved. Restart Hub to apply the language.",
                            L"設定を保存しました。言語の変更はHubの再起動後に"
                            L"反映されます。")
                       : tr(L"Settings saved.", L"設定を保存しました。"),
                   g_palette.success);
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
            sync_chat_bubbles(true, true);
            current_chat_file_ = file;
        }
    }
    void save_chat_transcript(bool automatic)
    {
        const std::wstring raw_text = get_window_text(chat_transcript_);
        std::wstring text;
        text.reserve(raw_text.size() + 64);
        for (std::size_t index = 0; index < raw_text.size(); ++index) {
            if (raw_text[index] == L'\r') {
                text += L"\r\n";
                if (index + 1 < raw_text.size() &&
                    raw_text[index + 1] == L'\n') {
                    ++index;
                }
            } else if (raw_text[index] == L'\n') {
                text += L"\r\n";
            } else {
                text += raw_text[index];
            }
        }
        if (text.empty()) {
            if (!automatic) {
                set_window_text(chat_status_,
                                tr(L"Nothing to save.",
                                   L"保存する内容がありません。"));
            }
            return;
        }
        const fs::path directory = hub::app_data_directory() / "conversations";
        std::error_code ec;
        fs::create_directories(directory, ec);
        if (ec) {
            if (!automatic) {
                set_window_text(
                    chat_status_,
                    tr(L"Cannot create conversations directory.",
                       L"会話フォルダーを作成できません。"));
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
                SetWindowTextW(page_title_, chat_title().c_str());
                set_window_text(
                    chat_status_,
                    tr(L"Chat saved: ", L"会話を保存しました: ") +
                        explicit_file.filename().wstring());
            } else {
                set_window_text(chat_status_,
                                tr(L"Failed to save chat.",
                                   L"会話の保存に失敗しました。"));
            }
        }
    }
    void handle_load_done(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        (void)payload;
        set_status(chat_status_, tr(L"Model ready", L"モデル準備完了"),
                   g_palette.success);
        append_chat_text(
                    L"Loaded " + get_window_text(chat_model_) + L"\r\n");
        format_markdown(chat_transcript_);
        update_chat_empty_state();
        {
            std::lock_guard lock(engine_mutex_);
            if (engine_ != nullptr) {
                chat_context_max_ = engine_->info().context_length;
                chat_context_used_ = 0;
                chat_prompt_tokens_ = 0;
                chat_stream_tokens_ = 0;
            }
        }
        update_context_meter();
        set_chat_busy(false);
        update_sidebar_model();
        if (send_after_load_) {
            send_after_load_ = false;
            const std::wstring pending = std::move(pending_prompt_);
            pending_prompt_.clear();
            if (!pending.empty()) {
                set_window_text(chat_prompt_, pending);
                start_generation();
            }
        }
    }

    void handle_load_failed(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        send_after_load_ = false;
        pending_prompt_.clear();
        set_status(chat_status_, tr(L"Load failed", L"ロード失敗"),
                   g_palette.danger);
        chat_context_used_ = 0;
        chat_context_max_ = 0;
        update_context_meter();
        set_chat_busy(false);
        update_sidebar_model();
        MessageBoxW(hwnd_, payload->c_str(), L"NEXUS Hub - load failed",
                    MB_OK | MB_ICONERROR);
    }

    void handle_generation_failed(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        if (!chat_history_.empty() &&
            chat_history_.back().role == "user") {
            chat_history_.pop_back();
        }
        append_chat_text( L"\r\n[error] " + *payload + L"\r\n");
        set_status(chat_status_, L"Generation failed", g_palette.danger);
        set_chat_busy(false);
    }

    void handle_benchmark_done(hub::BenchmarkPayload* payload)
    {
        std::unique_ptr<hub::BenchmarkPayload> value(payload);
        set_window_text(bench_output_, value->display);
        set_status(bench_status_, L"Benchmark complete.", g_palette.success);
        append_benchmark_history(value->history_line);
        EnableWindow(bench_run_, TRUE);
        EnableWindow(bench_cancel_, FALSE);
        chat_busy_ = false;
    }

    void handle_benchmark_failed(std::wstring* text)
    {
        std::unique_ptr<std::wstring> payload(text);
        set_window_text(bench_output_, *payload);
        set_status(bench_status_, L"Benchmark failed", g_palette.danger);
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
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC dc = BeginPaint(hwnd_, &paint);
            if (dc != nullptr) {
                RECT client{};
                GetClientRect(hwnd_, &client);
                const int width = client.right - client.left;
                const int height = client.bottom - client.top;
                if (width > 0 && height > 0) {
                    HDC memory = CreateCompatibleDC(dc);
                    HBITMAP bitmap =
                        CreateCompatibleBitmap(dc, width, height);
                    if (memory != nullptr && bitmap != nullptr) {
                        const HGDIOBJ previous =
                            SelectObject(memory, bitmap);
                        painting_buffered_ = true;
                        handle_message(WM_ERASEBKGND,
                                       reinterpret_cast<WPARAM>(memory), 0);
                        painting_buffered_ = false;
                        BitBlt(dc, 0, 0, width, height, memory, 0, 0,
                               SRCCOPY);
                        SelectObject(memory, previous);
                    }
                    if (bitmap != nullptr) {
                        DeleteObject(bitmap);
                    }
                    if (memory != nullptr) {
                        DeleteDC(memory);
                    }
                }
            }
            EndPaint(hwnd_, &paint);
            return 0;
        }
        case WM_ERASEBKGND: {
            // The screen erase is suppressed; the complete surface is drawn
            // into a memory DC by WM_PAINT and copied in one BitBlt.
            if (!painting_buffered_) {
                return 1;
            }
            HDC dc = reinterpret_cast<HDC>(wparam);
            RECT client{};
            GetClientRect(hwnd_, &client);
            FillRect(dc, &client, background_brush_);
            const LONG sidebar_width = ui_px(sidebar_collapsed_
                                                 ? kSidebarCollapsedWidth
                                                 : kSidebarWidth);
            RECT sidebar{0, 0, sidebar_width, client.bottom};
            FillRect(dc, &sidebar, sidebar_brush_);
            const int icon_x = ui_px(sidebar_collapsed_ ? 20 : 22);
            const int icon_y = ui_px(18);
            const int icon_size = ui_px(32);
            if (icon_big_ != nullptr) {
                DrawIconEx(dc, icon_x, icon_y, icon_big_, icon_size,
                           icon_size, 0, nullptr, DI_NORMAL);
            } else {
                RECT logo{icon_x, icon_y, icon_x + icon_size,
                          icon_y + icon_size};
                draw_rounded_card(dc, logo, g_palette.accent,
                                  g_palette.accent, ui_px(9));
            }
            HBRUSH border = CreateSolidBrush(g_palette.border);
            if (!sidebar_collapsed_) {
                RECT search_card{
                    ui_px(sidebar_search_card_.left),
                    ui_px(sidebar_search_card_.top),
                    ui_px(sidebar_search_card_.right),
                    ui_px(sidebar_search_card_.bottom)};
                draw_rounded_card(dc, search_card, g_palette.surface,
                                  g_palette.surface, ui_px(8));
            }

            const auto card = [&](const RECT& logical,
                                  COLORREF fill = g_palette.surface) {
                RECT physical{ui_px(logical.left), ui_px(logical.top),
                              ui_px(logical.right), ui_px(logical.bottom)};
                draw_rounded_card(dc, physical, fill, g_palette.border,
                                  ui_px(8));
            };
            if (current_tab_ == tab_chat) {
                if (chat_composer_card_.right > chat_composer_card_.left) {
                    RECT composer{ui_px(chat_composer_card_.left),
                                  ui_px(chat_composer_card_.top),
                                  ui_px(chat_composer_card_.right),
                                  ui_px(chat_composer_card_.bottom)};
                    draw_rounded_card(dc, composer, g_palette.surface,
                                      g_palette.border, ui_px(10));
                }
                if (chat_advanced_open_) {
                    RECT panel{ui_px(chat_advanced_card_.left),
                               ui_px(chat_advanced_card_.top),
                               ui_px(chat_advanced_card_.right),
                               ui_px(chat_advanced_card_.bottom)};
                    FillRect(dc, &panel, background_brush_);
                    RECT edge{panel.left, panel.top, panel.left + 1,
                              panel.bottom};
                    FillRect(dc, &edge, border);
                }
                if (tool_pending_) {
                    card(chat_tool_card_, g_palette.surface_raised);
                }
            } else if (current_tab_ == tab_models) {
                card(models_list_card_);
                card(models_details_card_);
                card(models_download_card_);
            } else if (current_tab_ == tab_hardware) {
                card(hardware_card_);
            } else if (current_tab_ == tab_benchmarks) {
                card(bench_form_card_);
                card(bench_result_card_);
                card(bench_history_card_);
            } else if (current_tab_ == tab_settings) {
                card(settings_card_);
            } else if (current_tab_ == tab_history) {
                card(history_list_card_);
            } else if (current_tab_ == tab_api) {
                card(api_settings_card_);
                card(api_info_card_);
            } else if (current_tab_ == tab_dashboard) {
                card(dash_status_card_);
                card(dash_model_card_);
                card(dash_gpu_card_);
                card(dash_api_card_);
                card(dash_actions_card_);
            } else if (current_tab_ == tab_logs) {
                card(logs_card_);
            } else if (current_tab_ == tab_about) {
                card(about_card_);
            } else if (current_tab_ == tab_tools) {
                card(tools_card_);
            }
            DeleteObject(border);
            return 1;
        }
        case WM_CTLCOLORBTN: {
            HDC dc = reinterpret_cast<HDC>(wparam);
            SetBkMode(dc, OPAQUE);
            SetTextColor(dc, g_palette.text);
            SetBkColor(dc, g_palette.sidebar);
            return reinterpret_cast<LRESULT>(sidebar_brush_);
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wparam);
            HWND control = reinterpret_cast<HWND>(lparam);
            if (control == chat_empty_title_ || control == chat_empty_text_ ||
                control == chat_status_ || control == chat_context_meter_ ||
                control == chat_prompt_hint_) {
                const auto status = status_colors_.find(control);
                if (status != status_colors_.end()) {
                    SetTextColor(dc, status->second);
                } else if (control == chat_empty_title_) {
                    SetTextColor(dc, g_palette.text);
                } else {
                    SetTextColor(dc, g_palette.muted);
                }
                SetBkMode(dc, OPAQUE);
                SetBkColor(dc, g_palette.sidebar);
                if (control == chat_prompt_hint_) {
                    SetBkColor(dc, g_palette.surface);
                    return reinterpret_cast<LRESULT>(surface_brush_);
                }
                return reinterpret_cast<LRESULT>(sidebar_brush_);
            }
            const LONG style = GetWindowLongW(control, GWL_STYLE);
            const auto status = status_colors_.find(control);
            if (status != status_colors_.end()) {
                SetTextColor(dc, status->second);
            } else if (std::find(muted_labels_.begin(), muted_labels_.end(),
                                 control) != muted_labels_.end()) {
                SetTextColor(dc, g_palette.muted);
            } else {
                SetTextColor(dc, g_palette.text);
            }
            if ((style & ES_READONLY) != 0) {
                SetBkColor(dc, g_palette.surface);
                return reinterpret_cast<LRESULT>(surface_brush_);
            }
            SetBkMode(dc, TRANSPARENT);
            const auto background = label_surfaces_.find(control);
            if (background != label_surfaces_.end()) {
                if (background->second == 1) {
                    return reinterpret_cast<LRESULT>(background_brush_);
                }
                if (background->second == 2) {
                    return reinterpret_cast<LRESULT>(sidebar_brush_);
                }
                return reinterpret_cast<LRESULT>(surface_brush_);
            }
            return reinterpret_cast<LRESULT>(background_brush_);
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = reinterpret_cast<HDC>(wparam);
            HWND control = reinterpret_cast<HWND>(lparam);
            SetBkMode(dc, OPAQUE);
            SetTextColor(dc, g_palette.text);
            if (control == chat_prompt_) {
                SetBkColor(dc, g_palette.surface);
                return reinterpret_cast<LRESULT>(surface_brush_);
            }
            if (control == sidebar_recent_) {
                SetBkColor(dc, g_palette.sidebar);
                return reinterpret_cast<LRESULT>(sidebar_brush_);
            }
            SetBkColor(dc, g_palette.surface_raised);
            return reinterpret_cast<LRESULT>(field_brush_);
        }
        case WM_THEMECHANGED:
            apply_theme_to_controls();
            RedrawWindow(hwnd_, nullptr, nullptr,
                         RDW_INVALIDATE | RDW_ALLCHILDREN);
            return 0;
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
            info->ptMaxTrackSize.x = ui_px(4096);
            info->ptMaxTrackSize.y = ui_px(4096);
            return 0;
        }
        case WM_MEASUREITEM: {
            auto* item = reinterpret_cast<MEASUREITEMSTRUCT*>(lparam);
            if (item != nullptr && item->CtlType == ODT_LISTBOX &&
                item->CtlID == id_sidebar_recent) {
                item->itemHeight = static_cast<UINT>(ui_px(30));
                return TRUE;
            }
            break;
        }
        case WM_DRAWITEM: {
            auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lparam);
            if (item != nullptr && item->CtlType == ODT_BUTTON &&
                item->CtlID == id_chat_model_button) {
                FillRect(item->hDC, &item->rcItem, surface_brush_);
                const bool pressed =
                    (item->itemState & ODS_SELECTED) != 0;
                const bool focused =
                    (item->itemState & ODS_FOCUS) != 0;
                if (pressed || focused) {
                    RECT row = item->rcItem;
                    InflateRect(&row, -2, -2);
                    draw_rounded_card(item->hDC, row,
                                      g_palette.surface_hover,
                                      focused ? g_palette.accent
                                              : g_palette.surface_hover,
                                      ui_px(7));
                }
                SetBkMode(item->hDC, TRANSPARENT);
                SetTextColor(item->hDC,
                             !IsWindowEnabled(item->hwndItem)
                                 ? g_palette.muted
                                 : g_palette.text);
                wchar_t text[128]{};
                GetWindowTextW(item->hwndItem, text, 128);
                RECT text_rect = item->rcItem;
                text_rect.left += 8;
                text_rect.right -= 26;
                DrawTextW(item->hDC, text, -1, &text_rect,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_END_ELLIPSIS | DT_NOPREFIX);
                RECT chevron = item->rcItem;
                chevron.left = chevron.right - 24;
                chevron.right -= 6;
                const HGDIOBJ old_font =
                    SelectObject(item->hDC, icon_font_);
                SetTextColor(item->hDC, g_palette.muted);
                DrawTextW(item->hDC, L"\xE70D", -1, &chevron,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE |
                              DT_NOPREFIX);
                SelectObject(item->hDC, old_font);
                return TRUE;
            }
            if (item != nullptr &&
                item->CtlType == ODT_STATIC &&
                (item->CtlID == id_models_header ||
                 item->CtlID == id_bench_header ||
                 item->CtlID == id_history_header)) {
                draw_list_header(item);
                return TRUE;
            }
            if (item != nullptr && item->CtlType == ODT_LISTBOX &&
                item->CtlID == id_sidebar_recent) {
                wchar_t text[256]{};
                SendMessageW(item->hwndItem, LB_GETTEXT,
                             static_cast<WPARAM>(item->itemID),
                             reinterpret_cast<LPARAM>(text));
                FillRect(item->hDC, &item->rcItem, sidebar_brush_);
                const bool selected =
                    (item->itemState & ODS_SELECTED) != 0;
                if (selected) {
                    RECT row = item->rcItem;
                    InflateRect(&row, -2, -1);
                    HBRUSH row_brush =
                        CreateSolidBrush(g_palette.surface_hover);
                    FillRect(item->hDC, &row, row_brush);
                    DeleteObject(row_brush);
                }
                SetBkMode(item->hDC, TRANSPARENT);
                SetTextColor(item->hDC, selected ? g_palette.text
                                                 : g_palette.muted);
                RECT text_rect = item->rcItem;
                text_rect.left += 10;
                text_rect.right -= 8;
                DrawTextW(item->hDC, text, -1, &text_rect,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_END_ELLIPSIS | DT_NOPREFIX);
                return TRUE;
            }
            if (item == nullptr || item->CtlType != ODT_BUTTON) {
                break;
            }
            const bool disabled =
                (item->itemState & ODS_DISABLED) != 0 ||
                !IsWindowEnabled(item->hwndItem);
            const bool pressed = (item->itemState & ODS_SELECTED) != 0;
            const bool focused = (item->itemState & ODS_FOCUS) != 0;
            wchar_t text[128]{};
            GetWindowTextW(item->hwndItem, text, 128);

            const int nav_tab = tab_for_nav_id(item->CtlID);
            if (nav_tab >= 0) {
                const bool active = nav_tab == current_tab_;
                const bool in_header = nav_tab == tab_settings;
                FillRect(item->hDC, &item->rcItem,
                         in_header ? background_brush_ : sidebar_brush_);
                if (active && !in_header && !sidebar_collapsed_) {
                    RECT bar = item->rcItem;
                    bar.right = bar.left + 2;
                    bar.top += 7;
                    bar.bottom -= 7;
                    HBRUSH bar_brush =
                        CreateSolidBrush(g_palette.accent_alt);
                    FillRect(item->hDC, &bar, bar_brush);
                    DeleteObject(bar_brush);
                }
                const wchar_t* glyph = tab_glyph(nav_tab);
                SetBkMode(item->hDC, TRANSPARENT);
                RECT icon_rect = item->rcItem;
                RECT text_rect = item->rcItem;
                const HGDIOBJ old_font =
                    SelectObject(item->hDC, icon_font_);
                if (in_header) {
                    icon_rect.left += 8;
                    icon_rect.right = icon_rect.left + 24;
                    SetTextColor(item->hDC, active ? g_palette.accent_alt
                                                   : g_palette.muted);
                    DrawTextW(item->hDC, glyph, -1, &icon_rect,
                              DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                                  DT_NOPREFIX);
                    SelectObject(item->hDC, old_font);
                    text_rect.left += 34;
                    text_rect.right -= 6;
                    SetTextColor(item->hDC, active ? g_palette.text
                                                   : g_palette.muted);
                    DrawTextW(item->hDC, text, -1, &text_rect,
                              DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                                  DT_END_ELLIPSIS);
                } else if (sidebar_collapsed_) {
                    icon_rect.left = 0;
                    icon_rect.right = item->rcItem.right - item->rcItem.left;
                    SetTextColor(item->hDC, active ? g_palette.accent_alt
                                                   : g_palette.muted);
                    DrawTextW(item->hDC, glyph, -1, &icon_rect,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE |
                                  DT_NOPREFIX);
                    SelectObject(item->hDC, old_font);
                } else {
                    icon_rect.left += 14;
                    icon_rect.right = icon_rect.left + 26;
                    SetTextColor(item->hDC, active ? g_palette.accent_alt
                                                   : g_palette.muted);
                    DrawTextW(item->hDC, glyph, -1, &icon_rect,
                              DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                                  DT_NOPREFIX);
                    SelectObject(item->hDC, old_font);
                    text_rect.left += 46;
                    text_rect.right -= 10;
                    SetTextColor(item->hDC, active ? g_palette.text
                                                   : g_palette.muted);
                    DrawTextW(item->hDC, text, -1, &text_rect,
                              DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                                  DT_END_ELLIPSIS);
                }
                if (focused) {
                    RECT focus_rect = item->rcItem;
                    InflateRect(&focus_rect, -3, -3);
                    HBRUSH focus_brush =
                        CreateSolidBrush(g_palette.accent);
                    FrameRect(item->hDC, &focus_rect, focus_brush);
                    DeleteObject(focus_brush);
                }
                return TRUE;
            }
            if (item->CtlID == id_nav_new_chat) {
                FillRect(item->hDC, &item->rcItem, sidebar_brush_);
                if (pressed || focused) {
                    RECT pill = item->rcItem;
                    InflateRect(&pill, -2, -1);
                    draw_rounded_card(item->hDC, pill, g_palette.surface_hover,
                                      focused ? g_palette.border
                                              : g_palette.surface_hover,
                                      ui_px(8));
                }
                SetBkMode(item->hDC, TRANSPARENT);
                SetTextColor(item->hDC, g_palette.accent);
                RECT plus_rect = item->rcItem;
                plus_rect.left += 16;
                plus_rect.right = plus_rect.left + 24;
                const HGDIOBJ old_font =
                    SelectObject(item->hDC, icon_font_);
                DrawTextW(item->hDC, L"\xE710", -1, &plus_rect,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_NOPREFIX);
                SelectObject(item->hDC, old_font);
                RECT text_rect = item->rcItem;
                text_rect.left += 44;
                text_rect.right -= 12;
                DrawTextW(item->hDC, text, -1, &text_rect,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_END_ELLIPSIS);
                return TRUE;
            }
            if (is_checkbox_control(item->CtlID)) {
                FillRect(item->hDC, &item->rcItem, sidebar_brush_);
                const bool checked =
                    SendMessageW(item->hwndItem, BM_GETCHECK, 0, 0) ==
                    BST_CHECKED;
                RECT box = item->rcItem;
                box.left += 2;
                box.right = box.left + 14;
                box.top += (box.bottom - box.top - 14) / 2;
                box.bottom = box.top + 14;
                HBRUSH box_brush = CreateSolidBrush(
                    checked ? g_palette.accent : g_palette.background);
                HPEN box_pen = CreatePen(PS_SOLID, 1,
                                         checked ? g_palette.accent
                                                  : g_palette.border);
                const HGDIOBJ old_brush =
                    SelectObject(item->hDC, box_brush);
                const HGDIOBJ old_pen = SelectObject(item->hDC, box_pen);
                Rectangle(item->hDC, box.left, box.top, box.right,
                          box.bottom);
                SelectObject(item->hDC, old_pen);
                SelectObject(item->hDC, old_brush);
                DeleteObject(box_pen);
                DeleteObject(box_brush);
                if (checked) {
                    SetBkMode(item->hDC, TRANSPARENT);
                    SetTextColor(item->hDC, RGB(255, 255, 255));
                    RECT check = box;
                    const HGDIOBJ old_font =
                        SelectObject(item->hDC, icon_font_);
                    DrawTextW(item->hDC, L"\xE73E", -1, &check,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE |
                                  DT_NOPREFIX);
                    SelectObject(item->hDC, old_font);
                }
                SetBkMode(item->hDC, TRANSPARENT);
                SetTextColor(item->hDC, disabled ? g_palette.muted
                                                 : g_palette.text);
                RECT text_rect = item->rcItem;
                text_rect.left = box.right + 10;
                text_rect.right -= 6;
                DrawTextW(item->hDC, text, -1, &text_rect,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_END_ELLIPSIS | DT_NOPREFIX);
                if (focused) {
                    RECT focus_rect = item->rcItem;
                    InflateRect(&focus_rect, -2, -2);
                    HBRUSH focus_brush =
                        CreateSolidBrush(g_palette.accent);
                    FrameRect(item->hDC, &focus_rect, focus_brush);
                    DeleteObject(focus_brush);
                }
                return TRUE;
            }
            COLORREF fill = g_palette.surface_raised;
            COLORREF border = g_palette.border;
            COLORREF text_color = g_palette.text;
            const ButtonKind kind = button_kind(item->CtlID);
            const bool on_background = button_on_background(item->CtlID);
            if (disabled) {
                fill = on_background ? g_palette.background
                                     : g_palette.surface;
                text_color = g_palette.muted;
            } else if (kind == ButtonKind::primary) {
                fill = pressed ? g_palette.accent_hover : g_palette.accent;
                border = fill;
                text_color = RGB(255, 255, 255);
            } else if (kind == ButtonKind::danger) {
                fill = pressed ? g_palette.surface_hover
                               : (on_background ? g_palette.background
                                                : g_palette.surface);
                border = on_background ? fill : g_palette.danger;
                text_color = g_palette.danger;
            } else if (kind == ButtonKind::ghost) {
                fill = pressed ? g_palette.surface_hover
                               : (on_background ? g_palette.background
                                                : g_palette.surface);
                border = pressed ? g_palette.border : fill;
                text_color = pressed ? g_palette.text : g_palette.muted;
            } else if (pressed) {
                fill = g_palette.surface_hover;
                border = g_palette.accent;
            }
            if (focused && !disabled) {
                border = g_palette.accent;
            }
            if (item->CtlID == id_nav_toggle) {
                FillRect(item->hDC, &item->rcItem, sidebar_brush_);
            } else {
                FillRect(item->hDC, &item->rcItem,
                         button_on_background(item->CtlID)
                             ? background_brush_
                             : surface_brush_);
            }
            draw_rounded_card(item->hDC, item->rcItem, fill, border,
                              ui_px(10));
            SetBkMode(item->hDC, TRANSPARENT);
            SetTextColor(item->hDC, text_color);
            if (icon_only_control(item->CtlID)) {
                RECT glyph_rect = item->rcItem;
                const HGDIOBJ old_font =
                    SelectObject(item->hDC, icon_font_);
                DrawTextW(item->hDC, control_glyph(item->CtlID), -1,
                          &glyph_rect,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE |
                              DT_NOPREFIX);
                SelectObject(item->hDC, old_font);
                if (focused && !disabled) {
                    RECT focus_rect = item->rcItem;
                    InflateRect(&focus_rect, -3, -3);
                    HBRUSH focus_brush =
                        CreateSolidBrush(g_palette.accent);
                    FrameRect(item->hDC, &focus_rect, focus_brush);
                    DeleteObject(focus_brush);
                }
                return TRUE;
            }
            RECT text_rect = item->rcItem;
            text_rect.left += 8;
            text_rect.right -= 8;
            DrawTextW(item->hDC, text, -1, &text_rect,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE |
                          DT_END_ELLIPSIS);
            return TRUE;
        }
        case WM_SIZE:
            if (wparam != SIZE_MINIMIZED) {
                layout();
            }
            return 0;
        case WM_TIMER:
            if (wparam == 1) {
                check_api_process();
                if (current_tab_ == tab_hardware) {
                    update_hardware();
                }
            }
            return 0;
        case WM_NOTIFY: {
            auto* header = reinterpret_cast<LPNMHDR>(lparam);
            if (header->code == NM_CUSTOMDRAW &&
                (header->hwndFrom == models_list_ ||
                 header->hwndFrom == bench_history_ ||
                 header->hwndFrom == history_list_)) {
                return draw_list_row(
                    reinterpret_cast<NMLVCUSTOMDRAW*>(lparam));
            }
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
        case WM_DROPFILES: {
            HDROP drop = reinterpret_cast<HDROP>(wparam);
            const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
            for (UINT index = 0; index < count; ++index) {
                const UINT length =
                    DragQueryFileW(drop, index, nullptr, 0);
                std::wstring path(length, L'\0');
                if (length > 0) {
                    DragQueryFileW(drop, index, path.data(), length + 1);
                    attach_path(fs::path(path));
                }
            }
            DragFinish(drop);
            return 0;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wparam);
            const int code = HIWORD(wparam);
#if defined(NEXUS_HUB_HAS_TOOLS)
            if (id == 300 && code == BN_CLICKED &&
                std::getenv("NEXUS_HUB_TEST_TOOL") != nullptr) {
                const auto request = build_hub_tool_request();
                if (request.enabled) {
                    server::ParsedToolResponse parsed;
                    parsed.is_tool_call = true;
                    server::ToolCall call;
                    call.id = "call-test";
                    call.name = "hub_clock";
                    call.arguments = server::JsonValue::make_object();
                    parsed.calls.push_back(std::move(call));
                    present_tool_calls(parsed);
                }
                return 0;
            }
#endif
            if (id == id_chat_prompt &&
                (code == EN_CHANGE || code == EN_SETFOCUS ||
                 code == EN_KILLFOCUS)) {
                const bool empty = GetWindowTextLengthW(chat_prompt_) == 0;
                const bool focused = GetFocus() == chat_prompt_;
                ShowWindow(chat_prompt_hint_,
                           empty && !focused ? SW_SHOW : SW_HIDE);
                if (code == EN_SETFOCUS) {
                    show_chat_model_menu(false);
                    show_chat_attach_menu(false);
                }
                return 0;
            }
            if (id == id_sidebar_recent &&
                (code == LBN_SELCHANGE || code == LBN_DBLCLK)) {
                const int index = static_cast<int>(SendMessageW(
                    sidebar_recent_, LB_GETCURSEL, 0, 0));
                if (index >= 0 &&
                    static_cast<std::size_t>(index) < recent_files_.size()) {
                    open_history_file(
                        recent_files_[static_cast<std::size_t>(index)]);
                }
                return 0;
            }
            if (id == id_sidebar_search && code == EN_CHANGE) {
                history_filter_ = lower_wide(get_window_text(
                    sidebar_search_));
                history_filter_active_ = !history_filter_.empty();
                refresh_history();
                if (history_filter_active_ &&
                    current_tab_ != tab_history) {
                    show_tab(tab_history);
                }
                return 0;
            }
            if (id == id_chat_model_filter && code == EN_CHANGE) {
                populate_chat_model_combo();
                return 0;
            }
            if (id == id_models_filter && code == EN_CHANGE) {
                populate_models_list();
                return 0;
            }
            if (id == id_chat_model && code == CBN_SELCHANGE) {
                update_chat_model_button();
                show_chat_model_menu(false);
                if (suppress_model_change_) {
                    return 0;
                }
                if (!chat_busy_) {
                    {
                        std::lock_guard lock(engine_mutex_);
                        engine_.reset();
                    }
                    send_after_load_ = false;
                    pending_prompt_.clear();
                    chat_context_used_ = 0;
                    chat_context_max_ = 0;
                    update_context_meter();
                    set_neutral_status(
                        chat_status_,
                        tr(L"Model selected; it will load on the next Send.",
                           L"モデルを選択しました。次回の送信時にロードします。"));
                    set_chat_busy(false);
                }
                return 0;
            }
            if (id == id_set_theme && code == CBN_SELCHANGE) {
                const bool dark =
                    SendMessageW(settings_theme_, CB_GETCURSEL, 0, 0) != 1;
                apply_theme(dark, false);
                set_window_text(settings_status_,
                                L"Theme preview. Save Settings to keep it.");
                return 0;
            }
            if (id == id_chat_model_button && code == BN_CLICKED) {
                show_chat_model_menu(!chat_model_menu_open_);
                return 0;
            }
            if (code == BN_CLICKED && is_checkbox_control(id)) {
                HWND control = GetDlgItem(hwnd_, id);
                if (control != nullptr) {
                    const LRESULT state =
                        SendMessageW(control, BM_GETCHECK, 0, 0);
                    SendMessageW(control, BM_SETCHECK,
                                 state == BST_CHECKED ? BST_UNCHECKED
                                                      : BST_CHECKED,
                                 0);
                    InvalidateRect(control, nullptr, TRUE);
                }
                return 0;
            }
            if (code == BN_CLICKED) {
                switch (id) {
                case id_nav_new_chat:
                    start_new_chat();
                    show_tab(tab_chat);
                    SetFocus(chat_prompt_);
                    return 0;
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
                case id_nav_api:
                    show_tab(tab_api);
                    return 0;
                case id_nav_dashboard:
                    refresh_dashboard();
                    show_tab(tab_dashboard);
                    return 0;
                case id_nav_tools:
                    update_tools_fields();
                    show_tab(tab_tools);
                    return 0;
                case id_nav_logs:
                    refresh_logs();
                    show_tab(tab_logs);
                    return 0;
                case id_nav_about:
                    refresh_about();
                    show_tab(tab_about);
                    return 0;
                case id_dash_chat:
                    show_tab(tab_chat);
                    SetFocus(chat_prompt_);
                    return 0;
                case id_dash_models:
                    refresh_models();
                    show_tab(tab_models);
                    return 0;
                case id_dash_hardware:
                    show_tab(tab_hardware);
                    return 0;
                case id_dash_api:
                    show_tab(tab_api);
                    return 0;
                case id_dash_settings:
                    show_tab(tab_settings);
                    return 0;
                case id_dash_refresh:
                    refresh_dashboard();
                    return 0;
                case id_logs_refresh:
                    refresh_logs();
                    return 0;
                case id_logs_open: {
                    ShellExecuteW(nullptr, L"open",
                                  hub::app_data_directory().wstring().c_str(),
                                  nullptr, nullptr, SW_SHOWNORMAL);
                    return 0;
                }
                case id_logs_copy:
                    if (copy_text_to_clipboard(hwnd_,
                                               get_window_text(logs_text_))) {
                        set_status(logs_status_, L"Log copied",
                                   g_palette.success);
                    }
                    return 0;
                case id_about_data:
                    ShellExecuteW(nullptr, L"open",
                                  hub::app_data_directory().wstring().c_str(),
                                  nullptr, nullptr, SW_SHOWNORMAL);
                    return 0;
                case id_about_logs:
                    refresh_logs();
                    show_tab(tab_logs);
                    return 0;
                case id_about_license: {
                    wchar_t module[MAX_PATH]{};
                    GetModuleFileNameW(nullptr, module, MAX_PATH);
                    const fs::path license =
                        fs::path(module).parent_path() / L"LICENSE";
                    if (fs::exists(license)) {
                        ShellExecuteW(nullptr, L"open",
                                      license.wstring().c_str(), nullptr,
                                      nullptr, SW_SHOWNORMAL);
                        set_status(about_status_,
                                   tr(L"Opened LICENSE", L"LICENSEを開きました"),
                                   g_palette.success);
                    } else {
                        set_status(
                            about_status_,
                            tr(L"LICENSE file is in the repository root.",
                               L"LICENSEファイルはリポジトリ直下にあります。"),
                            g_palette.warning);
                    }
                    return 0;
                }
                case id_tools_save: {
                    settings_.tools_enabled =
                        SendMessageW(tools_enabled_, BM_GETCHECK, 0, 0) ==
                        BST_CHECKED;
                    settings_.allow_clock_tool =
                        SendMessageW(tools_clock_, BM_GETCHECK, 0, 0) ==
                        BST_CHECKED;
                    settings_.allow_echo_tool =
                        SendMessageW(tools_echo_, BM_GETCHECK, 0, 0) ==
                        BST_CHECKED;
                    settings_.allow_system_tool =
                        SendMessageW(tools_system_, BM_GETCHECK, 0, 0) ==
                        BST_CHECKED;
                    settings_.tool_max_rounds = std::clamp(
                        parse_int(get_window_text(tools_rounds_), 3), 1, 10);
                    settings_.tool_timeout_seconds = std::clamp(
                        parse_int(get_window_text(tools_timeout_), 5), 1, 60);
                    std::string error;
                    if (hub::save_settings(settings_, error)) {
                        update_tools_fields();
                        set_status(tools_status_,
                                   tr(L"Tool settings saved.",
                                      L"Tool設定を保存しました。"),
                                   g_palette.success);
                    } else {
                        set_status(tools_status_,
                                   tr(L"Save failed: ", L"保存失敗: ") +
                                       widen(error),
                                   g_palette.danger);
                    }
                    return 0;
                }
                case id_api_generate:
                    SetWindowTextW(api_key_, make_api_key().c_str());
                    return 0;
                case id_api_copy_key:
                    if (copy_text_to_clipboard(
                            hwnd_, get_window_text(api_key_))) {
                        set_status(api_status_, L"API key copied",
                                   g_palette.success);
                    } else {
                        set_status(api_status_, L"Nothing to copy",
                                   g_palette.warning);
                    }
                    return 0;
                case id_api_start:
                    start_api_server();
                    return 0;
                case id_api_stop:
                    stop_api_server();
                    return 0;
                case id_chat_browse:
                case id_models_import:
                    start_import();
                    return 0;
                case id_chat_load:
                    start_load();
                    return 0;
                case id_chat_send:
                    request_send();
                    return 0;
                case id_chat_tool_approve:
                    approve_tool_calls();
                    return 0;
                case id_chat_tool_deny:
                    deny_tool_calls();
                    return 0;
                case id_chat_stop:
                    if (!chat_busy_) {
                        return 0;
                    }
                    cancel_.store(true);
                    set_window_text(chat_status_,
                                    tr(L"Stopping...", L"停止中..."));
                    return 0;
                case id_chat_attach:
                    show_chat_attach_menu(!chat_attach_menu_open_);
                    return 0;
                case id_chat_attachment_remove:
                    remove_chat_attachments();
                    return 0;
                case id_chat_controls:
                    chat_advanced_open_ = !chat_advanced_open_;
                    layout();
                    update_chat_empty_state();
                    RedrawWindow(hwnd_, nullptr, nullptr,
                                 RDW_INVALIDATE | RDW_ALLCHILDREN |
                                     RDW_UPDATENOW);
                    return 0;
                case id_chat_suggest_1:
                    set_window_text(
                        chat_prompt_,
                        tr(L"Summarize this document and list the key decisions:\n",
                           L"この文書を要約し、重要な決定事項を列挙してください:\n"));
                    SetFocus(chat_prompt_);
                    return 0;
                case id_chat_suggest_2:
                    set_window_text(
                        chat_prompt_,
                        tr(L"Explain this code and point out correctness or security risks:\n",
                           L"このコードを説明し、正確性・セキュリティ上の問題を指摘してください:\n"));
                    SetFocus(chat_prompt_);
                    return 0;
                case id_chat_suggest_3:
                    set_window_text(
                        chat_prompt_,
                        tr(L"Help me plan this project with milestones and risks:\n",
                           L"マイルストーンとリスクを含めて、このプロジェクトを計画してください:\n"));
                    SetFocus(chat_prompt_);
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
                        set_window_text(chat_status_,
                                        tr(L"Reply copied",
                                           L"返答をコピーしました"));
                    } else {
                        set_window_text(chat_status_,
                                        tr(L"Nothing to copy",
                                           L"コピーする内容がありません"));
                    }
                    return 0;
                case id_chat_regenerate:
                    if (chat_busy_ || last_prompt_.empty()) {
                        return 0;
                    }
                    drop_last_exchange();
                    set_window_text(chat_prompt_, last_prompt_);
                    request_send();
                    return 0;
                case id_chat_edit:
                    if (chat_busy_ || last_prompt_.empty()) {
                        return 0;
                    }
                    drop_last_exchange();
                    set_window_text(chat_prompt_, last_prompt_);
                    SetFocus(chat_prompt_);
                    set_window_text(chat_status_,
                                    tr(L"Editing last prompt",
                                       L"最後のプロンプトを編集中"));
                    return 0;
                case id_chat_copy_code: {
                    const std::wstring code_text =
                        extract_fenced_code(last_reply_);
                    if (code_text.empty()) {
                        set_window_text(chat_status_,
                                        tr(L"No code block found",
                                           L"コードブロックがありません"));
                    } else if (copy_text_to_clipboard(hwnd_, code_text)) {
                        set_window_text(chat_status_,
                                        tr(L"Code copied",
                                           L"コードをコピーしました"));
                    } else {
                        set_window_text(chat_status_,
                                        tr(L"Copy failed",
                                           L"コピーに失敗しました"));
                    }
                    return 0;
                }
                case id_models_refresh:
                    refresh_models();
                    return 0;
                case id_models_catalog: {
                    models_catalog_view_ = !models_catalog_view_;
                    const wchar_t* columns[5] = {
                        tr(L"Name", L"名前"),
                        tr(L"Size", L"サイズ"),
                        models_catalog_view_ ? tr(L"Family", L"ファミリー")
                                             : tr(L"Architecture",
                                                  L"アーキテクチャ"),
                        models_catalog_view_ ? tr(L"Status", L"状態")
                                             : tr(L"Quantization",
                                                  L"量子化"),
                        models_catalog_view_ ? tr(L"Fit", L"適合")
                                             : tr(L"Ready", L"準備完了")};
                    for (int column = 0; column < 5; ++column) {
                        LVCOLUMNW info{};
                        info.mask = LVCF_TEXT;
                        info.pszText =
                            const_cast<wchar_t*>(columns[column]);
                        ListView_SetColumn(models_list_, column, &info);
                    }
                    if (models_catalog_view_) {
                        populate_models_list();
                    } else {
                        refresh_models();
                    }
                    return 0;
                }
                case id_models_delete: {
                    const int index = selected_index(models_list_);
                    if (index < 0 ||
                        static_cast<std::size_t>(index) >= models_.size()) {
                        return 0;
                    }
                    const auto path = models_[static_cast<std::size_t>(index)].path;
                    if (MessageBoxW(
                            hwnd_,
                            tr(L"Delete this model file?",
                               L"このモデルファイルを削除しますか？"),
                            L"NEXUS Hub",
                            MB_YESNO | MB_ICONWARNING) != IDYES) {
                        return 0;
                    }
                    std::string error;
                    if (!hub::remove_model(path, error)) {
                        MessageBoxW(
                            hwnd_, widen(error).c_str(),
                            tr(L"Delete failed", L"削除失敗"),
                            MB_OK | MB_ICONERROR);
                    }
                    refresh_models();
                    return 0;
                }
                case id_models_use: {
                    const int index = selected_index(models_list_);
                    if (index >= 0) {
                        int local_index = index;
                        if (models_catalog_view_) {
                            const auto& catalog =
                                shared::builtin_catalog();
                            if (static_cast<std::size_t>(index) >=
                                catalog.size()) {
                                return 0;
                            }
                            const auto& model =
                                catalog[static_cast<std::size_t>(index)];
                            local_index = -1;
                            for (std::size_t i = 0; i < models_.size();
                                 ++i) {
                                if (shared::catalog_matches_local_name(
                                        model, models_[i].name)) {
                                    local_index = static_cast<int>(i);
                                    break;
                                }
                            }
                            if (local_index < 0) {
                                set_window_text(
                                    models_status_,
                                    tr(L"Catalog reference only. Download "
                                       L"the GGUF from the source URL, then "
                                       L"import it.",
                                       L"カタログ参照のみです。配布元URLから"
                                       L"GGUFを取得し、インポートしてください。"));
                                return 0;
                            }
                        }
                        if (chat_model_filter_ != nullptr) {
                            SetWindowTextW(chat_model_filter_, L"");
                        }
                        populate_chat_model_combo();
                        select_combo_model(chat_model_, local_index);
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
                case id_hardware_unload:
                    if (chat_busy_) {
                        return 0;
                    }
                    {
                        std::lock_guard lock(engine_mutex_);
                        engine_.reset();
                    }
                    send_after_load_ = false;
                    pending_prompt_.clear();
                    chat_context_used_ = 0;
                    chat_context_max_ = 0;
                    chat_prompt_tokens_ = 0;
                    chat_stream_tokens_ = 0;
                    update_context_meter();
                    set_chat_busy(false);
                    set_window_text(
                        chat_status_,
                        tr(L"Model unloaded. The next Send reloads it.",
                           L"モデルを解放しました。次回の送信時に再ロードします。"));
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
        case hub::WM_APP_CONTEXT:
            chat_prompt_tokens_ = static_cast<std::uint32_t>(wparam);
            chat_context_max_ = static_cast<std::uint32_t>(lparam);
            chat_stream_tokens_ = 0;
            chat_context_used_ = chat_prompt_tokens_;
            update_context_meter();
            return 0;
        case WM_APP_LOAD_FAILED:
            handle_load_failed(reinterpret_cast<std::wstring*>(lparam));
            return 0;
        case WM_APP_TOKEN: {
            std::unique_ptr<std::wstring> text(
                reinterpret_cast<std::wstring*>(lparam));
            last_reply_ += *text;
            append_chat_text( *text);
            update_chat_empty_state();
            ++chat_stream_tokens_;
            if ((chat_stream_tokens_ & 3U) == 0) {
                chat_context_used_ =
                    chat_prompt_tokens_ + chat_stream_tokens_;
                update_context_meter();
            }
            return 0;
        }
        case WM_APP_GENERATION_DONE: {
            std::unique_ptr<std::wstring> text(
                reinterpret_cast<std::wstring*>(lparam));
            append_text(chat_transcript_, *text);
            format_markdown(chat_transcript_);
            chat_generating_ = false;
            sync_chat_bubbles(true);
            update_chat_empty_state();
            save_chat_transcript(true);
            chat_context_used_ = chat_prompt_tokens_ + chat_stream_tokens_;
            if (!last_reply_.empty()) {
                chat_history_.push_back(
                    {"assistant", narrow(last_reply_)});
            } else if (!chat_history_.empty() &&
                       chat_history_.back().role == "user") {
                chat_history_.pop_back();
            }
            update_context_meter();
            bool tool_presented = false;
#if defined(NEXUS_HUB_HAS_TOOLS)
            if (!last_reply_.empty() && active_tool_request_.enabled) {
                const auto parsed = server::parse_tool_response(
                    narrow(last_reply_), active_tool_request_,
                    "hub-call-" + std::to_string(tool_rounds_used_ + 1) +
                        "-");
                if (!parsed.error.empty()) {
                    append_chat_text(
                                L"\r\n[tool error] " +
                                    widen(parsed.error) + L"\r\n");
                    set_status(chat_status_,
                               tr(L"Tool response rejected. Nothing was "
                                  L"executed.",
                                  L"Tool応答を拒否しました。何も実行していません。"),
                               g_palette.danger);
                } else if (parsed.is_tool_call) {
                    if (tool_rounds_used_ >= settings_.tool_max_rounds) {
                        append_text(
                            chat_transcript_,
                            L"\r\n[tool] Round limit reached. Nothing was "
                            L"executed.\r\n");
                        set_status(
                            chat_status_,
                            tr(L"Tool round limit reached. Nothing was "
                               L"executed.",
                               L"Tool回数上限に達しました。何も実行していません。"),
                            g_palette.warning);
                    } else {
                        present_tool_calls(parsed);
                        tool_presented = true;
                    }
                } else {
                    active_tool_request_ = {};
                }
            }
#endif
            if (!tool_presented) {
                set_status(chat_status_, tr(L"Ready", L"準備完了"),
                           g_palette.success);
                set_chat_busy(false);
            }
            return 0;
        }
        case WM_APP_TOOL_DONE:
            handle_tool_done(
                reinterpret_cast<hub::ToolExecutionPayload*>(lparam));
            return 0;
        case WM_APP_TOOL_FAILED:
            handle_tool_failed(reinterpret_cast<std::wstring*>(lparam));
            return 0;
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
            stop_api_server();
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
    HICON icon_big_ = nullptr;
    HICON icon_small_ = nullptr;
    HICON icon_mark_ = nullptr;
    HWND tab_ = nullptr;
    HFONT font_ = nullptr;
    HFONT small_font_ = nullptr;
    HFONT heading_font_ = nullptr;
    HFONT title_font_ = nullptr;
    HFONT section_font_ = nullptr;
    HFONT mono_font_ = nullptr;
    HFONT icon_font_ = nullptr;
    HBRUSH background_brush_ = nullptr;
    HBRUSH surface_brush_ = nullptr;
    HBRUSH field_brush_ = nullptr;
    HBRUSH sidebar_brush_ = nullptr;
    HIMAGELIST row_height_images_ = nullptr;
    HWND sidebar_brand_ = nullptr;
    HWND sidebar_subtitle_ = nullptr;
    HWND sidebar_section_ = nullptr;
    HWND sidebar_footer_ = nullptr;
    HWND sidebar_version_ = nullptr;
    HWND sidebar_toggle_ = nullptr;
    HWND sidebar_new_chat_ = nullptr;
    HWND sidebar_search_ = nullptr;
    HWND sidebar_recent_ = nullptr;
    HWND sidebar_recent_empty_ = nullptr;
    HWND sidebar_model_ = nullptr;
    HWND header_local_ = nullptr;
    RECT sidebar_search_card_{};
    HWND page_title_ = nullptr;
    HWND page_subtitle_ = nullptr;
    bool sidebar_collapsed_ = false;
    bool painting_buffered_ = false;
    bool models_catalog_view_ = false;
    std::array<HWND, kTabCount> nav_{};
    HWND nav_tooltip_ = nullptr;
    std::array<std::wstring, kTabCount> nav_tooltips_{};
    std::wstring nav_toggle_tooltip_;
    hub::Settings settings_;
    shared::Preferences preferences_;
    std::vector<hub::ModelEntry> models_;
    std::array<std::vector<HWND>, kTabCount> pages_{};
    std::vector<HWND> muted_labels_;
    std::unordered_map<HWND, int> label_surfaces_;
    std::unordered_map<HWND, COLORREF> status_colors_;

    HWND chat_section_model_ = nullptr;
    HWND chat_section_conversation_ = nullptr;
    HWND chat_section_generation_ = nullptr;
    RECT chat_model_card_{};
    RECT chat_conversation_card_{};
    RECT chat_composer_card_{};
    RECT chat_composer_rule_{};
    RECT chat_advanced_card_{};
    HWND chat_model_ = nullptr;
    HWND chat_model_button_ = nullptr;
    std::vector<ChatAttachment> chat_attachments_;
    HWND chat_attachment_label_ = nullptr;
    HWND chat_attachment_remove_ = nullptr;
    bool chat_attach_menu_open_ = false;
    RECT chat_attach_menu_rect_{};
    int chat_attach_menu_hover_ = -1;
    std::vector<std::pair<std::wstring, int>> chat_model_menu_items_;
    std::wstring chat_model_search_;
    RECT chat_model_menu_rect_{};
    int chat_model_menu_hover_ = -1;
    bool chat_model_menu_open_ = false;
    HWND chat_model_filter_ = nullptr;
    HWND chat_context_meter_ = nullptr;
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
    HWND chat_scroll_ = nullptr;
    std::vector<ChatBubble> chat_bubbles_;
    std::wstring chat_synced_text_;
    int chat_scroll_offset_ = 0;
    int chat_content_height_ = 0;
    bool chat_auto_scroll_ = true;
    bool chat_generating_ = false;
    bool chat_empty_state_ = true;
    bool chat_actions_state_ = false;
    HWND chat_empty_title_ = nullptr;
    HWND chat_empty_text_ = nullptr;
    HWND chat_empty_icon_ = nullptr;
    HWND chat_prompt_ = nullptr;
    HWND chat_prompt_hint_ = nullptr;
    HWND chat_send_ = nullptr;
    HWND chat_stop_ = nullptr;
    HWND chat_clear_ = nullptr;
    HWND chat_status_ = nullptr;
    HWND chat_save_ = nullptr;
    HWND chat_copy_ = nullptr;
    HWND chat_regenerate_ = nullptr;
    HWND chat_edit_ = nullptr;
    HWND chat_copy_code_ = nullptr;
    HWND chat_attach_ = nullptr;
    HWND chat_controls_ = nullptr;
    HWND chat_suggest_[3]{};
    RECT chat_empty_icon_rect_{};
    bool chat_advanced_open_ = false;
    bool history_filter_active_ = false;
    std::wstring history_filter_;
    HWND chat_tool_panel_ = nullptr;
    HWND chat_tool_approve_ = nullptr;
    HWND chat_tool_deny_ = nullptr;
    HWND chat_tool_history_ = nullptr;
    RECT chat_tool_card_{};
    bool tool_pending_ = false;
    int tool_rounds_used_ = 0;
    std::wstring last_tool_display_;
    std::wstring pending_tool_prompt_;
#if defined(NEXUS_HUB_HAS_TOOLS)
    server::ToolRequest active_tool_request_;
    std::vector<server::ToolCall> pending_tool_calls_;
#endif
    std::vector<std::wstring> tool_history_;
    std::wstring last_prompt_;
    std::wstring last_reply_;
    fs::path current_chat_file_;
    std::vector<shared::ContextMessage> chat_history_;
    std::uint32_t chat_context_used_ = 0;
    std::uint32_t chat_context_max_ = 0;
    std::uint32_t chat_prompt_tokens_ = 0;
    std::uint32_t chat_stream_tokens_ = 0;
    shared::ResponseLanguage chat_language_hint_ =
        shared::ResponseLanguage::automatic;
    bool suppress_model_change_ = false;
    HWND chat_label_model_ = nullptr;
    HWND chat_label_backend_ = nullptr;
    HWND chat_label_gpu_ = nullptr;
    HWND chat_label_threads_ = nullptr;
    HWND chat_label_context_ = nullptr;
    HWND chat_label_temperature_ = nullptr;
    HWND chat_label_top_p_ = nullptr;
    HWND chat_label_max_tokens_ = nullptr;
    HWND chat_label_seed_ = nullptr;

    HWND history_section_list_ = nullptr;
    RECT history_list_card_{};
    HWND history_header_ = nullptr;
    HWND history_list_ = nullptr;
    HWND history_refresh_ = nullptr;
    HWND history_open_ = nullptr;
    HWND history_delete_ = nullptr;
    HWND history_new_ = nullptr;
    HWND history_export_ = nullptr;
    HWND history_status_ = nullptr;
    std::vector<fs::path> history_files_;
    std::vector<fs::path> recent_files_;
    HWND models_section_list_ = nullptr;
    HWND models_section_details_ = nullptr;
    HWND models_section_download_ = nullptr;
    RECT models_list_card_{};
    RECT models_details_card_{};
    RECT models_download_card_{};
    HWND models_header_ = nullptr;
    HWND models_list_ = nullptr;
    HWND models_filter_ = nullptr;
    HWND models_catalog_ = nullptr;
    HWND models_refresh_ = nullptr;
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

    RECT hardware_card_{};
    HWND hardware_text_ = nullptr;
    HWND hardware_refresh_ = nullptr;
    HWND hardware_unload_ = nullptr;

    HWND bench_section_form_ = nullptr;
    HWND bench_section_result_ = nullptr;
    HWND bench_section_history_ = nullptr;
    RECT bench_form_card_{};
    RECT bench_result_card_{};
    RECT bench_history_card_{};
    HWND bench_header_ = nullptr;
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

    RECT settings_card_{};
    HWND settings_section_storage_ = nullptr;
    HWND settings_section_runtime_ = nullptr;
    HWND settings_section_appearance_ = nullptr;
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
    HWND settings_label_theme_ = nullptr;
    HWND settings_theme_ = nullptr;
    HWND settings_label_language_ = nullptr;
    HWND settings_language_ = nullptr;
    HWND settings_label_response_language_ = nullptr;
    HWND settings_response_language_ = nullptr;
    HWND tools_section_ = nullptr;
    HWND tools_enabled_ = nullptr;
    HWND tools_clock_ = nullptr;
    HWND tools_echo_ = nullptr;
    HWND tools_system_ = nullptr;
    HWND tools_label_rounds_ = nullptr;
    HWND tools_rounds_ = nullptr;
    HWND tools_label_timeout_ = nullptr;
    HWND tools_timeout_ = nullptr;
    HWND tools_note_ = nullptr;
    HWND tools_save_ = nullptr;
    HWND tools_status_ = nullptr;
    RECT tools_card_{};
    HWND settings_save_ = nullptr;
    HWND settings_status_ = nullptr;

    HWND api_section_settings_ = nullptr;
    HWND api_section_endpoints_ = nullptr;
    RECT api_settings_card_{};
    RECT api_info_card_{};
    HWND api_label_model_ = nullptr;
    HWND api_model_ = nullptr;
    HWND api_label_host_ = nullptr;
    HWND api_host_ = nullptr;
    HWND api_label_port_ = nullptr;
    HWND api_port_ = nullptr;
    HWND api_label_key_ = nullptr;
    HWND api_key_ = nullptr;
    HWND api_label_backend_ = nullptr;
    HWND api_backend_ = nullptr;
    HWND api_generate_ = nullptr;
    HWND api_copy_key_ = nullptr;
    HWND api_start_ = nullptr;
    HWND api_stop_ = nullptr;
    HWND api_status_ = nullptr;
    HWND api_info_ = nullptr;
    HANDLE api_process_ = nullptr;
    DWORD api_process_id_ = 0;
    std::wstring api_base_;
    bool api_lan_ = false;
    bool api_reported_running_ = false;
    std::chrono::steady_clock::time_point api_started_at_{};

    HWND dash_section_status_ = nullptr;
    HWND dash_section_model_ = nullptr;
    HWND dash_section_gpu_ = nullptr;
    HWND dash_section_api_ = nullptr;
    HWND dash_section_actions_ = nullptr;
    HWND dash_status_ = nullptr;
    HWND dash_model_ = nullptr;
    HWND dash_gpu_ = nullptr;
    HWND dash_api_state_ = nullptr;
    HWND dash_chat_ = nullptr;
    HWND dash_models_ = nullptr;
    HWND dash_hardware_ = nullptr;
    HWND dash_api_ = nullptr;
    HWND dash_settings_ = nullptr;
    HWND dash_refresh_ = nullptr;
    HWND dash_hint_ = nullptr;
    RECT dash_status_card_{};
    RECT dash_model_card_{};
    RECT dash_gpu_card_{};
    RECT dash_api_card_{};
    RECT dash_actions_card_{};

    HWND logs_section_ = nullptr;
    HWND logs_text_ = nullptr;
    HWND logs_refresh_ = nullptr;
    HWND logs_open_ = nullptr;
    HWND logs_copy_ = nullptr;
    HWND logs_status_ = nullptr;
    RECT logs_card_{};

    HWND about_section_ = nullptr;
    HWND about_text_ = nullptr;
    HWND about_data_ = nullptr;
    HWND about_logs_ = nullptr;
    HWND about_license_ = nullptr;
    HWND about_status_ = nullptr;
    RECT about_card_{};

    std::unique_ptr<runtime::Engine> engine_;
    std::mutex engine_mutex_;
    std::thread worker_;
    std::wstring pending_prompt_;
    bool send_after_load_ = false;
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
