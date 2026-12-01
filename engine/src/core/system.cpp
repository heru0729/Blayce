#include "nexus/runtime/system.h"

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#include <unistd.h>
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

} // namespace nexus::runtime
