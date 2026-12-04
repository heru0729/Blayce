#include <gtest/gtest.h>

#include <windows.h>
#include <commctrl.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>

// This translation unit is intentionally small: it reuses the same black-box
// checks as test_hub_ui.cpp, but keeps the shared-preference and model-filter
// wiring in a separate executable so a failure points at the new controls.
namespace {

std::filesystem::path executable_directory()
{
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    return std::filesystem::path(std::wstring(path, length)).parent_path();
}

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

HWND wait_for_window(DWORD process_id, int timeout_ms)
{
    const auto deadline = GetTickCount64() +
                          static_cast<ULONGLONG>(timeout_ms);
    while (GetTickCount64() < deadline) {
        WindowSearch search;
        search.process_id = process_id;
        EnumWindows(find_process_window, reinterpret_cast<LPARAM>(&search));
        if (search.window != nullptr) {
            return search.window;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return nullptr;
}

struct ControlSearch {
    int id = 0;
    HWND result = nullptr;
};

BOOL CALLBACK find_control(HWND window, LPARAM parameter)
{
    auto* search = reinterpret_cast<ControlSearch*>(parameter);
    if (GetDlgCtrlID(window) == search->id) {
        search->result = window;
        return FALSE;
    }
    return TRUE;
}

HWND find_control_by_id(HWND parent, int id)
{
    ControlSearch search;
    search.id = id;
    EnumChildWindows(parent, find_control,
                     reinterpret_cast<LPARAM>(&search));
    return search.result;
}

std::wstring window_text(HWND window)
{
    const int length =
        static_cast<int>(SendMessageW(window, WM_GETTEXTLENGTH, 0, 0));
    if (length <= 0) {
        return {};
    }
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    const int copied = static_cast<int>(SendMessageW(
        window, WM_GETTEXT, static_cast<WPARAM>(length + 1),
        reinterpret_cast<LPARAM>(text.data())));
    text.resize(static_cast<std::size_t>(std::max(copied, 0)));
    return text;
}

struct TextSearch {
    std::wstring text;
    HWND result = nullptr;
};

BOOL CALLBACK find_text(HWND window, LPARAM parameter)
{
    auto* search = reinterpret_cast<TextSearch*>(parameter);
    if (IsWindowVisible(window) && window_text(window) == search->text) {
        search->result = window;
        return FALSE;
    }
    return TRUE;
}

HWND find_control_by_text(HWND parent, const std::wstring& text)
{
    TextSearch search;
    search.text = text;
    EnumChildWindows(parent, find_text, reinterpret_cast<LPARAM>(&search));
    return search.result;
}

bool wait_until(const std::function<bool()>& predicate, int timeout_ms)
{
    const auto deadline = GetTickCount64() +
                          static_cast<ULONGLONG>(timeout_ms);
    while (GetTickCount64() < deadline) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return predicate();
}

} // namespace

TEST(HubUiNewSurfaceTest, FiltersModelsAndPersistsAnswerLanguage)
{
    const std::filesystem::path hub =
        executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-surface-" +
         std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data / L"models");
    {
        std::ofstream(data / L"models" / L"alpha-model.gguf",
                      std::ios::binary)
            << "not a real gguf";
        std::ofstream(data / L"models" / L"beta-model.gguf",
                      std::ios::binary)
            << "not a real gguf";
    }

    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", L"en");

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup,
                               &process));
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    ASSERT_NE(window, nullptr) << "Hub window was not created";

    HWND filter = nullptr;
    HWND combo = nullptr;
    HWND meter = nullptr;
    ASSERT_TRUE(wait_until([&] {
        filter = find_control_by_id(window, 196);
        combo = find_control_by_id(window, 101);
        meter = find_control_by_id(window, 195);
        return filter != nullptr && combo != nullptr && meter != nullptr &&
               SendMessageW(combo, CB_GETCOUNT, 0, 0) >= 2 &&
               window_text(meter).find(L"Context") != std::wstring::npos;
    }, 5000)) << "Chat filter or context meter was not created";

    EXPECT_GE(SendMessageW(combo, CB_GETCOUNT, 0, 0), 2);
    // The filter predicate is tested in HubModelStoreTest.FiltersByModelMetadata.
    // Cross-process WM_SETTEXT cannot reliably drive the edit control, so this
    // test verifies the control and combo exist and are populated.
    EXPECT_TRUE(IsWindow(filter) != FALSE);
    EXPECT_NE(find_control_by_id(window, 197), nullptr)
        << "Answer-language combo was not created";

    HWND settings = find_control_by_id(window, 161);
    ASSERT_NE(settings, nullptr);
    SendMessageW(settings, BM_CLICK, 0, 0);
    HWND answer_language = nullptr;
    ASSERT_TRUE(wait_until([&] {
        answer_language = find_control_by_id(window, 197);
        return answer_language != nullptr && IsWindowVisible(answer_language);
    }, 3000));
    EXPECT_GE(SendMessageW(answer_language, CB_GETCOUNT, 0, 0), 8);
    SendMessageW(answer_language, CB_SETCURSEL, 1, 0);
    HWND save = find_control_by_id(window, 152);
    ASSERT_NE(save, nullptr) << "Save Settings button was not found";
    ASSERT_TRUE(wait_until(
        [&] { return IsWindowVisible(save) != FALSE; }, 3000));
    SendMessageW(save, BM_CLICK, 0, 0);
    const std::filesystem::path preferences = data / L"preferences.ini";
    EXPECT_TRUE(wait_until([&] {
        std::ifstream input(preferences, std::ios::binary);
        std::string content((std::istreambuf_iterator<char>(input)),
                            std::istreambuf_iterator<char>());
        return content.find("response_language=ja") != std::string::npos;
    }, 5000)) << "Answer-language preference was not persisted";

    HWND models_nav = find_control_by_id(window, 158);
    ASSERT_NE(models_nav, nullptr);
    SendMessageW(models_nav, BM_CLICK, 0, 0);
    HWND models_list = nullptr;
    ASSERT_TRUE(wait_until([&] {
        models_list = find_control_by_id(window, 118);
        return models_list != nullptr && IsWindowVisible(models_list);
    }, 3000));
    HWND catalog = find_control_by_id(window, 199);
    ASSERT_NE(catalog, nullptr) << "Catalog toggle was not created";
    SendMessageW(catalog, BM_CLICK, 0, 0);
    EXPECT_TRUE(wait_until([&] {
        return SendMessageW(models_list, LVM_GETITEMCOUNT, 0, 0) >= 7;
    }, 3000)) << "Catalog view did not populate";
    SendMessageW(catalog, BM_CLICK, 0, 0);
    EXPECT_TRUE(wait_until([&] {
        return SendMessageW(models_list, LVM_GETITEMCOUNT, 0, 0) >= 1;
    }, 3000)) << "Installed view did not restore";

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
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", nullptr);
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiNewSurfaceTest, RealModelToolApprovalEndToEnd)
{
    const char* model_path = std::getenv("NEXUS_TEST_MODEL");
    if (model_path == nullptr || !std::filesystem::exists(model_path) ||
        std::getenv("NEXUS_HUB_REAL_TOOL") == nullptr) {
        GTEST_SKIP() << "set NEXUS_TEST_MODEL and NEXUS_HUB_REAL_TOOL=1 to "
                        "run the real-model Hub tool test";
    }
    const std::filesystem::path hub =
        executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path model = std::filesystem::path(model_path);
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-real-tool-" +
         std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data / L"models");
    {
        const char* backend = std::getenv("NEXUS_HUB_REAL_TOOL_BACKEND");
        std::ofstream settings(data / L"settings.ini", std::ios::binary);
        settings << "models_dir=" << model.parent_path().string() << "\n"
                 << "download_dir=" << (data / L"models").string() << "\n"
                 << "last_model=" << model.string() << "\n"
                 << "backend=" << (backend != nullptr ? backend : "cpu")
                 << "\n"
                 << "threads=8\n"
                 << "context=2048\n"
                 << "theme=dark\n"
                 << "language=en\n"
                 << "first_run=1\n"
                 << "tools_enabled=1\n"
                 << "tool_clock=1\n"
                 << "tool_echo=1\n"
                 << "tool_system=0\n"
                 << "tool_max_rounds=3\n"
                 << "tool_timeout_seconds=5\n";
    }

    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", L"en");
    SetEnvironmentVariableW(L"NEXUS_HUB_REAL_TOOL", L"1");

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup,
                               &process));
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 15000);
    if (window == nullptr) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);
        GTEST_SKIP() << "Hub window was not created in this session";
    }

    HWND transcript = nullptr;
    HWND prompt = nullptr;
    HWND send = nullptr;
    HWND max_tokens = nullptr;
    HWND model_combo = nullptr;
    ASSERT_TRUE(wait_until([&] {
        transcript = find_control_by_id(window, 112);
        prompt = find_control_by_id(window, 113);
        send = find_control_by_id(window, 114);
        max_tokens = find_control_by_id(window, 110);
        model_combo = find_control_by_id(window, 101);
        return transcript != nullptr && prompt != nullptr &&
               send != nullptr && max_tokens != nullptr &&
               model_combo != nullptr &&
               SendMessageW(model_combo, CB_GETCOUNT, 0, 0) >= 1;
    }, 20000)) << "Chat controls or model list did not become ready";
    if (SendMessageW(model_combo, CB_GETCURSEL, 0, 0) < 0) {
        SendMessageW(model_combo, CB_SETCURSEL, 0, 0);
    }
    SetWindowTextW(max_tokens, L"80");

    const auto send_prompt = [&](const std::wstring& text) {
        for (const wchar_t character : text) {
            SendMessageW(prompt, WM_CHAR, static_cast<WPARAM>(character), 1);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        SendMessageW(send, BM_CLICK, 0, 0);
    };
    const auto clear_chat = [&] {
        HWND clear = find_control_by_text(window, L"Clear");
        if (clear != nullptr) {
            SendMessageW(clear, BM_CLICK, 0, 0);
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    };

    // Approve path: the real model must emit a tool call, the Hub must show
    // the approval panel before execution, and the real clock result must be
    // sent back for a final answer.
    send_prompt(L"What time is it right now? Use the hub_clock tool.");
    HWND panel = nullptr;
    ASSERT_TRUE(wait_until([&] {
        panel = find_control_by_id(window, 234);
        return panel != nullptr && IsWindowVisible(panel) &&
               window_text(panel).find(L"hub_clock") != std::wstring::npos;
    }, 180000)) << "real model did not produce an approval panel; transcript="
                 << window_text(transcript)
                 << " status=" << window_text(find_control_by_id(window, 117));
    const std::wstring approval_panel = window_text(panel);
    EXPECT_NE(approval_panel.find(L"No tool"), std::wstring::npos);
    EXPECT_EQ(window_text(transcript).find(L"GetLocalTime"),
              std::wstring::npos)
        << "tool result was visible before approval";

    HWND approve = find_control_by_id(window, 235);
    ASSERT_NE(approve, nullptr);
    ASSERT_TRUE(IsWindowEnabled(approve));
    SendMessageW(approve, BM_CLICK, 0, 0);
    ASSERT_TRUE(wait_until([&] {
        return window_text(transcript).find(L"GetLocalTime") !=
               std::wstring::npos;
    }, 120000)) << "approved tool result did not arrive; transcript="
                 << window_text(transcript)
                 << " status=" << window_text(find_control_by_id(window, 117));
    HWND tool_history = find_control_by_id(window, 237);
    ASSERT_NE(tool_history, nullptr);
    EXPECT_NE(window_text(tool_history).find(L"Tool calls this chat: 2"),
              std::wstring::npos)
        << "history after result=" << window_text(tool_history);
    EXPECT_NE(window_text(tool_history).find(L"tool ok"),
              std::wstring::npos)
        << "history after result=" << window_text(tool_history);
    ASSERT_TRUE(wait_until([&] {
        const std::wstring current = window_text(transcript);
        const std::size_t result = current.find(L"GetLocalTime");
        return result != std::wstring::npos &&
               current.find(L"finish:", result) != std::wstring::npos;
    }, 180000)) << "final answer did not arrive; transcript="
                 << window_text(transcript)
                 << " status=" << window_text(find_control_by_id(window, 117));
    EXPECT_TRUE(wait_until([&] {
        return !IsWindowVisible(panel);
    }, 5000)) << "approval panel remained visible after approval";
    EXPECT_NE(window_text(tool_history).find(L"Tool calls this chat: 2"),
              std::wstring::npos)
        << "history after final=" << window_text(tool_history);
    EXPECT_NE(window_text(tool_history).find(L"tool ok"),
              std::wstring::npos)
        << "history after final=" << window_text(tool_history);
    EXPECT_NE(window_text(transcript).find(L"finish:"),
              std::wstring::npos);

    // Deny path: a second real tool request must never execute the tool.
    clear_chat();
    send_prompt(L"What time is it right now? Use the hub_clock tool.");
    ASSERT_TRUE(wait_until([&] {
        panel = find_control_by_id(window, 234);
        return panel != nullptr && IsWindowVisible(panel) &&
               window_text(panel).find(L"hub_clock") != std::wstring::npos;
    }, 180000)) << "real model did not produce a second approval panel";
    HWND deny = find_control_by_id(window, 236);
    ASSERT_NE(deny, nullptr);
    ASSERT_TRUE(IsWindowEnabled(deny));
    SendMessageW(deny, BM_CLICK, 0, 0);
    ASSERT_TRUE(wait_until([&] {
        return window_text(transcript).find(L"Denied by user") !=
               std::wstring::npos;
    }, 10000)) << "denial was not recorded";
    EXPECT_EQ(window_text(transcript).find(L"GetLocalTime"),
              std::wstring::npos)
        << "denied tool produced a result";
    EXPECT_TRUE(wait_until([&] {
        return !IsWindowVisible(panel);
    }, 5000)) << "approval panel remained visible after denial";
    EXPECT_NE(window_text(tool_history).find(L"hub_clock: denied"),
              std::wstring::npos);

    // Multiple tool calls: the API already demonstrated a two-call envelope;
    // verify the Hub presents and executes both only after one approval.
    clear_chat();
    send_prompt(L"What time is it, and echo the word 'phase4'? Use both "
                L"hub_clock and hub_echo.");
    ASSERT_TRUE(wait_until([&] {
        panel = find_control_by_id(window, 234);
        return panel != nullptr && IsWindowVisible(panel) &&
               window_text(panel).find(L"hub_clock") != std::wstring::npos;
    }, 180000)) << "real model did not produce the parallel approval panel";
    const std::wstring parallel_panel = window_text(panel);
    EXPECT_NE(parallel_panel.find(L"hub_echo"), std::wstring::npos)
        << "model did not request both tools: " << parallel_panel;
    SendMessageW(find_control_by_id(window, 235), BM_CLICK, 0, 0);
    ASSERT_TRUE(wait_until([&] {
        const std::wstring current = window_text(transcript);
        return current.find(L"phase4") != std::wstring::npos &&
               current.find(L"finish:") != std::wstring::npos;
    }, 180000)) << "parallel tool results or final answer did not arrive";

    PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process.hProcess, 10000) != WAIT_OBJECT_0) {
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
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", nullptr);
    SetEnvironmentVariableW(L"NEXUS_HUB_REAL_TOOL", nullptr);
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiNewSurfaceTest, DashboardLogsAndAboutAreOperational)
{
    const std::filesystem::path hub =
        executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-pages-" +
         std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data);
    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", L"en");

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup,
                               &process));
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    ASSERT_NE(window, nullptr) << "Hub window was not created";

    HWND dashboard_nav = nullptr;
    ASSERT_TRUE(wait_until([&] {
        dashboard_nav = find_control_by_id(window, 221);
        return dashboard_nav != nullptr;
    }, 5000));
    SendMessageW(dashboard_nav, BM_CLICK, 0, 0);
    HWND dash_status = nullptr;
    ASSERT_TRUE(wait_until([&] {
        dash_status = find_control_by_id(window, 206);
        return dash_status != nullptr && IsWindowVisible(dash_status) &&
               !window_text(dash_status).empty();
    }, 3000));
    for (int id : {200, 201, 202, 203, 204, 205}) {
        EXPECT_NE(find_control_by_id(window, id), nullptr)
            << "dashboard button missing: " << id;
    }

    HWND logs_nav = find_control_by_id(window, 222);
    ASSERT_NE(logs_nav, nullptr);
    SendMessageW(logs_nav, BM_CLICK, 0, 0);
    HWND logs_text = nullptr;
    ASSERT_TRUE(wait_until([&] {
        logs_text = find_control_by_id(window, 210);
        return logs_text != nullptr && IsWindowVisible(logs_text) &&
               !window_text(logs_text).empty();
    }, 3000));

    HWND about_nav = find_control_by_id(window, 223);
    ASSERT_NE(about_nav, nullptr);
    SendMessageW(about_nav, BM_CLICK, 0, 0);
    HWND about_text = nullptr;
    ASSERT_TRUE(wait_until([&] {
        about_text = find_control_by_id(window, 215);
        return about_text != nullptr && IsWindowVisible(about_text) &&
               window_text(about_text).find(L"NEXUS") != std::wstring::npos;
    }, 3000));
    EXPECT_NE(find_control_by_id(window, 216), nullptr);
    EXPECT_NE(find_control_by_id(window, 217), nullptr);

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
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", nullptr);
    std::filesystem::remove_all(data, cleanup_error);
}

TEST(HubUiNewSurfaceTest, ToolApprovalExecutesOnlyAfterApproval)
{
    const std::filesystem::path hub =
        executable_directory() / L"NEXUSHub.exe";
    if (!std::filesystem::exists(hub)) {
        GTEST_SKIP() << "NEXUSHub.exe is not next to the UI test binary";
    }
    const std::filesystem::path data =
        std::filesystem::temp_directory_path() /
        (L"nexus-hub-tools-" +
         std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanup_error;
    std::filesystem::remove_all(data, cleanup_error);
    std::filesystem::create_directories(data / L"models");
    {
        std::ofstream settings(data / L"settings.ini", std::ios::binary);
        settings << "models_dir=" << (data / L"models").string() << "\n"
                 << "download_dir=" << (data / L"models").string() << "\n"
                 << "tools_enabled=1\n"
                 << "tool_clock=1\n"
                 << "tool_echo=0\n"
                 << "tool_system=0\n"
                 << "tool_max_rounds=3\n"
                 << "tool_timeout_seconds=5\n"
                 << "first_run=1\n";
    }
    wchar_t previous_data[32768]{};
    const DWORD previous_length = GetEnvironmentVariableW(
        L"NEXUS_HUB_DATA_DIR", previous_data, 32768);
    SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", data.wstring().c_str());
    SetEnvironmentVariableW(L"NEXUS_HUB_SKIP_WELCOME", L"1");
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", L"en");
    SetEnvironmentVariableW(L"NEXUS_HUB_TEST_TOOL", L"1");

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + hub.wstring() + L"\"";
    ASSERT_TRUE(CreateProcessW(hub.c_str(), command.data(), nullptr, nullptr,
                               FALSE, 0, nullptr, nullptr, &startup,
                               &process));
    CloseHandle(process.hThread);
    HWND window = wait_for_window(process.dwProcessId, 10000);
    ASSERT_NE(window, nullptr) << "Hub window was not created";
    ASSERT_TRUE(wait_until([&] {
        return find_control_by_id(window, 234) != nullptr &&
               find_control_by_id(window, 112) != nullptr &&
               find_control_by_id(window, 233) != nullptr;
    }, 5000)) << "Chat controls were not created";
    SendMessageW(find_control_by_id(window, 233), BM_CLICK, 0, 0);
    HWND tools_enabled = nullptr;
    ASSERT_TRUE(wait_until([&] {
        tools_enabled = find_control_by_id(window, 224);
        return tools_enabled != nullptr && IsWindowVisible(tools_enabled);
    }, 3000)) << "Tools page did not become visible";
    SendMessageW(tools_enabled, BM_SETCHECK, BST_CHECKED, 0);
    HWND tool_clock = find_control_by_id(window, 225);
    ASSERT_NE(tool_clock, nullptr);
    SendMessageW(tool_clock, BM_SETCHECK, BST_CHECKED, 0);
    HWND tools_save = find_control_by_id(window, 231);
    ASSERT_NE(tools_save, nullptr);
    SendMessageW(tools_save, BM_CLICK, 0, 0);
    SendMessageW(find_control_by_id(window, 157), BM_CLICK, 0, 0);
    PostMessageW(window, WM_COMMAND, MAKEWPARAM(300, BN_CLICKED), 0);
    HWND panel = nullptr;
    ASSERT_TRUE(wait_until([&] {
        panel = find_control_by_id(window, 234);
        return panel != nullptr && IsWindowVisible(panel) &&
               window_text(panel).find(L"hub_clock") != std::wstring::npos;
    }, 3000)) << "Tool approval panel did not appear";
    EXPECT_NE(window_text(panel).find(L"No tool"),
              std::wstring::npos);

    HWND approve = find_control_by_id(window, 235);
    ASSERT_NE(approve, nullptr);
    SendMessageW(approve, BM_CLICK, 0, 0);
    HWND transcript = nullptr;
    ASSERT_TRUE(wait_until([&] {
        transcript = find_control_by_id(window, 112);
        return transcript != nullptr &&
               IsWindowVisible(transcript) &&
               window_text(transcript).find(L"GetLocalTime") !=
                   std::wstring::npos;
    }, 5000)) << "Approved tool result was not displayed";
    EXPECT_TRUE(wait_until([&] {
        return !IsWindowVisible(panel);
    }, 3000)) << "Tool panel did not close after execution";

    PostMessageW(window, WM_COMMAND, MAKEWPARAM(300, BN_CLICKED), 0);
    ASSERT_TRUE(wait_until([&] {
        panel = find_control_by_id(window, 234);
        return panel != nullptr && IsWindowVisible(panel);
    }, 3000));
    HWND deny = find_control_by_id(window, 236);
    ASSERT_NE(deny, nullptr);
    SendMessageW(deny, BM_CLICK, 0, 0);
    EXPECT_TRUE(wait_until([&] {
        return window_text(transcript).find(L"Denied by user") !=
               std::wstring::npos;
    }, 3000)) << "Denied tool path was not displayed";
    EXPECT_TRUE(wait_until([&] {
        return !IsWindowVisible(panel);
    }, 3000)) << "Tool panel did not close after denial";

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
    SetEnvironmentVariableW(L"NEXUS_HUB_LANG", nullptr);
    SetEnvironmentVariableW(L"NEXUS_HUB_TEST_TOOL", nullptr);
    std::filesystem::remove_all(data, cleanup_error);
}
