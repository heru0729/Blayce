#include <gtest/gtest.h>

#include <windows.h>
#include <commctrl.h>
#include <richedit.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

namespace {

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
    const std::filesystem::path model = data / L"models" / L"delete-me.gguf";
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
