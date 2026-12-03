#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nexus::shared {

struct HardwareProfile {
    std::uint32_t logical_cores = 0;
    std::uint64_t ram_bytes = 0;
    std::uint64_t vram_bytes = 0;
};

struct ModelFootprint {
    std::uint64_t weights_bytes = 0;
    std::uint64_t kv_bytes_per_token = 0;
    std::uint32_t context_length = 0;
    std::uint32_t layer_count = 0;
};

struct HardwarePlan {
    std::size_t threads = 0;
    std::uint32_t context_length = 0;
    std::string backend = "auto";
    std::uint32_t gpu_layers = 0;
    std::uint64_t estimated_ram_bytes = 0;
    std::uint64_t estimated_vram_bytes = 0;
    bool fits = true;
    bool threads_manual = false;
    bool context_manual = false;
    bool backend_manual = false;
    bool gpu_layers_manual = false;
    std::vector<std::string> notes;
};

// Estimates a safe starting configuration. Manual values are preserved and
// never silently replaced. All memory figures are estimates unless the caller
// passes measured values; the result is not a performance guarantee.
HardwarePlan plan_hardware(const HardwareProfile& hardware,
                           const ModelFootprint& model,
                           std::size_t requested_threads = 0,
                           std::uint32_t requested_context = 0,
                           const std::string& requested_backend = "auto",
                           std::uint32_t requested_gpu_layers = 0);

} // namespace nexus::shared
