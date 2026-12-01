#pragma once

#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

namespace nexus::runtime::detail {

#pragma pack(push, 1)
struct BlockQ4_0 {
    std::uint16_t d;
    std::uint8_t qs[16];
};

struct BlockQ4_1 {
    std::uint16_t d;
    std::uint16_t m;
    std::uint8_t qs[16];
};

struct BlockQ5_0 {
    std::uint16_t d;
    std::uint8_t qh[4];
    std::uint8_t qs[16];
};

struct BlockQ5_1 {
    std::uint16_t d;
    std::uint16_t m;
    std::uint8_t qh[4];
    std::uint8_t qs[16];
};

struct BlockQ8_0 {
    std::uint16_t d;
    std::int8_t qs[32];
};

struct BlockQ8_1 {
    std::uint16_t d;
    std::uint16_t s;
    std::int8_t qs[32];
};

struct BlockQ4_K {
    std::uint16_t d;
    std::uint16_t dmin;
    std::uint8_t scales[12];
    std::uint8_t qs[128];
};

struct BlockQ5_K {
    std::uint16_t d;
    std::uint16_t dmin;
    std::uint8_t scales[12];
    std::uint8_t qh[32];
    std::uint8_t qs[128];
};

struct BlockQ6_K {
    std::uint8_t ql[128];
    std::uint8_t qh[64];
    std::int8_t scales[16];
    std::uint16_t d;
};
#pragma pack(pop)

static_assert(sizeof(BlockQ4_0) == 18);
static_assert(sizeof(BlockQ4_1) == 20);
static_assert(sizeof(BlockQ5_0) == 22);
static_assert(sizeof(BlockQ5_1) == 24);
static_assert(sizeof(BlockQ8_0) == 34);
static_assert(sizeof(BlockQ8_1) == 36);
static_assert(sizeof(BlockQ4_K) == 144);
static_assert(sizeof(BlockQ5_K) == 176);
static_assert(sizeof(BlockQ6_K) == 210);

inline void get_scale_min_k4(int index, const std::uint8_t* scales,
                             std::uint8_t& scale, std::uint8_t& minimum) noexcept
{
    if (index < 4) {
        scale = scales[index] & 63U;
        minimum = scales[index + 4] & 63U;
    } else {
        scale = static_cast<std::uint8_t>(
            (scales[index + 4] & 0x0FU) |
            ((scales[index - 4] >> 6U) << 4U));
        minimum = static_cast<std::uint8_t>(
            (scales[index + 4] >> 4U) |
            ((scales[index] >> 6U) << 4U));
    }
}

inline float checked_quant_scale(std::uint16_t bits, const char* type)
{
    const float value = half_to_float(bits);
    if (!std::isfinite(value)) {
        fail(ErrorCode::malformed_file,
             std::string("non-finite quantization scale for ") + type);
    }
    return value;
}

// Decodes one 32-element block. This is the single source of truth shared by
// the conversion path and the direct quantized CPU kernels.
inline void decode_block(DType dtype, const void* src, float* dst)
{
    if (src == nullptr || dst == nullptr) {
        fail(ErrorCode::invalid_argument, "decode_block received a null pointer");
    }
    switch (dtype) {
    case DType::q4_0: {
        BlockQ4_0 block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q4_0");
        for (std::size_t i = 0; i < 16; ++i) {
            const std::uint8_t byte = block.qs[i];
            dst[i] = d * static_cast<float>(static_cast<int>(byte & 0x0FU) - 8);
            dst[i + 16] =
                d * static_cast<float>(static_cast<int>(byte >> 4U) - 8);
        }
        return;
    }
    case DType::q4_1: {
        BlockQ4_1 block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q4_1");
        const float m = checked_quant_scale(block.m, "q4_1");
        for (std::size_t i = 0; i < 16; ++i) {
            const std::uint8_t byte = block.qs[i];
            dst[i] = d * static_cast<float>(byte & 0x0FU) + m;
            dst[i + 16] = d * static_cast<float>(byte >> 4U) + m;
        }
        return;
    }
    case DType::q5_0: {
        BlockQ5_0 block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q5_0");
        std::uint32_t qh = 0;
        std::memcpy(&qh, block.qh, sizeof(qh));
        for (std::size_t i = 0; i < 16; ++i) {
            const std::uint8_t byte = block.qs[i];
            const int low = static_cast<int>((byte & 0x0FU) |
                                             (((qh >> i) & 1U) << 4U)) -
                            16;
            const int high = static_cast<int>((byte >> 4U) |
                                              (((qh >> (i + 16U)) & 1U) << 4U)) -
                             16;
            dst[i] = d * static_cast<float>(low);
            dst[i + 16] = d * static_cast<float>(high);
        }
        return;
    }
    case DType::q5_1: {
        BlockQ5_1 block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q5_1");
        const float m = checked_quant_scale(block.m, "q5_1");
        std::uint32_t qh = 0;
        std::memcpy(&qh, block.qh, sizeof(qh));
        for (std::size_t i = 0; i < 16; ++i) {
            const std::uint8_t byte = block.qs[i];
            const int low = static_cast<int>((byte & 0x0FU) |
                                             (((qh >> i) & 1U) << 4U));
            const int high = static_cast<int>((byte >> 4U) |
                                              (((qh >> (i + 16U)) & 1U) << 4U));
            dst[i] = d * static_cast<float>(low) + m;
            dst[i + 16] = d * static_cast<float>(high) + m;
        }
        return;
    }
    case DType::q8_0: {
        BlockQ8_0 block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q8_0");
        for (std::size_t i = 0; i < 32; ++i) {
            dst[i] = d * static_cast<float>(block.qs[i]);
        }
        return;
    }
    case DType::q8_1: {
        BlockQ8_1 block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q8_1");
        for (std::size_t i = 0; i < 32; ++i) {
            dst[i] = d * static_cast<float>(block.qs[i]);
        }
        return;
    }
    case DType::q4_k: {
        BlockQ4_K block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q4_k");
        const float dmin = checked_quant_scale(block.dmin, "q4_k");
        const std::uint8_t* q = block.qs;
        int is = 0;
        for (std::size_t j = 0; j < 256; j += 64) {
            std::uint8_t sc1 = 0;
            std::uint8_t m1 = 0;
            std::uint8_t sc2 = 0;
            std::uint8_t m2 = 0;
            get_scale_min_k4(is, block.scales, sc1, m1);
            get_scale_min_k4(is + 1, block.scales, sc2, m2);
            const float d1 = d * static_cast<float>(sc1);
            const float min1 = dmin * static_cast<float>(m1);
            const float d2 = d * static_cast<float>(sc2);
            const float min2 = dmin * static_cast<float>(m2);
            for (std::size_t l = 0; l < 32; ++l) {
                dst[j + l] = d1 * static_cast<float>(q[l] & 0x0FU) - min1;
                dst[j + l + 32] =
                    d2 * static_cast<float>(q[l] >> 4U) - min2;
            }
            q += 32;
            is += 2;
        }
        return;
    }
    case DType::q5_k: {
        BlockQ5_K block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q5_k");
        const float dmin = checked_quant_scale(block.dmin, "q5_k");
        const std::uint8_t* ql = block.qs;
        const std::uint8_t* qh = block.qh;
        int is = 0;
        std::uint8_t u1 = 1;
        std::uint8_t u2 = 2;
        for (std::size_t j = 0; j < 256; j += 64) {
            std::uint8_t sc1 = 0;
            std::uint8_t m1 = 0;
            std::uint8_t sc2 = 0;
            std::uint8_t m2 = 0;
            get_scale_min_k4(is, block.scales, sc1, m1);
            get_scale_min_k4(is + 1, block.scales, sc2, m2);
            const float d1 = d * static_cast<float>(sc1);
            const float min1 = dmin * static_cast<float>(m1);
            const float d2 = d * static_cast<float>(sc2);
            const float min2 = dmin * static_cast<float>(m2);
            for (std::size_t l = 0; l < 32; ++l) {
                const int low = static_cast<int>(ql[l] & 0x0FU) +
                                ((qh[l] & u1) != 0 ? 16 : 0);
                const int high = static_cast<int>(ql[l] >> 4U) +
                                 ((qh[l] & u2) != 0 ? 16 : 0);
                dst[j + l] = d1 * static_cast<float>(low) - min1;
                dst[j + l + 32] = d2 * static_cast<float>(high) - min2;
            }
            ql += 32;
            is += 2;
            u1 = static_cast<std::uint8_t>(u1 << 2U);
            u2 = static_cast<std::uint8_t>(u2 << 2U);
        }
        return;
    }
    case DType::q6_k: {
        BlockQ6_K block{};
        std::memcpy(&block, src, sizeof(block));
        const float d = checked_quant_scale(block.d, "q6_k");
        for (std::size_t n = 0; n < 256; n += 128) {
            const std::uint8_t* ql = block.ql + n / 2;
            const std::uint8_t* qh = block.qh + n / 4;
            const std::int8_t* sc = block.scales + n / 16;
            for (std::size_t l = 0; l < 32; ++l) {
                const int is = static_cast<int>(l / 16);
                const int q1 = static_cast<int>((ql[l] & 0x0FU) |
                                                (((qh[l] >> 0U) & 3U) << 4U)) -
                               32;
                const int q2 = static_cast<int>((ql[l + 32] & 0x0FU) |
                                                (((qh[l] >> 2U) & 3U) << 4U)) -
                               32;
                const int q3 = static_cast<int>((ql[l] >> 4U) |
                                                (((qh[l] >> 4U) & 3U) << 4U)) -
                               32;
                const int q4 = static_cast<int>((ql[l + 32] >> 4U) |
                                                (((qh[l] >> 6U) & 3U) << 4U)) -
                               32;
                dst[n + l] = d * static_cast<float>(sc[is]) *
                             static_cast<float>(q1);
                dst[n + l + 32] = d * static_cast<float>(sc[is + 2]) *
                                  static_cast<float>(q2);
                dst[n + l + 64] = d * static_cast<float>(sc[is + 4]) *
                                  static_cast<float>(q3);
                dst[n + l + 96] = d * static_cast<float>(sc[is + 6]) *
                                  static_cast<float>(q4);
            }
        }
        return;
    }
    default:
        fail(ErrorCode::unsupported_dtype,
             "decode_block called for non-block dtype " +
                 std::string(to_string(dtype)));
    }
}

inline bool direct_quantized_compute(DType dtype) noexcept
{
    switch (dtype) {
    case DType::q4_0:
    case DType::q4_1:
    case DType::q5_0:
    case DType::q5_1:
    case DType::q8_0:
    case DType::q4_k:
    case DType::q5_k:
    case DType::q6_k:
        return true;
    default:
        return false;
    }
}

} // namespace nexus::runtime::detail
