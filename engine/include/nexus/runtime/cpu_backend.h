#pragma once

#include "nexus/runtime/backend.h"
#include "nexus/runtime/ops.h"
#include "nexus/runtime/thread_pool.h"

#include <memory>

namespace nexus::runtime {

// CPU implementation of the backend contract. Thread count 0 selects the
// detected logical core count, clamped to [1, 256].
class CpuBackend final : public Backend {
public:
    explicit CpuBackend(std::size_t thread_count = 0);
    ~CpuBackend() override;

    CpuBackend(const CpuBackend&) = delete;
    CpuBackend& operator=(const CpuBackend&) = delete;

    BackendKind kind() const noexcept override { return BackendKind::cpu; }
    const DeviceInfo& info() const noexcept override;
    bool supports(DType dtype) const noexcept override;

    ThreadPool& thread_pool() noexcept;
    SimdLevel simd() const noexcept;
    ExecutionContext context() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::runtime
