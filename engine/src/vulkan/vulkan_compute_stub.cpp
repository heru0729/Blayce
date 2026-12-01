#include "nexus/runtime/vulkan_compute.h"

namespace nexus::runtime {

struct VulkanCompute::Impl {
    VulkanComputeInfo info;
};

VulkanCompute::VulkanCompute() : impl_(std::make_unique<Impl>())
{
    impl_->info.error = "Vulkan support was not enabled in this build";
}

VulkanCompute::~VulkanCompute() = default;

VulkanCompute::VulkanCompute(VulkanCompute&&) noexcept = default;

VulkanCompute& VulkanCompute::operator=(VulkanCompute&&) noexcept = default;

bool VulkanCompute::available() const noexcept
{
    return false;
}

const VulkanComputeInfo& VulkanCompute::info() const noexcept
{
    static const VulkanComputeInfo empty{};
    return impl_ != nullptr ? impl_->info : empty;
}

VulkanMatmulResult VulkanCompute::matmul_f32(const float*, const float*, float*,
                                             std::uint32_t, std::uint32_t,
                                             std::uint32_t)
{
    VulkanMatmulResult result;
    result.error = "Vulkan support was not enabled in this build";
    return result;
}

} // namespace nexus::runtime
