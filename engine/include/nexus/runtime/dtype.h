#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nexus::runtime {

// Storage types supported by the NEXUS Runtime tensor engine. Quantized types
// use the GGML block layout. A quantized tensor's logical element count must be
// divisible by block_size, and its innermost dimension must be block aligned.
enum class DType : std::uint8_t {
    f32 = 0,
    f16,
    bf16,
    q4_0,
    q4_1,
    q5_0,
    q5_1,
    q8_0,
    q8_1,
    q4_k,
    q5_k,
    q6_k,
};

struct DTypeInfo {
    std::string_view name;
    std::size_t block_size; // logical elements per storage block
    std::size_t type_size;  // bytes per storage block
    bool quantized;
};

const DTypeInfo& dtype_info(DType dtype);
std::string_view to_string(DType dtype) noexcept;
std::optional<DType> dtype_from_name(std::string_view name) noexcept;

bool is_quantized(DType dtype) noexcept;

// Throws Error(invalid_argument) when `elements` is not block aligned for a
// quantized dtype, or Error(out_of_range) on overflow.
std::size_t bytes_for_elements(DType dtype, std::size_t elements);

float half_to_float(std::uint16_t bits) noexcept;
std::uint16_t float_to_half(float value) noexcept;
float bfloat16_to_float(std::uint16_t bits) noexcept;
std::uint16_t float_to_bfloat16(float value) noexcept;

// Dequantizes/converts `count` logical elements into float[count]. `count` must
// be block aligned for quantized dtypes. src must point at at least
// bytes_for_elements(dtype, count) readable bytes.
void dequantize_row(DType dtype, const void* src, float* dst, std::size_t count);

} // namespace nexus::runtime
