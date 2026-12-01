#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace nexus::runtime {

struct VulkanComputeInfo {
    bool available = false;
    std::string device;
    std::string driver;
    std::string error;
    std::uint32_t api_version = 0;
    std::uint64_t device_local_bytes = 0;
    std::uint64_t allocated_bytes = 0;
    std::uint64_t allocation_count = 0;
    bool timestamp_queries = false;
};

struct VulkanMatmulResult {
    bool ok = false;
    std::string error;
    double gpu_ms = 0.0;
    double upload_ms = 0.0;
    double download_ms = 0.0;
};

// Minimal Vulkan 1.0 compute context used by the runtime's self-tests and the
// future GPU transformer path. Every call is synchronous and falls back to a
// clear error instead of pretending that GPU execution happened.
class VulkanCompute {
public:
    VulkanCompute();
    ~VulkanCompute();

    VulkanCompute(VulkanCompute&&) noexcept;
    VulkanCompute& operator=(VulkanCompute&&) noexcept;

    VulkanCompute(const VulkanCompute&) = delete;
    VulkanCompute& operator=(const VulkanCompute&) = delete;

    bool available() const noexcept;
    const VulkanComputeInfo& info() const noexcept;

    // C(MxN) = A(MxK) * B(KxN), all row-major F32. C is overwritten.
    VulkanMatmulResult matmul_f32(const float* a, const float* b, float* c,
                                  std::uint32_t m, std::uint32_t n,
                                  std::uint32_t k);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::runtime
