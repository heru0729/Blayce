#pragma once

#include <cstdint>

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

} // namespace nexus::runtime
