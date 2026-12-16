// nexus-tray: Windows system-tray resident launcher for NEXUS.
//
// Responsibilities:
//   * Single instance (named mutex); a second launch just opens the GUI.
//   * Starts nexus-server.exe from the same directory with no console
//     window, waits for GET /health, and opens the Web GUI in the browser
//     (unless launched with --autostart, e.g. from the Run registry key).
//   * If a NEXUS server is already answering on 127.0.0.1:8080 it is used
//     as-is; if some other application owns the port, that is reported
//     instead of silently failing.
//   * Tray icon menu: open GUI/settings, server/model status, server
//     restart/stop (one click, while running too), update check and
//     in-app update via the server API, open the server log, autostart
//     toggle (HKCU\...\Run), quit. Items enable/disable with the
//     server state; an externally started server cannot be stopped or
//     restarted from here.
//   * The child server is placed in a Job Object with
//     JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE so it cannot outlive the tray
//     process, even if the tray is killed. BREAKAWAY_OK lets the
//     server launch the in-app-update installer outside the job, so
//     stopping the tray during an update does not kill the installer.
//
// Win32 API only; no external dependencies.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <atomic>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cwctype>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr wchar_t kWindowClass[] = L"NexusTrayWindow";
constexpr wchar_t kMutexName[] = L"Local\\NEXUS-Tray-SingleInstance";
constexpr wchar_t kGuiUrl[] = L"http://127.0.0.1:8080/";
constexpr std::uint16_t kPort = 8080;
// The server loads the remembered model before it starts listening, so a
// large model can take a while to become healthy. Be generous; an early
// child exit is still reported immediately.
constexpr DWORD kStartupTimeoutMs = 120000;
constexpr UINT kTrayIconId = 1;
constexpr UINT kTimerId = 1;

constexpr UINT WM_TRAYICON = WM_APP + 1;
constexpr UINT WM_SERVER_READY = WM_APP + 2;
constexpr UINT WM_SERVER_FAILED = WM_APP + 3;
constexpr UINT WM_STATE_CHANGED = WM_APP + 4;
constexpr UINT WM_EXTERNAL_GONE = WM_APP + 5;
constexpr UINT WM_UPDATE_RESULT = WM_APP + 6;

constexpr UINT ID_OPEN_GUI = 1001;
constexpr UINT ID_MODEL_STATUS = 1002;
constexpr UINT ID_SERVER_STATUS = 1003;
constexpr UINT ID_RESTART_SERVER = 1004;
constexpr UINT ID_TOGGLE_AUTOSTART = 1005;
constexpr UINT ID_QUIT = 1006;
constexpr UINT ID_OPEN_LOG = 1007;
constexpr UINT ID_STOP_SERVER = 1008;
constexpr UINT ID_CHECK_UPDATE = 1009;
constexpr UINT ID_APPLY_UPDATE = 1010;
constexpr UINT ID_OPEN_SETTINGS = 1011;
// Unexpected child exits are retried automatically this many times
// (with growing delays) before giving up to the manual restart menu.
constexpr int kMaxAutoRestarts = 3;

enum class ServerState {
    starting,
    running_owned,    // child process started by this tray
    running_external, // a NEXUS server someone else started
    stopped,          // child exited unexpectedly / external server gone
    conflict,         // port 8080 owned by a non-NEXUS application
    failed,           // spawn failure / early exit / startup timeout
};

HINSTANCE g_instance = nullptr;
HWND g_window = nullptr;
NOTIFYICONDATAW g_icon{};
bool g_icon_added = false;
UINT g_taskbar_created_message = 0;

std::wstring g_exe_path;
std::wstring g_exe_dir;
bool g_autostart_launch = false;

std::atomic<ServerState> g_state{ServerState::starting};
std::atomic<bool> g_starting{false};
std::atomic<bool> g_quitting{false};
std::atomic<bool> g_external_probe_active{false};
// True while a tray-initiated update check/apply is talking to the
// server, so the menu items can be disabled and double-clicks ignored.
std::atomic<bool> g_update_active{false};

// Guards g_child_process, g_job, g_last_error and the two flags below.
std::mutex g_mutex;
HANDLE g_child_process = nullptr;
HANDLE g_job = nullptr;
std::wstring g_last_error;
std::wstring g_balloon_text;
bool g_balloon_error = false;
bool g_open_when_ready = false;
bool g_dialog_on_failure = false;

DWORD g_last_gui_open_tick = 0;
unsigned g_timer_ticks = 0;
int g_auto_restarts = 0;
unsigned g_restart_at_tick = 0; // 0 = no auto-restart scheduled

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

void copy_wide(wchar_t* destination, std::size_t capacity,
               const std::wstring& source)
{
    if (capacity == 0) {
        return;
    }
    const std::size_t count =
        source.size() < capacity - 1 ? source.size() : capacity - 1;
    for (std::size_t i = 0; i < count; ++i) {
        destination[i] = source[i];
    }
    destination[count] = L'\0';
}

std::wstring module_path()
{
    std::vector<wchar_t> buffer(MAX_PATH);
    for (;;) {
        const DWORD length = GetModuleFileNameW(
            nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            return {};
        }
        if (length < buffer.size()) {
            return std::wstring(buffer.data(), length);
        }
        if (buffer.size() >= 32768) {
            return std::wstring(buffer.data(), buffer.size());
        }
        buffer.resize(buffer.size() * 2);
    }
}

std::wstring parent_dir(const std::wstring& path)
{
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return L".";
    }
    if (slash == 0) {
        return path.substr(0, 1);
    }
    return path.substr(0, slash);
}

bool file_exists(const std::wstring& path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring utf8_to_wide(const std::string& text)
{
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(),
                        static_cast<int>(text.size()), result.data(), length);
    return result;
}

void open_gui()
{
    // A double click delivers up/down/up sequences; collapse bursts so the
    // browser does not open several tabs for one gesture.
    const DWORD now = GetTickCount();
    if (now - g_last_gui_open_tick < 1500) {
        return;
    }
    g_last_gui_open_tick = now;
    ShellExecuteW(nullptr, L"open", kGuiUrl, nullptr, nullptr, SW_SHOWNORMAL);
}

void open_settings()
{
    // The GUI opens its settings dialog for the #settings hash.
    ShellExecuteW(nullptr, L"open", L"http://127.0.0.1:8080/#settings",
                  nullptr, nullptr, SW_SHOWNORMAL);
}

// ---------------------------------------------------------------------------
// Minimal HTTP client for loopback probes (no WinHTTP proxy involvement)
// ---------------------------------------------------------------------------

struct HttpResult {
    bool connected = false;
    int status = 0;
    std::string body;
};

HttpResult http_request(const char* method, const char* path,
                        DWORD timeout_ms)
{
    HttpResult result;
    const SOCKET socket_handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_handle == INVALID_SOCKET) {
        return result;
    }
    // Never let a probe socket leak into the spawned server process.
    SetHandleInformation(reinterpret_cast<HANDLE>(socket_handle),
                         HANDLE_FLAG_INHERIT, 0);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(kPort);
    InetPtonW(AF_INET, L"127.0.0.1", &address.sin_addr);

    // Non-blocking connect with a bounded wait so a firewalled/dropping
    // port cannot stall the tray.
    u_long non_blocking = 1;
    ioctlsocket(socket_handle, FIONBIO, &non_blocking);
    bool connected = false;
    if (connect(socket_handle, reinterpret_cast<sockaddr*>(&address),
                sizeof(address)) == 0) {
        connected = true;
    } else if (WSAGetLastError() == WSAEWOULDBLOCK) {
        fd_set write_set;
        FD_ZERO(&write_set);
        FD_SET(socket_handle, &write_set);
        timeval wait{};
        wait.tv_sec = static_cast<long>(timeout_ms / 1000);
        wait.tv_usec = static_cast<long>(timeout_ms % 1000) * 1000;
        if (select(0, nullptr, &write_set, nullptr, &wait) > 0) {
            int error = 0;
            int error_size = sizeof(error);
            if (getsockopt(socket_handle, SOL_SOCKET, SO_ERROR,
                           reinterpret_cast<char*>(&error),
                           &error_size) == 0 &&
                error == 0) {
                connected = true;
            }
        }
    }
    if (!connected) {
        closesocket(socket_handle);
        return result;
    }
    result.connected = true;

    u_long blocking = 0;
    ioctlsocket(socket_handle, FIONBIO, &blocking);
    setsockopt(socket_handle, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));
    setsockopt(socket_handle, SOL_SOCKET, SO_SNDTIMEO,
               reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));

    std::string request = method;
    request += " ";
    request += path;
    request += " HTTP/1.0\r\nHost: 127.0.0.1\r\nConnection: close\r\n";
    if (std::string(method) == "POST") {
        request += "Content-Length: 0\r\n";
    }
    request += "\r\n";
    std::size_t sent = 0;
    while (sent < request.size()) {
        const int chunk = send(socket_handle, request.data() + sent,
                               static_cast<int>(request.size() - sent), 0);
        if (chunk <= 0) {
            closesocket(socket_handle);
            return result;
        }
        sent += static_cast<std::size_t>(chunk);
    }

    std::string response;
    char buffer[4096];
    while (response.size() < 262144) {
        const int chunk =
            recv(socket_handle, buffer, static_cast<int>(sizeof(buffer)), 0);
        if (chunk <= 0) {
            break;
        }
        response.append(buffer, static_cast<std::size_t>(chunk));
    }
    closesocket(socket_handle);

    if (response.rfind("HTTP/", 0) == 0) {
        const std::size_t space = response.find(' ');
        if (space != std::string::npos) {
            result.status = std::atoi(response.c_str() + space + 1);
        }
    }
    const std::size_t body_at = response.find("\r\n\r\n");
    if (body_at != std::string::npos) {
        result.body = response.substr(body_at + 4);
    }
    return result;
}

HttpResult http_get(const char* path, DWORD timeout_ms)
{
    return http_request("GET", path, timeout_ms);
}

// Finds "key" : "value" in a flat JSON object body. Tolerant of spacing;
// handles the common string escapes including \uXXXX (encoded back to
// UTF-8 so the caller can convert once).
bool json_string_value(const std::string& body, const char* key,
                       std::string& value)
{
    const std::string needle = std::string("\"") + key + "\"";
    std::size_t at = body.find(needle);
    if (at == std::string::npos) {
        return false;
    }
    at += needle.size();
    while (at < body.size() &&
           (body[at] == ' ' || body[at] == '\t' || body[at] == ':')) {
        ++at;
    }
    if (at >= body.size() || body[at] != '"') {
        return false;
    }
    ++at;
    value.clear();
    while (at < body.size() && body[at] != '"') {
        char ch = body[at++];
        if (ch != '\\' || at >= body.size()) {
            value += ch;
            continue;
        }
        const char escape = body[at++];
        switch (escape) {
        case 'n': value += '\n'; break;
        case 't': value += '\t'; break;
        case 'r': value += '\r'; break;
        case 'b': value += '\b'; break;
        case 'f': value += '\f'; break;
        case 'u': {
            if (at + 4 > body.size()) {
                return false;
            }
            unsigned code = 0;
            for (int i = 0; i < 4; ++i) {
                const char hex = body[at++];
                code <<= 4;
                if (hex >= '0' && hex <= '9') {
                    code += static_cast<unsigned>(hex - '0');
                } else if (hex >= 'a' && hex <= 'f') {
                    code += static_cast<unsigned>(hex - 'a' + 10);
                } else if (hex >= 'A' && hex <= 'F') {
                    code += static_cast<unsigned>(hex - 'A' + 10);
                } else {
                    return false;
                }
            }
            // Surrogate pairs are not expected in model ids; a lone
            // surrogate is encoded as-is and will not convert cleanly,
            // which only affects the menu label.
            if (code < 0x80) {
                value += static_cast<char>(code);
            } else if (code < 0x800) {
                value += static_cast<char>(0xC0 | (code >> 6));
                value += static_cast<char>(0x80 | (code & 0x3F));
            } else {
                value += static_cast<char>(0xE0 | (code >> 12));
                value += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                value += static_cast<char>(0x80 | (code & 0x3F));
            }
            break;
        }
        default: value += escape; break;
        }
    }
    return at < body.size();
}

bool json_bool_value(const std::string& body, const char* key, bool& value)
{
    const std::string needle = std::string("\"") + key + "\"";
    std::size_t at = body.find(needle);
    if (at == std::string::npos) {
        return false;
    }
    at += needle.size();
    while (at < body.size() &&
           (body[at] == ' ' || body[at] == '\t' || body[at] == ':')) {
        ++at;
    }
    if (body.compare(at, 4, "true") == 0) {
        value = true;
        return true;
    }
    if (body.compare(at, 5, "false") == 0) {
        value = false;
        return true;
    }
    return false;
}

enum class Probe { nexus, other, none };

Probe probe_health(DWORD timeout_ms, bool* model_loaded = nullptr)
{
    const HttpResult result = http_get("/health", timeout_ms);
    if (!result.connected) {
        return Probe::none;
    }
    std::string status;
    bool loaded = false;
    if (result.status == 200 &&
        json_string_value(result.body, "status", status) && status == "ok" &&
        json_bool_value(result.body, "model_loaded", loaded)) {
        if (model_loaded != nullptr) {
            *model_loaded = loaded;
        }
        return Probe::nexus;
    }
    return Probe::other;
}

// ---------------------------------------------------------------------------
// Autostart (HKCU Run key)
// ---------------------------------------------------------------------------

constexpr wchar_t kRunKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValueName[] = L"NEXUS";

std::wstring to_lower(std::wstring text)
{
    for (wchar_t& ch : text) {
        ch = static_cast<wchar_t>(towlower(ch));
    }
    return text;
}

bool autostart_enabled()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_QUERY_VALUE,
                      &key) != ERROR_SUCCESS) {
        return false;
    }
    wchar_t buffer[1024];
    DWORD size = sizeof(buffer);
    DWORD type = 0;
    const LSTATUS status = RegQueryValueExW(
        key, kRunValueName, nullptr, &type,
        reinterpret_cast<BYTE*>(buffer), &size);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) {
        return false;
    }
    const std::size_t chars =
        size / sizeof(wchar_t) < 1024 ? size / sizeof(wchar_t) : 1024;
    std::wstring value(buffer, chars);
    while (!value.empty() && value.back() == L'\0') {
        value.pop_back();
    }
    // Only claim "enabled" when the entry points at this very executable;
    // a stale entry for another install is overwritten on toggle-on.
    return to_lower(value).find(to_lower(g_exe_path)) != std::wstring::npos;
}

bool set_autostart(bool enable)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0,
                      KEY_QUERY_VALUE | KEY_SET_VALUE, &key) !=
        ERROR_SUCCESS) {
        return false;
    }
    LSTATUS status;
    if (enable) {
        const std::wstring command = L"\"" + g_exe_path + L"\" --autostart";
        status = RegSetValueExW(
            key, kRunValueName, 0, REG_SZ,
            reinterpret_cast<const BYTE*>(command.c_str()),
            static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    } else {
        status = RegDeleteValueW(key, kRunValueName);
        if (status == ERROR_FILE_NOT_FOUND) {
            status = ERROR_SUCCESS;
        }
    }
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

// ---------------------------------------------------------------------------
// Tray icon presentation
// ---------------------------------------------------------------------------

std::wstring state_tooltip()
{
    switch (g_state.load()) {
    case ServerState::starting:
        return L"NEXUS - サーバー起動中…";
    case ServerState::running_owned:
    case ServerState::running_external:
        return L"NEXUS - 実行中 (クリックでGUIを開く)";
    case ServerState::stopped:
        return L"NEXUS - サーバー停止中";
    case ServerState::conflict:
        return L"NEXUS - ポート8080が使用中";
    case ServerState::failed:
        return L"NEXUS - サーバー起動失敗";
    }
    return L"NEXUS";
}

void refresh_tooltip()
{
    if (!g_icon_added) {
        return;
    }
    copy_wide(g_icon.szTip, sizeof(g_icon.szTip) / sizeof(wchar_t),
              state_tooltip());
    g_icon.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_icon);
}

void show_balloon(const std::wstring& title, const std::wstring& text,
                  bool error)
{
    if (!g_icon_added) {
        return;
    }
    copy_wide(g_icon.szInfoTitle,
              sizeof(g_icon.szInfoTitle) / sizeof(wchar_t), title);
    copy_wide(g_icon.szInfo, sizeof(g_icon.szInfo) / sizeof(wchar_t), text);
    g_icon.dwInfoFlags = error ? NIIF_ERROR : NIIF_INFO;
    g_icon.uFlags = NIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &g_icon);
}

bool add_tray_icon()
{
    g_icon = NOTIFYICONDATAW{};
    g_icon.cbSize = sizeof(g_icon);
    g_icon.hWnd = g_window;
    g_icon.uID = kTrayIconId;
    g_icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_icon.uCallbackMessage = WM_TRAYICON;
    const int icon_size = GetSystemMetrics(SM_CXSMICON);
    HICON icon = static_cast<HICON>(LoadImageW(
        g_instance, MAKEINTRESOURCEW(1), IMAGE_ICON, icon_size, icon_size,
        LR_DEFAULTCOLOR));
    if (icon == nullptr) {
        icon = LoadIconW(nullptr, IDI_APPLICATION);
    }
    g_icon.hIcon = icon;
    copy_wide(g_icon.szTip, sizeof(g_icon.szTip) / sizeof(wchar_t),
              state_tooltip());
    g_icon_added = Shell_NotifyIconW(NIM_ADD, &g_icon) != FALSE;
    return g_icon_added;
}

void remove_tray_icon()
{
    if (g_icon_added) {
        Shell_NotifyIconW(NIM_DELETE, &g_icon);
        g_icon_added = false;
    }
}

// ---------------------------------------------------------------------------
// Server process management
// ---------------------------------------------------------------------------

std::wstring server_log_path()
{
    wchar_t local_app_data[MAX_PATH];
    const DWORD length = GetEnvironmentVariableW(
        L"LOCALAPPDATA", local_app_data,
        static_cast<DWORD>(sizeof(local_app_data) / sizeof(wchar_t)));
    std::wstring base;
    if (length > 0 &&
        length < sizeof(local_app_data) / sizeof(wchar_t)) {
        base.assign(local_app_data, length);
    } else {
        base = g_exe_dir;
    }
    const std::wstring nexus_dir = base + L"\\NEXUS";
    const std::wstring log_dir = nexus_dir + L"\\logs";
    CreateDirectoryW(nexus_dir.c_str(), nullptr);
    CreateDirectoryW(log_dir.c_str(), nullptr);
    return log_dir + L"\\nexus-server.log";
}

bool ensure_job_locked()
{
    if (g_job != nullptr) {
        return true;
    }
    // Not inheritable (default security attributes): the child must not
    // hold a job handle, or kill-on-close would never trigger.
    g_job = CreateJobObjectW(nullptr, nullptr);
    if (g_job == nullptr) {
        return false;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    // BREAKAWAY_OK lets the server launch the in-app-update installer
    // outside this job (CREATE_BREAKAWAY_FROM_JOB). Without it the
    // installer joins the job, and when it stops this tray as its
    // first step, the job closing terminates the installer itself
    // before it replaces any file.
    info.BasicLimitInformation.LimitFlags =
        JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE |
        JOB_OBJECT_LIMIT_BREAKAWAY_OK;
    if (!SetInformationJobObject(g_job, JobObjectExtendedLimitInformation,
                                 &info, sizeof(info))) {
        CloseHandle(g_job);
        g_job = nullptr;
        return false;
    }
    return true;
}

void terminate_child_locked()
{
    if (g_child_process != nullptr) {
        if (WaitForSingleObject(g_child_process, 0) == WAIT_TIMEOUT) {
            TerminateProcess(g_child_process, 0);
            WaitForSingleObject(g_child_process, 5000);
        }
        CloseHandle(g_child_process);
        g_child_process = nullptr;
    }
}

// Spawns nexus-server.exe next to this executable. On failure returns
// false and fills `error`.
bool spawn_server(std::wstring& error)
{
    const std::wstring server_path = g_exe_dir + L"\\nexus-server.exe";
    if (!file_exists(server_path)) {
        error = L"nexus-server.exe が見つかりません:\n" + server_path +
                L"\n\nnexus-tray.exe と同じフォルダに配置してください。";
        return false;
    }

    std::wstring command = L"\"" + server_path +
                           L"\" --host 127.0.0.1 --port 8080";
    const std::wstring gui_dir = g_exe_dir + L"\\gui";
    if (file_exists(gui_dir + L"\\index.html")) {
        command += L" --gui-dir \"" + gui_dir + L"\"";
    }
    std::vector<wchar_t> command_buffer(command.begin(), command.end());
    command_buffer.push_back(L'\0');

    // Redirect stdout/stderr to a log file so startup failures are
    // diagnosable even though there is no console window.
    SECURITY_ATTRIBUTES inherit{};
    inherit.nLength = sizeof(inherit);
    inherit.bInheritHandle = TRUE;
    const std::wstring log_path = server_log_path();
    // Append across restarts (with a size cap) instead of truncating:
    // when an in-app update stops this server and the tray relaunches
    // it, CREATE_ALWAYS erased exactly the update log lines needed to
    // diagnose the failure.
    HANDLE log_file = CreateFileW(log_path.c_str(), GENERIC_WRITE,
                                  FILE_SHARE_READ, &inherit, OPEN_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log_file != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER log_size{};
        constexpr LONGLONG kMaxLogBytes = 8LL * 1024 * 1024;
        if (GetFileSizeEx(log_file, &log_size) &&
            log_size.QuadPart > kMaxLogBytes) {
            SetFilePointer(log_file, 0, nullptr, FILE_BEGIN);
            SetEndOfFile(log_file);
        } else {
            SetFilePointer(log_file, 0, nullptr, FILE_END);
        }
        SYSTEMTIME now{};
        GetLocalTime(&now);
        char separator[96];
        const int separator_length = std::snprintf(
            separator, sizeof(separator),
            "\r\n--- nexus-server starting %04d-%02d-%02d %02d:%02d:%02d "
            "---\r\n",
            now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
            now.wSecond);
        if (separator_length > 0) {
            DWORD written = 0;
            WriteFile(log_file, separator,
                      static_cast<DWORD>(separator_length), &written,
                      nullptr);
        }
    }
    HANDLE null_input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ,
                                    &inherit, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    const bool redirect =
        log_file != INVALID_HANDLE_VALUE && null_input != INVALID_HANDLE_VALUE;
    if (!redirect) {
        if (log_file != INVALID_HANDLE_VALUE) {
            CloseHandle(log_file);
        }
        if (null_input != INVALID_HANDLE_VALUE) {
            CloseHandle(null_input);
        }
        log_file = nullptr;
        null_input = nullptr;
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    if (redirect) {
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = null_input;
        startup.hStdOutput = log_file;
        startup.hStdError = log_file;
    }
    PROCESS_INFORMATION process{};
    // Suspended so the process can join the job before it runs anything.
    const BOOL created = CreateProcessW(
        server_path.c_str(), command_buffer.data(), nullptr, nullptr,
        redirect ? TRUE : FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
        nullptr, g_exe_dir.c_str(), &startup, &process);
    if (redirect) {
        CloseHandle(log_file);
        CloseHandle(null_input);
    }
    if (!created) {
        error = L"nexus-server.exe を起動できませんでした (エラー " +
                std::to_wstring(GetLastError()) + L"):\n" + server_path;
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (ensure_job_locked()) {
            // Best effort: assignment can fail when this process already
            // runs inside a job with incompatible limits on older
            // Windows. Explicit termination on quit still applies.
            AssignProcessToJobObject(g_job, process.hProcess);
        }
        terminate_child_locked();
        g_child_process = process.hProcess;
    }
    ResumeThread(process.hThread);
    CloseHandle(process.hThread);
    if (g_quitting.load()) {
        // Quit raced with startup; do not leave the child behind.
        std::lock_guard<std::mutex> lock(g_mutex);
        terminate_child_locked();
    }
    return true;
}

bool child_has_exited(DWORD& exit_code)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_child_process == nullptr) {
        exit_code = 0;
        return true;
    }
    if (WaitForSingleObject(g_child_process, 0) != WAIT_OBJECT_0) {
        return false;
    }
    if (!GetExitCodeProcess(g_child_process, &exit_code)) {
        exit_code = 0;
    }
    return true;
}

void finish_start_failure(ServerState state, const std::wstring& error)
{
    g_state.store(state);
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_last_error = error;
    }
    g_starting.store(false);
    PostMessageW(g_window, WM_SERVER_FAILED, 0, 0);
}

void start_server_worker()
{
    // A NEXUS server that is already up (started by hand, by the CLI, or
    // by a previous tray) is adopted instead of spawning a second one.
    for (int attempt = 0; attempt < 3; ++attempt) {
        const Probe probe = probe_health(800);
        if (probe == Probe::nexus) {
            g_state.store(ServerState::running_external);
            g_starting.store(false);
            PostMessageW(g_window, WM_SERVER_READY, 0, 0);
            return;
        }
        if (probe == Probe::none) {
            break;
        }
        // Something answers on 8080 but it is not NEXUS. Retry briefly in
        // case a NEXUS server is mid-startup, then report the conflict.
        if (attempt == 2) {
            finish_start_failure(
                ServerState::conflict,
                L"ポート8080は別のアプリケーションが使用しているため、"
                L"NEXUSサーバーを起動できませんでした。\n\n"
                L"そのアプリケーションを終了してから、トレイアイコンの"
                L"右クリックメニューで「サーバーを再起動」を選んでください。");
            return;
        }
        Sleep(500);
    }

    if (g_quitting.load()) {
        g_starting.store(false);
        return;
    }
    std::wstring error;
    if (!spawn_server(error)) {
        finish_start_failure(ServerState::failed, error);
        return;
    }

    const DWORD deadline = GetTickCount() + kStartupTimeoutMs;
    for (;;) {
        if (g_quitting.load()) {
            std::lock_guard<std::mutex> lock(g_mutex);
            terminate_child_locked();
            g_starting.store(false);
            return;
        }
        DWORD exit_code = 0;
        if (child_has_exited(exit_code)) {
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                if (g_child_process != nullptr) {
                    CloseHandle(g_child_process);
                    g_child_process = nullptr;
                }
            }
            finish_start_failure(
                ServerState::failed,
                L"NEXUSサーバーが起動直後に終了しました (終了コード " +
                    std::to_wstring(exit_code) +
                    L")。\nポート8080が使用中の可能性もあります。\n\nログ: " +
                    server_log_path());
            return;
        }
        if (probe_health(500) == Probe::nexus) {
            g_state.store(ServerState::running_owned);
            g_starting.store(false);
            PostMessageW(g_window, WM_SERVER_READY, 0, 0);
            return;
        }
        if (static_cast<std::int32_t>(GetTickCount() - deadline) >= 0) {
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                terminate_child_locked();
            }
            finish_start_failure(
                ServerState::failed,
                L"NEXUSサーバーの起動がタイムアウトしました (" +
                    std::to_wstring(kStartupTimeoutMs / 1000) +
                    L"秒)。\n\nログ: " + server_log_path());
            return;
        }
        Sleep(250);
    }
}

void start_server_async(bool open_when_ready, bool dialog_on_failure)
{
    bool expected = false;
    if (!g_starting.compare_exchange_strong(expected, true)) {
        // Already starting; just remember that the GUI should open.
        std::lock_guard<std::mutex> lock(g_mutex);
        if (open_when_ready) {
            g_open_when_ready = true;
        }
        return;
    }
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_open_when_ready = open_when_ready;
        g_dialog_on_failure = dialog_on_failure;
        g_last_error.clear();
    }
    g_state.store(ServerState::starting);
    PostMessageW(g_window, WM_STATE_CHANGED, 0, 0);
    std::thread(start_server_worker).detach();
}

// ---------------------------------------------------------------------------
// Menu actions: server restart/stop and in-app update
// ---------------------------------------------------------------------------

void post_balloon(const std::wstring& text, bool error)
{
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_balloon_text = text;
        g_balloon_error = error;
    }
    PostMessageW(g_window, WM_UPDATE_RESULT, 0, 0);
}

// One-click restart of the child server. The state is moved to
// `stopped` before terminating so the timer does not treat the exit
// as unexpected and schedule an auto-restart on top of this one.
void restart_server_async()
{
    std::thread([] {
        g_restart_at_tick = 0;
        g_auto_restarts = 0;
        if (g_state.load() == ServerState::running_owned) {
            g_state.store(ServerState::stopped);
            PostMessageW(g_window, WM_STATE_CHANGED, 0, 0);
            std::lock_guard<std::mutex> lock(g_mutex);
            terminate_child_locked();
        }
        if (!g_quitting.load()) {
            start_server_async(false, true);
        }
    }).detach();
}

void stop_server_async()
{
    std::thread([] {
        g_restart_at_tick = 0;
        g_auto_restarts = 0;
        g_state.store(ServerState::stopped);
        PostMessageW(g_window, WM_STATE_CHANGED, 0, 0);
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            terminate_child_locked();
        }
        post_balloon(L"NEXUSサーバーを停止しました。", false);
    }).detach();
}

std::wstring update_error_text(const HttpResult& result,
                               const std::wstring& fallback)
{
    std::string message;
    if (json_string_value(result.body, "message", message) &&
        !message.empty()) {
        return utf8_to_wide(message);
    }
    if (!result.connected) {
        return L"サーバーに接続できませんでした。";
    }
    if (result.status == 0) {
        return L"サーバーからの応答がタイムアウトしました。";
    }
    return fallback + L" (HTTP " + std::to_wstring(result.status) + L")";
}

void check_update_async()
{
    bool expected = false;
    if (!g_update_active.compare_exchange_strong(expected, true)) {
        return;
    }
    std::thread([] {
        const HttpResult result = http_get("/v1/update/check", 20000);
        g_update_active.store(false);
        if (result.status != 200) {
            post_balloon(L"アップデート確認に失敗しました: " +
                             update_error_text(result, L"確認できませんでした"),
                         true);
            return;
        }
        std::string current;
        std::string latest;
        bool available = false;
        json_string_value(result.body, "current_version", current);
        json_string_value(result.body, "latest_version", latest);
        json_bool_value(result.body, "update_available", available);
        if (available) {
            post_balloon(
                L"新しいバージョン v" + utf8_to_wide(latest) +
                    L" があります（現在 v" + utf8_to_wide(current) +
                    L"）。右クリックメニューの「今すぐ更新」から"
                    L"更新できます。",
                false);
        } else {
            post_balloon(L"既に最新バージョンです（v" +
                             utf8_to_wide(current) + L"）。",
                         false);
        }
    }).detach();
}

void apply_update_async()
{
    bool expected = false;
    if (!g_update_active.compare_exchange_strong(expected, true)) {
        return;
    }
    std::thread([] {
        const HttpResult applied =
            http_request("POST", "/v1/update/apply", 10000);
        if (applied.status != 202) {
            g_update_active.store(false);
            post_balloon(L"更新を開始できませんでした: " +
                             update_error_text(applied, L"開始できませんでした"),
                         true);
            return;
        }
        post_balloon(L"更新を開始しました。ダウンロードと検証のあと、"
                     L"自動で再起動します。",
                     false);
        // Poll until the update resolves. Once the installer is
        // launched the server exits (and the installer stops this
        // tray), so a lost connection after `installing` is success.
        bool saw_installing = false;
        for (int attempt = 0; attempt < 600 && !g_quitting.load();
             ++attempt) {
            Sleep(1000);
            const HttpResult status = http_get("/v1/update/status", 3000);
            if (!status.connected || status.status != 200) {
                if (saw_installing) {
                    break;
                }
                continue;
            }
            std::string state;
            json_string_value(status.body, "state", state);
            if (state == "installing" || state == "launching") {
                saw_installing = true;
            } else if (state == "failed") {
                std::string error;
                json_string_value(status.body, "error", error);
                post_balloon(
                    L"更新に失敗しました" +
                        (error.empty()
                             ? std::wstring()
                             : L"（" + utf8_to_wide(error) + L"）") +
                        L"。詳細はサーバーログを確認してください。",
                    true);
                break;
            } else if (state == "up_to_date") {
                post_balloon(L"既に最新バージョンです。", false);
                break;
            }
        }
        g_update_active.store(false);
    }).detach();
}

// ---------------------------------------------------------------------------
// Menu
// ---------------------------------------------------------------------------

std::wstring model_menu_label()
{
    const ServerState state = g_state.load();
    if (state == ServerState::starting) {
        return L"モデル: 状態不明 (起動中)";
    }
    if (state != ServerState::running_owned &&
        state != ServerState::running_external) {
        return L"モデル: 状態不明";
    }
    bool model_loaded = false;
    if (probe_health(500, &model_loaded) != Probe::nexus) {
        return L"モデル: 状態不明";
    }
    const HttpResult models = http_get("/v1/models", 500);
    if (models.status == 200) {
        std::string id;
        std::string status;
        if (json_string_value(models.body, "id", id) && !id.empty()) {
            std::wstring label = L"モデル: " + utf8_to_wide(id);
            if (json_string_value(models.body, "status", status) &&
                status == "loading") {
                label += L" (読込中)";
            } else if (status == "error") {
                label += L" (読込エラー)";
            }
            return label;
        }
        return L"モデル: 未ロード";
    }
    // /v1/models can require an API key on an externally started server;
    // /health still tells us whether anything is loaded.
    return model_loaded ? L"モデル: 状態不明" : L"モデル: 未ロード";
}

std::wstring server_menu_label()
{
    switch (g_state.load()) {
    case ServerState::starting:
        return L"サーバー: 起動中…";
    case ServerState::running_owned:
        return L"サーバー: 実行中";
    case ServerState::running_external:
        return L"サーバー: 実行中 (外部起動)";
    case ServerState::stopped:
        return L"サーバー: 停止中";
    case ServerState::conflict:
        return L"サーバー: ポート8080競合";
    case ServerState::failed:
        return L"サーバー: 起動失敗";
    }
    return L"サーバー: 状態不明";
}

void show_context_menu()
{
    const ServerState state = g_state.load();
    const bool running_owned = state == ServerState::running_owned;
    const bool running_external = state == ServerState::running_external;
    const bool running = running_owned || running_external;
    const bool starting = state == ServerState::starting;
    const bool update_active = g_update_active.load();

    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }
    AppendMenuW(menu, MF_STRING | (running ? MF_ENABLED : MF_GRAYED),
                ID_OPEN_GUI, L"GUIを開く");
    AppendMenuW(menu, MF_STRING | (running ? MF_ENABLED : MF_GRAYED),
                ID_OPEN_SETTINGS, L"設定");
    AppendMenuW(menu, MF_STRING | MF_GRAYED, ID_SERVER_STATUS,
                server_menu_label().c_str());
    AppendMenuW(menu, MF_STRING | MF_GRAYED, ID_MODEL_STATUS,
                model_menu_label().c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    // Restart is always one click away while our child is running;
    // when stopped it becomes plain start. An externally started
    // server is not ours to stop or restart.
    if (running_owned) {
        AppendMenuW(menu, MF_STRING, ID_RESTART_SERVER,
                    L"サーバーを再起動");
        AppendMenuW(menu, MF_STRING, ID_STOP_SERVER, L"サーバーを停止");
    } else if (running_external) {
        AppendMenuW(menu, MF_STRING | MF_GRAYED, ID_RESTART_SERVER,
                    L"サーバーを再起動（外部起動のため不可）");
        AppendMenuW(menu, MF_STRING | MF_GRAYED, ID_STOP_SERVER,
                    L"サーバーを停止（外部起動のため不可）");
    } else if (starting) {
        AppendMenuW(menu, MF_STRING | MF_GRAYED, ID_RESTART_SERVER,
                    L"サーバーを起動中…");
    } else {
        AppendMenuW(menu, MF_STRING, ID_RESTART_SERVER,
                    L"サーバーを起動");
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu,
                MF_STRING |
                    (running && !update_active ? MF_ENABLED : MF_GRAYED),
                ID_CHECK_UPDATE,
                update_active ? L"アップデート処理中…"
                              : L"アップデートを確認");
    AppendMenuW(menu,
                MF_STRING |
                    (running && !update_active ? MF_ENABLED : MF_GRAYED),
                ID_APPLY_UPDATE, L"今すぐ更新");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_OPEN_LOG, L"サーバーログを開く");
    AppendMenuW(menu,
                MF_STRING | (autostart_enabled() ? MF_CHECKED : MF_UNCHECKED),
                ID_TOGGLE_AUTOSTART, L"Windowsログイン時に自動起動");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_QUIT, L"終了");

    POINT cursor{};
    GetCursorPos(&cursor);
    // Required so the menu dismisses when clicking elsewhere.
    SetForegroundWindow(g_window);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, cursor.x, cursor.y, 0, g_window,
                   nullptr);
    PostMessageW(g_window, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

// ---------------------------------------------------------------------------
// Window procedure
// ---------------------------------------------------------------------------

void quit()
{
    if (g_quitting.exchange(true)) {
        return;
    }
    KillTimer(g_window, kTimerId);
    remove_tray_icon();
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        // Only our own child is terminated; an externally started server
        // is left running. Closing the job handle afterwards is the
        // backstop that also covers a tray crash/kill.
        terminate_child_locked();
        if (g_job != nullptr) {
            CloseHandle(g_job);
            g_job = nullptr;
        }
    }
    DestroyWindow(g_window);
}

void on_tray_click()
{
    const ServerState state = g_state.load();
    if (state == ServerState::running_owned ||
        state == ServerState::running_external) {
        open_gui();
    } else if (state == ServerState::starting) {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_open_when_ready = true;
        show_balloon(L"NEXUS", L"サーバーを起動しています…", false);
    } else {
        show_balloon(L"NEXUS", L"サーバーを起動しています…", false);
        start_server_async(true, true);
    }
}

void on_timer()
{
    ++g_timer_ticks;
    if (g_restart_at_tick != 0 && g_timer_ticks >= g_restart_at_tick &&
        !g_quitting.load()) {
        g_restart_at_tick = 0;
        if (g_state.load() == ServerState::stopped) {
            start_server_async(false, false);
        }
    }
    const ServerState state = g_state.load();
    if (state == ServerState::running_owned) {
        DWORD exit_code = 0;
        if (child_has_exited(exit_code) && !g_quitting.load()) {
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                if (g_child_process != nullptr) {
                    CloseHandle(g_child_process);
                    g_child_process = nullptr;
                }
            }
            g_state.store(ServerState::stopped);
            refresh_tooltip();
            if (g_auto_restarts < kMaxAutoRestarts) {
                ++g_auto_restarts;
                // 2s, 5s, 10s backoff via the 1s timer.
                const unsigned delay =
                    g_auto_restarts == 1 ? 2 : (g_auto_restarts == 2 ? 5 : 10);
                g_restart_at_tick = g_timer_ticks + delay;
                show_balloon(
                    L"NEXUS",
                    L"NEXUSサーバーが予期せず終了しました (終了コード " +
                        std::to_wstring(exit_code) +
                        L")。自動で再起動します…",
                    true);
            } else {
                show_balloon(
                    L"NEXUS",
                    L"NEXUSサーバーが予期せず終了しました (終了コード " +
                        std::to_wstring(exit_code) +
                        L")。右クリックメニューから再起動できます。ログ: " +
                        server_log_path(),
                    true);
            }
        }
    } else if (state == ServerState::running_external &&
               g_timer_ticks % 5 == 0) {
        bool expected = false;
        if (g_external_probe_active.compare_exchange_strong(expected, true)) {
            std::thread([] {
                const Probe probe = probe_health(500);
                g_external_probe_active.store(false);
                if (probe != Probe::nexus && !g_quitting.load()) {
                    PostMessageW(g_window, WM_EXTERNAL_GONE, 0, 0);
                }
            }).detach();
        }
    }
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam,
                             LPARAM lparam)
{
    if (message == g_taskbar_created_message && g_taskbar_created_message != 0) {
        // Explorer restarted; the tray icon is gone and must be re-added.
        g_icon_added = false;
        add_tray_icon();
        return 0;
    }
    switch (message) {
    case WM_TRAYICON:
        switch (LOWORD(lparam)) {
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case NIN_BALLOONUSERCLICK:
            on_tray_click();
            break;
        case WM_RBUTTONUP:
        case WM_CONTEXTMENU:
            show_context_menu();
            break;
        default:
            break;
        }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case ID_OPEN_GUI:
            open_gui();
            break;
        case ID_OPEN_SETTINGS:
            open_settings();
            break;
        case ID_RESTART_SERVER:
            if (g_state.load() == ServerState::running_owned) {
                show_balloon(L"NEXUS", L"サーバーを再起動しています…",
                             false);
                restart_server_async();
            } else {
                show_balloon(L"NEXUS", L"サーバーを起動しています…",
                             false);
                start_server_async(true, true);
            }
            break;
        case ID_STOP_SERVER:
            if (g_state.load() == ServerState::running_owned) {
                stop_server_async();
            }
            break;
        case ID_CHECK_UPDATE:
            show_balloon(L"NEXUS", L"アップデートを確認しています…",
                         false);
            check_update_async();
            break;
        case ID_APPLY_UPDATE:
            if (MessageBoxW(g_window,
                            L"NEXUSを最新バージョンに更新します。\n"
                            L"ダウンロードと検証のあと、アプリが"
                            L"再起動します。会話やモデルは保持されます。"
                            L"\n\nよろしいですか？",
                            L"NEXUSアップデート",
                            MB_YESNO | MB_ICONQUESTION) == IDYES) {
                apply_update_async();
            }
            break;
        case ID_TOGGLE_AUTOSTART: {
            const bool enable = !autostart_enabled();
            if (!set_autostart(enable)) {
                MessageBoxW(g_window,
                            L"自動起動の設定を変更できませんでした。",
                            L"NEXUS", MB_OK | MB_ICONERROR);
            }
            break;
        }
        case ID_OPEN_LOG: {
            const std::wstring log_path = server_log_path();
            ShellExecuteW(nullptr, L"open", log_path.c_str(), nullptr,
                          nullptr, SW_SHOWNORMAL);
            break;
        }
        case ID_QUIT:
            quit();
            break;
        default:
            break;
        }
        return 0;
    case WM_SERVER_READY: {
        g_auto_restarts = 0;
        g_restart_at_tick = 0;
        bool open = false;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            open = g_open_when_ready;
            g_open_when_ready = false;
        }
        refresh_tooltip();
        if (open) {
            open_gui();
        }
        return 0;
    }
    case WM_SERVER_FAILED: {
        std::wstring error;
        bool dialog = false;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            error = g_last_error;
            dialog = g_dialog_on_failure;
            g_open_when_ready = false;
        }
        refresh_tooltip();
        show_balloon(L"NEXUS", error, true);
        if (dialog) {
            MessageBoxW(g_window, error.c_str(), L"NEXUS",
                        MB_OK | MB_ICONERROR);
        }
        return 0;
    }
    case WM_STATE_CHANGED:
        refresh_tooltip();
        return 0;
    case WM_UPDATE_RESULT: {
        std::wstring text;
        bool error = false;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            text = g_balloon_text;
            error = g_balloon_error;
        }
        if (!text.empty()) {
            show_balloon(L"NEXUS", text, error);
        }
        return 0;
    }
    case WM_EXTERNAL_GONE:
        if (g_state.load() == ServerState::running_external &&
            !g_quitting.load()) {
            // The adopted server went away (e.g. an upgrade stopped it).
            // Start our own instead of sitting stopped with the GUI
            // showing 未接続.
            g_state.store(ServerState::stopped);
            refresh_tooltip();
            show_balloon(L"NEXUS",
                         L"NEXUSサーバーが終了しました。自動で再起動"
                         L"します…",
                         true);
            start_server_async(false, false);
        }
        return 0;
    case WM_TIMER:
        on_timer();
        return 0;
    case WM_CLOSE:
        quit();
        return 0;
    case WM_ENDSESSION:
        if (wparam != FALSE) {
            g_quitting.store(true);
            std::lock_guard<std::mutex> lock(g_mutex);
            terminate_child_locked();
        }
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, wparam, lparam);
    }
}

bool parse_autostart_flag()
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv == nullptr) {
        return false;
    }
    bool found = false;
    for (int i = 1; i < argc; ++i) {
        if (std::wstring(argv[i]) == L"--autostart") {
            found = true;
        }
    }
    LocalFree(argv);
    return found;
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int)
{
    g_instance = instance;
    g_exe_path = module_path();
    g_exe_dir = parent_dir(g_exe_path);
    g_autostart_launch = parse_autostart_flag();

    WSADATA wsa_data{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        MessageBoxW(nullptr, L"ネットワークを初期化できませんでした。",
                    L"NEXUS", MB_OK | MB_ICONERROR);
        return 1;
    }

    // Single instance: a second manual launch opens the GUI (waiting
    // briefly for the first instance to finish starting the server) and
    // exits. A duplicate --autostart launch exits silently.
    HANDLE mutex = CreateMutexW(nullptr, TRUE, kMutexName);
    if (mutex != nullptr && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (!g_autostart_launch) {
            for (int attempt = 0; attempt < 60; ++attempt) {
                if (probe_health(500) == Probe::nexus) {
                    break;
                }
                Sleep(500);
            }
            ShellExecuteW(nullptr, L"open", kGuiUrl, nullptr, nullptr,
                          SW_SHOWNORMAL);
        }
        CloseHandle(mutex);
        WSACleanup();
        return 0;
    }

    SetProcessDPIAware();
    g_taskbar_created_message = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    window_class.lpszClassName = kWindowClass;
    if (RegisterClassExW(&window_class) == 0) {
        WSACleanup();
        return 1;
    }
    g_window = CreateWindowExW(0, kWindowClass, L"NEXUS", WS_POPUP, 0, 0, 0, 0,
                               nullptr, nullptr, instance, nullptr);
    if (g_window == nullptr) {
        WSACleanup();
        return 1;
    }

    add_tray_icon();
    SetTimer(g_window, kTimerId, 1000, nullptr);
    // Manual launch opens the GUI once ready; --autostart stays quiet.
    start_server_async(!g_autostart_launch, !g_autostart_launch);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    remove_tray_icon();
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        terminate_child_locked();
        if (g_job != nullptr) {
            CloseHandle(g_job);
            g_job = nullptr;
        }
    }
    if (mutex != nullptr) {
        CloseHandle(mutex);
    }
    WSACleanup();
    return static_cast<int>(message.wParam);
}
