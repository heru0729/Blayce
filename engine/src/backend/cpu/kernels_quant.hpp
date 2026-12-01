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
                         std::size_t k);

} // namespace nexus::runtime::detail::cpu
