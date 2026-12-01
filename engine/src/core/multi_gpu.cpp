#include "nexus/runtime/multi_gpu.h"

#include <algorithm>
#include <limits>
#include <numeric>
#include <sstream>

namespace nexus::runtime {
namespace {

std::vector<GpuDeviceBudget> usable_devices(
    const std::vector<VulkanDeviceInfo>& devices, std::uint64_t reserve)
{
    std::vector<GpuDeviceBudget> result;
    for (std::size_t index = 0; index < devices.size(); ++index) {
        const auto& device = devices[index];
        if (!device.available || !device.compute_queue ||
            device.device_type == "cpu") {
            continue;
        }
        GpuDeviceBudget budget;
        budget.device = device;
        budget.source_index = static_cast<std::uint32_t>(index);
        budget.reserve_bytes = reserve;
        if (device.device_local_memory_bytes > reserve) {
            budget.usable_bytes = device.device_local_memory_bytes - reserve;
        }
        result.push_back(std::move(budget));
    }
    return result;
}

bool checked_add(std::uint64_t left, std::uint64_t right,
                 std::uint64_t& result)
{
    if (left > std::numeric_limits<std::uint64_t>::max() - right) {
        return false;
    }
    result = left + right;
    return true;
}

std::uint64_t proportional_target(std::uint64_t required,
                                  std::uint64_t usable,
                                  std::uint64_t total_usable)
{
    if (total_usable == 0) {
        return 0;
    }
    const long double target =
        static_cast<long double>(required) * static_cast<long double>(usable) /
        static_cast<long double>(total_usable);
    if (target <= 0.0L) {
        return 1;
    }
    if (target >=
        static_cast<long double>(std::numeric_limits<std::uint64_t>::max())) {
        return std::numeric_limits<std::uint64_t>::max();
    }
    return static_cast<std::uint64_t>(target);
}

std::uint64_t sum_bytes(const std::vector<std::uint64_t>& values)
{
    return std::accumulate(values.begin(), values.end(), std::uint64_t{0});
}

MultiGpuPlan infeasible(ParallelismStrategy strategy, std::string reason)
{
    MultiGpuPlan plan;
    plan.feasible = false;
    plan.strategy = strategy;
    plan.reason = std::move(reason);
    return plan;
}

} // namespace

std::string_view to_string(ParallelismStrategy strategy) noexcept
{
    switch (strategy) {
    case ParallelismStrategy::layer: return "layer";
    case ParallelismStrategy::tensor: return "tensor";
    case ParallelismStrategy::pipeline: return "pipeline";
    case ParallelismStrategy::hybrid: return "hybrid";
    }
    return "unknown";
}

MultiGpuPlan plan_pipeline_parallelism(
    const std::vector<VulkanDeviceInfo>& devices,
    const std::vector<std::uint64_t>& layer_weight_bytes,
    std::uint64_t kv_bytes_per_layer, std::uint64_t reserve_per_device_bytes)
{
    auto budgets = usable_devices(devices, reserve_per_device_bytes);
    if (budgets.empty()) {
        return infeasible(ParallelismStrategy::pipeline,
                          "no Vulkan compute device with usable memory");
    }
    if (layer_weight_bytes.empty()) {
        return infeasible(ParallelismStrategy::pipeline, "model has no layers");
    }
    const std::uint64_t total_weights = sum_bytes(layer_weight_bytes);
    std::uint64_t total_kv = 0;
    if (kv_bytes_per_layer != 0 &&
        layer_weight_bytes.size() >
            std::numeric_limits<std::uint64_t>::max() / kv_bytes_per_layer) {
        return infeasible(ParallelismStrategy::pipeline, "KV byte count overflows");
    }
    total_kv =
        kv_bytes_per_layer * static_cast<std::uint64_t>(layer_weight_bytes.size());
    std::uint64_t total_required = 0;
    if (!checked_add(total_weights, total_kv, total_required)) {
        return infeasible(ParallelismStrategy::pipeline,
                          "model byte count overflows");
    }
    const std::uint64_t total_usable =
        std::accumulate(budgets.begin(), budgets.end(), std::uint64_t{0},
                        [](std::uint64_t value, const GpuDeviceBudget& budget) {
                            return value + budget.usable_bytes;
                        });
    if (total_required == 0) {
        MultiGpuPlan plan;
        plan.feasible = true;
        plan.strategy = ParallelismStrategy::pipeline;
        plan.devices = budgets;
        plan.layer_device.assign(layer_weight_bytes.size(), 0);
        plan.reason = "zero-byte model";
        return plan;
    }
    if (total_usable < total_required) {
        return infeasible(ParallelismStrategy::pipeline,
                          "insufficient aggregate Vulkan memory");
    }

    MultiGpuPlan plan;
    plan.strategy = ParallelismStrategy::pipeline;
    plan.devices = budgets;
    plan.total_weight_bytes = total_weights;
    plan.total_kv_bytes = total_kv;
    plan.layer_device.assign(layer_weight_bytes.size(), -1);

    std::size_t device_index = 0;
    std::uint64_t device_target =
        proportional_target(total_required, budgets[0].usable_bytes,
                            total_usable);
    for (std::size_t layer = 0; layer < layer_weight_bytes.size(); ++layer) {
        std::uint64_t need = 0;
        if (!checked_add(layer_weight_bytes[layer], kv_bytes_per_layer, need)) {
            return infeasible(ParallelismStrategy::pipeline,
                              "layer byte count overflows");
        }
        // Advance to a device that can hold this layer. Prefer the current
        // device until its proportional target is reached.
        while (true) {
            auto& budget = plan.devices[device_index];
            std::uint64_t projected = 0;
            const bool fits = checked_add(budget.assigned_bytes, need,
                                          projected) &&
                              projected <= budget.usable_bytes;
            const bool under_target =
                budget.assigned_bytes == 0 ||
                (checked_add(budget.assigned_bytes, need, projected) &&
                 projected <= device_target);
            if (fits && (under_target || device_index + 1 == plan.devices.size())) {
                budget.assigned_bytes = projected;
                plan.layer_device[layer] = static_cast<std::int32_t>(device_index);
                break;
            }
            if (device_index + 1 >= plan.devices.size()) {
                return infeasible(ParallelismStrategy::pipeline,
                                  "layer " + std::to_string(layer) +
                                      " does not fit on any GPU");
            }
            ++device_index;
            device_target = proportional_target(
                total_required, plan.devices[device_index].usable_bytes,
                total_usable);
        }
    }

    plan.feasible = true;
    plan.requires_inter_device_transfer = false;
    std::uint32_t used = 0;
    for (const auto& budget : plan.devices) {
        if (budget.assigned_bytes != 0) {
            ++used;
        }
    }
    plan.requires_inter_device_transfer = used > 1;
    plan.reason = used > 1 ? "contiguous layer split across " +
                                 std::to_string(used) + " GPUs"
                           : "all layers fit on one GPU";
    return plan;
}

MultiGpuPlan plan_tensor_parallelism(
    const std::vector<VulkanDeviceInfo>& devices,
    const std::vector<std::uint64_t>& layer_weight_bytes,
    std::uint64_t kv_bytes_per_layer, std::uint64_t reserve_per_device_bytes)
{
    auto budgets = usable_devices(devices, reserve_per_device_bytes);
    if (budgets.empty()) {
        return infeasible(ParallelismStrategy::tensor,
                          "no Vulkan compute device with usable memory");
    }
    if (layer_weight_bytes.empty()) {
        return infeasible(ParallelismStrategy::tensor, "model has no layers");
    }
    MultiGpuPlan plan;
    plan.strategy = ParallelismStrategy::tensor;
    plan.devices = budgets;
    plan.layer_device.assign(layer_weight_bytes.size(), -1);
    const std::uint64_t shards =
        static_cast<std::uint64_t>(plan.devices.size());
    for (const auto weight : layer_weight_bytes) {
        std::uint64_t per_layer = 0;
        if (!checked_add(weight, kv_bytes_per_layer, per_layer)) {
            return infeasible(ParallelismStrategy::tensor,
                              "layer byte count overflows");
        }
        const std::uint64_t shard = (per_layer + shards - 1) / shards;
        for (auto& budget : plan.devices) {
            std::uint64_t projected = 0;
            if (!checked_add(budget.assigned_bytes, shard, projected) ||
                projected > budget.usable_bytes) {
                return infeasible(ParallelismStrategy::tensor,
                                  "tensor shard does not fit on a GPU");
            }
            budget.assigned_bytes = projected;
        }
        plan.total_weight_bytes += weight;
        plan.total_kv_bytes += kv_bytes_per_layer;
    }
    plan.feasible = true;
    plan.requires_inter_device_transfer = plan.devices.size() > 1;
    plan.reason = "even tensor shards across " +
                  std::to_string(plan.devices.size()) + " GPUs";
    return plan;
}

MultiGpuPlan plan_hybrid(
    const std::vector<VulkanDeviceInfo>& devices,
    const std::vector<std::uint64_t>& layer_weight_bytes,
    std::uint64_t kv_bytes_per_layer, std::uint64_t reserve_per_device_bytes,
    std::uint64_t cpu_available_bytes)
{
    auto pipeline = plan_pipeline_parallelism(
        devices, layer_weight_bytes, kv_bytes_per_layer,
        reserve_per_device_bytes);
    if (pipeline.feasible) {
        pipeline.strategy = ParallelismStrategy::hybrid;
        return pipeline;
    }

    auto budgets = usable_devices(devices, reserve_per_device_bytes);
    if (layer_weight_bytes.empty()) {
        return infeasible(ParallelismStrategy::hybrid, "model has no layers");
    }
    MultiGpuPlan plan;
    plan.strategy = ParallelismStrategy::hybrid;
    plan.devices = budgets;
    plan.layer_device.assign(layer_weight_bytes.size(), -1);
    plan.total_weight_bytes = sum_bytes(layer_weight_bytes);
    plan.total_kv_bytes =
        kv_bytes_per_layer *
        static_cast<std::uint64_t>(layer_weight_bytes.size());
    std::size_t device_index = 0;
    std::size_t first_cpu_layer = layer_weight_bytes.size();
    std::uint64_t cpu_needed = 0;
    for (std::size_t layer = 0; layer < layer_weight_bytes.size(); ++layer) {
        std::uint64_t need = 0;
        if (!checked_add(layer_weight_bytes[layer], kv_bytes_per_layer, need)) {
            return infeasible(ParallelismStrategy::hybrid,
                              "layer byte count overflows");
        }
        bool assigned = false;
        while (device_index < plan.devices.size()) {
            auto& budget = plan.devices[device_index];
            std::uint64_t projected = 0;
            if (checked_add(budget.assigned_bytes, need, projected) &&
                projected <= budget.usable_bytes) {
                budget.assigned_bytes = projected;
                plan.layer_device[layer] =
                    static_cast<std::int32_t>(device_index);
                assigned = true;
                break;
            }
            ++device_index;
        }
        if (!assigned) {
            if (first_cpu_layer == layer_weight_bytes.size()) {
                first_cpu_layer = layer;
            }
            if (!checked_add(cpu_needed, need, cpu_needed)) {
                return infeasible(ParallelismStrategy::hybrid,
                                  "CPU byte count overflows");
            }
        }
    }
    if (cpu_needed > cpu_available_bytes) {
        return infeasible(ParallelismStrategy::hybrid,
                          "model does not fit in GPU + CPU memory");
    }
    plan.feasible = true;
    plan.requires_inter_device_transfer =
        first_cpu_layer < layer_weight_bytes.size() &&
        first_cpu_layer != 0;
    plan.reason =
        first_cpu_layer == 0
            ? "CPU-only plan"
            : std::to_string(first_cpu_layer) + " layer(s) on GPU, " +
                  std::to_string(layer_weight_bytes.size() - first_cpu_layer) +
                  " on CPU";
    return plan;
}

std::string describe_plan(const MultiGpuPlan& plan)
{
    std::ostringstream out;
    out << "feasible=" << (plan.feasible ? "yes" : "no")
        << " execution_available=" << (plan.execution_available ? "yes" : "no")
        << " strategy=" << to_string(plan.strategy)
        << " layers=" << plan.layer_device.size()
        << " weight_bytes=" << plan.total_weight_bytes
        << " kv_bytes=" << plan.total_kv_bytes
        << " inter_device_transfer="
        << (plan.requires_inter_device_transfer ? "yes" : "no")
        << " reason=" << plan.reason;
    for (std::size_t i = 0; i < plan.devices.size(); ++i) {
        out << " device" << i << "=" << plan.devices[i].device.name
            << ":" << plan.devices[i].assigned_bytes << "/"
            << plan.devices[i].usable_bytes;
    }
    return out.str();
}

} // namespace nexus::runtime
