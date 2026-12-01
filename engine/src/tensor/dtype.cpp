#include "nexus/runtime/dtype.h"

#include "nexus/runtime/error.h"

#include <array>
#include <cstring>
#include <limits>

namespace nexus::runtime {
namespace {

constexpr std::array<DTypeInfo, 12> kDTypeTable{{
    {"f32", 1, 4, false},
    {"f16", 1, 2, false},
    {"bf16", 1, 2, false},
    {"q4_0", 32, 18, true},
    {"q4_1", 32, 20, true},
    {"q5_0", 32, 22, true},
    {"q5_1", 32, 24, true},
    {"q8_0", 32, 34, true},
    {"q8_1", 32, 36, true},
    {"q4_k", 256, 144, true},
    {"q5_k", 256, 176, true},
    {"q6_k", 256, 210, true},
}};

std::uint32_t float_bits(float value) noexcept
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

float bits_float(std::uint32_t bits) noexcept
{
    float value = 0.0F;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

std::uint16_t f32_bits_to_f16(std::uint32_t f) noexcept
{
    const std::uint32_t sign = (f >> 16U) & 0x8000U;
    const std::uint32_t abs = f & 0x7FFFFFFFU;

    if (abs > 0x7F800000U) {
        return static_cast<std::uint16_t>(sign | 0x7E00U);
    }
    if (abs >= 0x47800000U) {
        return static_cast<std::uint16_t>(sign | 0x7C00U);
    }
    if (abs < 0x33000000U) {
        return static_cast<std::uint16_t>(sign);
    }

    if (abs < 0x38800000U) {
        const std::uint32_t exponent = abs >> 23U;
        std::uint32_t mantissa = (abs & 0x7FFFFFU) | 0x800000U;
        const std::uint32_t shift = 126U - exponent;
        std::uint32_t rounded = mantissa >> shift;
        const std::uint32_t mask = (1U << shift) - 1U;
        const std::uint32_t remainder = mantissa & mask;
        const std::uint32_t halfway = 1U << (shift - 1U);
        if (remainder > halfway || (remainder == halfway && (rounded & 1U) != 0U)) {
            ++rounded;
        }
        return static_cast<std::uint16_t>(sign | rounded);
    }

    const std::uint32_t biased_exponent = ((abs >> 23U) - 112U) << 10U;
    const std::uint32_t mantissa = abs & 0x7FFFFFU;
    std::uint32_t rounded = mantissa >> 13U;
    const std::uint32_t remainder = mantissa & 0x1FFFU;
    if (remainder > 0x1000U || (remainder == 0x1000U && (rounded & 1U) != 0U)) {
        ++rounded;
    }
    std::uint32_t result = sign | biased_exponent | rounded;
    if ((result & 0x7C00U) >= 0x7C00U) {
        result = sign | 0x7C00U;
    }
    return static_cast<std::uint16_t>(result);
}

} // namespace

const DTypeInfo& dtype_info(DType dtype)
{
    const auto index = static_cast<std::size_t>(dtype);
    if (index >= kDTypeTable.size()) {
        fail(ErrorCode::unsupported_dtype,
             "invalid dtype value " + std::to_string(static_cast<unsigned>(dtype)));
    }
    return kDTypeTable[index];
}

std::string_view to_string(DType dtype) noexcept
{
    switch (dtype) {
    case DType::f32: return "f32";
    case DType::f16: return "f16";
    case DType::bf16: return "bf16";
    case DType::q4_0: return "q4_0";
    case DType::q4_1: return "q4_1";
    case DType::q5_0: return "q5_0";
    case DType::q5_1: return "q5_1";
    case DType::q8_0: return "q8_0";
    case DType::q8_1: return "q8_1";
    case DType::q4_k: return "q4_k";
    case DType::q5_k: return "q5_k";
    case DType::q6_k: return "q6_k";
    }
    return "unknown";
}

std::optional<DType> dtype_from_name(std::string_view name) noexcept
{
    for (std::size_t i = 0; i < kDTypeTable.size(); ++i) {
        if (kDTypeTable[i].name == name) {
            return static_cast<DType>(i);
        }
    }
    return std::nullopt;
}

bool is_quantized(DType dtype) noexcept
{
    switch (dtype) {
    case DType::q4_0:
    case DType::q4_1:
    case DType::q5_0:
    case DType::q5_1:
    case DType::q8_0:
    case DType::q8_1:
    case DType::q4_k:
    case DType::q5_k:
    case DType::q6_k:
        return true;
    case DType::f32:
    case DType::f16:
    case DType::bf16:
        return false;
    }
    return false;
}

std::size_t bytes_for_elements(DType dtype, std::size_t elements)
{
    const auto& info = dtype_info(dtype);
    if (elements == 0) {
        return 0;
    }
    if (info.block_size == 0 || info.type_size == 0) {
        fail(ErrorCode::unsupported_dtype, "dtype has no storage layout");
    }
    if (elements % info.block_size != 0) {
        fail(ErrorCode::invalid_argument,
             "element count " + std::to_string(elements) + " is not a multiple of " +
                 std::to_string(info.block_size) + " for dtype " +
                 std::string(info.name));
    }
    const std::size_t blocks = elements / info.block_size;
    if (blocks > std::numeric_limits<std::size_t>::max() / info.type_size) {
        fail(ErrorCode::out_of_range, "tensor storage size overflows size_t");
    }
    return blocks * info.type_size;
}

float half_to_float(std::uint16_t bits) noexcept
{
    const std::uint32_t sign = static_cast<std::uint32_t>(bits & 0x8000U) << 16U;
    const std::uint32_t exponent = (bits >> 10U) & 0x1FU;
    std::uint32_t mantissa = bits & 0x3FFU;

    std::uint32_t result = 0;
    if (exponent == 0) {
        if (mantissa == 0) {
            result = sign;
        } else {
            int shift = -1;
            do {
                ++shift;
                mantissa <<= 1U;
            } while ((mantissa & 0x400U) == 0);
            mantissa &= 0x3FFU;
            const auto unbiased = static_cast<std::uint32_t>(127 - 15 - shift);
            result = sign | (unbiased << 23U) | (mantissa << 13U);
        }
    } else if (exponent == 0x1FU) {
        result = sign | 0x7F800000U | (mantissa << 13U);
    } else {
        result = sign | ((exponent - 15U + 127U) << 23U) | (mantissa << 13U);
    }
    return bits_float(result);
}

std::uint16_t float_to_half(float value) noexcept
{
    return f32_bits_to_f16(float_bits(value));
}

float bfloat16_to_float(std::uint16_t bits) noexcept
{
    return bits_float(static_cast<std::uint32_t>(bits) << 16U);
}

std::uint16_t float_to_bfloat16(float value) noexcept
{
    std::uint32_t bits = float_bits(value);
    if ((bits & 0x7F800000U) == 0x7F800000U && (bits & 0x007FFFFFU) != 0) {
        return static_cast<std::uint16_t>((bits >> 16U) | 0x0040U);
    }
    const std::uint32_t lsb = (bits >> 16U) & 1U;
    bits += 0x7FFFU + lsb;
    return static_cast<std::uint16_t>(bits >> 16U);
}

void dequantize_row(DType dtype, const void* src, float* dst, std::size_t count)
{
    if (count == 0) {
        return;
    }
    if (src == nullptr || dst == nullptr) {
        fail(ErrorCode::invalid_argument, "dequantize_row received a null pointer");
    }

    switch (dtype) {
    case DType::f32:
        std::memcpy(dst, src, count * sizeof(float));
        return;
    case DType::f16: {
        // GGUF permits byte-level data offsets; never assume 2-byte alignment.
        const auto* bytes = static_cast<const std::uint8_t*>(src);
        for (std::size_t i = 0; i < count; ++i) {
            std::uint16_t bits = 0;
            std::memcpy(&bits, bytes + i * 2, sizeof(bits));
            dst[i] = half_to_float(bits);
        }
        return;
    }
    case DType::bf16: {
        const auto* bytes = static_cast<const std::uint8_t*>(src);
        for (std::size_t i = 0; i < count; ++i) {
            std::uint16_t bits = 0;
            std::memcpy(&bits, bytes + i * 2, sizeof(bits));
            dst[i] = bfloat16_to_float(bits);
        }
        return;
    }
    default:
        break;
    }

    if (count % dtype_info(dtype).block_size != 0) {
        fail(ErrorCode::invalid_argument,
             "dequantization count is not block aligned for dtype " +
                 std::string(to_string(dtype)));
    }
    // Block decoding lives in quant.cpp to keep the storage-layout switch
    // above independent of the GGML block definitions.
    extern void dequantize_quantized(DType, const void*, float*, std::size_t);
    dequantize_quantized(dtype, src, dst, count);
}

} // namespace nexus::runtime
