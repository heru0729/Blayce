#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace nexus::hub {

constexpr UINT WM_APP_DOWNLOAD_PROGRESS = WM_APP + 10;
constexpr UINT WM_APP_DOWNLOAD_DONE = WM_APP + 11;
constexpr UINT WM_APP_LOAD_DONE = WM_APP + 20;
constexpr UINT WM_APP_LOAD_FAILED = WM_APP + 21;
constexpr UINT WM_APP_TOKEN = WM_APP + 22;
constexpr UINT WM_APP_GENERATION_DONE = WM_APP + 23;
constexpr UINT WM_APP_GENERATION_FAILED = WM_APP + 24;
constexpr UINT WM_APP_BENCHMARK_DONE = WM_APP + 25;
constexpr UINT WM_APP_BENCHMARK_FAILED = WM_APP + 26;
constexpr UINT WM_APP_IMPORT_DONE = WM_APP + 27;
constexpr UINT WM_APP_CONTEXT = WM_APP + 28;
constexpr UINT WM_APP_TOOL_DONE = WM_APP + 29;
constexpr UINT WM_APP_TOOL_FAILED = WM_APP + 30;

struct DownloadProgress {
    std::uint64_t downloaded = 0;
    std::uint64_t total = 0;
    std::wstring status;
    bool finished = false;
};

struct BenchmarkPayload {
    std::wstring display;
    std::string history_line;
};

struct ToolExecutionPayload {
    std::wstring prompt;
    std::wstring display;
    std::vector<std::wstring> tool_names;
    bool error = false;
    bool limit_reached = false;
};

} // namespace nexus::hub
