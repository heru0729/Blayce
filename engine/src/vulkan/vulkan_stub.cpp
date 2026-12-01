#include "nexus/runtime/vulkan.h"

namespace nexus::runtime {

bool vulkan_loader_available()
{
    return false;
}

bool vulkan_backend_compiled() noexcept
{
    return false;
}

std::vector<VulkanDeviceInfo> enumerate_vulkan_devices()
{
    VulkanDeviceInfo info;
    info.error = "Vulkan support was not enabled in this build";
    return {std::move(info)};
}

VulkanDeviceInfo query_preferred_vulkan_device()
{
    VulkanDeviceInfo info;
    info.error = "Vulkan support was not enabled in this build";
    return info;
}

} // namespace nexus::runtime
