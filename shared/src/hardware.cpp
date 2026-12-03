#include "nexus/shared/hardware.h"

#include <algorithm>
#include <sstream>

namespace nexus::shared {
namespace {

constexpr std::uint64_t giB = 1024ULL * 1024ULL * 1024ULL;

std::uint64_t saturating_add(std::uint64_t left, std::uint64_t right)
{
    if (left > UINT64_MAX - right) {
        return UINT64_MAX;
    }
    return left + right;
}

std::uint64_t saturating_mul(std::uint64_t left, std::uint64_t right)
{
    if (left != 0 && right > UINT64_MAX / left) {
        return UINT64_MAX;
    }
    return left * right;
}

} // namespace

HardwarePlan plan_hardware(const HardwareProfile& hardware,
                           const ModelFootprint& model,
                           std::size_t requested_threads,
                           std::uint32_t requested_context,
                           const std::string& requested_backend,
                           std::uint32_t requested_gpu_layers)
{
    HardwarePlan plan;
    plan.threads_manual = requested_threads != 0;
    plan.context_manual = requested_context != 0;
    plan.backend_manual = requested_backend != "auto";
    plan.gpu_layers_manual = requested_gpu_layers != 0;

    if (plan.threads_manual) {
        plan.threads = requested_threads;
        plan.notes.push_back("manual threads preserved");
    } else {
        const std::uint32_t cores =
            std::max<std::uint32_t>(1, hardware.logical_cores);
        plan.threads = std::min<std::size_t>(
            32, std::max<std::size_t>(1, cores > 1 ? cores - 1 : 1));
        plan.notes.push_back("threads auto-selected (one core left free)");
    }

    const std::uint64_t memory_total =
        saturating_add(hardware.ram_bytes, hardware.vram_bytes);
    const std::uint64_t weights = model.weights_bytes;
    const bool weights_fit = weights <= memory_total;
    const std::uint64_t workspace = giB;
    std::uint64_t available = 0;
    if (memory_total > saturating_add(weights, workspace)) {
        available = memory_total - weights - workspace;
    }
    const std::uint64_t max_context_by_memory =
        model.kv_bytes_per_token == 0
            ? model.context_length
            : available / model.kv_bytes_per_token;

    const std::uint32_t model_context =
        model.context_length == 0 ? 2048U : model.context_length;
    if (plan.context_manual) {
        plan.context_length = requested_context;
        plan.notes.push_back("manual context preserved");
    } else {
        plan.context_length = static_cast<std::uint32_t>(std::min<std::uint64_t>(
            model_context, max_context_by_memory));
        if (plan.context_length < 128) {
            plan.context_length = 128;
        }
        plan.notes.push_back("context fitted to estimated RAM/VRAM");
    }

    if (plan.backend_manual) {
        plan.backend = requested_backend;
        plan.notes.push_back("manual backend preserved");
    } else if (hardware.vram_bytes >= weights && weights != 0) {
        plan.backend = "vulkan";
        plan.notes.push_back("Vulkan preferred: weights fit in VRAM");
    } else {
        plan.backend = "cpu";
        plan.notes.push_back("CPU selected: weights do not fit in VRAM");
    }

    if (plan.gpu_layers_manual) {
        plan.gpu_layers = requested_gpu_layers;
        plan.notes.push_back("manual GPU layer count preserved");
    } else if (plan.backend == "vulkan" && model.layer_count != 0 &&
               weights != 0) {
        const std::uint64_t ratio =
            std::min<std::uint64_t>(
                model.layer_count,
                (hardware.vram_bytes * model.layer_count) / weights);
        plan.gpu_layers = static_cast<std::uint32_t>(ratio);
        if (plan.gpu_layers == 0) {
            plan.gpu_layers = 1;
        }
    } else {
        plan.gpu_layers = 0;
    }

    const std::uint64_t kv_bytes = saturating_mul(
        plan.context_length, model.kv_bytes_per_token);
    plan.estimated_ram_bytes = saturating_add(weights, kv_bytes);
    plan.estimated_vram_bytes =
        model.layer_count == 0 || weights == 0
            ? 0
            : saturating_mul(
                  weights, plan.gpu_layers) /
                  model.layer_count;
    plan.fits = weights_fit &&
                saturating_add(plan.estimated_ram_bytes, workspace) <=
                    saturating_add(hardware.ram_bytes,
                                   hardware.vram_bytes);
    if (!plan.fits) {
        plan.notes.push_back(
            "estimated weights/KV exceed detected RAM+VRAM");
    }
    if (plan.context_manual && plan.context_length > max_context_by_memory &&
        model.kv_bytes_per_token != 0) {
        plan.notes.push_back(
            "manual context may exceed estimated memory headroom");
    }
    return plan;
}

} // namespace nexus::shared
