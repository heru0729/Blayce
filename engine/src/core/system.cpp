#include "nexus/runtime/system.h"

#if defined(_WIN32)
#include <windows.h>
#include <dxgi1_6.h>
#include <psapi.h>

#include <utility>
#else
#include <sys/resource.h>
#include <unistd.h>

#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#endif

namespace nexus::runtime {
namespace {

#if defined(_WIN32)
double filetime_seconds(const FILETIME& time) noexcept
{
    ULARGE_INTEGER value{};
    value.LowPart = time.dwLowDateTime;
    value.HighPart = time.dwHighDateTime;
    return static_cast<double>(value.QuadPart) / 10'000'000.0;
}
#endif

} // namespace

MemoryInfo query_memory_info() noexcept
{
    MemoryInfo info;
#if defined(_WIN32)
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) {
        info.total_physical_bytes = status.ullTotalPhys;
        info.available_physical_bytes = status.ullAvailPhys;
        info.total_virtual_bytes = status.ullTotalVirtual;
        info.available_virtual_bytes = status.ullAvailVirtual;
    }
#else
    const long page_size = sysconf(_SC_PHYS_PAGES);
    const long available_pages = sysconf(_SC_AVPHYS_PAGES);
    const long page_bytes = sysconf(_SC_PAGE_SIZE);
    if (page_size > 0 && page_bytes > 0) {
        info.total_physical_bytes =
            static_cast<std::uint64_t>(page_size) * static_cast<std::uint64_t>(page_bytes);
    }
    if (available_pages > 0 && page_bytes > 0) {
        info.available_physical_bytes = static_cast<std::uint64_t>(available_pages) *
                                        static_cast<std::uint64_t>(page_bytes);
    }
#endif
    return info;
}

ProcessMemoryInfo query_process_memory() noexcept
{
    ProcessMemoryInfo info;
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof(counters);
    if (GetProcessMemoryInfo(GetCurrentProcess(),
                             reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                             sizeof(counters))) {
        info.working_set_bytes = counters.WorkingSetSize;
        info.peak_working_set_bytes = counters.PeakWorkingSetSize;
        info.private_bytes = counters.PrivateUsage;
        info.commit_bytes = counters.PagefileUsage;
        info.page_fault_count = counters.PageFaultCount;
    }
#else
    const long page_bytes = sysconf(_SC_PAGE_SIZE);
    if (page_bytes > 0) {
        std::ifstream statm("/proc/self/statm");
        std::uint64_t total_pages = 0;
        std::uint64_t resident_pages = 0;
        if (statm >> total_pages >> resident_pages) {
            info.working_set_bytes =
                resident_pages * static_cast<std::uint64_t>(page_bytes);
            info.private_bytes = info.working_set_bytes;
        }
    }
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)) {
        std::istringstream stream(line);
        std::string key;
        std::uint64_t value = 0;
        std::string unit;
        stream >> key >> value >> unit;
        if (key == "VmHWM:") {
            info.peak_working_set_bytes = value * 1024;
        } else if (key == "VmSize:") {
            info.commit_bytes = value * 1024;
        }
    }
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        info.page_fault_count = static_cast<std::uint64_t>(usage.ru_minflt) +
                                static_cast<std::uint64_t>(usage.ru_majflt);
    }
#endif
    return info;
}

ProcessCpuTime query_process_cpu_time() noexcept
{
    ProcessCpuTime info;
#if defined(_WIN32)
    FILETIME creation{};
    FILETIME exit{};
    FILETIME kernel{};
    FILETIME user{};
    if (GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) {
        info.user_seconds = filetime_seconds(user);
        info.kernel_seconds = filetime_seconds(kernel);
    }
#else
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        info.user_seconds = static_cast<double>(usage.ru_utime.tv_sec) +
                            static_cast<double>(usage.ru_utime.tv_usec) / 1.0e6;
        info.kernel_seconds = static_cast<double>(usage.ru_stime.tv_sec) +
                              static_cast<double>(usage.ru_stime.tv_usec) / 1.0e6;
    }
#endif
    return info;
}

GpuMemoryBudgetInfo query_gpu_memory_budget() noexcept
{
    GpuMemoryBudgetInfo info;
#if defined(_WIN32)
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IDXGIFactory1* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1),
                                  reinterpret_cast<void**>(&factory)))) {
        if (SUCCEEDED(initialized)) {
            CoUninitialize();
        }
        return info;
    }
    IDXGIAdapter1* adapter = nullptr;
    for (UINT index = 0;
         factory->EnumAdapters1(index, &adapter) != DXGI_ERROR_NOT_FOUND;
         ++index) {
        DXGI_ADAPTER_DESC1 description{};
        if (adapter == nullptr || FAILED(adapter->GetDesc1(&description))) {
            if (adapter != nullptr) {
                adapter->Release();
                adapter = nullptr;
            }
            continue;
        }
        if ((description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0) {
            adapter->Release();
            adapter = nullptr;
            continue;
        }
        IDXGIAdapter3* adapter3 = nullptr;
        if (SUCCEEDED(adapter->QueryInterface(
                __uuidof(IDXGIAdapter3),
                reinterpret_cast<void**>(&adapter3)))) {
            DXGI_QUERY_VIDEO_MEMORY_INFO local{};
            DXGI_QUERY_VIDEO_MEMORY_INFO non_local{};
            const bool local_ok = SUCCEEDED(adapter3->QueryVideoMemoryInfo(
                0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &local));
            const bool non_local_ok = SUCCEEDED(
                adapter3->QueryVideoMemoryInfo(
                    0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &non_local));
            if (local_ok || non_local_ok) {
                info.available = true;
                info.local_segment_available = local_ok;
                info.non_local_segment_available = non_local_ok;
                info.local_budget_bytes = local.Budget;
                info.local_usage_bytes = local.CurrentUsage;
                info.non_local_budget_bytes = non_local.Budget;
                info.non_local_usage_bytes = non_local.CurrentUsage;
                const int length = WideCharToMultiByte(
                    CP_UTF8, 0, description.Description, -1, nullptr, 0,
                    nullptr, nullptr);
                if (length > 0) {
                    std::string buffer(static_cast<std::size_t>(length), '\0');
                    WideCharToMultiByte(
                        CP_UTF8, 0, description.Description, -1,
                        buffer.data(), length, nullptr, nullptr);
                    buffer.resize(static_cast<std::size_t>(length - 1));
                    info.adapter_name = std::move(buffer);
                }
            }
            adapter3->Release();
        }
        adapter->Release();
        adapter = nullptr;
        if (info.available) {
            break;
        }
    }
    factory->Release();
    if (SUCCEEDED(initialized)) {
        CoUninitialize();
    }
#endif
    return info;
}

} // namespace nexus::runtime
