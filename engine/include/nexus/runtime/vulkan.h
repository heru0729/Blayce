#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nexus::runtime {

struct VulkanDeviceInfo {
    bool available = false;
    std::string name;
    std::string driver;
    std::string error;
    std::uint32_t api_version = 0;
    std::uint32_t vendor_id = 0;
    std::uint32_t device_id = 0;
    std::uint32_t driver_version = 0;
    std::string device_type; // "discrete", "integrated", "virtual", ...
    std::uint64_t device_local_memory_bytes = 0;
    // Current heap budget/usage from VK_EXT_memory_budget (device-local
    // heaps summed). 0 = the driver did not report a budget; placement
    // then falls back to heap size minus a reserve. The budget already
    // accounts for other processes (desktop, browser, another engine),
    // which heap size alone cannot see.
    std::uint64_t device_local_budget_bytes = 0;
    std::uint64_t device_local_usage_bytes = 0;
    std::uint64_t max_storage_buffer_range_bytes = 0;
    std::uint32_t max_compute_shared_memory_bytes = 0;
    std::uint32_t max_compute_workgroup_invocations = 0;
    std::uint32_t memory_heap_count = 0;
    std::uint32_t queue_family_count = 0;
    bool compute_queue = false;
};

// Loads vulkan-1.dll dynamically. No Vulkan SDK/import library is required at
// runtime. Returns an empty vector and fills VulkanDeviceInfo::error through
// query_preferred_vulkan_device() if the loader or driver is unavailable.
std::vector<VulkanDeviceInfo> enumerate_vulkan_devices();

// Prefers a discrete device with a compute queue, with an AMD preference.
// Unavailable Vulkan is reported honestly and CPU execution remains available.
VulkanDeviceInfo query_preferred_vulkan_device();

bool vulkan_loader_available();

// True when this build includes the Vulkan backend (not merely a driver).
bool vulkan_backend_compiled() noexcept;

} // namespace nexus::runtime
