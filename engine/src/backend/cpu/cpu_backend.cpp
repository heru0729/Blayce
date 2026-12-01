#include "nexus/runtime/cpu_backend.h"

#include "nexus/runtime/cpu.h"
#include "nexus/runtime/system.h"

#include <sstream>
#include <string>

namespace nexus::runtime {

std::string_view to_string(BackendKind kind) noexcept
{
    switch (kind) {
    case BackendKind::cpu: return "cpu";
    case BackendKind::vulkan: return "vulkan";
    case BackendKind::hybrid: return "hybrid";
    }
    return "unknown";
}

struct CpuBackend::Impl {
    Impl(std::size_t thread_count, SimdLevel simd_level)
        : pool(thread_count)
        , simd(simd_level)
    {
        const CpuInfo cpu = CpuInfo::query();
        const MemoryInfo memory = query_memory_info();

        info.kind = BackendKind::cpu;
        info.name = "NEXUS CPU Backend";
        info.driver = std::string("NEXUS Runtime (") + std::string(to_string(simd)) +
                      " dispatch)";
        info.memory_bytes = memory.total_physical_bytes;
        info.available = true;

        std::ostringstream details;
        details << cpu.brand << "; " << cpu.logical_cores << " logical threads";
        if (cpu.physical_cores != 0) {
            details << " / " << cpu.physical_cores << " physical cores";
        }
        details << "; SIMD " << cpu.features.to_string();
        details << "; thread pool " << pool.size();
        info.details = details.str();
    }

    ThreadPool pool;
    SimdLevel simd;
    DeviceInfo info;
};

CpuBackend::CpuBackend(std::size_t thread_count)
    : impl_(std::make_unique<Impl>(thread_count, detect_best_simd()))
{
}

CpuBackend::~CpuBackend() = default;

const DeviceInfo& CpuBackend::info() const noexcept
{
    return impl_->info;
}

bool CpuBackend::supports(DType dtype) const noexcept
{
    // Native compute is F32; other storage types are dequantized before use.
    return dtype == DType::f32;
}

ThreadPool& CpuBackend::thread_pool() noexcept
{
    return impl_->pool;
}

SimdLevel CpuBackend::simd() const noexcept
{
    return impl_->simd;
}

ExecutionContext CpuBackend::context() noexcept
{
    return ExecutionContext{&impl_->pool, impl_->simd};
}

} // namespace nexus::runtime
