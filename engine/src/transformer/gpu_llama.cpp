#include "gpu_llama.hpp"

#include "tensor/quant_internal.hpp"
#include "vulkan/shaders_spv.h"

#include <volk.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace nexus::runtime::detail {
namespace {

constexpr std::uint32_t kMaxHeadDimension = 128;
constexpr std::uint32_t kMaxContextForAttention = 32768;
constexpr std::uint32_t kDescriptorSetCapacity = 4096;
constexpr std::uint32_t kBindingCount = 5;

std::string vk_result_string(VkResult result)
{
    switch (result) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_NOT_READY: return "VK_NOT_READY";
    case VK_TIMEOUT: return "VK_TIMEOUT";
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
    default:
        return "VkResult(" + std::to_string(static_cast<int>(result)) + ")";
    }
}

struct GpuBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize size = 0;
    // Actual vkAllocateMemory size (may exceed size due to alignment).
    VkDeviceSize allocation_bytes = 0;
    bool host_visible = false;
    void* mapped = nullptr;
};

struct GpuMatrix {
    GpuBuffer buffer;
    DType dtype = DType::f32;
    std::uint32_t rows = 0;
    std::uint32_t cols = 0;
    bool quantized = false;
};

struct PushGemv {
    std::uint32_t n;
    std::uint32_t k;
};

struct PushQuantGemv {
    std::uint32_t n;
    std::uint32_t k;
    std::uint32_t format;
    std::uint32_t row_bytes;
};

struct PushRmsNorm {
    std::uint32_t n;
    float eps;
};

struct PushRope {
    std::uint32_t head_count;
    std::uint32_t head_dim;
    std::uint32_t rope_dim;
    std::uint32_t position;
    float freq_base;
};

struct PushAttention {
    std::uint32_t position;
    std::uint32_t head_count;
    std::uint32_t kv_head_count;
    std::uint32_t head_dim;
    std::uint32_t capacity;
    std::uint32_t kv_dim;
    float scale;
    std::uint32_t kv_page_size;
    std::uint32_t kv_page_count;
};

struct PushCount {
    std::uint32_t n;
};

struct PushBias {
    std::uint32_t rows;
    std::uint32_t cols;
};

struct PushSample {
    std::uint32_t vocab;
    std::uint32_t top_k;
    std::uint32_t greedy;
    float temperature;
    float top_p;
    float target;
};

static_assert(sizeof(PushGemv) == 8);
static_assert(sizeof(PushRmsNorm) == 8);
static_assert(sizeof(PushRope) == 20);
static_assert(sizeof(PushAttention) == 36);
static_assert(sizeof(PushCount) == 4);
static_assert(sizeof(PushBias) == 8);
static_assert(sizeof(PushSample) == 24);

bool has_compute_queue(VkPhysicalDevice physical, std::uint32_t& family)
{
    std::uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, nullptr);
    if (count == 0) {
        return false;
    }
    std::vector<VkQueueFamilyProperties> queues(count);
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, queues.data());
    for (std::uint32_t i = 0; i < count; ++i) {
        if ((queues[i].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0) {
            family = i;
            return true;
        }
    }
    return false;
}

int score_device(const VkPhysicalDeviceProperties& properties,
                 std::uint64_t local_bytes)
{
    int score = 0;
    if (local_bytes != 0) {
        score += 1000;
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

} // namespace

struct GpuLlama::Impl {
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
    VkDescriptorPool descriptor_pool = VK_NULL_HANDLE;
    VkPipeline gemv_pipeline = VK_NULL_HANDLE;
    VkPipeline gemv_quant_pipeline = VK_NULL_HANDLE;
    VkPipeline rmsnorm_pipeline = VK_NULL_HANDLE;
    VkPipeline rope_pipeline = VK_NULL_HANDLE;
    VkPipeline attention_pipeline = VK_NULL_HANDLE;
    VkPipeline flash_attention_pipeline = VK_NULL_HANDLE;
    VkPipeline flash_attention_paged_pipeline = VK_NULL_HANDLE;
    VkPipeline flash_attention_batch_pipeline = VK_NULL_HANDLE;
    VkPipeline flash_attention_batch_paged_pipeline = VK_NULL_HANDLE;
    VkPipeline rmsnorm_batch_pipeline = VK_NULL_HANDLE;
    VkPipeline rope_batch_pipeline = VK_NULL_HANDLE;
    VkPipeline rope_neox_pipeline = VK_NULL_HANDLE;
    VkPipeline rope_neox_batch_pipeline = VK_NULL_HANDLE;
    VkPipeline add_pipeline = VK_NULL_HANDLE;
    VkPipeline add_bias_pipeline = VK_NULL_HANDLE;
    VkPipeline silu_mul_pipeline = VK_NULL_HANDLE;
    VkPipeline sampling_pipeline = VK_NULL_HANDLE;
    // Pipeline currently bound in the command buffer being recorded;
    // reset by begin_commands. Skips redundant vkCmdBindPipeline calls
    // for consecutive same-pipeline dispatches (q/k/v, gate/up).
    VkPipeline bound_pipeline = VK_NULL_HANDLE;

    GpuLlamaInfo info;

    struct LayerBuffers {
        GpuBuffer attn_norm;
        GpuMatrix attn_q;
        GpuBuffer attn_q_bias;
        GpuMatrix attn_k;
        GpuBuffer attn_k_bias;
        GpuMatrix attn_v;
        GpuBuffer attn_v_bias;
        GpuMatrix attn_out;
        GpuBuffer ffn_norm;
        GpuMatrix ffn_gate;
        GpuMatrix ffn_up;
        GpuMatrix ffn_down;
    };

    std::vector<LayerBuffers> layers;
    GpuBuffer output_norm;
    GpuMatrix output_weight;

    std::vector<GpuBuffer> k_cache;
    std::vector<GpuBuffer> v_cache;

    GpuBuffer x;
    GpuBuffer h;
    GpuBuffer q;
    GpuBuffer k;
    GpuBuffer v;
    GpuBuffer attn;
    GpuBuffer gate;
    GpuBuffer up;
    GpuBuffer ffn;
    GpuBuffer logits;
    GpuBuffer staging;
    GpuBuffer dummy;
    GpuBuffer sampling_result;
    // One bit per vocabulary entry; scratch mask for the sampling shader's
    // top-k extraction (binding 2). Sized ceil(vocabulary / 32) words, so
    // large vocabularies (Qwen2.5/DeepSeek ~152k) need only ~19 KiB.
    GpuBuffer sampling_mask;
    GpuBuffer batch_x;
    GpuBuffer batch_h;
    GpuBuffer batch_q;
    GpuBuffer batch_k;
    GpuBuffer batch_v;
    GpuBuffer batch_attn;
    GpuBuffer batch_gate;
    GpuBuffer batch_up;
    GpuBuffer batch_ffn;
    GpuBuffer kv_page_table;
    std::uint32_t prefill_batch_capacity = 0;

    std::uint32_t hidden = 0;
    std::uint32_t ffn_dim = 0;
    std::uint32_t kv_dim = 0;
    std::uint32_t vocabulary = 0;
    std::uint32_t layer_count = 0;
    std::uint32_t context = 0;
    std::uint32_t head_count = 0;
    std::uint32_t head_count_kv = 0;
    std::uint32_t head_dim = 0;
    std::uint32_t rope_dim = 0;
    float rms_epsilon = 1.0e-5F;
    float rope_freq_base = 10000.0F;
    float attention_scale = 0.0F;
    bool has_output_head = false;
    bool attention_bias = false;
    bool neox_rope = false;
    bool kv_paged = false;
    bool kv_paging_requested = true;
    bool kv_reuse_enabled = false;
    std::uint32_t kv_requested_page_size = 128;
    std::uint32_t kv_page_size = 0;
    std::uint32_t kv_max_pages = 0;
    std::uint32_t kv_capacity_pages = 0;
    std::uint32_t kv_pages_used = 0;
    std::uint64_t kv_page_allocations = 0;
    std::uint64_t kv_page_reuses = 0;
    std::vector<std::uint32_t> kv_free_pages;

    ~Impl() { destroy(); }

    bool initialize(const LlamaModel& model, std::uint32_t gpu_layers,
                    std::uint32_t context_length, bool include_output_head,
                    std::uint32_t prefill_batch_size, bool gpu_kv_paging,
                    std::uint32_t gpu_kv_page_size, std::string& error);

    bool create_device(std::string& error);
    bool create_pipelines(std::string& error);
    bool create_activations(std::string& error);
    bool create_batch_activations(std::string& error);
    bool create_kv_cache(std::string& error);
    bool upload_weights(const LlamaModel& model, bool include_output_head,
                        std::string& error);

    std::uint32_t find_memory_type(std::uint32_t type_bits,
                                   VkMemoryPropertyFlags required,
                                   VkMemoryPropertyFlags preferred) const;

    bool create_buffer(GpuBuffer& result, VkDeviceSize size,
                       VkBufferUsageFlags usage, bool host_visible,
                       std::string& error);
    void destroy_buffer(GpuBuffer& buffer);
    bool ensure_staging(VkDeviceSize size, std::string& error);
    bool upload_buffer(GpuBuffer& destination, const void* source,
                       VkDeviceSize size, std::string& error);

    bool upload_vector(GpuBuffer& destination, const Tensor& tensor,
                       std::string& error);
    bool upload_matrix(GpuMatrix& destination, const Tensor& tensor,
                       bool transpose, std::string& error);

    bool create_pipeline(const std::uint32_t* code, std::size_t words,
                         VkPipeline& pipeline, std::string& error);

    bool begin_commands(std::string& error);
    bool submit_commands(std::string& error);
    // barrier_after=false is only for dispatches whose output is consumed
    // by a later dispatch that is itself preceded by a barrier (or an
    // explicit record_barrier), e.g. q/k before v in the same layer.
    bool record_dispatch(VkPipeline pipeline,
                         const std::vector<VkBuffer>& buffers,
                         const void* push_constant, std::uint32_t push_size,
                         std::uint32_t groups, std::string& error,
                         bool barrier_after = true);
    bool record_dispatch_2d(VkPipeline pipeline,
                            const std::vector<VkBuffer>& buffers,
                            const void* push_constant, std::uint32_t push_size,
                            std::uint32_t groups_x, std::uint32_t groups_y,
                            std::string& error, bool barrier_after = true);
    void record_barrier(VkAccessFlags source_access,
                        VkAccessFlags destination_access,
                        VkPipelineStageFlags source_stage,
                        VkPipelineStageFlags destination_stage);
    void record_copy(VkBuffer source, VkBuffer destination,
                     VkDeviceSize size, VkDeviceSize source_offset,
                     VkDeviceSize destination_offset);

    bool gemv(const GpuBuffer& a, const GpuMatrix& b, const GpuBuffer& c,
              std::uint32_t n, std::uint32_t inner, std::string& error,
              bool barrier_after = true);
    bool gemv_batch(const GpuBuffer& a, const GpuMatrix& b, const GpuBuffer& c,
                    std::uint32_t n, std::uint32_t inner,
                    std::uint32_t token_count, std::string& error,
                    bool barrier_after = true);
    bool rms_norm(const GpuBuffer& input, const GpuBuffer& weight,
                  const GpuBuffer& output, std::string& error);
    bool rope(const GpuBuffer& data, std::uint32_t heads, std::uint32_t position,
              std::string& error, bool barrier_after = true);
    bool attention(const GpuBuffer& query, const GpuBuffer& keys,
                   const GpuBuffer& values, const GpuBuffer& output,
                   std::uint32_t layer, std::uint32_t position,
                   std::string& error);
    bool attention_paged(const GpuBuffer& query, const GpuBuffer& keys,
                         const GpuBuffer& values, const GpuBuffer& output,
                         std::uint32_t position, std::string& error);
    bool attention_batch_paged(const GpuBuffer& query, const GpuBuffer& keys,
                               const GpuBuffer& values, const GpuBuffer& output,
                               std::uint32_t token_count,
                               std::uint32_t position_base,
                               std::string& error);
    bool ensure_kv_page(std::uint32_t position, std::string& error);
    bool grow_kv_cache(std::string& error);
    void reset_kv_cache() noexcept;
    bool rewind_kv_cache(std::uint32_t length, std::string& error);
    bool trim_kv_cache(std::string& error);
    VkDeviceSize kv_page_offset(std::uint32_t position) const noexcept;
    bool rms_norm_batch(const GpuBuffer& input, const GpuBuffer& weight,
                        const GpuBuffer& output, std::uint32_t rows,
                        std::string& error);
    bool rope_batch(const GpuBuffer& data, std::uint32_t heads,
                    std::uint32_t token_count, std::uint32_t position_base,
                    std::string& error, bool barrier_after = true);
    bool attention_batch(const GpuBuffer& query, const GpuBuffer& keys,
                         const GpuBuffer& values, const GpuBuffer& output,
                         std::uint32_t token_count, std::uint32_t position_base,
                         std::string& error);
    bool add_batch(const GpuBuffer& a, const GpuBuffer& b, const GpuBuffer& c,
                   std::uint32_t elements, std::string& error);
    bool silu_mul_batch(const GpuBuffer& gate, const GpuBuffer& up,
                        const GpuBuffer& output, std::uint32_t elements,
                        std::string& error);
    bool add(const GpuBuffer& a, const GpuBuffer& b, const GpuBuffer& c,
             std::uint32_t n, std::string& error);
    bool add_bias(const GpuBuffer& a, const GpuBuffer& bias,
                  const GpuBuffer& c, std::uint32_t rows, std::uint32_t cols,
                  std::string& error, bool barrier_after = true);
    bool silu_mul(const GpuBuffer& gate_buffer, const GpuBuffer& up_buffer,
                  const GpuBuffer& output, std::string& error);

    bool forward_layers(const float* input, std::uint32_t layer_begin,
                        std::uint32_t layer_end, std::uint32_t position,
                        float* output, std::string& error);
    bool forward_token_full(const float* input, std::uint32_t position,
                            bool produce_logits, std::string& error);
    bool forward_head_from_batch(std::uint32_t row, std::string& error);
    bool read_logits(float* output, std::string& error);
    bool record_layers(std::uint32_t layer_begin, std::uint32_t layer_end,
                       std::uint32_t position, std::string& error);
    bool record_head(std::string& error);
    bool forward_head(const float* input, float* logits_output,
                      std::string& error);
    bool sample_logits(float temperature, std::int32_t top_k, float top_p,
                       float target, bool greedy, std::int32_t& token,
                       std::string& error);
    bool sampling_available() const
    {
        return sampling_pipeline != VK_NULL_HANDLE &&
               sampling_result.buffer != VK_NULL_HANDLE &&
               sampling_mask.buffer != VK_NULL_HANDLE;
    }
    bool sample_host_logits(const float* values, std::uint32_t count,
                            float temperature, std::int32_t top_k,
                            float top_p, float target, bool greedy,
                            std::int32_t& token, std::string& error);
    bool forward_prefill_layers(const float* input, std::uint32_t token_count,
                                std::uint32_t start_position, float* output,
                                bool download_output, std::string& error);

    void destroy();
};

std::uint32_t GpuLlama::Impl::find_memory_type(
    std::uint32_t type_bits, VkMemoryPropertyFlags required,
    VkMemoryPropertyFlags preferred) const
{
    for (std::uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i) {
        if ((type_bits & (1U << i)) == 0) {
            continue;
        }
        const VkMemoryPropertyFlags flags =
            memory_properties.memoryTypes[i].propertyFlags;
        if ((flags & required) == required &&
            (flags & preferred) == preferred) {
            return i;
        }
    }
    for (std::uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i) {
        if ((type_bits & (1U << i)) != 0 &&
            (memory_properties.memoryTypes[i].propertyFlags & required) ==
                required) {
            return i;
        }
    }
    return std::numeric_limits<std::uint32_t>::max();
}

bool GpuLlama::Impl::create_buffer(GpuBuffer& result, VkDeviceSize size,
                                   VkBufferUsageFlags usage, bool host_visible,
                                   std::string& error)
{
    if (size == 0) {
        error = "cannot create a zero-length GPU buffer";
        return false;
    }
    if (result.buffer != VK_NULL_HANDLE) {
        // Never leak the previous allocation by overwriting the handle.
        destroy_buffer(result);
    }
    VkBufferCreateInfo buffer_info{};
    buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer_info.size = size;
    buffer_info.usage = usage;
    buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkResult vk = vkCreateBuffer(device, &buffer_info, nullptr, &result.buffer);
    if (vk != VK_SUCCESS) {
        error = "vkCreateBuffer failed: " + vk_result_string(vk);
        return false;
    }
    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device, result.buffer, &requirements);
    const VkMemoryPropertyFlags required =
        host_visible ? (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
                     : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    std::uint32_t type = find_memory_type(requirements.memoryTypeBits, required,
                                          0);
    if (type == std::numeric_limits<std::uint32_t>::max() && !host_visible) {
        type = find_memory_type(requirements.memoryTypeBits,
                                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                0);
    }
    if (type == std::numeric_limits<std::uint32_t>::max()) {
        error = "no suitable Vulkan memory type";
        vkDestroyBuffer(device, result.buffer, nullptr);
        result.buffer = VK_NULL_HANDLE;
        return false;
    }
    VkMemoryAllocateInfo allocate_info{};
    allocate_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocate_info.allocationSize = requirements.size;
    allocate_info.memoryTypeIndex = type;
    vk = vkAllocateMemory(device, &allocate_info, nullptr, &result.memory);
    if (vk != VK_SUCCESS) {
        error = "vkAllocateMemory failed: " + vk_result_string(vk);
        vkDestroyBuffer(device, result.buffer, nullptr);
        result.buffer = VK_NULL_HANDLE;
        return false;
    }
    vk = vkBindBufferMemory(device, result.buffer, result.memory, 0);
    if (vk != VK_SUCCESS) {
        error = "vkBindBufferMemory failed: " + vk_result_string(vk);
        vkDestroyBuffer(device, result.buffer, nullptr);
        vkFreeMemory(device, result.memory, nullptr);
        result.memory = VK_NULL_HANDLE;
        result.buffer = VK_NULL_HANDLE;
        return false;
    }
    result.size = size;
    result.allocation_bytes = requirements.size;
    result.host_visible = host_visible;
    if (host_visible) {
        vk = vkMapMemory(device, result.memory, 0, VK_WHOLE_SIZE, 0,
                         &result.mapped);
        if (vk != VK_SUCCESS) {
            error = "vkMapMemory failed: " + vk_result_string(vk);
            vkDestroyBuffer(device, result.buffer, nullptr);
            vkFreeMemory(device, result.memory, nullptr);
            result = GpuBuffer{};
            return false;
        }
    }
    info.allocated_bytes += requirements.size;
    return true;
}

void GpuLlama::Impl::destroy_buffer(GpuBuffer& buffer)
{
    if (buffer.buffer == VK_NULL_HANDLE) {
        return;
    }
    if (buffer.mapped != nullptr && buffer.memory != VK_NULL_HANDLE) {
        vkUnmapMemory(device, buffer.memory);
    }
    vkDestroyBuffer(device, buffer.buffer, nullptr);
    if (buffer.memory != VK_NULL_HANDLE) {
        vkFreeMemory(device, buffer.memory, nullptr);
    }
    if (buffer.allocation_bytes != 0 &&
        info.allocated_bytes >= buffer.allocation_bytes) {
        info.allocated_bytes -= buffer.allocation_bytes;
    }
    buffer = GpuBuffer{};
}

bool GpuLlama::Impl::create_device(std::string& error)
{
    if (volkInitialize() != VK_SUCCESS) {
        error = "vulkan-1.dll or vkGetInstanceProcAddr is unavailable";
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
    VkResult vk = vkCreateInstance(&instance_info, nullptr, &instance);
    if (vk != VK_SUCCESS) {
        error = "vkCreateInstance failed: " + vk_result_string(vk);
        return false;
    }
    volkLoadInstance(instance);

    std::uint32_t count = 0;
    vk = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    if (vk != VK_SUCCESS || count == 0) {
        error = vk == VK_SUCCESS ? "no Vulkan physical devices"
                                 : "vkEnumeratePhysicalDevices failed: " +
                                       vk_result_string(vk);
        return false;
    }
    std::vector<VkPhysicalDevice> devices(count);
    vk = vkEnumeratePhysicalDevices(instance, &count, devices.data());
    if (vk != VK_SUCCESS) {
        error = "vkEnumeratePhysicalDevices failed: " + vk_result_string(vk);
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
        if (!has_compute_queue(candidate, family)) {
            continue;
        }
        const int score = score_device(properties, local_bytes);
        if (score > best_score) {
            best_score = score;
            physical = candidate;
            queue_family = family;
            memory_properties = memory;
            info.device = properties.deviceName;
            info.error.clear();
        }
    }
    if (physical == VK_NULL_HANDLE) {
        error = "no Vulkan device with a compute queue";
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
    vk = vkCreateDevice(physical, &device_info, nullptr, &device);
    if (vk != VK_SUCCESS) {
        error = "vkCreateDevice failed: " + vk_result_string(vk);
        return false;
    }
    volkLoadDevice(device);
    vkGetDeviceQueue(device, queue_family, 0, &queue);

    VkCommandPoolCreateInfo pool_info{};
    pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_info.queueFamilyIndex = queue_family;
    vk = vkCreateCommandPool(device, &pool_info, nullptr, &command_pool);
    if (vk != VK_SUCCESS) {
        error = "vkCreateCommandPool failed: " + vk_result_string(vk);
        return false;
    }
    VkCommandBufferAllocateInfo command_info{};
    command_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    command_info.commandPool = command_pool;
    command_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    command_info.commandBufferCount = 1;
    vk = vkAllocateCommandBuffers(device, &command_info, &command);
    if (vk != VK_SUCCESS) {
        error = "vkAllocateCommandBuffers failed: " + vk_result_string(vk);
        return false;
    }
    VkFenceCreateInfo fence_info{};
    fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    vk = vkCreateFence(device, &fence_info, nullptr, &fence);
    if (vk != VK_SUCCESS) {
        error = "vkCreateFence failed: " + vk_result_string(vk);
        return false;
    }

    VkDescriptorSetLayoutBinding bindings[kBindingCount]{};
    for (std::uint32_t i = 0; i < kBindingCount; ++i) {
        bindings[i].binding = i;
        bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        bindings[i].descriptorCount = 1;
        bindings[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    VkDescriptorSetLayoutCreateInfo layout_info{};
    layout_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layout_info.bindingCount = kBindingCount;
    layout_info.pBindings = bindings;
    vk = vkCreateDescriptorSetLayout(device, &layout_info, nullptr, &set_layout);
    if (vk != VK_SUCCESS) {
        error = "vkCreateDescriptorSetLayout failed: " + vk_result_string(vk);
        return false;
    }
    VkPushConstantRange push_range{};
    push_range.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    push_range.offset = 0;
    push_range.size = 64;
    VkPipelineLayoutCreateInfo pipeline_layout_info{};
    pipeline_layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipeline_layout_info.setLayoutCount = 1;
    pipeline_layout_info.pSetLayouts = &set_layout;
    pipeline_layout_info.pushConstantRangeCount = 1;
    pipeline_layout_info.pPushConstantRanges = &push_range;
    vk = vkCreatePipelineLayout(device, &pipeline_layout_info, nullptr,
                                &pipeline_layout);
    if (vk != VK_SUCCESS) {
        error = "vkCreatePipelineLayout failed: " + vk_result_string(vk);
        return false;
    }

    VkDescriptorPoolSize pool_size{};
    pool_size.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    pool_size.descriptorCount = kDescriptorSetCapacity * kBindingCount;
    VkDescriptorPoolCreateInfo descriptor_pool_info{};
    descriptor_pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    descriptor_pool_info.maxSets = kDescriptorSetCapacity;
    descriptor_pool_info.poolSizeCount = 1;
    descriptor_pool_info.pPoolSizes = &pool_size;
    vk = vkCreateDescriptorPool(device, &descriptor_pool_info, nullptr,
                                &descriptor_pool);
    if (vk != VK_SUCCESS) {
        error = "vkCreateDescriptorPool failed: " + vk_result_string(vk);
        return false;
    }
    return true;
}

bool GpuLlama::Impl::create_pipeline(const std::uint32_t* code,
                                     std::size_t words,
                                     VkPipeline& pipeline,
                                     std::string& error)
{
    VkShaderModuleCreateInfo shader_info{};
    shader_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    shader_info.codeSize = words * sizeof(std::uint32_t);
    shader_info.pCode = code;
    VkShaderModule shader = VK_NULL_HANDLE;
    VkResult vk = vkCreateShaderModule(device, &shader_info, nullptr, &shader);
    if (vk != VK_SUCCESS) {
        error = "vkCreateShaderModule failed: " + vk_result_string(vk);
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
    vk = vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipeline_info,
                                  nullptr, &pipeline);
    vkDestroyShaderModule(device, shader, nullptr);
    if (vk != VK_SUCCESS) {
        error = "vkCreateComputePipelines failed: " + vk_result_string(vk);
        return false;
    }
    return true;
}

bool GpuLlama::Impl::create_pipelines(std::string& error)
{
    if (!create_pipeline(shaders::kGemvSpv, shaders::kGemvSpvWordCount,
                         gemv_pipeline, error) ||
        !create_pipeline(shaders::kGemvQuantSpv,
                         shaders::kGemvQuantSpvWordCount,
                         gemv_quant_pipeline, error) ||
        !create_pipeline(shaders::kRmsnormSpv,
                         shaders::kRmsnormSpvWordCount, rmsnorm_pipeline,
                         error) ||
        !create_pipeline(shaders::kRopeSpv, shaders::kRopeSpvWordCount,
                         rope_pipeline, error) ||
        !create_pipeline(shaders::kAttentionSpv,
                         shaders::kAttentionSpvWordCount, attention_pipeline,
                         error) ||
        !create_pipeline(shaders::kAddSpv, shaders::kAddSpvWordCount,
                         add_pipeline, error) ||
        !create_pipeline(shaders::kSiluMulSpv,
                         shaders::kSiluMulSpvWordCount, silu_mul_pipeline,
                         error)) {
        return false;
    }
    std::string neox_error;
    if (!create_pipeline(shaders::kRopeNeoxSpv,
                         shaders::kRopeNeoxSpvWordCount, rope_neox_pipeline,
                         neox_error)) {
        rope_neox_pipeline = VK_NULL_HANDLE;
    }
    std::string neox_batch_error;
    if (!create_pipeline(shaders::kRopeNeoxBatchSpv,
                         shaders::kRopeNeoxBatchSpvWordCount,
                         rope_neox_batch_pipeline, neox_batch_error)) {
        rope_neox_batch_pipeline = VK_NULL_HANDLE;
    }
    std::string bias_error;
    if (!create_pipeline(shaders::kAddBiasSpv,
                         shaders::kAddBiasSpvWordCount, add_bias_pipeline,
                         bias_error)) {
        add_bias_pipeline = VK_NULL_HANDLE;
    }
    std::string flash_error;
    if (!create_pipeline(shaders::kAttentionFlashSpv,
                         shaders::kAttentionFlashSpvWordCount,
                         flash_attention_pipeline, flash_error)) {
        flash_attention_pipeline = VK_NULL_HANDLE;
    }
    std::string paged_error;
    if (!create_pipeline(shaders::kAttentionFlashPagedSpv,
                         shaders::kAttentionFlashPagedSpvWordCount,
                         flash_attention_paged_pipeline, paged_error)) {
        flash_attention_paged_pipeline = VK_NULL_HANDLE;
    }
    if (!create_pipeline(shaders::kRmsnormBatchSpv,
                         shaders::kRmsnormBatchSpvWordCount,
                         rmsnorm_batch_pipeline, error) ||
        !create_pipeline(shaders::kRopeBatchSpv,
                         shaders::kRopeBatchSpvWordCount, rope_batch_pipeline,
                         error) ||
        !create_pipeline(shaders::kAttentionFlashBatchSpv,
                         shaders::kAttentionFlashBatchSpvWordCount,
                         flash_attention_batch_pipeline, error)) {
        return false;
    }
    std::string batch_paged_error;
    if (!create_pipeline(shaders::kAttentionFlashBatchPagedSpv,
                         shaders::kAttentionFlashBatchPagedSpvWordCount,
                         flash_attention_batch_paged_pipeline,
                         batch_paged_error)) {
        flash_attention_batch_paged_pipeline = VK_NULL_HANDLE;
    }
    std::string sampling_error;
    if (!create_pipeline(shaders::kSamplingSpv,
                         shaders::kSamplingSpvWordCount, sampling_pipeline,
                         sampling_error)) {
        sampling_pipeline = VK_NULL_HANDLE;
    }
    return true;
}

bool GpuLlama::Impl::ensure_staging(VkDeviceSize size, std::string& error)
{
    if (staging.buffer != VK_NULL_HANDLE && staging.size >= size) {
        return true;
    }
    destroy_buffer(staging);
    return create_buffer(staging, size,
                         VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                             VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                         true, error);
}

bool GpuLlama::Impl::begin_commands(std::string& error)
{
    VkResult vk = vkResetDescriptorPool(device, descriptor_pool, 0);
    if (vk != VK_SUCCESS) {
        error = "vkResetDescriptorPool failed: " + vk_result_string(vk);
        return false;
    }
    vk = vkResetCommandBuffer(command, 0);
    if (vk != VK_SUCCESS) {
        error = "vkResetCommandBuffer failed: " + vk_result_string(vk);
        return false;
    }
    VkCommandBufferBeginInfo begin_info{};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vk = vkBeginCommandBuffer(command, &begin_info);
    if (vk != VK_SUCCESS) {
        error = "vkBeginCommandBuffer failed: " + vk_result_string(vk);
        return false;
    }
    bound_pipeline = VK_NULL_HANDLE;
    return true;
}

void GpuLlama::Impl::record_barrier(VkAccessFlags source_access,
                                    VkAccessFlags destination_access,
                                    VkPipelineStageFlags source_stage,
                                    VkPipelineStageFlags destination_stage)
{
    VkMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    barrier.srcAccessMask = source_access;
    barrier.dstAccessMask = destination_access;
    vkCmdPipelineBarrier(command, source_stage, destination_stage, 0, 1,
                         &barrier, 0, nullptr, 0, nullptr);
}

void GpuLlama::Impl::record_copy(VkBuffer source, VkBuffer destination,
                                 VkDeviceSize size, VkDeviceSize source_offset,
                                 VkDeviceSize destination_offset)
{
    VkBufferCopy copy{};
    copy.srcOffset = source_offset;
    copy.dstOffset = destination_offset;
    copy.size = size;
    vkCmdCopyBuffer(command, source, destination, 1, &copy);
}

bool GpuLlama::Impl::record_dispatch(VkPipeline pipeline,
                                     const std::vector<VkBuffer>& buffers,
                                     const void* push_constant,
                                     std::uint32_t push_size,
                                     std::uint32_t groups,
                                     std::string& error, bool barrier_after)
{
    return record_dispatch_2d(pipeline, buffers, push_constant, push_size,
                              groups, 1, error, barrier_after);
}

bool GpuLlama::Impl::record_dispatch_2d(VkPipeline pipeline,
                                        const std::vector<VkBuffer>& buffers,
                                        const void* push_constant,
                                        std::uint32_t push_size,
                                        std::uint32_t groups_x,
                                        std::uint32_t groups_y,
                                        std::string& error, bool barrier_after)
{
    if (groups_x == 0 || groups_y == 0) {
        error = "compute dispatch has zero workgroups";
        return false;
    }
    VkDescriptorSetAllocateInfo allocate_info{};
    allocate_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate_info.descriptorPool = descriptor_pool;
    allocate_info.descriptorSetCount = 1;
    allocate_info.pSetLayouts = &set_layout;
    VkDescriptorSet set = VK_NULL_HANDLE;
    VkResult vk = vkAllocateDescriptorSets(device, &allocate_info, &set);
    if (vk != VK_SUCCESS) {
        error = "vkAllocateDescriptorSets failed: " + vk_result_string(vk);
        return false;
    }
    if (buffers.empty() || buffers.size() > kBindingCount) {
        error = "compute dispatch has an invalid buffer count";
        return false;
    }
    // Write only the bindings the caller passes. Every call site passes
    // exactly the bindings its shader statically uses, so unwritten
    // bindings are never accessed; previously all five were rewritten
    // (with a dummy) on every one of the ~560 dispatches per token.
    VkDescriptorBufferInfo buffer_info[kBindingCount]{};
    VkWriteDescriptorSet writes[kBindingCount]{};
    const auto write_count = static_cast<std::uint32_t>(buffers.size());
    for (std::uint32_t i = 0; i < write_count; ++i) {
        buffer_info[i].buffer =
            buffers[i] != VK_NULL_HANDLE ? buffers[i] : dummy.buffer;
        buffer_info[i].range = VK_WHOLE_SIZE;
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = set;
        writes[i].dstBinding = i;
        writes[i].descriptorCount = 1;
        writes[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writes[i].pBufferInfo = &buffer_info[i];
    }
    vkUpdateDescriptorSets(device, write_count, writes, 0, nullptr);

    if (bound_pipeline != pipeline) {
        vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        bound_pipeline = pipeline;
    }
    vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_COMPUTE,
                            pipeline_layout, 0, 1, &set, 0, nullptr);
    vkCmdPushConstants(command, pipeline_layout, VK_SHADER_STAGE_COMPUTE_BIT,
                       0, push_size, push_constant);
    vkCmdDispatch(command, groups_x, groups_y, 1);
    if (barrier_after) {
        record_barrier(VK_ACCESS_SHADER_WRITE_BIT,
                       VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    }
    return true;
}

bool GpuLlama::Impl::submit_commands(std::string& error)
{
    VkResult vk = vkEndCommandBuffer(command);
    if (vk != VK_SUCCESS) {
        error = "vkEndCommandBuffer failed: " + vk_result_string(vk);
        return false;
    }
    vk = vkResetFences(device, 1, &fence);
    if (vk != VK_SUCCESS) {
        error = "vkResetFences failed: " + vk_result_string(vk);
        return false;
    }
    VkSubmitInfo submit_info{};
    submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit_info.commandBufferCount = 1;
    submit_info.pCommandBuffers = &command;
    vk = vkQueueSubmit(queue, 1, &submit_info, fence);
    if (vk != VK_SUCCESS) {
        error = "vkQueueSubmit failed: " + vk_result_string(vk);
        return false;
    }
    vk = vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX);
    if (vk != VK_SUCCESS) {
        error = "vkWaitForFences failed: " + vk_result_string(vk);
        return false;
    }
    return true;
}

bool GpuLlama::Impl::upload_buffer(GpuBuffer& destination, const void* source,
                                   VkDeviceSize size, std::string& error)
{
    if (size > destination.size) {
        error = "upload exceeds GPU buffer size";
        return false;
    }
    // Upload in bounded chunks. Growing the staging buffer to the largest
    // tensor (the Q6_K output head is ~426 MiB on 7B Qwen2.5/DeepSeek)
    // kept that much extra memory resident for the engine's lifetime and
    // could itself exhaust a small device-local host-visible heap.
    constexpr VkDeviceSize kUploadChunkBytes = 32U * 1024 * 1024;
    if (!ensure_staging(std::min(size, kUploadChunkBytes), error)) {
        return false;
    }
    const auto* bytes = static_cast<const std::uint8_t*>(source);
    for (VkDeviceSize offset = 0; offset < size;) {
        const VkDeviceSize chunk =
            std::min(kUploadChunkBytes, size - offset);
        std::memcpy(staging.mapped, bytes + offset,
                    static_cast<std::size_t>(chunk));
        if (!begin_commands(error)) {
            return false;
        }
        record_copy(staging.buffer, destination.buffer, chunk, 0, offset);
        record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT,
                       VK_ACCESS_SHADER_READ_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        if (!submit_commands(error)) {
            return false;
        }
        offset += chunk;
    }
    return true;
}

bool GpuLlama::Impl::upload_vector(GpuBuffer& destination,
                                   const Tensor& tensor, std::string& error)
{
    if (tensor.dtype() != DType::f32) {
        error = "GPU norm tensor is not F32";
        return false;
    }
    const VkDeviceSize bytes = tensor.numel() * sizeof(float);
    if (!create_buffer(destination, bytes,
                       VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                           VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                       false, error)) {
        return false;
    }
    return upload_buffer(destination, tensor.data(), bytes, error);
}

bool gpu_quantized_format(DType dtype)
{
    return direct_quantized_compute(dtype);
}

bool GpuLlama::Impl::upload_matrix(GpuMatrix& destination, const Tensor& tensor,
                                   bool transpose, std::string& error)
{
    if (tensor.shape().rank() != 2) {
        error = "GPU matrix weight must be rank 2";
        return false;
    }
    const std::int64_t rows64 = tensor.dim(0);
    const std::int64_t cols64 = tensor.dim(1);
    if (rows64 <= 0 || cols64 <= 0) {
        error = "GPU matrix weight has an empty dimension";
        return false;
    }
    const std::size_t rows = static_cast<std::size_t>(rows64);
    const std::size_t cols = static_cast<std::size_t>(cols64);
    GpuMatrix result;
    result.dtype = tensor.dtype();
    result.rows = static_cast<std::uint32_t>(rows);
    result.cols = static_cast<std::uint32_t>(cols);

    if (tensor.dtype() == DType::f32) {
        const std::size_t bytes = rows * cols * sizeof(float);
        if (!create_buffer(result.buffer, bytes,
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                               VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                           false, error)) {
            return false;
        }
        result.quantized = false;
        if (!transpose) {
            if (!upload_buffer(result.buffer, tensor.data(), bytes, error)) {
                return false;
            }
            destination = std::move(result);
            return true;
        }
        const float* source = tensor.f32_data();
        std::vector<float> transposed(rows * cols);
        for (std::size_t row = 0; row < rows; ++row) {
            for (std::size_t col = 0; col < cols; ++col) {
                transposed[col * rows + row] = source[row * cols + col];
            }
        }
        if (!upload_buffer(result.buffer, transposed.data(), bytes, error)) {
            return false;
        }
        destination = std::move(result);
        return true;
    }

    if (!gpu_quantized_format(tensor.dtype())) {
        error = "GPU does not support quantized storage format " +
                std::string(to_string(tensor.dtype()));
        return false;
    }
    const DTypeInfo& type_info = dtype_info(tensor.dtype());
    if ((cols % type_info.block_size) != 0) {
        error = "quantized GPU row is not block aligned";
        return false;
    }
    const std::size_t row_bytes =
        (cols / type_info.block_size) * type_info.type_size;
    const std::size_t bytes = row_bytes * rows;
    if (bytes != tensor.storage_bytes()) {
        error = "quantized GPU tensor storage size is inconsistent";
        return false;
    }
    if (!create_buffer(result.buffer, bytes,
                       VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                           VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                       false, error)) {
        return false;
    }
    result.quantized = true;
    if (!upload_buffer(result.buffer, tensor.data(), bytes, error)) {
        return false;
    }
    destination = std::move(result);
    return true;
}

bool GpuLlama::Impl::create_activations(std::string& error)
{
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                     VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                                     VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    return create_buffer(x, VkDeviceSize(hidden) * sizeof(float), usage, false,
                         error) &&
           create_buffer(h, VkDeviceSize(hidden) * sizeof(float), usage, false,
                         error) &&
           create_buffer(q, VkDeviceSize(hidden) * sizeof(float), usage, false,
                         error) &&
           create_buffer(k, VkDeviceSize(kv_dim) * sizeof(float), usage, false,
                         error) &&
           create_buffer(v, VkDeviceSize(kv_dim) * sizeof(float), usage, false,
                         error) &&
           create_buffer(attn, VkDeviceSize(hidden) * sizeof(float), usage,
                         false, error) &&
           create_buffer(gate, VkDeviceSize(ffn_dim) * sizeof(float), usage,
                         false, error) &&
           create_buffer(up, VkDeviceSize(ffn_dim) * sizeof(float), usage, false,
                         error) &&
           create_buffer(ffn, VkDeviceSize(hidden) * sizeof(float), usage, false,
                         error) &&
           (!has_output_head ||
            create_buffer(logits, VkDeviceSize(vocabulary) * sizeof(float),
                          usage, false, error)) &&
           create_buffer(dummy, 256, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true,
                         error);
}

bool GpuLlama::Impl::create_batch_activations(std::string& error)
{
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                     VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                                     VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    const VkDeviceSize batch = prefill_batch_capacity;
    const VkDeviceSize hidden_bytes = batch * hidden * sizeof(float);
    const VkDeviceSize ffn_bytes = batch * ffn_dim * sizeof(float);
    const VkDeviceSize kv_bytes = batch * kv_dim * sizeof(float);
    return create_buffer(batch_x, hidden_bytes, usage, false, error) &&
           create_buffer(batch_h, hidden_bytes, usage, false, error) &&
           create_buffer(batch_q, hidden_bytes, usage, false, error) &&
           create_buffer(batch_k, kv_bytes, usage, false, error) &&
           create_buffer(batch_v, kv_bytes, usage, false, error) &&
           create_buffer(batch_attn, hidden_bytes, usage, false, error) &&
           create_buffer(batch_gate, ffn_bytes, usage, false, error) &&
           create_buffer(batch_up, ffn_bytes, usage, false, error) &&
           create_buffer(batch_ffn, hidden_bytes, usage, false, error);
}
bool GpuLlama::Impl::create_kv_cache(std::string& error)
{
    kv_paged = kv_paging_requested &&
               flash_attention_paged_pipeline != VK_NULL_HANDLE &&
               flash_attention_batch_paged_pipeline != VK_NULL_HANDLE;
    VkDeviceSize per_layer = 0;
    if (kv_paged) {
        kv_page_size = std::min<std::uint32_t>(
            kv_requested_page_size == 0 ? 128U : kv_requested_page_size,
            context);
        const std::uint64_t max_pages =
            (static_cast<std::uint64_t>(context) + kv_page_size - 1U) /
            kv_page_size;
        if (max_pages == 0 ||
            max_pages > std::numeric_limits<std::uint32_t>::max()) {
            error = "invalid GPU KV page count";
            return false;
        }
        kv_max_pages = static_cast<std::uint32_t>(max_pages);
        // Allocate the full pool up front. The placement budget already
        // reserves the full-context KV, and growing mid-generation made
        // the first forward past the initial pages the place where an
        // over-committed heap (other processes holding VRAM) surfaced
        // as VK_ERROR_OUT_OF_DEVICE_MEMORY with no recovery path.
        // Allocating here surfaces it at load, where the engine retries
        // with fewer GPU layers. Trimming after generation can still
        // shrink the pool; regrowth peak is included in the budget.
        kv_capacity_pages = kv_max_pages;
        kv_pages_used = 0;
        kv_free_pages.clear();
        for (std::uint32_t page = 0; page < kv_capacity_pages; ++page) {
            kv_free_pages.push_back(page);
        }
        kv_page_allocations = kv_capacity_pages;
        kv_page_reuses = 0;
        kv_reuse_enabled = false;
        if (!create_buffer(
                kv_page_table,
                VkDeviceSize(kv_max_pages) * sizeof(std::uint32_t),
                VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, error)) {
            return false;
        }
        auto* table = static_cast<std::uint32_t*>(kv_page_table.mapped);
        std::fill(table, table + kv_max_pages, 0xFFFFFFFFU);
        per_layer = VkDeviceSize(kv_capacity_pages) * kv_page_size * kv_dim *
                    sizeof(float);
    } else {
        per_layer = VkDeviceSize(context) * kv_dim * sizeof(float);
    }

    const VkBufferUsageFlags usage =
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
        VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    k_cache.resize(layer_count);
    v_cache.resize(layer_count);
    for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
        if (!create_buffer(k_cache[layer], per_layer, usage, false, error) ||
            !create_buffer(v_cache[layer], per_layer, usage, false, error)) {
            return false;
        }
    }
    info.kv_cache_bytes = per_layer * layer_count * 2;
    info.kv_paged = kv_paged;
    info.kv_page_size = kv_page_size;
    info.kv_pages_allocated = kv_capacity_pages;
    info.kv_pages_used = kv_pages_used;
    info.kv_page_allocations = kv_page_allocations;
    info.kv_page_reuses = kv_page_reuses;
    return true;
}

VkDeviceSize GpuLlama::Impl::kv_page_offset(std::uint32_t position) const noexcept
{
    if (!kv_paged) {
        return VkDeviceSize(position) * kv_dim * sizeof(float);
    }
    const auto* table = static_cast<const std::uint32_t*>(kv_page_table.mapped);
    const std::uint32_t logical = position / kv_page_size;
    const std::uint32_t physical_page = table[logical];
    if (physical_page == 0xFFFFFFFFU) {
        return 0;
    }
    const std::uint32_t slot =
        physical_page * kv_page_size + (position % kv_page_size);
    return VkDeviceSize(slot) * kv_dim * sizeof(float);
}

bool GpuLlama::Impl::grow_kv_cache(std::string& error)
{
    if (!kv_paged) {
        return true;
    }
    if (kv_capacity_pages >= kv_max_pages) {
        error = "GPU KV page pool is exhausted";
        return false;
    }
    const std::uint32_t old_capacity = kv_capacity_pages;
    const std::uint32_t new_capacity = std::min<std::uint32_t>(
        kv_max_pages,
        std::max<std::uint32_t>(1U, old_capacity * 2U));
    if (new_capacity <= old_capacity) {
        error = "GPU KV page pool cannot grow";
        return false;
    }
    const VkDeviceSize old_bytes =
        VkDeviceSize(old_capacity) * kv_page_size * kv_dim * sizeof(float);
    const VkDeviceSize new_bytes =
        VkDeviceSize(new_capacity) * kv_page_size * kv_dim * sizeof(float);
    const VkBufferUsageFlags usage =
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
        VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    std::vector<GpuBuffer> new_k(layer_count);
    std::vector<GpuBuffer> new_v(layer_count);
    for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
        if (!create_buffer(new_k[layer], new_bytes, usage, false, error) ||
            !create_buffer(new_v[layer], new_bytes, usage, false, error)) {
            for (auto& buffer : new_k) {
                destroy_buffer(buffer);
            }
            for (auto& buffer : new_v) {
                destroy_buffer(buffer);
            }
            return false;
        }
    }
    if (!begin_commands(error)) {
        for (auto& buffer : new_k) {
            destroy_buffer(buffer);
        }
        for (auto& buffer : new_v) {
            destroy_buffer(buffer);
        }
        return false;
    }
    for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
        record_copy(k_cache[layer].buffer, new_k[layer].buffer, old_bytes, 0, 0);
        record_copy(v_cache[layer].buffer, new_v[layer].buffer, old_bytes, 0, 0);
    }
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    if (!submit_commands(error)) {
        for (auto& buffer : new_k) {
            destroy_buffer(buffer);
        }
        for (auto& buffer : new_v) {
            destroy_buffer(buffer);
        }
        return false;
    }
    for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
        destroy_buffer(k_cache[layer]);
        destroy_buffer(v_cache[layer]);
        k_cache[layer] = new_k[layer];
        v_cache[layer] = new_v[layer];
    }
    for (std::uint32_t page = old_capacity; page < new_capacity; ++page) {
        kv_free_pages.push_back(page);
    }
    kv_page_allocations += new_capacity - old_capacity;
    kv_capacity_pages = new_capacity;
    info.kv_cache_bytes =
        VkDeviceSize(new_capacity) * kv_page_size * kv_dim * sizeof(float) *
        layer_count * 2;
    info.kv_pages_allocated = new_capacity;
    info.kv_page_allocations = kv_page_allocations;
    return true;
}

bool GpuLlama::Impl::ensure_kv_page(std::uint32_t position, std::string& error)
{
    if (!kv_paged) {
        return true;
    }
    const std::uint32_t logical = position / kv_page_size;
    if (logical >= kv_max_pages) {
        error = "GPU KV position exceeds page table";
        return false;
    }
    auto* table = static_cast<std::uint32_t*>(kv_page_table.mapped);
    if (table[logical] != 0xFFFFFFFFU) {
        return true;
    }
    const bool had_free_page = !kv_free_pages.empty();
    if (!had_free_page && !grow_kv_cache(error)) {
        return false;
    }
    const std::uint32_t physical_page = kv_free_pages.back();
    kv_free_pages.pop_back();
    if (had_free_page) {
        if (kv_reuse_enabled) {
            ++kv_page_reuses;
        }
    }
    table[logical] = physical_page;
    ++kv_pages_used;
    info.kv_pages_used = kv_pages_used;
    info.kv_page_reuses = kv_page_reuses;
    return true;
}

void GpuLlama::Impl::reset_kv_cache() noexcept
{
    if (!kv_paged || kv_page_table.mapped == nullptr) {
        return;
    }
    auto* table = static_cast<std::uint32_t*>(kv_page_table.mapped);
    for (std::uint32_t logical = 0; logical < kv_max_pages; ++logical) {
        if (table[logical] != 0xFFFFFFFFU) {
            kv_free_pages.push_back(table[logical]);
            table[logical] = 0xFFFFFFFFU;
        }
    }
    kv_reuse_enabled = kv_reuse_enabled || kv_pages_used > 0;
    kv_pages_used = 0;
    info.kv_pages_used = 0;
}

bool GpuLlama::Impl::rewind_kv_cache(std::uint32_t length,
                                     std::string& error)
{
    if (length > context) {
        error = "GPU KV rewind length exceeds context";
        return false;
    }
    if (!kv_paged) {
        // Flat KV addresses by absolute position; the caller prefills from
        // `length` and overwrites stale positions.
        return true;
    }
    if (kv_page_table.mapped == nullptr) {
        error = "GPU KV page table is not mapped";
        return false;
    }
    auto* table = static_cast<std::uint32_t*>(kv_page_table.mapped);
    const std::uint32_t keep_pages = std::max<std::uint32_t>(
        1, (length + kv_page_size - 1) / kv_page_size);
    for (std::uint32_t logical = keep_pages; logical < kv_max_pages;
         ++logical) {
        if (table[logical] != 0xFFFFFFFFU) {
            kv_free_pages.push_back(table[logical]);
            table[logical] = 0xFFFFFFFFU;
        }
    }
    std::uint32_t used = 0;
    for (std::uint32_t logical = 0; logical < kv_max_pages; ++logical) {
        if (table[logical] != 0xFFFFFFFFU) {
            ++used;
        }
    }
    if (kv_pages_used > used) {
        kv_reuse_enabled = true;
    }
    kv_pages_used = used;
    info.kv_pages_used = used;
    info.kv_page_reuses = kv_page_reuses;
    return true;
}

bool GpuLlama::Impl::trim_kv_cache(std::string& error)
{
    if (!kv_paged) {
        return true;
    }
    std::uint32_t used = 0;
    auto* table = static_cast<std::uint32_t*>(kv_page_table.mapped);
    for (std::uint32_t logical = 0; logical < kv_max_pages; ++logical) {
        if (table[logical] != 0xFFFFFFFFU) {
            ++used;
        }
    }
    const std::uint32_t new_capacity = std::max<std::uint32_t>(4U, used);
    if (new_capacity >= kv_capacity_pages) {
        return true;
    }
    const VkDeviceSize page_bytes =
        VkDeviceSize(kv_page_size) * kv_dim * sizeof(float);
    const VkDeviceSize new_bytes = VkDeviceSize(new_capacity) * page_bytes;
    const VkBufferUsageFlags usage =
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
        VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    std::vector<GpuBuffer> new_k(layer_count);
    std::vector<GpuBuffer> new_v(layer_count);
    for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
        if (!create_buffer(new_k[layer], new_bytes, usage, false, error) ||
            !create_buffer(new_v[layer], new_bytes, usage, false, error)) {
            for (auto& buffer : new_k) {
                destroy_buffer(buffer);
            }
            for (auto& buffer : new_v) {
                destroy_buffer(buffer);
            }
            return false;
        }
    }
    if (!begin_commands(error)) {
        for (auto& buffer : new_k) {
            destroy_buffer(buffer);
        }
        for (auto& buffer : new_v) {
            destroy_buffer(buffer);
        }
        return false;
    }
    std::vector<std::uint32_t> new_table(kv_max_pages, 0xFFFFFFFFU);
    std::uint32_t next_physical = 0;
    for (std::uint32_t logical = 0; logical < kv_max_pages; ++logical) {
        if (table[logical] == 0xFFFFFFFFU) {
            continue;
        }
        const std::uint32_t old_physical = table[logical];
        const std::uint32_t new_physical = next_physical++;
        new_table[logical] = new_physical;
        for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
            record_copy(k_cache[layer].buffer, new_k[layer].buffer, page_bytes,
                        VkDeviceSize(old_physical) * page_bytes,
                        VkDeviceSize(new_physical) * page_bytes);
            record_copy(v_cache[layer].buffer, new_v[layer].buffer, page_bytes,
                        VkDeviceSize(old_physical) * page_bytes,
                        VkDeviceSize(new_physical) * page_bytes);
        }
    }
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    if (!submit_commands(error)) {
        for (auto& buffer : new_k) {
            destroy_buffer(buffer);
        }
        for (auto& buffer : new_v) {
            destroy_buffer(buffer);
        }
        return false;
    }
    for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
        destroy_buffer(k_cache[layer]);
        destroy_buffer(v_cache[layer]);
        k_cache[layer] = new_k[layer];
        v_cache[layer] = new_v[layer];
    }
    for (std::uint32_t logical = 0; logical < kv_max_pages; ++logical) {
        table[logical] = new_table[logical];
    }
    kv_free_pages.clear();
    for (std::uint32_t page = next_physical; page < new_capacity; ++page) {
        kv_free_pages.push_back(page);
    }
    kv_capacity_pages = new_capacity;
    kv_pages_used = next_physical;
    info.kv_cache_bytes = new_bytes * layer_count * 2;
    info.kv_pages_allocated = new_capacity;
    info.kv_pages_used = kv_pages_used;
    return true;
}

bool GpuLlama::Impl::upload_weights(const LlamaModel& model,
                                    bool include_output_head,
                                    std::string& error)
{
    const auto& weights = model.weights();
    layers.resize(layer_count);
    for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
        const auto& source = weights.layers[layer];
        auto& destination = layers[layer];
        if (!upload_vector(destination.attn_norm, source.attn_norm, error) ||
            !upload_matrix(destination.attn_q, source.attn_q, true, error) ||
            !upload_matrix(destination.attn_k, source.attn_k, true, error) ||
            !upload_matrix(destination.attn_v, source.attn_v, true, error) ||
            !upload_matrix(destination.attn_out, source.attn_output, true,
                           error) ||
            !upload_vector(destination.ffn_norm, source.ffn_norm, error) ||
            !upload_matrix(destination.ffn_gate, source.ffn_gate, true, error) ||
            !upload_matrix(destination.ffn_up, source.ffn_up, true, error) ||
            !upload_matrix(destination.ffn_down, source.ffn_down, true, error)) {
            return false;
        }
        if (source.attn_q_bias.valid()) {
            if (!upload_vector(destination.attn_q_bias, source.attn_q_bias,
                               error) ||
                !upload_vector(destination.attn_k_bias, source.attn_k_bias,
                               error) ||
                !upload_vector(destination.attn_v_bias, source.attn_v_bias,
                               error)) {
                return false;
            }
        }
        info.weight_bytes +=
            source.attn_norm.storage_bytes() + source.attn_q.storage_bytes() +
            source.attn_k.storage_bytes() + source.attn_v.storage_bytes() +
            source.attn_output.storage_bytes() +
            source.ffn_norm.storage_bytes() + source.ffn_gate.storage_bytes() +
            source.ffn_up.storage_bytes() + source.ffn_down.storage_bytes();
        if (source.attn_q_bias.valid()) {
            info.weight_bytes += source.attn_q_bias.storage_bytes() +
                                 source.attn_k_bias.storage_bytes() +
                                 source.attn_v_bias.storage_bytes();
        }
    }
    if (include_output_head) {
        if (!upload_vector(output_norm, weights.output_norm, error) ||
            !upload_matrix(output_weight, weights.output, true, error)) {
            return false;
        }
        info.weight_bytes +=
            weights.output_norm.storage_bytes() +
            weights.output.storage_bytes();
    }
    return true;
}

bool GpuLlama::Impl::initialize(const LlamaModel& model,
                                std::uint32_t gpu_layers,
                                std::uint32_t context_length,
                                bool include_output_head,
                                std::uint32_t prefill_batch_size,
                                bool gpu_kv_paging,
                                std::uint32_t gpu_kv_page_size,
                                std::string& error)
{
    const auto& config = model.config();
    if (!config.vulkan_supported) {
        error = "Vulkan graph does not implement this model's features "
                "(architecture '" +
                config.architecture + "'); CPU inference is required";
        return false;
    }
    hidden = config.embedding_length;
    ffn_dim = config.feed_forward_length;
    kv_dim = config.head_count_kv * config.head_dim;
    vocabulary = config.vocabulary_size;
    layer_count = gpu_layers;
    context = context_length;
    head_count = config.head_count;
    head_count_kv = config.head_count_kv;
    head_dim = config.head_dim;
    rope_dim = config.rope_dimension_count;
    rms_epsilon = config.rms_epsilon;
    rope_freq_base = config.rope_freq_base;
    attention_bias = config.attention_bias;
    neox_rope = config.neox_rope;
    has_output_head = include_output_head;
    prefill_batch_capacity =
        prefill_batch_size > 1 ? std::min(prefill_batch_size, context_length) : 0;
    kv_paging_requested = gpu_kv_paging;
    kv_requested_page_size = gpu_kv_page_size == 0 ? 128 : gpu_kv_page_size;
    attention_scale = 1.0F / std::sqrt(static_cast<float>(head_dim));

    if (gpu_layers == 0 || gpu_layers > config.layer_count) {
        error = "invalid GPU layer count";
        return false;
    }
    if (context_length == 0 || context_length > kMaxContextForAttention) {
        error = "GPU attention supports context length up to " +
                std::to_string(kMaxContextForAttention);
        return false;
    }
    if (head_dim == 0 || head_dim > kMaxHeadDimension) {
        error = "GPU attention supports head_dim up to " +
                std::to_string(kMaxHeadDimension);
        return false;
    }
    if (context_length > 0 && kv_dim == 0) {
        error = "GPU model has zero KV dimension";
        return false;
    }

    if (!create_device(error) || !create_pipelines(error)) {
        return false;
    }
    if (attention_bias && add_bias_pipeline == VK_NULL_HANDLE) {
        error = "Vulkan add-bias shader is unavailable";
        return false;
    }
    if (neox_rope && (rope_neox_pipeline == VK_NULL_HANDLE ||
                      rope_neox_batch_pipeline == VK_NULL_HANDLE)) {
        error = "Vulkan NeoX RoPE shader is unavailable";
        return false;
    }

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physical, &properties);
    if (flash_attention_pipeline == VK_NULL_HANDLE &&
        (context_length > 4096 ||
         properties.limits.maxComputeSharedMemorySize <
             4096 * sizeof(float) + 2 * 128 * sizeof(float))) {
        error = "GPU shared memory is too small for the attention kernel";
        return false;
    }

    if (!create_activations(error) || !create_kv_cache(error) ||
        (prefill_batch_capacity > 1 && !create_batch_activations(error)) ||
        !upload_weights(model, include_output_head, error)) {
        return false;
    }
    if (sampling_pipeline != VK_NULL_HANDLE &&
        (!create_buffer(sampling_result, 2U * sizeof(std::uint32_t),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, error) ||
         !create_buffer(
             sampling_mask,
             VkDeviceSize(std::max(1U, (vocabulary + 31U) / 32U)) *
                 sizeof(std::uint32_t),
             VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, error))) {
        return false;
    }
    if (!ensure_staging(VkDeviceSize(32) * 1024 * 1024, error)) {
        return false;
    }

    info.available = true;
    info.layer_count = layer_count;
    info.context_length = context;
    info.output_head_on_gpu = include_output_head;
    return true;
}

bool GpuLlama::Impl::gemv(const GpuBuffer& a, const GpuMatrix& b,
                          const GpuBuffer& c, std::uint32_t n,
                          std::uint32_t inner, std::string& error,
                          bool barrier_after)
{
    return gemv_batch(a, b, c, n, inner, 1, error, barrier_after);
}

bool GpuLlama::Impl::gemv_batch(const GpuBuffer& a, const GpuMatrix& b,
                                const GpuBuffer& c, std::uint32_t n,
                                std::uint32_t inner, std::uint32_t token_count,
                                std::string& error, bool barrier_after)
{
    if (b.quantized) {
        if (b.rows != n || b.cols != inner || b.rows == 0) {
            error = "quantized GEMV matrix shape does not match output";
            return false;
        }
        const VkDeviceSize row_bytes = b.buffer.size / b.rows;
        const PushQuantGemv push{n, inner,
                                 static_cast<std::uint32_t>(b.dtype),
                                 static_cast<std::uint32_t>(row_bytes)};
        return record_dispatch_2d(gemv_quant_pipeline,
                                  {a.buffer, b.buffer.buffer, c.buffer}, &push,
                                  sizeof(push), n, token_count, error,
                                  barrier_after);
    }
    const PushGemv push{n, inner};
    return record_dispatch_2d(gemv_pipeline,
                              {a.buffer, b.buffer.buffer, c.buffer}, &push,
                              sizeof(push), (n + 15) / 16, token_count, error,
                              barrier_after);
}

bool GpuLlama::Impl::rms_norm(const GpuBuffer& input, const GpuBuffer& weight,
                              const GpuBuffer& output, std::string& error)
{
    const PushRmsNorm push{hidden, rms_epsilon};
    return record_dispatch(rmsnorm_pipeline,
                           {input.buffer, weight.buffer, output.buffer}, &push,
                           sizeof(push), 1, error);
}

bool GpuLlama::Impl::rope(const GpuBuffer& data, std::uint32_t heads,
                          std::uint32_t position, std::string& error,
                          bool barrier_after)
{
    const PushRope push{heads, head_dim, rope_dim, position, rope_freq_base};
    const std::uint32_t pairs = heads * (rope_dim / 2);
    const VkPipeline selected = neox_rope ? rope_neox_pipeline : rope_pipeline;
    return record_dispatch(selected, {data.buffer}, &push, sizeof(push),
                           (pairs + 63) / 64, error, barrier_after);
}

bool GpuLlama::Impl::attention(const GpuBuffer& query, const GpuBuffer& keys,
                               const GpuBuffer& values, const GpuBuffer& output,
                               std::uint32_t layer, std::uint32_t position,
                               std::string& error)
{
    (void)layer;
    if (kv_paged && flash_attention_paged_pipeline != VK_NULL_HANDLE) {
        return attention_paged(query, keys, values, output, position, error);
    }
    const PushAttention push{position, head_count, head_count_kv, head_dim,
                             context, kv_dim, attention_scale, 0, 0};
    const VkPipeline selected = flash_attention_pipeline != VK_NULL_HANDLE
                                    ? flash_attention_pipeline
                                    : attention_pipeline;
    return record_dispatch(selected,
                           {query.buffer, keys.buffer, values.buffer,
                            output.buffer},
                           &push, sizeof(push), head_count, error);
}

bool GpuLlama::Impl::attention_paged(const GpuBuffer& query,
                                     const GpuBuffer& keys,
                                     const GpuBuffer& values,
                                     const GpuBuffer& output,
                                     std::uint32_t position,
                                     std::string& error)
{
    if (flash_attention_paged_pipeline == VK_NULL_HANDLE) {
        error = "paged Flash Attention pipeline is unavailable";
        return false;
    }
    record_barrier(VK_ACCESS_HOST_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_HOST_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    const PushAttention push{position, head_count, head_count_kv, head_dim,
                             context, kv_dim, attention_scale, kv_page_size,
                             kv_max_pages};
    return record_dispatch(flash_attention_paged_pipeline,
                           {query.buffer, keys.buffer, values.buffer,
                            output.buffer, kv_page_table.buffer},
                           &push, sizeof(push), head_count, error);
}

bool GpuLlama::Impl::add(const GpuBuffer& a, const GpuBuffer& b,
                         const GpuBuffer& c, std::uint32_t n,
                         std::string& error)
{
    const PushCount push{n};
    return record_dispatch(add_pipeline, {a.buffer, b.buffer, c.buffer}, &push,
                           sizeof(push), (n + 255) / 256, error);
}

bool GpuLlama::Impl::add_bias(const GpuBuffer& a, const GpuBuffer& bias,
                              const GpuBuffer& c, std::uint32_t rows,
                              std::uint32_t cols, std::string& error,
                              bool barrier_after)
{
    if (add_bias_pipeline == VK_NULL_HANDLE) {
        error = "add-bias pipeline is unavailable";
        return false;
    }
    if (rows == 0 || cols == 0) {
        error = "add-bias received an empty shape";
        return false;
    }
    const PushBias push{rows, cols};
    const std::uint32_t total = rows * cols;
    return record_dispatch(add_bias_pipeline,
                           {a.buffer, bias.buffer, c.buffer}, &push,
                           sizeof(push), (total + 255) / 256, error,
                           barrier_after);
}

bool GpuLlama::Impl::silu_mul(const GpuBuffer& gate_buffer,
                              const GpuBuffer& up_buffer,
                              const GpuBuffer& output, std::string& error)
{
    const PushCount push{ffn_dim};
    return record_dispatch(silu_mul_pipeline,
                           {gate_buffer.buffer, up_buffer.buffer, output.buffer},
                           &push, sizeof(push), (ffn_dim + 255) / 256, error);
}

bool GpuLlama::Impl::rms_norm_batch(const GpuBuffer& input,
                                    const GpuBuffer& weight,
                                    const GpuBuffer& output,
                                    std::uint32_t rows, std::string& error)
{
    const PushRmsNorm push{hidden, rms_epsilon};
    return record_dispatch_2d(rmsnorm_batch_pipeline,
                              {input.buffer, weight.buffer, output.buffer},
                              &push, sizeof(push), rows, 1, error);
}

bool GpuLlama::Impl::rope_batch(const GpuBuffer& data, std::uint32_t heads,
                                std::uint32_t token_count,
                                std::uint32_t position_base,
                                std::string& error, bool barrier_after)
{
    const PushRope push{heads, head_dim, rope_dim, position_base,
                        rope_freq_base};
    const std::uint32_t pairs = heads * (rope_dim / 2);
    const VkPipeline selected =
        neox_rope ? rope_neox_batch_pipeline : rope_batch_pipeline;
    return record_dispatch_2d(selected, {data.buffer}, &push,
                              sizeof(push), (pairs + 63) / 64, token_count,
                              error, barrier_after);
}

bool GpuLlama::Impl::attention_batch(
    const GpuBuffer& query, const GpuBuffer& keys, const GpuBuffer& values,
    const GpuBuffer& output, std::uint32_t token_count,
    std::uint32_t position_base, std::string& error)
{
    if (kv_paged && flash_attention_batch_paged_pipeline != VK_NULL_HANDLE) {
        return attention_batch_paged(query, keys, values, output, token_count,
                                     position_base, error);
    }
    const PushAttention push{position_base, head_count, head_count_kv, head_dim,
                             context, kv_dim, attention_scale, 0, 0};
    return record_dispatch_2d(flash_attention_batch_pipeline,
                              {query.buffer, keys.buffer, values.buffer,
                               output.buffer},
                              &push, sizeof(push), head_count, token_count,
                              error);
}

bool GpuLlama::Impl::attention_batch_paged(
    const GpuBuffer& query, const GpuBuffer& keys, const GpuBuffer& values,
    const GpuBuffer& output, std::uint32_t token_count,
    std::uint32_t position_base, std::string& error)
{
    if (flash_attention_batch_paged_pipeline == VK_NULL_HANDLE) {
        error = "paged batched Flash Attention pipeline is unavailable";
        return false;
    }
    record_barrier(VK_ACCESS_HOST_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_HOST_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    const PushAttention push{position_base, head_count, head_count_kv, head_dim,
                             context, kv_dim, attention_scale, kv_page_size,
                             kv_max_pages};
    return record_dispatch_2d(flash_attention_batch_paged_pipeline,
                              {query.buffer, keys.buffer, values.buffer,
                               output.buffer, kv_page_table.buffer},
                              &push, sizeof(push), head_count, token_count,
                              error);
}

bool GpuLlama::Impl::add_batch(const GpuBuffer& a, const GpuBuffer& b,
                               const GpuBuffer& c, std::uint32_t elements,
                               std::string& error)
{
    const PushCount push{elements};
    return record_dispatch(add_pipeline, {a.buffer, b.buffer, c.buffer}, &push,
                           sizeof(push), (elements + 255) / 256, error);
}

bool GpuLlama::Impl::silu_mul_batch(const GpuBuffer& gate_buffer,
                                    const GpuBuffer& up_buffer,
                                    const GpuBuffer& output,
                                    std::uint32_t elements, std::string& error)
{
    const PushCount push{elements};
    return record_dispatch(silu_mul_pipeline,
                           {gate_buffer.buffer, up_buffer.buffer, output.buffer},
                           &push, sizeof(push), (elements + 255) / 256, error);
}
bool GpuLlama::Impl::record_layers(std::uint32_t layer_begin,
                                   std::uint32_t layer_end,
                                   std::uint32_t position,
                                   std::string& error)
{
    if (layer_begin >= layer_end || layer_end > layer_count) {
        error = "GPU layer range is invalid";
        return false;
    }
    if (position >= context) {
        error = "GPU forward position exceeds context";
        return false;
    }
    const VkDeviceSize kv_bytes = VkDeviceSize(kv_dim) * sizeof(float);
    for (std::uint32_t layer = layer_begin; layer < layer_end; ++layer) {
        const auto& weights = layers[layer];
        if (!rms_norm(x, weights.attn_norm, h, error) ||
            !gemv(h, weights.attn_q, q, hidden, hidden, error, false) ||
            !gemv(h, weights.attn_k, k, kv_dim, hidden, error, false) ||
            !gemv(h, weights.attn_v, v, kv_dim, hidden, error)) {
            return false;
        }
        if (attention_bias &&
            (!add_bias(q, weights.attn_q_bias, q, 1, hidden, error, false) ||
             !add_bias(k, weights.attn_k_bias, k, 1, kv_dim, error, false) ||
             !add_bias(v, weights.attn_v_bias, v, 1, kv_dim, error))) {
            return false;
        }
        // No barrier after either rope: the explicit compute->transfer
        // barrier below orders both before the KV copies and attention.
        if (!rope(q, head_count, position, error, false) ||
            !rope(k, head_count_kv, position, error, false)) {
            return false;
        }
        record_barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT);
        const VkDeviceSize cache_offset = kv_page_offset(position);
        record_copy(k.buffer, k_cache[layer].buffer, kv_bytes, 0, cache_offset);
        record_copy(v.buffer, v_cache[layer].buffer, kv_bytes, 0, cache_offset);
        record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

        if (!attention(q, k_cache[layer], v_cache[layer], attn, layer, position,
                       error) ||
            !gemv(attn, weights.attn_out, h, hidden, hidden, error) ||
            !add(x, h, x, hidden, error) ||
            !rms_norm(x, weights.ffn_norm, h, error) ||
            !gemv(h, weights.ffn_gate, gate, ffn_dim, hidden, error, false) ||
            !gemv(h, weights.ffn_up, up, ffn_dim, hidden, error) ||
            !silu_mul(gate, up, gate, error) ||
            !gemv(gate, weights.ffn_down, ffn, hidden, ffn_dim, error) ||
            !add(x, ffn, x, hidden, error)) {
            return false;
        }
    }
    return true;
}

bool GpuLlama::Impl::record_head(std::string& error)
{
    if (!has_output_head) {
        error = "GPU output head was not initialized";
        return false;
    }
    return rms_norm(x, output_norm, h, error) &&
           gemv(h, output_weight, logits, vocabulary, hidden, error);
}

bool GpuLlama::Impl::forward_layers(const float* input,
                                    std::uint32_t layer_begin,
                                    std::uint32_t layer_end,
                                    std::uint32_t position, float* output,
                                    std::string& error)
{
    if (input == nullptr || output == nullptr) {
        error = "GPU forward received a null host pointer";
        return false;
    }
    if (layer_begin >= layer_end || layer_end > layer_count) {
        error = "GPU layer range is invalid";
        return false;
    }
    if (position >= context) {
        error = "GPU forward position exceeds context";
        return false;
    }
    const VkDeviceSize hidden_bytes = VkDeviceSize(hidden) * sizeof(float);
    const VkDeviceSize kv_bytes = VkDeviceSize(kv_dim) * sizeof(float);
    if (!ensure_staging(std::max<VkDeviceSize>(hidden_bytes, kv_bytes), error)) {
        return false;
    }
    std::memcpy(staging.mapped, input, static_cast<std::size_t>(hidden_bytes));
    info.uploaded_bytes += hidden_bytes;
    if (!ensure_kv_page(position, error)) {
        return false;
    }
    if (!begin_commands(error)) {
        return false;
    }
    record_copy(staging.buffer, x.buffer, hidden_bytes, 0, 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

    if (!record_layers(layer_begin, layer_end, position, error)) {
        return false;
    }

    record_barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT);
    record_copy(x.buffer, staging.buffer, hidden_bytes, 0, 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT);
    if (!submit_commands(error)) {
        return false;
    }
    std::memcpy(output, staging.mapped, static_cast<std::size_t>(hidden_bytes));
    info.downloaded_bytes += hidden_bytes;
    return true;
}

bool GpuLlama::Impl::forward_token_full(const float* input,
                                        std::uint32_t position,
                                        bool produce_logits,
                                        std::string& error)
{
    if (input == nullptr) {
        error = "GPU token forward received a null host pointer";
        return false;
    }
    if (position >= context) {
        error = "GPU forward position exceeds context";
        return false;
    }
    if (produce_logits && !has_output_head) {
        error = "GPU output head was not initialized";
        return false;
    }
    const VkDeviceSize hidden_bytes = VkDeviceSize(hidden) * sizeof(float);
    if (!ensure_staging(hidden_bytes, error)) {
        return false;
    }
    std::memcpy(staging.mapped, input, static_cast<std::size_t>(hidden_bytes));
    info.uploaded_bytes += hidden_bytes;
    if (!ensure_kv_page(position, error)) {
        return false;
    }
    if (!begin_commands(error)) {
        return false;
    }
    record_copy(staging.buffer, x.buffer, hidden_bytes, 0, 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    if (!record_layers(0, layer_count, position, error)) {
        return false;
    }
    if (produce_logits && !record_head(error)) {
        return false;
    }
    record_barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                   VK_PIPELINE_STAGE_HOST_BIT);
    return submit_commands(error);
}

bool GpuLlama::Impl::forward_head_from_batch(std::uint32_t row,
                                             std::string& error)
{
    if (!has_output_head) {
        error = "GPU output head was not initialized";
        return false;
    }
    if (prefill_batch_capacity == 0 || row >= prefill_batch_capacity) {
        error = "GPU batch head row is out of range";
        return false;
    }
    const VkDeviceSize hidden_bytes = VkDeviceSize(hidden) * sizeof(float);
    if (!begin_commands(error)) {
        return false;
    }
    record_copy(batch_x.buffer, x.buffer, hidden_bytes,
                VkDeviceSize(row) * hidden * sizeof(float), 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    if (!record_head(error)) {
        return false;
    }
    record_barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                   VK_PIPELINE_STAGE_HOST_BIT);
    return submit_commands(error);
}

bool GpuLlama::Impl::read_logits(float* output, std::string& error)
{
    if (output == nullptr || logits.buffer == VK_NULL_HANDLE) {
        error = "GPU logits readback requires a valid buffer";
        return false;
    }
    const VkDeviceSize logits_bytes = VkDeviceSize(vocabulary) * sizeof(float);
    if (!ensure_staging(logits_bytes, error)) {
        return false;
    }
    if (!begin_commands(error)) {
        return false;
    }
    record_copy(logits.buffer, staging.buffer, logits_bytes, 0, 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT);
    if (!submit_commands(error)) {
        return false;
    }
    std::memcpy(output, staging.mapped, static_cast<std::size_t>(logits_bytes));
    info.downloaded_bytes += logits_bytes;
    return true;
}

bool GpuLlama::Impl::forward_prefill_layers(const float* input,
                                            std::uint32_t token_count,
                                            std::uint32_t start_position,
                                            float* output, bool download_output,
                                            std::string& error)
{
    if (input == nullptr || (download_output && output == nullptr)) {
        error = "GPU prefill received a null host pointer";
        return false;
    }
    if (prefill_batch_capacity < 2 || token_count == 0 ||
        token_count > prefill_batch_capacity) {
        error = "GPU prefill batch size is invalid";
        return false;
    }
    if (start_position > context ||
        token_count > context - start_position) {
        error = "GPU prefill position exceeds context";
        return false;
    }
    if (flash_attention_batch_pipeline == VK_NULL_HANDLE) {
        error = "GPU batched flash attention is unavailable";
        return false;
    }
    const VkDeviceSize hidden_bytes =
        VkDeviceSize(token_count) * hidden * sizeof(float);
    const VkDeviceSize kv_bytes = VkDeviceSize(kv_dim) * sizeof(float);
    if (!ensure_staging(std::max(hidden_bytes, kv_bytes), error)) {
        return false;
    }
    std::memcpy(staging.mapped, input, static_cast<std::size_t>(hidden_bytes));
    info.uploaded_bytes += hidden_bytes;
    for (std::uint32_t row = 0; row < token_count; ++row) {
        if (!ensure_kv_page(start_position + row, error)) {
            return false;
        }
    }
    if (!begin_commands(error)) {
        return false;
    }
    record_copy(staging.buffer, batch_x.buffer, hidden_bytes, 0, 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

    for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
        const auto& weights = layers[layer];
        if (!rms_norm_batch(batch_x, weights.attn_norm, batch_h, token_count,
                            error) ||
            !gemv_batch(batch_h, weights.attn_q, batch_q, hidden, hidden,
                        token_count, error, false) ||
            !gemv_batch(batch_h, weights.attn_k, batch_k, kv_dim, hidden,
                        token_count, error, false) ||
            !gemv_batch(batch_h, weights.attn_v, batch_v, kv_dim, hidden,
                        token_count, error)) {
            return false;
        }
        if (attention_bias &&
            (!add_bias(batch_q, weights.attn_q_bias, batch_q, token_count,
                       hidden, error, false) ||
             !add_bias(batch_k, weights.attn_k_bias, batch_k, token_count,
                       kv_dim, error, false) ||
             !add_bias(batch_v, weights.attn_v_bias, batch_v, token_count,
                       kv_dim, error))) {
            return false;
        }
        if (!rope_batch(batch_q, head_count, token_count, start_position,
                        error, false) ||
            !rope_batch(batch_k, head_count_kv, token_count, start_position,
                        error, false)) {
            return false;
        }
        record_barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT);
        // Coalesce the per-row KV copies into one copy per cache when the
        // destination positions are contiguous (always true for the flat
        // cache, usually true within a page). Falls back to per-row
        // copies across page boundaries.
        const VkDeviceSize first_offset = kv_page_offset(start_position);
        bool contiguous = true;
        for (std::uint32_t row = 1; row < token_count; ++row) {
            if (kv_page_offset(start_position + row) !=
                first_offset + VkDeviceSize(row) * kv_bytes) {
                contiguous = false;
                break;
            }
        }
        if (contiguous) {
            const VkDeviceSize total_bytes =
                VkDeviceSize(token_count) * kv_bytes;
            record_copy(batch_k.buffer, k_cache[layer].buffer, total_bytes,
                        0, first_offset);
            record_copy(batch_v.buffer, v_cache[layer].buffer, total_bytes,
                        0, first_offset);
        } else {
            for (std::uint32_t row = 0; row < token_count; ++row) {
                const VkDeviceSize source_offset =
                    VkDeviceSize(row) * kv_dim * sizeof(float);
                const VkDeviceSize destination_offset =
                    kv_page_offset(start_position + row);
                record_copy(batch_k.buffer, k_cache[layer].buffer, kv_bytes,
                            source_offset, destination_offset);
                record_copy(batch_v.buffer, v_cache[layer].buffer, kv_bytes,
                            source_offset, destination_offset);
            }
        }
        record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        if (!attention_batch(batch_q, k_cache[layer], v_cache[layer],
                             batch_attn, token_count, start_position, error) ||
            !gemv_batch(batch_attn, weights.attn_out, batch_h, hidden, hidden,
                        token_count, error) ||
            !add_batch(batch_x, batch_h, batch_x, token_count * hidden, error) ||
            !rms_norm_batch(batch_x, weights.ffn_norm, batch_h, token_count,
                            error) ||
            !gemv_batch(batch_h, weights.ffn_gate, batch_gate, ffn_dim, hidden,
                        token_count, error, false) ||
            !gemv_batch(batch_h, weights.ffn_up, batch_up, ffn_dim, hidden,
                        token_count, error) ||
            !silu_mul_batch(batch_gate, batch_up, batch_gate,
                            token_count * ffn_dim, error) ||
            !gemv_batch(batch_gate, weights.ffn_down, batch_ffn, hidden,
                        ffn_dim, token_count, error) ||
            !add_batch(batch_x, batch_ffn, batch_x, token_count * hidden,
                       error)) {
            return false;
        }
    }

    if (download_output) {
        record_barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT);
        record_copy(batch_x.buffer, staging.buffer, hidden_bytes, 0, 0);
        record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT,
                       VK_PIPELINE_STAGE_HOST_BIT);
    }
    if (!submit_commands(error)) {
        return false;
    }
    if (download_output) {
        std::memcpy(output, staging.mapped,
                    static_cast<std::size_t>(hidden_bytes));
        info.downloaded_bytes += hidden_bytes;
    }
    return true;
}
bool GpuLlama::Impl::forward_head(const float* input, float* logits_output,
                                  std::string& error)
{
    if (!has_output_head) {
        error = "GPU output head was not initialized";
        return false;
    }
    if (input == nullptr || logits_output == nullptr) {
        error = "GPU head received a null host pointer";
        return false;
    }
    const VkDeviceSize hidden_bytes = VkDeviceSize(hidden) * sizeof(float);
    const VkDeviceSize logits_bytes = VkDeviceSize(vocabulary) * sizeof(float);
    if (!ensure_staging(std::max(hidden_bytes, logits_bytes), error)) {
        return false;
    }
    std::memcpy(staging.mapped, input, static_cast<std::size_t>(hidden_bytes));
    info.uploaded_bytes += hidden_bytes;
    if (!begin_commands(error)) {
        return false;
    }
    record_copy(staging.buffer, x.buffer, hidden_bytes, 0, 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    if (!record_head(error)) {
        return false;
    }
    record_barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT);
    record_copy(logits.buffer, staging.buffer, logits_bytes, 0, 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT);
    if (!submit_commands(error)) {
        return false;
    }
    std::memcpy(logits_output, staging.mapped,
                static_cast<std::size_t>(logits_bytes));
    info.downloaded_bytes += logits_bytes;
    return true;
}

bool GpuLlama::Impl::sample_logits(float temperature, std::int32_t top_k,
                                   float top_p, float target, bool greedy,
                                   std::int32_t& token, std::string& error)
{
    if (sampling_pipeline == VK_NULL_HANDLE ||
        sampling_result.buffer == VK_NULL_HANDLE ||
        sampling_mask.buffer == VK_NULL_HANDLE) {
        error = "GPU sampling is unavailable";
        return false;
    }
    if (sampling_result.mapped == nullptr) {
        error = "GPU sampling result buffer is not host-visible";
        return false;
    }
    if (logits.buffer == VK_NULL_HANDLE || vocabulary == 0) {
        error = "GPU sampling has no logits buffer";
        return false;
    }
    // No vocabulary cap: the top-k mask lives in the sampling_mask storage
    // buffer (one bit per entry), not shared memory. The mask is sized for
    // this model's vocabulary at initialization; verify it still covers it
    // so a mismatch fails cleanly instead of writing out of bounds.
    if (sampling_mask.size <
        VkDeviceSize((vocabulary + 31U) / 32U) * sizeof(std::uint32_t)) {
        error = "GPU sampling mask buffer is smaller than the vocabulary";
        return false;
    }
    if (!greedy && (top_k <= 0 || top_k > 128)) {
        error = "GPU sampling supports top_k in [1, 128]";
        return false;
    }
    const PushSample push{vocabulary, static_cast<std::uint32_t>(top_k),
                          greedy ? 1U : 0U, temperature, top_p, target};
    if (!begin_commands(error)) {
        return false;
    }
    if (!record_dispatch(
            sampling_pipeline,
            {logits.buffer, sampling_result.buffer, sampling_mask.buffer},
            &push, sizeof(push), 1, error)) {
        return false;
    }
    record_barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                   VK_PIPELINE_STAGE_HOST_BIT);
    if (!submit_commands(error)) {
        return false;
    }
    const auto* output =
        static_cast<const std::uint32_t*>(sampling_result.mapped);
    info.downloaded_bytes += 2U * sizeof(std::uint32_t);
    const std::uint32_t status = output[1];
    if (status != 0U) {
        error = "GPU sampling rejected logits (status " +
                std::to_string(status) + ")";
        return false;
    }
    if (output[0] >= vocabulary) {
        error = "GPU sampling produced an out-of-range token";
        return false;
    }
    token = static_cast<std::int32_t>(output[0]);
    return true;
}

bool GpuLlama::Impl::sample_host_logits(const float* values,
                                        std::uint32_t count, float temperature,
                                        std::int32_t top_k, float top_p,
                                        float target, bool greedy,
                                        std::int32_t& token,
                                        std::string& error)
{
    if (values == nullptr || count != vocabulary) {
        error = "GPU host sampling requires exactly vocabulary logits";
        return false;
    }
    if (logits.buffer == VK_NULL_HANDLE) {
        error = "GPU logits buffer is unavailable";
        return false;
    }
    const VkDeviceSize logits_bytes = VkDeviceSize(vocabulary) * sizeof(float);
    if (!ensure_staging(logits_bytes, error)) {
        return false;
    }
    std::memcpy(staging.mapped, values, static_cast<std::size_t>(logits_bytes));
    info.uploaded_bytes += logits_bytes;
    if (!begin_commands(error)) {
        return false;
    }
    record_copy(staging.buffer, logits.buffer, logits_bytes, 0, 0);
    record_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    if (!submit_commands(error)) {
        return false;
    }
    return sample_logits(temperature, top_k, top_p, target, greedy, token,
                         error);
}

void GpuLlama::Impl::destroy()
{
    if (device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device);
        for (auto& layer : layers) {
            destroy_buffer(layer.attn_norm);
            destroy_buffer(layer.attn_q.buffer);
            destroy_buffer(layer.attn_q_bias);
            destroy_buffer(layer.attn_k.buffer);
            destroy_buffer(layer.attn_k_bias);
            destroy_buffer(layer.attn_v.buffer);
            destroy_buffer(layer.attn_v_bias);
            destroy_buffer(layer.attn_out.buffer);
            destroy_buffer(layer.ffn_norm);
            destroy_buffer(layer.ffn_gate.buffer);
            destroy_buffer(layer.ffn_up.buffer);
            destroy_buffer(layer.ffn_down.buffer);
        }
        for (auto& buffer : k_cache) {
            destroy_buffer(buffer);
        }
        for (auto& buffer : v_cache) {
            destroy_buffer(buffer);
        }
        destroy_buffer(output_norm);
        destroy_buffer(output_weight.buffer);
        destroy_buffer(x);
        destroy_buffer(h);
        destroy_buffer(q);
        destroy_buffer(k);
        destroy_buffer(v);
        destroy_buffer(attn);
        destroy_buffer(gate);
        destroy_buffer(up);
        destroy_buffer(ffn);
        destroy_buffer(logits);
        destroy_buffer(staging);
        destroy_buffer(dummy);
        destroy_buffer(sampling_result);
        destroy_buffer(sampling_mask);
        destroy_buffer(batch_x);
        destroy_buffer(batch_h);
        destroy_buffer(batch_q);
        destroy_buffer(batch_k);
        destroy_buffer(batch_v);
        destroy_buffer(batch_attn);
        destroy_buffer(batch_gate);
        destroy_buffer(batch_up);
        destroy_buffer(batch_ffn);
        destroy_buffer(kv_page_table);

        if (gemv_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, gemv_pipeline, nullptr);
        }
        if (gemv_quant_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, gemv_quant_pipeline, nullptr);
        }
        if (rmsnorm_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, rmsnorm_pipeline, nullptr);
        }
        if (rope_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, rope_pipeline, nullptr);
        }
        if (attention_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, attention_pipeline, nullptr);
        }
        if (flash_attention_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, flash_attention_pipeline, nullptr);
        }
        if (flash_attention_paged_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, flash_attention_paged_pipeline, nullptr);
        }
        if (flash_attention_batch_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, flash_attention_batch_pipeline, nullptr);
        }
        if (flash_attention_batch_paged_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, flash_attention_batch_paged_pipeline,
                              nullptr);
        }
        if (rmsnorm_batch_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, rmsnorm_batch_pipeline, nullptr);
        }
        if (rope_batch_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, rope_batch_pipeline, nullptr);
        }
        if (add_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, add_pipeline, nullptr);
        }
        if (silu_mul_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, silu_mul_pipeline, nullptr);
        }
        if (sampling_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, sampling_pipeline, nullptr);
        }
        if (rope_neox_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, rope_neox_pipeline, nullptr);
        }
        if (rope_neox_batch_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, rope_neox_batch_pipeline, nullptr);
        }
        if (add_bias_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, add_bias_pipeline, nullptr);
        }
        if (descriptor_pool != VK_NULL_HANDLE) {
            vkDestroyDescriptorPool(device, descriptor_pool, nullptr);
        }
        if (pipeline_layout != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(device, pipeline_layout, nullptr);
        }
        if (set_layout != VK_NULL_HANDLE) {
            vkDestroyDescriptorSetLayout(device, set_layout, nullptr);
        }
        if (fence != VK_NULL_HANDLE) {
            vkDestroyFence(device, fence, nullptr);
        }
        if (command_pool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(device, command_pool, nullptr);
        }
        vkDestroyDevice(device, nullptr);
    }
    if (instance != VK_NULL_HANDLE) {
        vkDestroyInstance(instance, nullptr);
    }
}

GpuLlama::GpuLlama() : impl_(std::make_unique<Impl>()) {}

GpuLlama::~GpuLlama() = default;

std::unique_ptr<GpuLlama> GpuLlama::create(const LlamaModel& model,
                                          std::uint32_t layer_count,
                                          std::uint32_t context_length,
                                          bool include_output_head,
                                          std::uint32_t prefill_batch_size,
                                          bool gpu_kv_paging,
                                          std::uint32_t gpu_kv_page_size,
                                          std::string& error)
{
    if (layer_count == 0 || layer_count > model.config().layer_count) {
        error = "invalid GPU layer count " + std::to_string(layer_count);
        return nullptr;
    }
    auto gpu = std::unique_ptr<GpuLlama>(new GpuLlama());
    if (!gpu->impl_->initialize(model, layer_count, context_length,
                                include_output_head, prefill_batch_size,
                                gpu_kv_paging, gpu_kv_page_size, error)) {
        if (!gpu->impl_->info.error.empty()) {
            error = gpu->impl_->info.error;
        }
        return nullptr;
    }
    return gpu;
}

const GpuLlamaInfo& GpuLlama::info() const noexcept
{
    return impl_->info;
}

bool GpuLlama::forward_layers(const float* input, std::uint32_t layer_begin,
                              std::uint32_t layer_end, std::uint32_t position,
                              float* output, std::string& error)
{
    return impl_->forward_layers(input, layer_begin, layer_end, position,
                                 output, error);
}

bool GpuLlama::forward_head(const float* input, float* logits,
                            std::string& error)
{
    return impl_->forward_head(input, logits, error);
}

bool GpuLlama::forward_token_full(const float* input, std::uint32_t position,
                                  bool produce_logits, std::string& error)
{
    return impl_->forward_token_full(input, position, produce_logits, error);
}

bool GpuLlama::forward_head_from_batch(std::uint32_t row, std::string& error)
{
    return impl_->forward_head_from_batch(row, error);
}

bool GpuLlama::read_logits(float* output, std::string& error)
{
    return impl_->read_logits(output, error);
}

void GpuLlama::reset_kv_cache() noexcept
{
    impl_->reset_kv_cache();
}

bool GpuLlama::rewind_kv_cache(std::uint32_t length, std::string& error)
{
    return impl_->rewind_kv_cache(length, error);
}

bool GpuLlama::trim_kv_cache(std::string& error)
{
    return impl_->trim_kv_cache(error);
}

bool GpuLlama::forward_prefill_layers(const float* input,
                                      std::uint32_t token_count,
                                      std::uint32_t start_position,
                                      float* output, bool download_output,
                                      std::string& error)
{
    return impl_->forward_prefill_layers(input, token_count, start_position,
                                         output, download_output, error);
}

bool GpuLlama::sample_logits(float temperature, std::int32_t top_k, float top_p,
                             float target, bool greedy, std::int32_t& token,
                             std::string& error)
{
    return impl_->sample_logits(temperature, top_k, top_p, target, greedy,
                                token, error);
}

bool GpuLlama::sampling_available() const
{
    return impl_->sampling_available();
}

bool GpuLlama::sample_host_logits(const float* values, std::uint32_t count,
                                  float temperature, std::int32_t top_k,
                                  float top_p, float target, bool greedy,
                                  std::int32_t& token, std::string& error)
{
    return impl_->sample_host_logits(values, count, temperature, top_k, top_p,
                                     target, greedy, token, error);
}

std::uint64_t GpuLlama::estimate_layer_bytes(const LlamaModel& model,
                                             std::uint32_t layer_begin,
                                             std::uint32_t layer_end)
{
    const auto& layers = model.weights().layers;
    if (layer_begin >= layer_end || layer_end > layers.size()) {
        return 0;
    }
    std::uint64_t bytes = 0;
    for (std::uint32_t layer = layer_begin; layer < layer_end; ++layer) {
        const auto& weights = layers[layer];
        bytes += weights.attn_norm.storage_bytes() +
                 weights.attn_q.storage_bytes() +
                 weights.attn_k.storage_bytes() +
                 weights.attn_v.storage_bytes() +
                 weights.attn_output.storage_bytes() +
                 weights.ffn_norm.storage_bytes() +
                 weights.ffn_gate.storage_bytes() +
                 weights.ffn_up.storage_bytes() +
                 weights.ffn_down.storage_bytes();
        if (weights.attn_q_bias.valid()) {
            bytes += weights.attn_q_bias.storage_bytes() +
                     weights.attn_k_bias.storage_bytes() +
                     weights.attn_v_bias.storage_bytes();
        }
    }
    return bytes;
}

std::uint64_t GpuLlama::estimate_output_head_bytes(const LlamaModel& model)
{
    const auto& weights = model.weights();
    return weights.output_norm.storage_bytes() +
           weights.output.storage_bytes();
}

std::uint64_t GpuLlama::estimate_runtime_bytes(
    const LlamaModel& model, std::uint32_t context_length,
    bool include_output_head, std::uint32_t prefill_batch_size)
{
    const auto& config = model.config();
    const std::uint64_t hidden = config.embedding_length;
    const std::uint64_t ffn = config.feed_forward_length;
    const std::uint64_t kv = static_cast<std::uint64_t>(config.head_count_kv) *
                             config.head_dim;
    const std::uint64_t vocabulary = config.vocabulary_size;
    const std::uint64_t token_activations =
        (5U * hidden + 2U * kv + 2U * ffn) * sizeof(float);
    std::uint64_t bytes = token_activations + 256U + 2U * sizeof(std::uint32_t);
    if (include_output_head) {
        bytes += vocabulary * sizeof(float);
    }
    const std::uint64_t batch = prefill_batch_size > 1
                                    ? std::min<std::uint64_t>(
                                          prefill_batch_size, context_length)
                                    : 0;
    if (batch > 0) {
        bytes += batch * token_activations;
    }
    // Weight uploads are chunked through a staging buffer capped at
    // 32 MiB (see upload_buffer); readback staging is at most one logits
    // row. The staging buffer is host-visible and may live in system RAM,
    // but counting it against the VRAM budget is the safe side.
    bytes += std::max<std::uint64_t>(
        32ULL * 1024 * 1024,
        include_output_head ? vocabulary * sizeof(float) : 0);
    // GPU sampling mask: one bit per vocabulary entry.
    bytes += ((vocabulary + 31U) / 32U) * sizeof(std::uint32_t);
    // Paged KV page table (128 positions per page is the default).
    bytes += ((static_cast<std::uint64_t>(context_length) + 127U) / 128U) *
             sizeof(std::uint32_t);
    return bytes;
}

} // namespace nexus::runtime::detail
