#include "nexus/runtime/dtype.h"

#include "quant_internal.hpp"
#include "nexus/runtime/error.h"

#include <cstdint>
#include <string>

namespace nexus::runtime {

// Called by dequantize_row for block-quantized dtypes.
void dequantize_quantized(DType dtype, const void* src, float* dst, std::size_t count)
{
    const auto& info = dtype_info(dtype);
    if (info.block_size == 0 ||
        (!detail::direct_quantized_compute(dtype) && dtype != DType::q8_1)) {
        fail(ErrorCode::unsupported_dtype,
             "no block decoder for dtype " + std::string(to_string(dtype)));
    }
    if (count % info.block_size != 0) {
        fail(ErrorCode::invalid_argument,
             "dequantize count is not block aligned for dtype " +
                 std::string(to_string(dtype)));
    }
    const auto* bytes = static_cast<const std::uint8_t*>(src);
    for (std::size_t block = 0; block < count / info.block_size; ++block) {
        detail::decode_block(dtype, bytes + block * info.type_size,
                            dst + block * info.block_size);
    }
}

} // namespace nexus::runtime
