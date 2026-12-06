#include "kernels_quant.hpp"

#include "tensor/quant_internal.hpp"
#include "nexus/runtime/error.h"

#include <cstddef>
#include <string>

namespace nexus::runtime::detail::cpu {

float dot_quant_row_scalar(DType dtype, const void* row, const float* x,
                           std::size_t k)
{
    if (row == nullptr || x == nullptr) {
        fail(ErrorCode::invalid_argument, "quantized dot received a null pointer");
    }
    if (!direct_quantized_compute(dtype)) {
        fail(ErrorCode::unsupported_quantization,
             "no direct quantized kernel for dtype " + std::string(to_string(dtype)));
    }
    const auto& info = dtype_info(dtype);
    if (k == 0 || k % info.block_size != 0) {
        fail(ErrorCode::invalid_argument,
             "quantized row length must be a positive multiple of its block size");
    }

    const auto* bytes = static_cast<const std::uint8_t*>(row);
    alignas(64) float block_values[256];
    float sum = 0.0F;
    for (std::size_t block = 0; block < k / info.block_size; ++block) {
        decode_block(dtype, bytes + block * info.type_size, block_values);
        const std::size_t offset = block * info.block_size;
        for (std::size_t i = 0; i < info.block_size; ++i) {
            sum += block_values[i] * x[offset + i];
        }
    }
    return sum;
}

void dot_quant_row_multi_scalar(DType dtype, const void* row, const float* x,
                                std::size_t k, std::size_t rows, float* out)
{
    if (rows == 0) {
        return;
    }
    if (out == nullptr) {
        fail(ErrorCode::invalid_argument, "quantized multi-dot received a null output");
    }
    for (std::size_t row_index = 0; row_index < rows; ++row_index) {
        out[row_index] = dot_quant_row_scalar(dtype, row, x + row_index * k, k);
    }
}

} // namespace nexus::runtime::detail::cpu
