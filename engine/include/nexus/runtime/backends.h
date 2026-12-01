#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nexus::runtime {

enum class InferenceBackendKind {
    cpu = 0,
    vulkan,
    cuda,
    hip,
    intel_gpu,
};

struct BackendInfo {
    InferenceBackendKind kind = InferenceBackendKind::cpu;
    std::string name;
    bool compiled = false;
    bool available = false;
    std::uint32_t device_count = 0;
    std::string reason;
};

std::string_view to_string(InferenceBackendKind kind) noexcept;

// Enumerates every backend this build knows about. Unavailable backends are
// reported with a reason; they are never presented as usable.
std::vector<BackendInfo> enumerate_backends();

bool vulkan_backend_compiled() noexcept;

} // namespace nexus::runtime
