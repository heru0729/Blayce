#include "nexus/runtime/backends.h"

#include "nexus/runtime/cpu.h"
#include "nexus/runtime/vulkan.h"

#include <string>

namespace nexus::runtime {

std::string_view to_string(InferenceBackendKind kind) noexcept
{
    switch (kind) {
    case InferenceBackendKind::cpu: return "cpu";
    case InferenceBackendKind::vulkan: return "vulkan";
    case InferenceBackendKind::cuda: return "cuda";
    case InferenceBackendKind::hip: return "hip";
    case InferenceBackendKind::intel_gpu: return "intel_gpu";
    }
    return "unknown";
}

std::vector<BackendInfo> enumerate_backends()
{
    std::vector<BackendInfo> result;

    const CpuInfo cpu = CpuInfo::query();
    BackendInfo cpu_info;
    cpu_info.kind = InferenceBackendKind::cpu;
    cpu_info.name = "NEXUS CPU Backend";
    cpu_info.compiled = true;
    cpu_info.available = true;
    cpu_info.device_count = 1;
    cpu_info.reason = cpu.brand + " | " + cpu.features.to_string() +
                      " | runtime dispatch: " +
                      (cpu.features.avx2 && cpu.features.fma ? "AVX2/FMA"
                                                             : "scalar/SSE");
    result.push_back(std::move(cpu_info));

    BackendInfo vulkan;
    vulkan.kind = InferenceBackendKind::vulkan;
    vulkan.name = "Vulkan Compute";
    vulkan.compiled = vulkan_backend_compiled();
    if (vulkan.compiled) {
        const auto devices = enumerate_vulkan_devices();
        for (const auto& device : devices) {
            if (device.available) {
                ++vulkan.device_count;
                if (vulkan.reason.empty()) {
                    vulkan.reason = device.name + " | " + device.driver;
                }
            } else if (vulkan.reason.empty()) {
                vulkan.reason = device.error;
            }
        }
        vulkan.available = vulkan.device_count != 0;
        if (vulkan.reason.empty()) {
            vulkan.reason = vulkan.available ? "Vulkan device available"
                                             : "no Vulkan compute device";
        }
    } else {
        vulkan.reason = "Vulkan support was not enabled in this build";
    }
    result.push_back(std::move(vulkan));

    BackendInfo cuda;
    cuda.kind = InferenceBackendKind::cuda;
    cuda.name = "CUDA";
    cuda.reason =
        "Not built in this distribution; requires an NVIDIA GPU and a validated "
        "CUDA toolchain";
    result.push_back(std::move(cuda));

    BackendInfo hip;
    hip.kind = InferenceBackendKind::hip;
    hip.name = "HIP";
    hip.reason =
        "Not built in this distribution; requires a validated ROCm/HIP "
        "toolchain and AMD GPU";
    result.push_back(std::move(hip));

    BackendInfo intel;
    intel.kind = InferenceBackendKind::intel_gpu;
    intel.name = "Intel GPU";
    intel.reason =
        "No validated Intel GPU backend in this build; Vulkan can be reported "
        "separately when an Intel Vulkan device is present";
    result.push_back(std::move(intel));

    return result;
}

} // namespace nexus::runtime
