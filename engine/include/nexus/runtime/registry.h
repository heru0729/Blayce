#pragma once

#include "nexus/runtime/dtype.h"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace nexus::runtime {

// Explicit capability registry. It is the single source of truth for what the
// current build can actually load, convert, and (in later phases) execute.
struct QuantizationSupport {
    std::uint32_t ggml_type = 0;
    DType dtype = DType::f32;
    std::string_view name;
    bool dequantize = false;
    bool native_compute = false; // usable directly by CPU/GPU kernels
    std::string_view notes;
};

const std::vector<QuantizationSupport>& quantization_registry();
const QuantizationSupport* find_quantization(std::uint32_t ggml_type) noexcept;
const QuantizationSupport* find_quantization(DType dtype) noexcept;

std::optional<DType> dtype_from_ggml(std::uint32_t ggml_type) noexcept;

// Returns a known GGML type name, or "unknown" for unrecognised values.
std::string_view ggml_type_name(std::uint32_t ggml_type) noexcept;

struct ArchitectureSupport {
    std::string_view name;
    bool inspectable = true;       // GGUF metadata/tensors can be read
    bool inference_implemented = false;
    std::string_view notes;
};

const std::vector<ArchitectureSupport>& architecture_registry();
const ArchitectureSupport* find_architecture(std::string_view name) noexcept;
bool architecture_inference_implemented(std::string_view name) noexcept;

} // namespace nexus::runtime
