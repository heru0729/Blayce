#pragma once

#include <cstdint>
#include <string>

namespace nexus::runtime {

struct MemoryInfo {
    std::uint64_t total_physical_bytes = 0;
    std::uint64_t available_physical_bytes = 0;
    std::uint64_t total_virtual_bytes = 0;
    std::uint64_t available_virtual_bytes = 0;
};

// Real values reported by the OS. Fields never contain invented data; a field
// that the platform cannot report remains 0.
MemoryInfo query_memory_info() noexcept;

struct ProcessMemoryInfo {
    std::uint64_t working_set_bytes = 0;
    std::uint64_t peak_working_set_bytes = 0;
    // Private commit and total commit as reported by the OS. Unsupported
    // platforms leave these zero.
    std::uint64_t private_bytes = 0;
    std::uint64_t commit_bytes = 0;
    std::uint64_t page_fault_count = 0;
};

struct ProcessCpuTime {
    double user_seconds = 0.0;
    double kernel_seconds = 0.0;
};

// Process-local measurements used by the CLI benchmark. Unsupported platforms
// return zeros rather than estimates.
ProcessMemoryInfo query_process_memory() noexcept;
ProcessCpuTime query_process_cpu_time() noexcept;

// Windows DXGI memory budget. Local is device-local VRAM; non-local is the
// OS-managed shared GPU memory budget. Usage fields are process-local. On
// unsupported platforms or when DXGI is unavailable, available=false and all
// fields remain zero.
struct GpuMemoryBudgetInfo {
    bool available = false;
    // True when the corresponding DXGI memory-segment query succeeded. A
    // successful query may still report a zero budget (for example, a machine
    // without a non-local/shared-memory segment); that is not a failure.
    bool local_segment_available = false;
    bool non_local_segment_available = false;
    std::string adapter_name;
    std::uint64_t local_budget_bytes = 0;
    std::uint64_t local_usage_bytes = 0;
    std::uint64_t non_local_budget_bytes = 0;
    std::uint64_t non_local_usage_bytes = 0;
};

GpuMemoryBudgetInfo query_gpu_memory_budget() noexcept;

} // namespace nexus::runtime
