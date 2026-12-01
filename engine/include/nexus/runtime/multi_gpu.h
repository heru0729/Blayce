#pragma once

#include "nexus/runtime/vulkan.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::runtime {

// Multi-GPU planning is intentionally separated from execution. NEXUS currently
// executes inference on one GPU (or CPU/hybrid). These structures describe what
// can be placed on multiple devices and expose the memory arithmetic so it can
// be unit-tested and simulated without claiming real multi-GPU execution.
enum class ParallelismStrategy {
    layer,
    tensor,
    pipeline,
    hybrid,
};

std::string_view to_string(ParallelismStrategy strategy) noexcept;

struct GpuDeviceBudget {
    VulkanDeviceInfo device;
    // Index in the caller's device vector before filtering.
    std::uint32_t source_index = 0;
    // Bytes reserved for the driver/OS and other applications.
    std::uint64_t reserve_bytes = 0;
    // Bytes available for NEXUS after reserve. Derived, not an OS guarantee.
    std::uint64_t usable_bytes = 0;
    // Bytes the planner assigned to this device.
    std::uint64_t assigned_bytes = 0;
};

struct MultiGpuPlan {
    bool feasible = false;
    // Planning is real arithmetic, but NEXUS cannot execute on multiple GPUs.
    bool execution_available = false;
    ParallelismStrategy strategy = ParallelismStrategy::pipeline;
    std::string reason;
    // For layer/pipeline plans: device index for each transformer layer.
    std::vector<std::int32_t> layer_device;
    // Per-device weight + KV assignment. Empty when infeasible.
    std::vector<GpuDeviceBudget> devices;
    std::uint64_t total_weight_bytes = 0;
    std::uint64_t total_kv_bytes = 0;
    // True when execution would require inter-device transfers every token.
    bool requires_inter_device_transfer = false;
};

// Builds a contiguous layer/pipeline split. Layers stay in order. If the model
// does not fit, the plan is infeasible and `reason` explains why.
MultiGpuPlan plan_pipeline_parallelism(
    const std::vector<VulkanDeviceInfo>& devices,
    const std::vector<std::uint64_t>& layer_weight_bytes,
    std::uint64_t kv_bytes_per_layer, std::uint64_t reserve_per_device_bytes);

// Splits every layer's weights and KV evenly across the devices that can hold
// their shard. This is a feasibility plan only; tensor-parallel execution is not
// implemented.
MultiGpuPlan plan_tensor_parallelism(
    const std::vector<VulkanDeviceInfo>& devices,
    const std::vector<std::uint64_t>& layer_weight_bytes,
    std::uint64_t kv_bytes_per_layer, std::uint64_t reserve_per_device_bytes);

// Chooses pipeline when a contiguous split fits; otherwise reports infeasible.
// Hybrid planning treats CPU as a final fallback and is represented by an empty
// layer_device (no GPU layer) rather than inventing a CPU device index.
MultiGpuPlan plan_hybrid(
    const std::vector<VulkanDeviceInfo>& devices,
    const std::vector<std::uint64_t>& layer_weight_bytes,
    std::uint64_t kv_bytes_per_layer, std::uint64_t reserve_per_device_bytes,
    std::uint64_t cpu_available_bytes);

// Human-readable, deterministic summary for CLI diagnostics.
std::string describe_plan(const MultiGpuPlan& plan);

} // namespace nexus::runtime
