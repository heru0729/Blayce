#include <gtest/gtest.h>

#include <windows.h>
#include <commctrl.h>
#include <richedit.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace {

class HubUiEnvironment : public ::testing::Environment {
public:
    void SetUp() override
    {
        SetEnvironmentVariableW(L"NEXUS_HUB_LANG", L"en");
    }
};

[[maybe_unused]] const bool hub_ui_environment_registered = [] {
    ::testing::AddGlobalTestEnvironment(new HubUiEnvironment);
    return true;
}();

struct WindowSearch {
    DWORD process_id = 0;
    HWND window = nullptr;
};

BOOL CALLBACK find_process_window(HWND window, LPARAM parameter)
{
    auto* search = reinterpret_cast<WindowSearch*>(parameter);
    DWORD process_id = 0;
    GetWindowThreadProcessId(window, &process_id);
    if (process_id != search->process_id) {
        return TRUE;
    }
    wchar_t class_name[128]{};
    GetClassNameW(window, class_name, 128);
    if (std::wstring(class_name) == L"NEXUSHubWindow") {
        search->window = window;
        return FALSE;
    }
    return TRUE;
}

struct ChildSearch {
    std::wstring text;
    std::wstring class_name;
    HWND result = nullptr;
    bool visible_only = false;
};

BOOL CALLBACK find_child(HWND window, LPARAM parameter)
{
    auto* search = reinterpret_cast<ChildSearch*>(parameter);
    if (search->visible_only && !IsWindowVisible(window)) {
        return TRUE;
    }
    wchar_t class_name[128]{};
    GetClassNameW(window, class_name, 128);
    if (!search->class_name.empty() &&
        _wcsicmp(search->class_name.c_str(), class_name) != 0) {
        return TRUE;
    }
    if (!search->text.empty()) {
        wchar_t text[256]{};
        GetWindowTextW(window, text, 256);
        if (search->text != text) {
            return TRUE;
        }
    }
    search->result = window;
    return FALSE;
}

HWND find_child_window(HWND parent, const std::wstring& class_name,
                       const std::wstring& text = {})
{
    ChildSearch search;
    search.class_name = class_name;
    search.text = text;
    EnumChildWindows(parent, find_child, reinterpret_cast<LPARAM>(&search));
    return search.result;
}

HWND find_visible_child_window(HWND parent, const std::wstring& class_name,
                               const std::wstring& text = {})
{
    ChildSearch search;
    search.class_name = class_name;
    search.text = text;
    search.visible_only = true;
    EnumChildWindows(parent, find_child, reinterpret_cast<LPARAM>(&search));
    return search.result;
}

struct DialogSearch {
    DWORD process_id = 0;
    HWND result = nullptr;
};

BOOL CALLBACK find_dialog(HWND window, LPARAM parameter)
{
    auto* search = reinterpret_cast<DialogSearch*>(parameter);
    DWORD process_id = 0;
    GetWindowThreadProcessId(window, &process_id);
    if (process_id != search->process_id) {
        return TRUE;
    }
    wchar_t class_name[128]{};
    GetClassNameW(window, class_name, 128);
    if (std::wstring(class_name) == L"#32770") {
        search->result = window;
        return FALSE;
    }
    return TRUE;
}

HWND wait_for_dialog(DWORD process_id, int timeout_ms)
{
    const auto deadline =
        GetTickCount64() + static_cast<ULONGLONG>(timeout_ms);
    while (GetTickCount64() < deadline) {
        DialogSearch search;
        search.process_id = process_id;
        EnumWindows(find_dialog, reinterpret_cast<LPARAM>(&search));
        if (search.result != nullptr) {
            return search.result;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return nullptr;
}

struct ListViewCounter {
    int visible = 0;
};

BOOL CALLBACK count_list_views(HWND window, LPARAM parameter)
{
    auto* counter = reinterpret_cast<ListViewCounter*>(parameter);
    wchar_t class_name[128]{};
    GetClassNameW(window, class_name, 128);
    if (_wcsicmp(WC_LISTVIEWW, class_name) == 0 &&
        IsWindowVisible(window)) {
        ++counter->visible;
    }
    return TRUE;
}

int visible_list_views(HWND parent)
{
    ListViewCounter counter;
    EnumChildWindows(parent, count_list_views,
                     reinterpret_cast<LPARAM>(&counter));
    return counter.visible;
}

HWND wait_for_window(DWORD process_id, int timeout_ms)
{
    const auto deadline =
        GetTickCount64() + static_cast<ULONGLONG>(timeout_ms);
    while (GetTickCount64() < deadline) {
        WindowSearch search;
        search.process_id = process_id;
        EnumWindows(find_process_window,
                    reinterpret_cast<LPARAM>(&search));
        if (search.window != nullptr) {
            return search.window;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return nullptr;
}

std::filesystem::path executable_directory()
{
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    return std::filesystem::path(std::wstring(path, length)).parent_path();
}

struct ControlIdSearch {
    int id = 0;
    HWND result = nullptr;
};

BOOL CALLBACK find_control_id(HWND window, LPARAM parameter)
{
    auto* search = reinterpret_cast<ControlIdSearch*>(parameter);
    if (GetDlgCtrlID(window) == search->id) {
        search->result = window;
        return FALSE;
    }
    return TRUE;
}

HWND find_control_by_id(HWND parent, int id)
{
    ControlIdSearch search;
    search.id = id;
    EnumChildWindows(parent, find_control_id,
                     reinterpret_cast<LPARAM>(&search));
    return search.result;
}

std::wstring window_text(HWND window)
{
    const auto length = static_cast<int>(
        SendMessageW(window, WM_GETTEXTLENGTH, 0, 0));
    if (length <= 0) {
        return {};
    }
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    const auto copied = static_cast<int>(SendMessageW(
        window, WM_GETTEXT, static_cast<WPARAM>(length + 1),
        reinterpret_cast<LPARAM>(text.data())));
    text.resize(static_cast<std::size_t>(std::max(copied, 0)));
    return text;
}

bool wait_for_text(HWND window, const std::wstring& needle, int timeout_ms)
{
    const auto deadline = GetTickCount64() +
                          static_cast<ULONGLONG>(timeout_ms);
    while (GetTickCount64() < deadline) {
        if (window_text(window).find(needle) != std::wstring::npos) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return false;
}

struct BoundsCheck {
    HWND parent = nullptr;
    RECT client{};
    bool ok = true;

    static BOOL CALLBACK callback(HWND child, LPARAM parameter)
    {
        auto* state = reinterpret_cast<BoundsCheck*>(parameter);
        if (!IsWindowVisible(child)) {
            return TRUE;
        }
        RECT rect{};
        if (!GetWindowRect(child, &rect)) {
            return TRUE;
        }
        MapWindowPoints(HWND_DESKTOP, state->parent,
                        reinterpret_cast<POINT*>(&rect), 2);
        if (rect.left < -1 || rect.top < -1 ||
            rect.right > state->client.right + 1 ||
            rect.bottom > state->client.bottom + 1) {
            state->ok = false;
            return FALSE;
        }
        return TRUE;
    }
};

bool visible_control_bounds_inside(HWND parent)
{
    BoundsCheck check;
    check.parent = parent;
    GetClientRect(parent, &check.client);
    EnumChildWindows(parent, BoundsCheck::callback,
                     reinterpret_cast<LPARAM>(&check));
    return check.ok;
}

bool send_synthetic_dpi_change(HWND window, HANDLE process, int dpi,
                               int logical_width, int logical_height)
{
    const int width = MulDiv(logical_width, dpi, 100);
    const int height = MulDiv(logical_height, dpi, 100);
    void* remote = VirtualAllocEx(process, nullptr, sizeof(RECT),
                                  MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (remote == nullptr) {
        return false;
    }
    RECT suggested{0, 0, width, height};
    const bool written =
        WriteProcessMemory(process, remote, &suggested, sizeof(suggested),
                           nullptr) != FALSE;
    if (written) {
        SendMessageW(window, WM_DPICHANGED,
                     MAKELPARAM(static_cast<WORD>(dpi),
                                static_cast<WORD>(dpi)),
                     reinterpret_cast<LPARAM>(remote));
    }
    VirtualFreeEx(process, remote, 0, MEM_RELEASE);
    return written;
}

} // namespace

TEST(HubUiTest, NavigationAndTranscriptControls)
{
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-ui-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data / L"conversations");
    {
        std::ofstream seed(data / L"conversations" / L"seed.txt",
                           std::ios::binary);
        for (int i = 0; i < 400; ++i) {
            seed << "## Section " << i << "\n"
                 << "**bold text** and `inline code` *italic* "
                    "[link](https://example.test)\n"
                 << "<script>alert('not rendered')</script>\n"
                 << "```cpp\nint value = " << i << ";\n```\n";
        }
    }
    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);

    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }
    HWND transcript = nullptr;
    for (int attempt = 0; attempt < 50 && transcript == nullptr; ++attempt) {
        transcript = find_child_window(window, MSFTEDIT_CLASS);
        if (transcript == nullptr) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_NE(transcript, nullptr)
        << "RichEdit transcript control is missing";

    HWND history = nullptr;
    for (int attempt = 0; attempt < 50 && history == nullptr; ++attempt) {
        history = find_child_window(window, L"BUTTON", L"History");
        if (history == nullptr) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_NE(history, nullptr);
    SendMessageW(history, BM_CLICK, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    EXPECT_GT(visible_list_views(window), 0)
        << "History tab did not show its list";

    HWND open = find_child_window(window, L"BUTTON", L"Open");
    ASSERT_NE(open, nullptr);
    SendMessageW(open, BM_CLICK, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    EXPECT_EQ(visible_list_views(window), 0)
        << "Open did not switch to the Chat tab";
    const std::wstring long_transcript = window_text(transcript);
    EXPECT_NE(long_transcript.find(L"Section 399"), std::wstring::npos)
        << "Long saved transcript was not opened";
    EXPECT_NE(long_transcript.find(L"```cpp"), std::wstring::npos)
        << "Code fence text was lost";
    EXPECT_NE(long_transcript.find(L"<script>alert"), std::wstring::npos)
        << "Raw text should remain text, not disappear";

    HWND history_again = find_child_window(window, L"BUTTON", L"History");
    ASSERT_NE(history_again, nullptr);
    SendMessageW(history_again, BM_CLICK, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    HWND delete_button = find_visible_child_window(window, L"BUTTON", L"Delete");
    ASSERT_NE(delete_button, nullptr);
    PostMessageW(delete_button, BM_CLICK, 0, 0);
    HWND dialog = wait_for_dialog(process.dwProcessId, 3000);
    if (dialog != nullptr) {
        SendMessageW(dialog, WM_COMMAND, IDYES, 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    HWND history_list = find_visible_child_window(window, WC_LISTVIEWW);
    if (history_list != nullptr) {
        EXPECT_EQ(SendMessageW(history_list, LVM_GETITEMCOUNT, 0, 0), 0)
            << "Deleted conversation is still listed";
    }

    HWND chat = find_child_window(window, L"BUTTON", L"Chat");
    ASSERT_NE(chat, nullptr);
    SendMessageW(chat, BM_CLICK, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    EXPECT_EQ(visible_list_views(window), 0)
        << "Models/history lists should be hidden on the Chat tab";

    EXPECT_NE(find_child_window(window, L"BUTTON", L"Copy Reply"), nullptr);
    EXPECT_NE(find_child_window(window, L"BUTTON", L"Regenerate"), nullptr);
    EXPECT_NE(find_child_window(window, L"BUTTON", L"Copy Code"), nullptr);

    PostMessageW(window, WM_CLOSE, 0, 0);
    const DWORD wait = WaitForSingleObject(process.hProcess, 5000);
    if (wait != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        std::wstring previous(previous_data, previous_length);
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", previous.c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, LayoutFitsMinimumWindowOnEveryPage)
{
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-layout-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data / L"conversations");
    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }
    MoveWindow(window, 20, 20, 1100, 720, TRUE);
    EXPECT_NE(reinterpret_cast<HICON>(
                  SendMessageW(window, WM_GETICON, ICON_BIG, 0)),
              nullptr)
        << "Hub did not install its big window icon";
    EXPECT_NE(reinterpret_cast<HICON>(
                  SendMessageW(window, WM_GETICON, ICON_SMALL, 0)),
              nullptr)
        << "Hub did not install its small window icon";
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    EXPECT_TRUE(visible_control_bounds_inside(window))
        << "A visible control is outside the client area at minimum size";
    const wchar_t* tabs[] = {L"Dashboard", L"Chat", L"Models", L"Hardware",
                             L"Performance", L"Tools", L"Settings", L"History",
                             L"Developer API", L"Logs", L"About"};
    for (const wchar_t* tab : tabs) {
        HWND button = find_child_window(window, L"BUTTON", tab);
        ASSERT_NE(button, nullptr) << tab;
        SendMessageW(button, BM_CLICK, 0, 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        EXPECT_TRUE(visible_control_bounds_inside(window))
            << "A visible control is outside the client area on " << tab;
    }
    PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR",
                                std::wstring(previous_data, previous_length)
                                    .c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, KeyboardTabChainSkipsStaticLabels)
{
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-tab-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data);
    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }

    EXPECT_NE(GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_CONTROLPARENT, 0)
        << "Hub must be a control parent for keyboard traversal";
    HWND api_nav = nullptr;
    for (int attempt = 0; attempt < 50 && api_nav == nullptr; ++attempt) {
        api_nav = find_control_by_id(window, 181);
        if (api_nav == nullptr) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_NE(api_nav, nullptr) << "Developer API navigation was not created";
    // Window creation completes before the initial page switch and layout.
    // Wait for the Chat controls (model combo and Browse) to become visible so
    // the tab-chain sample does not race startup on a loaded machine.
    bool chat_ready = false;
    for (int attempt = 0; attempt < 100 && !chat_ready; ++attempt) {
        HWND model = find_control_by_id(window, 101);
        HWND browse = find_control_by_id(window, 102);
        chat_ready = model != nullptr && browse != nullptr &&
                     IsWindowVisible(model) && IsWindowVisible(browse);
        if (!chat_ready) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_TRUE(chat_ready)
        << "Chat page did not become visible before the tab-chain check";

    auto tab_chain = [&]() {
        std::vector<HWND> stops;
        HWND first = GetNextDlgTabItem(window, nullptr, FALSE);
        HWND current = first;
        for (int guard = 0; current != nullptr && guard < 256; ++guard) {
            stops.push_back(current);
            HWND next = GetNextDlgTabItem(window, current, FALSE);
            if (next == nullptr || next == first) {
                break;
            }
            current = next;
        }
        return stops;
    };

    const std::vector<HWND> stops = tab_chain();
    EXPECT_GE(stops.size(), 20U);
    bool has_prompt = false;
    bool has_clear = false;
    bool has_api_nav = false;
    for (HWND control : stops) {
        wchar_t class_name[64]{};
        GetClassNameW(control, class_name, 64);
        EXPECT_NE(_wcsicmp(class_name, L"STATIC"), 0)
            << "static label must not be a tab stop";
        EXPECT_TRUE(IsWindowVisible(control))
            << "tab stop id=" << GetDlgCtrlID(control)
            << " class=" << class_name;
        EXPECT_NE(GetWindowLongPtrW(control, GWL_STYLE) & WS_TABSTOP, 0);
        if (GetDlgCtrlID(control) == 113) {
            has_prompt = true;
        }
        if (GetDlgCtrlID(control) == 116) {
            has_clear = true;
        }
        if (GetDlgCtrlID(control) == 181) {
            has_api_nav = true;
        }
        if (_wcsicmp(class_name, L"BUTTON") == 0) {
            EXPECT_FALSE(window_text(control).empty())
                << "button " << GetDlgCtrlID(control)
                << " has no accessible name";
        }
    }
    EXPECT_TRUE(has_prompt) << "prompt editor is missing from tab order";
    EXPECT_TRUE(has_clear) << "Clear button is missing from tab order";
    EXPECT_TRUE(has_api_nav) << "Developer API navigation is missing from tab order";

    for (const wchar_t* tab : {L"Dashboard", L"Models", L"Hardware",
                               L"Performance", L"Tools", L"Settings", L"History",
                               L"Developer API", L"Logs", L"About"}) {
        HWND button = find_child_window(window, L"BUTTON", tab);
        ASSERT_NE(button, nullptr) << tab;
        SendMessageW(button, BM_CLICK, 0, 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        const std::vector<HWND> page_stops = tab_chain();
        EXPECT_FALSE(page_stops.empty()) << tab;
        for (HWND control : page_stops) {
            wchar_t class_name[64]{};
            GetClassNameW(control, class_name, 64);
            EXPECT_NE(_wcsicmp(class_name, L"STATIC"), 0)
                << "static label on " << tab;
        }
    }

    PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        SetEnvironmentVariableW(
            L"NEXUS_HUB_DATA_DIR",
            std::wstring(previous_data, previous_length).c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, LoadsModelAndGeneratesThroughRuntime)
{
    const char* model_path = std::getenv("NEXUS_TEST_MODEL");
    if (model_path == nullptr || !std::filesystem::exists(model_path)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-inference-日本語-" +
         std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data / L"models");
    std::filesystem::create_directories(data / L"conversations");
    const std::filesystem::path model = data / L"models" / L"test model.gguf";
    std::filesystem::copy_file(model_path, model,
                               std::filesystem::copy_options::overwrite_existing,
                               cleanup_error);
    ASSERT_FALSE(cleanup_error) << cleanup_error.message();
    {
        const std::u8string models = (data / L"models").u8string();
        std::ofstream settings(data / L"settings.ini", std::ios::binary);
        settings << "models_dir="
                 << reinterpret_cast<const char*>(models.c_str()) << "\n"
                 << "download_dir="
                 << reinterpret_cast<const char*>(models.c_str()) << "\n"
                 << "backend=cpu\n"
                 << "theme=dark\n"
                 << "first_run=1\n";
    }

    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }
    HWND transcript = nullptr;
    for (int attempt = 0; attempt < 50 && transcript == nullptr; ++attempt) {
        transcript = find_child_window(window, MSFTEDIT_CLASS);
        if (transcript == nullptr) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_NE(transcript, nullptr);
    HWND backend = find_control_by_id(window, 104);
    ASSERT_NE(backend, nullptr);
    SendMessageW(backend, CB_SETCURSEL, 1, 0);
    HWND model_combo = find_control_by_id(window, 101);
    ASSERT_NE(model_combo, nullptr);
    int selected = -1;
    for (int attempt = 0; attempt < 100 && selected < 0; ++attempt) {
        selected = static_cast<int>(
            SendMessageW(model_combo, CB_GETCURSEL, 0, 0));
        if (selected < 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_GE(selected, 0) << "Model combo was not populated";

    HWND max_tokens = find_control_by_id(window, 110);
    HWND prompt = find_control_by_id(window, 113);
    HWND send = find_control_by_id(window, 114);
    ASSERT_NE(max_tokens, nullptr);
    ASSERT_NE(prompt, nullptr);
    ASSERT_NE(send, nullptr);
    EXPECT_TRUE(IsWindowEnabled(send));
    SetWindowTextW(max_tokens, L"4");
    EXPECT_TRUE(IsWindow(prompt));
    EXPECT_TRUE(IsWindowEnabled(prompt));
    EXPECT_EQ(GetWindowTextLengthW(prompt), 0)
        << "prompt must start empty instead of containing a default sentence";
    for (const wchar_t character : std::wstring(L"Once upon a time")) {
        SendMessageW(prompt, WM_CHAR, static_cast<WPARAM>(character), 1);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    SendMessageW(send, BM_CLICK, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_EQ(GetWindowTextLengthW(prompt), 0)
        << "prompt was not cleared after send";
    ASSERT_TRUE(wait_for_text(transcript, L"finish:", 30000))
        << window_text(transcript)
        << " status=" << window_text(find_control_by_id(window, 117));
    EXPECT_NE(window_text(transcript).find(L"Loaded "), std::wstring::npos);
    EXPECT_NE(window_text(transcript).find(L"generated:"),
              std::wstring::npos);
    EXPECT_NE(window_text(transcript).find(L"cache:"), std::wstring::npos);
    EXPECT_NE(window_text(transcript).find(L"reused"),
              std::wstring::npos);

    // A second turn must send prior conversation context, not just the new
    // prompt. The finish line records the prompt size and cache reuse.
    for (const wchar_t character : std::wstring(L"And then?")) {
        SendMessageW(prompt, WM_CHAR, static_cast<WPARAM>(character), 1);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    SendMessageW(send, BM_CLICK, 0, 0);
    bool second_finish = false;
    for (int attempt = 0; attempt < 300 && !second_finish; ++attempt) {
        const std::wstring current = window_text(transcript);
        const std::size_t first = current.find(L"finish:");
        second_finish = first != std::wstring::npos &&
                        current.find(L"finish:", first + 1) !=
                            std::wstring::npos;
        if (!second_finish) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    EXPECT_TRUE(second_finish)
        << window_text(transcript)
        << " status=" << window_text(find_control_by_id(window, 117));
    EXPECT_NE(window_text(find_control_by_id(window, 195))
                  .find(L"Context:"),
              std::wstring::npos);

    HWND hardware_nav = find_child_window(window, L"BUTTON", L"Hardware");
    ASSERT_NE(hardware_nav, nullptr);
    SendMessageW(hardware_nav, BM_CLICK, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    HWND unload = find_child_window(window, L"BUTTON", L"Unload Model");
    ASSERT_NE(unload, nullptr);
    EXPECT_TRUE(IsWindowEnabled(unload));
    SendMessageW(unload, BM_CLICK, 0, 0);
    for (int attempt = 0; attempt < 50 && IsWindowEnabled(unload); ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    EXPECT_FALSE(IsWindowEnabled(unload));
    EXPECT_NE(window_text(find_control_by_id(window, 117))
                  .find(L"Model unloaded"),
              std::wstring::npos);

    PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR",
                                std::wstring(previous_data, previous_length)
                                    .c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, HandlesSyntheticDpiChanges)
{
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-dpi-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data);
    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }
    for (const int dpi : {120, 144, 192}) {
        ASSERT_TRUE(send_synthetic_dpi_change(window, process.hProcess, dpi,
                                              1100, 720))
            << "failed to send WM_DPICHANGED for " << dpi << " DPI";
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        RECT client{};
        GetClientRect(window, &client);
        EXPECT_GT(client.right, 800) << "DPI " << dpi;
        EXPECT_GT(client.bottom, 600) << "DPI " << dpi;
        EXPECT_TRUE(visible_control_bounds_inside(window))
            << "A visible control is outside the client at " << dpi
            << " DPI";
    }
    PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR",
                                std::wstring(previous_data, previous_length)
                                    .c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, StartsAndStopsApiServerPage)
{
    const char* model_path = std::getenv("NEXUS_TEST_MODEL");
    if (model_path == nullptr || !std::filesystem::exists(model_path)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    const std::filesystem::path server =
        executable_directory() / L"nexus-server.exe";
    if (!std::filesystem::exists(hub) || !std::filesystem::exists(server)) {
        GTEST_SKIP() << "Hub/server binaries are not next to the UI test";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-api-ui-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data / L"models");
    const std::filesystem::path model = data / L"models" / L"api-test.gguf";
    std::filesystem::copy_file(model_path, model,
                               std::filesystem::copy_options::overwrite_existing,
                               cleanup_error);
    ASSERT_FALSE(cleanup_error) << cleanup_error.message();
    const std::u8string models = (data / L"models").u8string();
    {
        std::ofstream settings(data / L"settings.ini", std::ios::binary);
        settings << "models_dir="
                 << reinterpret_cast<const char*>(models.c_str()) << "\n"
                 << "download_dir="
                 << reinterpret_cast<const char*>(models.c_str()) << "\n"
                 << "backend=cpu\n"
                 << "first_run=1\n";
    }
    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }
    HWND api_nav = nullptr;
    for (int attempt = 0; attempt < 50 && api_nav == nullptr; ++attempt) {
        api_nav = find_child_window(window, L"BUTTON", L"Developer API");
        if (api_nav == nullptr) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_NE(api_nav, nullptr);
    SendMessageW(api_nav, BM_CLICK, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    HWND model_combo = find_control_by_id(window, 182);
    ASSERT_NE(model_combo, nullptr);
    int selected = -1;
    for (int attempt = 0; attempt < 100 && selected < 0; ++attempt) {
        selected = static_cast<int>(
            SendMessageW(model_combo, CB_GETCURSEL, 0, 0));
        if (selected < 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_GE(selected, 0);
    const int port = 19000 + static_cast<int>(GetCurrentProcessId() % 1000);
    HWND port_edit = find_control_by_id(window, 184);
    HWND start = find_control_by_id(window, 189);
    HWND stop = find_control_by_id(window, 190);
    HWND status = find_control_by_id(window, 191);
    ASSERT_NE(port_edit, nullptr);
    ASSERT_NE(start, nullptr);
    ASSERT_NE(stop, nullptr);
    ASSERT_NE(status, nullptr);
    SetWindowTextW(port_edit, std::to_wstring(port).c_str());
    SendMessageW(start, BM_CLICK, 0, 0);
    ASSERT_TRUE(wait_for_text(status, L"Starting", 10000))
        << window_text(status);
    ASSERT_TRUE(wait_for_text(status, L"Running on", 8000))
        << window_text(status);
    SendMessageW(stop, BM_CLICK, 0, 0);
    ASSERT_TRUE(wait_for_text(status, L"Server stopped", 5000))
        << window_text(status);

    PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR",
                                std::wstring(previous_data, previous_length)
                                    .c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, FirstRunShowsOnboarding)
{
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-onboarding-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data);
    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", nullptr);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }
    HWND dialog = wait_for_dialog(process.dwProcessId, 5000);
    EXPECT_NE(dialog, nullptr) << "First-run onboarding dialog was not shown";
    if (dialog != nullptr) {
        SendMessageW(dialog, WM_USER + 102, 1001, 0);
        const auto deadline = GetTickCount64() + 3000;
        while (GetTickCount64() < deadline) {
            if (!IsWindow(dialog)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR",
                                std::wstring(previous_data, previous_length)
                                    .c_str());
    }
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, ModelDeleteDialogRemovesFile)
{
    const char* model_path = std::getenv("NEXUS_TEST_MODEL");
    if (model_path == nullptr || !std::filesystem::exists(model_path)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-model-ui-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data / L"models");
    const std::wstring long_name =
        L"very_long_モデル_" + std::wstring(40, L'あ') + L"_test.gguf";
    const std::filesystem::path model = data / L"models" / long_name;
    std::filesystem::copy_file(model_path, model,
                               std::filesystem::copy_options::overwrite_existing,
                               cleanup_error);
    ASSERT_FALSE(cleanup_error) << cleanup_error.message();

    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }

    HWND models = nullptr;
    for (int attempt = 0; attempt < 50 && models == nullptr; ++attempt) {
        models = find_child_window(window, L"BUTTON", L"Models");
        if (models == nullptr) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    ASSERT_NE(models, nullptr);
    SendMessageW(models, BM_CLICK, 0, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    HWND delete_button = find_visible_child_window(window, L"BUTTON", L"Delete");
    ASSERT_NE(delete_button, nullptr);
    PostMessageW(delete_button, BM_CLICK, 0, 0);
    HWND dialog = wait_for_dialog(process.dwProcessId, 3000);
    if (dialog != nullptr) {
        SendMessageW(dialog, WM_COMMAND, IDYES, 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    EXPECT_FALSE(std::filesystem::exists(model));

    PostMessageW(window, WM_CLOSE, 0, 0);
    const DWORD wait = WaitForSingleObject(process.hProcess, 5000);
    if (wait != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        std::wstring previous(previous_data, previous_length);
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", previous.c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, JapaneseLanguageLocalizesCoreChatControls)
{
    const std::filesystem::path hub = executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-ja-ui-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data);

    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", L"ja");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", L"en");
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }

    HWND chat = nullptr;
    HWND send = nullptr;
    for (int attempt = 0; attempt < 50 &&
                            (chat == nullptr || send == nullptr);
         ++attempt) {
        chat = find_child_window(window, L"BUTTON", L"チャット");
        send = find_child_window(window, L"BUTTON", L"送信");
        if (chat == nullptr || send == nullptr) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    EXPECT_NE(chat, nullptr);
    EXPECT_NE(send, nullptr);
    HWND prompt = find_control_by_id(window, 113);
    ASSERT_NE(prompt, nullptr);
    EXPECT_EQ(GetWindowTextLengthW(prompt), 0);

    PostMessageW(window, WM_CLOSE, 0, 0);
    const DWORD wait = WaitForSingleObject(process.hProcess, 5000);
    if (wait != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        std::wstring previous(previous_data, previous_length);
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", previous.c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiTest, DroppedAttachmentShowsChipAndCanBeRemoved)
{
    const std::filesystem::path hub =
        executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-attachment-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data);
    const std::filesystem::path attachment = data / L"dropped-note.txt";
    {
        std::ofstream output(attachment, std::ios::binary);
        output << "NEXUS attachment test.\r\nLocal text only.\r\n";
    }

    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup, &process))
        << GetLastError();
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }

    const std::wstring path = attachment.wstring();
    const std::size_t path_bytes =
        (path.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(
        GHND, sizeof(DROPFILES) + path_bytes + sizeof(wchar_t));
    ASSERT_NE(memory, nullptr);
    auto* base = static_cast<BYTE*>(GlobalLock(memory));
    ASSERT_NE(base, nullptr);
    auto* files = reinterpret_cast<DROPFILES*>(base);
    files->pFiles = sizeof(DROPFILES);
    files->fWide = TRUE;
    std::memcpy(base + sizeof(DROPFILES), path.c_str(), path_bytes);
    GlobalUnlock(memory);
    ASSERT_TRUE(PostMessageW(window, WM_DROPFILES,
                             reinterpret_cast<WPARAM>(memory), 0));

    HWND label = nullptr;
    for (int attempt = 0; attempt < 50; ++attempt) {
        label = find_control_by_id(window, 258);
        if (label != nullptr && IsWindowVisible(label) &&
            window_text(label).find(L"dropped-note.txt") !=
                std::wstring::npos) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    ASSERT_NE(label, nullptr);
    EXPECT_TRUE(IsWindowVisible(label));
    EXPECT_NE(window_text(label).find(L"dropped-note.txt"),
              std::wstring::npos);

    HWND remove = find_control_by_id(window, 259);
    ASSERT_NE(remove, nullptr);
    SendMessageW(remove, BM_CLICK, 0, 0);
    for (int attempt = 0; attempt < 30 && IsWindowVisible(label); ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    EXPECT_FALSE(IsWindowVisible(label));

    PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hProcess);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        std::wstring previous(previous_data, previous_length);
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", previous.c_str());
    }
    std::filesystem::remove_all(data, cleanup_error);
}
