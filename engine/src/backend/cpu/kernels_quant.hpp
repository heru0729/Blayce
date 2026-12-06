#pragma once

#include "nexus/runtime/dtype.h"

#include <cstddef>

namespace nexus::runtime::detail::cpu {

// Dot product of a quantized weight row (K is block aligned; 32 or 256
// elements per block) with an F32 activation vector. The row remains in its
// quantized block storage; decoding is done one block at a time. Throws on
// corrupt block scales.
float dot_quant_row_scalar(DType dtype, const void* row, const float* x,
                           std::size_t k);
float dot_quant_row_avx2(DType dtype, const void* row, const float* x,
                         std::size_t k,
                         const float* activation_sums = nullptr);

// Computes the dot product of one quantized weight row with `rows` consecutive
// F32 activation rows (x is [rows, k], contiguous). Decoding of the weight block
// and its scales happens once per row group, which is the prefill fast path.
// `out` must have room for `rows` floats.
void dot_quant_row_multi_scalar(DType dtype, const void* row, const float* x,
                                std::size_t k, std::size_t rows, float* out);
// `activation_sums`, when non-null, holds the sum of each 32-element activation
// sub-block as [rows, k/32]. Q4_K/Q5_K need that sum for their min term; passing
// it avoids recomputing it for every output column.
void dot_quant_row_multi_avx2(DType dtype, const void* row, const float* x,
                              std::size_t k, std::size_t rows, float* out,
                              const float* activation_sums = nullptr);

} // namespace nexus::runtime::detail::cpu
