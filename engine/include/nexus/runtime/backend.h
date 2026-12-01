#pragma once

#include "nexus/runtime/dtype.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace nexus::runtime {

enum class BackendKind {
    cpu,
    vulkan,
    hybrid,
};

std::string_view to_string(BackendKind kind) noexcept;

struct DeviceInfo {
    BackendKind kind = BackendKind::cpu;
    std::string name;
    std::string driver;
    std::uint64_t memory_bytes = 0;
    bool available = false;
    std::string details;
};

// Common backend interface. NEXUS Runtime 0.3.0 ships only the CPU backend;
// the Vulkan backend implements the same contract in Phase 4.
class Backend {
public:
    virtual ~Backend() = default;

    virtual BackendKind kind() const noexcept = 0;
    virtual const DeviceInfo& info() const noexcept = 0;
    virtual bool supports(DType dtype) const noexcept = 0;
};

} // namespace nexus::runtime
