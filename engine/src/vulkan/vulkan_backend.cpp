#include "nexus/runtime/vulkan.h"

#include <array>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace nexus::runtime {
namespace {

#if defined(_WIN32)
struct VulkanLoader {
    HMODULE module = nullptr;
    PFN_vkGetInstanceProcAddr get_instance_proc = nullptr;

    VulkanLoader()
    {
        module = LoadLibraryA("vulkan-1.dll");
        if (module != nullptr) {
            FARPROC proc = GetProcAddress(module, "vkGetInstanceProcAddr");
            static_assert(sizeof(proc) == sizeof(get_instance_proc));
            std::memcpy(&get_instance_proc, &proc, sizeof(proc));
        }
    }

    ~VulkanLoader()
    {
        if (module != nullptr) {
            FreeLibrary(module);
        }
    }

    bool available() const noexcept
    {
        return module != nullptr && get_instance_proc != nullptr;
    }

    template <typename T>
    T instance_fn(VkInstance instance, const char* name) const
    {
        return reinterpret_cast<T>(get_instance_proc(instance, name));
    }
};
#else
struct VulkanLoader {
    bool available() const noexcept { return false; }
    template <typename T>
    T instance_fn(VkInstance, const char*) const
    {
        return nullptr;
    }
};
#endif

VulkanLoader& loader()
{
    static VulkanLoader value;
    return value;
}

std::string result_string(VkResult result)
{
    switch (result) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
    case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
    default: return "VkResult(" + std::to_string(static_cast<int>(result)) + ")";
    }
}

std::string vendor_name(std::uint32_t vendor)
{
    switch (vendor) {
    case 0x1002: return "AMD";
    case 0x10DE: return "NVIDIA";
    case 0x8086: return "Intel";
    case 0x1010: return "Imagination";
    case 0x13B5: return "ARM";
    case 0x5143: return "Qualcomm";
    default: return "Vendor 0x" + std::to_string(vendor);
    }
}

std::string device_type_name(VkPhysicalDeviceType type)
{
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return "discrete";
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return "integrated";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return "virtual";
    case VK_PHYSICAL_DEVICE_TYPE_CPU: return "cpu";
    default: return "other";
    }
}

struct InstanceHandle {
    VkInstance instance = VK_NULL_HANDLE;
    PFN_vkDestroyInstance destroy = nullptr;
    PFN_vkEnumeratePhysicalDevices enumerate = nullptr;
    PFN_vkGetPhysicalDeviceProperties get_properties = nullptr;
    PFN_vkGetPhysicalDeviceMemoryProperties get_memory = nullptr;
    PFN_vkGetPhysicalDeviceMemoryProperties2 get_memory2 = nullptr;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties get_queues = nullptr;
};

bool create_instance(InstanceHandle& handle, std::string& error)
{
    if (!loader().available()) {
        error = "vulkan-1.dll or vkGetInstanceProcAddr is unavailable";
        return false;
    }
    const auto create = loader().instance_fn<PFN_vkCreateInstance>(
        VK_NULL_HANDLE, "vkCreateInstance");
    if (create == nullptr) {
        error = "vkCreateInstance is unavailable";
        return false;
    }

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "NEXUS Runtime";
    app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app.pEngineName = "NEXUS Runtime";
    app.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    app.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.pApplicationInfo = &app;

    const VkResult result = create(&info, nullptr, &handle.instance);
    if (result != VK_SUCCESS) {
        error = "vkCreateInstance failed: " + result_string(result);
        handle.instance = VK_NULL_HANDLE;
        return false;
    }
    handle.destroy = loader().instance_fn<PFN_vkDestroyInstance>(
        handle.instance, "vkDestroyInstance");
    handle.enumerate = loader().instance_fn<PFN_vkEnumeratePhysicalDevices>(
        handle.instance, "vkEnumeratePhysicalDevices");
    handle.get_properties =
        loader().instance_fn<PFN_vkGetPhysicalDeviceProperties>(
            handle.instance, "vkGetPhysicalDeviceProperties");
    handle.get_memory =
        loader().instance_fn<PFN_vkGetPhysicalDeviceMemoryProperties>(
            handle.instance, "vkGetPhysicalDeviceMemoryProperties");
    handle.get_queues =
        loader().instance_fn<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(
            handle.instance, "vkGetPhysicalDeviceQueueFamilyProperties");
    // Optional: heap budget query (VK_EXT_memory_budget). Absence only
    // means placement uses heap size minus a reserve.
    handle.get_memory2 =
        loader().instance_fn<PFN_vkGetPhysicalDeviceMemoryProperties2>(
            handle.instance, "vkGetPhysicalDeviceMemoryProperties2");
    if (handle.get_memory2 == nullptr) {
        handle.get_memory2 = reinterpret_cast<
            PFN_vkGetPhysicalDeviceMemoryProperties2>(
            loader().instance_fn<PFN_vkVoidFunction>(
                handle.instance,
                "vkGetPhysicalDeviceMemoryProperties2KHR"));
    }
    if (handle.destroy == nullptr || handle.enumerate == nullptr ||
        handle.get_properties == nullptr || handle.get_memory == nullptr ||
        handle.get_queues == nullptr) {
        error = "required Vulkan instance functions are unavailable";
        if (handle.destroy != nullptr) {
            handle.destroy(handle.instance, nullptr);
        }
        handle.instance = VK_NULL_HANDLE;
        return false;
    }
    return true;
}

void destroy_instance(InstanceHandle& handle)
{
    if (handle.instance != VK_NULL_HANDLE && handle.destroy != nullptr) {
        handle.destroy(handle.instance, nullptr);
    }
    handle.instance = VK_NULL_HANDLE;
}

VulkanDeviceInfo query_device(const VkPhysicalDevice device,
                              const VkPhysicalDeviceProperties& properties,
                              const InstanceHandle& handle)
{
    VulkanDeviceInfo result;
    result.available = true;
    result.name = properties.deviceName;
    result.api_version = properties.apiVersion;
    result.vendor_id = properties.vendorID;
    result.device_id = properties.deviceID;
    result.driver_version = properties.driverVersion;
    result.device_type = device_type_name(properties.deviceType);
    result.max_storage_buffer_range_bytes =
        properties.limits.maxStorageBufferRange;
    result.max_compute_shared_memory_bytes =
        properties.limits.maxComputeSharedMemorySize;
    result.max_compute_workgroup_invocations =
        properties.limits.maxComputeWorkGroupInvocations;
    result.memory_heap_count = 0;
    result.queue_family_count = 0;
    result.driver = vendor_name(properties.vendorID) + " device 0x" +
                    std::to_string(properties.deviceID);

    VkPhysicalDeviceMemoryProperties memory{};
    handle.get_memory(device, &memory);
    result.memory_heap_count = memory.memoryHeapCount;
    for (std::uint32_t i = 0; i < memory.memoryHeapCount; ++i) {
        if ((memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0) {
            result.device_local_memory_bytes += memory.memoryHeaps[i].size;
        }
    }
    if (handle.get_memory2 != nullptr) {
        VkPhysicalDeviceMemoryBudgetPropertiesEXT budget{};
        budget.sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT;
        VkPhysicalDeviceMemoryProperties2 memory2{};
        memory2.sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2;
        memory2.pNext = &budget;
        handle.get_memory2(device, &memory2);
        for (std::uint32_t i = 0; i < memory.memoryHeapCount; ++i) {
            if ((memory.memoryHeaps[i].flags &
                 VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) == 0) {
                continue;
            }
            // A zero budget means the driver did not fill the extension
            // struct; leave the fields 0 so callers use the reserve path.
            if (budget.heapBudget[i] != 0) {
                result.device_local_budget_bytes += budget.heapBudget[i];
                result.device_local_usage_bytes += budget.heapUsage[i];
            }
        }
    }

    std::uint32_t queue_count = 0;
    handle.get_queues(device, &queue_count, nullptr);
    result.queue_family_count = queue_count;
    std::vector<VkQueueFamilyProperties> queues(queue_count);
    if (queue_count != 0) {
        handle.get_queues(device, &queue_count, queues.data());
    }
    for (const auto& queue : queues) {
        if ((queue.queueFlags & VK_QUEUE_COMPUTE_BIT) != 0) {
            result.compute_queue = true;
            break;
        }
    }
    return result;
}

} // namespace

bool vulkan_loader_available()
{
    return loader().available();
}

bool vulkan_backend_compiled() noexcept
{
    return true;
}

std::vector<VulkanDeviceInfo> enumerate_vulkan_devices()
{
    std::vector<VulkanDeviceInfo> devices;
    std::string error;
    InstanceHandle instance;
    if (!create_instance(instance, error)) {
        VulkanDeviceInfo unavailable;
        unavailable.error = error;
        devices.push_back(std::move(unavailable));
        return devices;
    }

    std::uint32_t count = 0;
    VkResult result = instance.enumerate(instance.instance, &count, nullptr);
    if (result != VK_SUCCESS || count == 0) {
        VulkanDeviceInfo unavailable;
        unavailable.error = result == VK_SUCCESS
                                ? "no Vulkan physical devices"
                                : "vkEnumeratePhysicalDevices failed: " +
                                      result_string(result);
        destroy_instance(instance);
        devices.push_back(std::move(unavailable));
        return devices;
    }

    std::vector<VkPhysicalDevice> physical(count);
    result = instance.enumerate(instance.instance, &count, physical.data());
    if (result != VK_SUCCESS) {
        VulkanDeviceInfo unavailable;
        unavailable.error = "vkEnumeratePhysicalDevices failed: " +
                            result_string(result);
        destroy_instance(instance);
        devices.push_back(std::move(unavailable));
        return devices;
    }

    for (const auto device : physical) {
        VkPhysicalDeviceProperties properties{};
        instance.get_properties(device, &properties);
        devices.push_back(query_device(device, properties, instance));
    }
    destroy_instance(instance);
    return devices;
}

VulkanDeviceInfo query_preferred_vulkan_device()
{
    const auto devices = enumerate_vulkan_devices();
    if (devices.empty()) {
        VulkanDeviceInfo result;
        result.error = "no Vulkan device information";
        return result;
    }

    int best_score = -1;
    const VulkanDeviceInfo* best = nullptr;
    for (const auto& device : devices) {
        if (!device.available) {
            if (devices.size() == 1) {
                return device;
            }
            continue;
        }
        // The score uses only queried properties; no benchmark estimates.
        int score = 0;
        if (device.compute_queue) {
            score += 1000;
        }
        if (device.device_local_memory_bytes != 0) {
            score += 100;
        }
        if (device.name.find("Radeon") != std::string::npos ||
            device.name.find("AMD") != std::string::npos) {
            score += 50;
        }
        if (device.device_local_memory_bytes >= (1ULL << 30)) {
            score += 10;
        }
        if (score > best_score) {
            best_score = score;
            best = &device;
        }
    }
    if (best == nullptr) {
        VulkanDeviceInfo result;
        result.error = devices.front().error;
        return result;
    }
    return *best;
}

} // namespace nexus::runtime
