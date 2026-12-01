#include "nexus/runtime/vulkan_compute.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include <volk.h>

#include "matmul_spv.h"

namespace nexus::runtime {
namespace {

constexpr std::uint32_t kTile = 16;

std::string vk_result_string(VkResult result)
{
    switch (result) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_NOT_READY: return "VK_NOT_READY";
    case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_EVENT_SET: return "VK_EVENT_SET";
    case VK_EVENT_RESET: return "VK_EVENT_RESET";
    case VK_INCOMPLETE: return "VK_INCOMPLETE";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
    case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
    case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
    case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
    case VK_ERROR_TOO_MANY_OBJECTS: return "VK_ERROR_TOO_MANY_OBJECTS";
    case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
    case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
    case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
    case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
    default:
        return "VkResult(" + std::to_string(static_cast<int>(result)) + ")";
    }
}

std::string vendor_name(std::uint32_t vendor)
{
    switch (vendor) {
    case 0x1002: return "AMD";
    case 0x10DE: return "NVIDIA";
    case 0x8086: return "Intel";
    case 0x13B5: return "ARM";
    case 0x5143: return "Qualcomm";
    default: return "Vendor 0x" + std::to_string(vendor);
    }
}

bool has_compute_queue(VkPhysicalDevice device, std::uint32_t& family,
                       std::uint32_t& timestamp_bits)
{
    std::uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
    if (count == 0) {
        return false;
    }
    std::vector<VkQueueFamilyProperties> queues(count);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, queues.data());
    for (std::uint32_t i = 0; i < count; ++i) {
        if ((queues[i].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0) {
            family = i;
            timestamp_bits = queues[i].timestampValidBits;
            return true;
        }
    }
    return false;
}

int score_device(const VkPhysicalDeviceProperties& properties,
                 std::uint64_t device_local_bytes, bool compute)
{
    int score = 0;
    if (compute) {
        score += 1000;
    }
    if (device_local_bytes != 0) {
        score += 100;
    }
    if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
        score += 500;
    } else if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
        score += 100;
    }
    if (properties.vendorID == 0x1002) {
        score += 50;
    }
    return score;
}

struct Buffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize size = 0;
    VkDeviceSize allocation_bytes = 0;
    void* mapped = nullptr;
};

double elapsed_ms(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(
               std::chrono::steady_clock::now() - start)
        .count();
}

} // namespace

struct VulkanCompute::Impl {
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    std::uint32_t queue_family = 0;
    VkPhysicalDeviceMemoryProperties memory_properties{};

    VkCommandPool command_pool = VK_NULL_HANDLE;
    VkCommandBuffer command = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;

    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkDescriptorPool descriptor_pool = VK_NULL_HANDLE;
    VkDescriptorSet descriptor_set = VK_NULL_HANDLE;

    VkQueryPool query_pool = VK_NULL_HANDLE;
    float timestamp_period_ns = 0.0F;

    Buffer a;
    Buffer b;
    Buffer c;

    VulkanComputeInfo info;

    ~Impl() { destroy(); }

    bool initialize()
    {
        if (volkInitialize() != VK_SUCCESS) {
            info.error = "vulkan-1.dll or vkGetInstanceProcAddr is unavailable";
            return false;
        }

        VkApplicationInfo application{};
        application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        application.pApplicationName = "NEXUS Runtime";
        application.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        application.pEngineName = "NEXUS Runtime";
        application.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        application.apiVersion = VK_API_VERSION_1_0;

        VkInstanceCreateInfo instance_info{};
        instance_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        instance_info.pApplicationInfo = &application;
        VkResult result = vkCreateInstance(&instance_info, nullptr, &instance);
        if (result != VK_SUCCESS) {
            info.error = "vkCreateInstance failed: " + vk_result_string(result);
            return false;
        }
        volkLoadInstance(instance);

        std::uint32_t count = 0;
        result = vkEnumeratePhysicalDevices(instance, &count, nullptr);
        if (result != VK_SUCCESS || count == 0) {
            info.error = result == VK_SUCCESS
                             ? "no Vulkan physical devices"
                             : "vkEnumeratePhysicalDevices failed: " +
                                   vk_result_string(result);
            return false;
        }
        std::vector<VkPhysicalDevice> devices(count);
        result = vkEnumeratePhysicalDevices(instance, &count, devices.data());
        if (result != VK_SUCCESS) {
            info.error = "vkEnumeratePhysicalDevices failed: " +
                         vk_result_string(result);
            return false;
        }

        int best_score = -1;
        for (const VkPhysicalDevice candidate : devices) {
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(candidate, &properties);
            VkPhysicalDeviceMemoryProperties memory{};
            vkGetPhysicalDeviceMemoryProperties(candidate, &memory);
            std::uint64_t local_bytes = 0;
            for (std::uint32_t i = 0; i < memory.memoryHeapCount; ++i) {
                if ((memory.memoryHeaps[i].flags &
                     VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0) {
                    local_bytes += memory.memoryHeaps[i].size;
                }
            }
            std::uint32_t family = 0;
            std::uint32_t timestamp_bits = 0;
            const bool compute =
                has_compute_queue(candidate, family, timestamp_bits);
            const int score = score_device(properties, local_bytes, compute);
            if (score > best_score) {
                best_score = score;
                physical = candidate;
                queue_family = family;
                memory_properties = memory;
                info.device = properties.deviceName;
                info.driver =
                    vendor_name(properties.vendorID) + " device 0x" +
                    std::to_string(properties.deviceID);
                info.api_version = properties.apiVersion;
                info.device_local_bytes = local_bytes;
                info.timestamp_queries =
                    timestamp_bits != 0 &&
                    properties.limits.timestampComputeAndGraphics != 0;
                timestamp_period_ns = properties.limits.timestampPeriod;
            }
        }
        if (physical == VK_NULL_HANDLE) {
            info.error = "no Vulkan physical device with a compute queue";
            return false;
        }

        const float priority = 1.0F;
        VkDeviceQueueCreateInfo queue_info{};
        queue_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queue_info.queueFamilyIndex = queue_family;
        queue_info.queueCount = 1;
        queue_info.pQueuePriorities = &priority;
        VkDeviceCreateInfo device_info{};
        device_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        device_info.queueCreateInfoCount = 1;
        device_info.pQueueCreateInfos = &queue_info;
        result = vkCreateDevice(physical, &device_info, nullptr, &device);
        if (result != VK_SUCCESS) {
            info.error = "vkCreateDevice failed: " + vk_result_string(result);
            return false;
        }
        volkLoadDevice(device);
        vkGetDeviceQueue(device, queue_family, 0, &queue);

        VkCommandPoolCreateInfo pool_info{};
        pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool_info.queueFamilyIndex = queue_family;
        result = vkCreateCommandPool(device, &pool_info, nullptr, &command_pool);
        if (result != VK_SUCCESS) {
            info.error = "vkCreateCommandPool failed: " + vk_result_string(result);
            return false;
        }
        VkCommandBufferAllocateInfo command_info{};
        command_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        command_info.commandPool = command_pool;
        command_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        command_info.commandBufferCount = 1;
        result = vkAllocateCommandBuffers(device, &command_info, &command);
        if (result != VK_SUCCESS) {
            info.error = "vkAllocateCommandBuffers failed: " +
                         vk_result_string(result);
            return false;
        }

        VkFenceCreateInfo fence_info{};
        fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        result = vkCreateFence(device, &fence_info, nullptr, &fence);
        if (result != VK_SUCCESS) {
            info.error = "vkCreateFence failed: " + vk_result_string(result);
            return false;
        }

        VkDescriptorSetLayoutBinding bindings[3]{};
        for (std::uint32_t i = 0; i < 3; ++i) {
            bindings[i].binding = i;
            bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            bindings[i].descriptorCount = 1;
            bindings[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        }
        VkDescriptorSetLayoutCreateInfo layout_info{};
        layout_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layout_info.bindingCount = 3;
        layout_info.pBindings = bindings;
        result = vkCreateDescriptorSetLayout(device, &layout_info, nullptr,
                                             &set_layout);
        if (result != VK_SUCCESS) {
            info.error = "vkCreateDescriptorSetLayout failed: " +
                         vk_result_string(result);
            return false;
        }

        VkPushConstantRange push_range{};
        push_range.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        push_range.offset = 0;
        push_range.size = 3 * sizeof(std::uint32_t);
        VkPipelineLayoutCreateInfo pipeline_layout_info{};
        pipeline_layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout_info.setLayoutCount = 1;
        pipeline_layout_info.pSetLayouts = &set_layout;
        pipeline_layout_info.pushConstantRangeCount = 1;
        pipeline_layout_info.pPushConstantRanges = &push_range;
        result = vkCreatePipelineLayout(device, &pipeline_layout_info, nullptr,
                                        &pipeline_layout);
        if (result != VK_SUCCESS) {
            info.error = "vkCreatePipelineLayout failed: " +
                         vk_result_string(result);
            return false;
        }

        VkShaderModuleCreateInfo shader_info{};
        shader_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader_info.codeSize =
            shaders::kMatmulSpvWordCount * sizeof(std::uint32_t);
        shader_info.pCode = shaders::kMatmulSpv;
        VkShaderModule shader = VK_NULL_HANDLE;
        result = vkCreateShaderModule(device, &shader_info, nullptr, &shader);
        if (result != VK_SUCCESS) {
            info.error = "vkCreateShaderModule failed: " +
                         vk_result_string(result);
            return false;
        }

        VkComputePipelineCreateInfo pipeline_info{};
        pipeline_info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        pipeline_info.stage.sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        pipeline_info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        pipeline_info.stage.module = shader;
        pipeline_info.stage.pName = "main";
        pipeline_info.layout = pipeline_layout;
        result = vkCreateComputePipelines(device, VK_NULL_HANDLE, 1,
                                          &pipeline_info, nullptr, &pipeline);
        vkDestroyShaderModule(device, shader, nullptr);
        if (result != VK_SUCCESS) {
            info.error = "vkCreateComputePipelines failed: " +
                         vk_result_string(result);
            return false;
        }

        VkDescriptorPoolSize pool_size{};
        pool_size.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        pool_size.descriptorCount = 3;
        VkDescriptorPoolCreateInfo descriptor_pool_info{};
        descriptor_pool_info.sType =
            VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        descriptor_pool_info.maxSets = 1;
        descriptor_pool_info.poolSizeCount = 1;
        descriptor_pool_info.pPoolSizes = &pool_size;
        result = vkCreateDescriptorPool(device, &descriptor_pool_info, nullptr,
                                        &descriptor_pool);
        if (result != VK_SUCCESS) {
            info.error = "vkCreateDescriptorPool failed: " +
                         vk_result_string(result);
            return false;
        }
        VkDescriptorSetAllocateInfo descriptor_info{};
        descriptor_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        descriptor_info.descriptorPool = descriptor_pool;
        descriptor_info.descriptorSetCount = 1;
        descriptor_info.pSetLayouts = &set_layout;
        result = vkAllocateDescriptorSets(device, &descriptor_info,
                                          &descriptor_set);
        if (result != VK_SUCCESS) {
            info.error = "vkAllocateDescriptorSets failed: " +
                         vk_result_string(result);
            return false;
        }

        if (info.timestamp_queries) {
            VkQueryPoolCreateInfo query_info{};
            query_info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
            query_info.queryType = VK_QUERY_TYPE_TIMESTAMP;
            query_info.queryCount = 2;
            result = vkCreateQueryPool(device, &query_info, nullptr, &query_pool);
            if (result != VK_SUCCESS) {
                query_pool = VK_NULL_HANDLE;
                info.timestamp_queries = false;
            }
        }

        info.available = true;
        return true;
    }

    std::uint32_t find_memory_type(std::uint32_t type_bits,
                                   VkMemoryPropertyFlags required) const
    {
        for (std::uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i) {
            if ((type_bits & (1U << i)) != 0 &&
                (memory_properties.memoryTypes[i].propertyFlags & required) ==
                    required) {
                return i;
            }
        }
        return std::numeric_limits<std::uint32_t>::max();
    }

    void destroy_buffer(Buffer& buffer)
    {
        if (buffer.mapped != nullptr && buffer.memory != VK_NULL_HANDLE) {
            vkUnmapMemory(device, buffer.memory);
        }
        if (buffer.buffer != VK_NULL_HANDLE) {
            vkDestroyBuffer(device, buffer.buffer, nullptr);
        }
        if (buffer.memory != VK_NULL_HANDLE) {
            vkFreeMemory(device, buffer.memory, nullptr);
        }
        if (buffer.allocation_bytes != 0 &&
            info.allocated_bytes >= buffer.allocation_bytes) {
            info.allocated_bytes -= buffer.allocation_bytes;
        }
        if (buffer.allocation_bytes != 0 && info.allocation_count != 0) {
            --info.allocation_count;
        }
        buffer = Buffer{};
    }

    bool ensure_buffer(Buffer& target, VkDeviceSize size, std::string& error)
    {
        if (target.buffer != VK_NULL_HANDLE && target.size >= size) {
            return true;
        }
        destroy_buffer(target);

        VkBufferCreateInfo buffer_info{};
        buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer_info.size = size;
        buffer_info.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        VkResult result =
            vkCreateBuffer(device, &buffer_info, nullptr, &target.buffer);
        if (result != VK_SUCCESS) {
            error = "vkCreateBuffer failed: " + vk_result_string(result);
            return false;
        }
        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(device, target.buffer, &requirements);
        const std::uint32_t type = find_memory_type(
            requirements.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (type == std::numeric_limits<std::uint32_t>::max()) {
            error = "no host-visible coherent Vulkan memory type";
            destroy_buffer(target);
            return false;
        }
        VkMemoryAllocateInfo allocate_info{};
        allocate_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocate_info.allocationSize = requirements.size;
        allocate_info.memoryTypeIndex = type;
        result = vkAllocateMemory(device, &allocate_info, nullptr, &target.memory);
        if (result != VK_SUCCESS) {
            error = "vkAllocateMemory failed: " + vk_result_string(result);
            destroy_buffer(target);
            return false;
        }
        result = vkBindBufferMemory(device, target.buffer, target.memory, 0);
        if (result != VK_SUCCESS) {
            error = "vkBindBufferMemory failed: " + vk_result_string(result);
            destroy_buffer(target);
            return false;
        }
        result = vkMapMemory(device, target.memory, 0, VK_WHOLE_SIZE, 0,
                             &target.mapped);
        if (result != VK_SUCCESS) {
            error = "vkMapMemory failed: " + vk_result_string(result);
            destroy_buffer(target);
            return false;
        }
        target.size = size;
        target.allocation_bytes = requirements.size;
        info.allocated_bytes += requirements.size;
        ++info.allocation_count;
        return true;
    }

    void destroy()
    {
        if (device != VK_NULL_HANDLE) {
            vkDeviceWaitIdle(device);
            destroy_buffer(a);
            destroy_buffer(b);
            destroy_buffer(c);
            if (query_pool != VK_NULL_HANDLE) {
                vkDestroyQueryPool(device, query_pool, nullptr);
                query_pool = VK_NULL_HANDLE;
            }
            if (descriptor_pool != VK_NULL_HANDLE) {
                vkDestroyDescriptorPool(device, descriptor_pool, nullptr);
                descriptor_pool = VK_NULL_HANDLE;
            }
            if (pipeline != VK_NULL_HANDLE) {
                vkDestroyPipeline(device, pipeline, nullptr);
                pipeline = VK_NULL_HANDLE;
            }
            if (pipeline_layout != VK_NULL_HANDLE) {
                vkDestroyPipelineLayout(device, pipeline_layout, nullptr);
                pipeline_layout = VK_NULL_HANDLE;
            }
            if (set_layout != VK_NULL_HANDLE) {
                vkDestroyDescriptorSetLayout(device, set_layout, nullptr);
                set_layout = VK_NULL_HANDLE;
            }
            if (command_pool != VK_NULL_HANDLE) {
                vkDestroyCommandPool(device, command_pool, nullptr);
                command_pool = VK_NULL_HANDLE;
            }
            if (fence != VK_NULL_HANDLE) {
                vkDestroyFence(device, fence, nullptr);
                fence = VK_NULL_HANDLE;
            }
            vkDestroyDevice(device, nullptr);
            device = VK_NULL_HANDLE;
        }
        if (instance != VK_NULL_HANDLE) {
            vkDestroyInstance(instance, nullptr);
            instance = VK_NULL_HANDLE;
        }
    }

    VulkanMatmulResult matmul(const float* a_data, const float* b_data,
                              float* c_data, std::uint32_t m, std::uint32_t n,
                              std::uint32_t k)
    {
        VulkanMatmulResult result;
        if (!info.available) {
            result.error = info.error.empty() ? "Vulkan compute unavailable"
                                              : info.error;
            return result;
        }
        if (a_data == nullptr || b_data == nullptr || c_data == nullptr) {
            result.error = "null matrix pointer";
            return result;
        }
        if (m == 0 || n == 0 || k == 0) {
            result.error = "zero matrix dimension";
            return result;
        }
        const std::uint64_t a_bytes =
            static_cast<std::uint64_t>(m) * k * sizeof(float);
        const std::uint64_t b_bytes =
            static_cast<std::uint64_t>(k) * n * sizeof(float);
        const std::uint64_t c_bytes =
            static_cast<std::uint64_t>(m) * n * sizeof(float);
        if (a_bytes > std::numeric_limits<VkDeviceSize>::max() ||
            b_bytes > std::numeric_limits<VkDeviceSize>::max() ||
            c_bytes > std::numeric_limits<VkDeviceSize>::max()) {
            result.error = "matrix size overflows VkDeviceSize";
            return result;
        }

        std::string error;
        if (!ensure_buffer(a, a_bytes, error) ||
            !ensure_buffer(b, b_bytes, error) ||
            !ensure_buffer(c, c_bytes, error)) {
            result.error = std::move(error);
            return result;
        }

        const auto upload_start = std::chrono::steady_clock::now();
        std::memcpy(a.mapped, a_data, static_cast<std::size_t>(a_bytes));
        std::memcpy(b.mapped, b_data, static_cast<std::size_t>(b_bytes));
        std::memset(c.mapped, 0, static_cast<std::size_t>(c_bytes));
        result.upload_ms = elapsed_ms(upload_start);

        VkDescriptorBufferInfo buffer_infos[3]{};
        buffer_infos[0] = {a.buffer, 0, a_bytes};
        buffer_infos[1] = {b.buffer, 0, b_bytes};
        buffer_infos[2] = {c.buffer, 0, c_bytes};
        VkWriteDescriptorSet writes[3]{};
        for (std::uint32_t i = 0; i < 3; ++i) {
            writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet = descriptor_set;
            writes[i].dstBinding = i;
            writes[i].descriptorCount = 1;
            writes[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            writes[i].pBufferInfo = &buffer_infos[i];
        }
        vkUpdateDescriptorSets(device, 3, writes, 0, nullptr);

        VkResult vk_result = vkResetCommandBuffer(command, 0);
        if (vk_result != VK_SUCCESS) {
            result.error = "vkResetCommandBuffer failed: " +
                           vk_result_string(vk_result);
            return result;
        }
        VkCommandBufferBeginInfo begin_info{};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vk_result = vkBeginCommandBuffer(command, &begin_info);
        if (vk_result != VK_SUCCESS) {
            result.error = "vkBeginCommandBuffer failed: " +
                           vk_result_string(vk_result);
            return result;
        }
        if (query_pool != VK_NULL_HANDLE) {
            vkCmdResetQueryPool(command, query_pool, 0, 2);
            vkCmdWriteTimestamp(command, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                query_pool, 0);
        }
        vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_COMPUTE,
                                pipeline_layout, 0, 1, &descriptor_set, 0,
                                nullptr);
        const std::uint32_t push[3] = {m, n, k};
        vkCmdPushConstants(command, pipeline_layout, VK_SHADER_STAGE_COMPUTE_BIT,
                           0, sizeof(push), push);
        vkCmdDispatch(command, (n + kTile - 1) / kTile,
                      (m + kTile - 1) / kTile, 1);
        VkMemoryBarrier host_barrier{};
        host_barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        host_barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        host_barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &host_barrier,
                             0, nullptr, 0, nullptr);
        if (query_pool != VK_NULL_HANDLE) {
            vkCmdWriteTimestamp(command, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                                query_pool, 1);
        }
        vk_result = vkEndCommandBuffer(command);
        if (vk_result != VK_SUCCESS) {
            result.error = "vkEndCommandBuffer failed: " +
                           vk_result_string(vk_result);
            return result;
        }

        vk_result = vkResetFences(device, 1, &fence);
        if (vk_result != VK_SUCCESS) {
            result.error = "vkResetFences failed: " +
                           vk_result_string(vk_result);
            return result;
        }
        VkSubmitInfo submit_info{};
        submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit_info.commandBufferCount = 1;
        submit_info.pCommandBuffers = &command;
        vk_result = vkQueueSubmit(queue, 1, &submit_info, fence);
        if (vk_result != VK_SUCCESS) {
            result.error = "vkQueueSubmit failed: " +
                           vk_result_string(vk_result);
            return result;
        }
        vk_result = vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX);
        if (vk_result != VK_SUCCESS) {
            result.error = "vkWaitForFences failed: " +
                           vk_result_string(vk_result);
            return result;
        }

        if (query_pool != VK_NULL_HANDLE) {
            std::uint64_t stamps[2]{};
            vk_result = vkGetQueryPoolResults(
                device, query_pool, 0, 2, sizeof(stamps), stamps,
                sizeof(std::uint64_t),
                VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
            if (vk_result == VK_SUCCESS && stamps[1] >= stamps[0]) {
                result.gpu_ms = static_cast<double>(stamps[1] - stamps[0]) *
                                static_cast<double>(timestamp_period_ns) /
                                1.0e6;
            }
        }

        const auto download_start = std::chrono::steady_clock::now();
        std::memcpy(c_data, c.mapped, static_cast<std::size_t>(c_bytes));
        result.download_ms = elapsed_ms(download_start);
        result.ok = true;
        return result;
    }
};

VulkanCompute::VulkanCompute() : impl_(std::make_unique<Impl>())
{
    impl_->initialize();
}

VulkanCompute::~VulkanCompute() = default;

VulkanCompute::VulkanCompute(VulkanCompute&&) noexcept = default;

VulkanCompute& VulkanCompute::operator=(VulkanCompute&&) noexcept = default;

bool VulkanCompute::available() const noexcept
{
    return impl_ != nullptr && impl_->info.available;
}

const VulkanComputeInfo& VulkanCompute::info() const noexcept
{
    static const VulkanComputeInfo empty{};
    return impl_ != nullptr ? impl_->info : empty;
}

VulkanMatmulResult VulkanCompute::matmul_f32(const float* a, const float* b,
                                             float* c, std::uint32_t m,
                                             std::uint32_t n, std::uint32_t k)
{
    if (impl_ == nullptr) {
        VulkanMatmulResult result;
        result.error = "Vulkan compute context was moved from";
        return result;
    }
    return impl_->matmul(a, b, c, m, n, k);
}

} // namespace nexus::runtime
