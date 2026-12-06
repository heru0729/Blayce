#include "kernels_quant.hpp"

#include "tensor/quant_internal.hpp"
#include "nexus/runtime/error.h"

#include <immintrin.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nexus::runtime::detail::cpu {
namespace {

inline float hsum256(__m256 value) noexcept
{
    __m128 low = _mm256_castps256_ps128(value);
    __m128 high = _mm256_extractf128_ps(value, 1);
    low = _mm_add_ps(low, high);
    __m128 shuffled = _mm_movehl_ps(low, low);
    low = _mm_add_ps(low, shuffled);
    shuffled = _mm_shuffle_ps(low, low, 1);
    low = _mm_add_ss(low, shuffled);
    return _mm_cvtss_f32(low);
}

inline float dot16_i8_f32_avx2(__m128i bytes, const float* x,
                                int subtract) noexcept
{
    __m256 acc0 = _mm256_setzero_ps();
    __m256 acc1 = _mm256_setzero_ps();
    const __m256i bias = _mm256_set1_epi32(subtract);
    __m256i low = _mm256_cvtepi8_epi32(bytes);
    __m256i high = _mm256_cvtepi8_epi32(_mm_srli_si128(bytes, 8));
    if (subtract != 0) {
        low = _mm256_sub_epi32(low, bias);
        high = _mm256_sub_epi32(high, bias);
    }
    acc0 = _mm256_fmadd_ps(_mm256_cvtepi32_ps(low), _mm256_loadu_ps(x), acc0);
    acc1 = _mm256_fmadd_ps(_mm256_cvtepi32_ps(high), _mm256_loadu_ps(x + 8), acc1);
    return hsum256(_mm256_add_ps(acc0, acc1));
}

const std::array<std::uint64_t, 256>& q5_high_bit_table() noexcept
{
    static const std::array<std::uint64_t, 256> table = [] {
        std::array<std::uint64_t, 256> values{};
        for (std::size_t byte = 0; byte < 256; ++byte) {
            for (std::size_t bit = 0; bit < 8; ++bit) {
                if ((byte & (1ULL << bit)) != 0) {
                    values[byte] |= 0x10ULL << (8 * bit);
                }
            }
        }
        return values;
    }();
    return table;
}

inline __m128i q5_high_bit_mask(std::uint32_t qh, std::size_t group) noexcept
{
    const auto& table = q5_high_bit_table();
    const std::uint32_t low_index = (qh >> (group * 16U)) & 0xFFU;
    const std::uint32_t high_index = (qh >> (group * 16U + 8U)) & 0xFFU;
    return _mm_set_epi64x(static_cast<long long>(table[high_index]),
                          static_cast<long long>(table[low_index]));
}

inline float sum_f32_avx2(const float* x, std::size_t count) noexcept
{
    __m256 acc = _mm256_setzero_ps();
    std::size_t i = 0;
    for (; i + 8 <= count; i += 8) {
        acc = _mm256_add_ps(acc, _mm256_loadu_ps(x + i));
    }
    float sum = hsum256(acc);
    for (; i < count; ++i) {
        sum += x[i];
    }
    return sum;
}

inline __m256 int8x8_to_f32(const std::int8_t* values) noexcept
{
    const __m128i raw = _mm_loadl_epi64(
        reinterpret_cast<const __m128i*>(values));
    return _mm256_cvtepi32_ps(_mm256_cvtepi8_epi32(raw));
}

// One pass over 32 activations computes both the quantized dot and their sum.
// Sharing the converted weight vectors and the activation loads across rows is
// what makes the prefill path faster than per-row dot calls.
inline void dot32_sum32_avx2(const float* x, __m256 w0, __m256 w1,
                             __m256 w2, __m256 w3, float& dot,
                             float& sum) noexcept
{
    const __m256 x0 = _mm256_loadu_ps(x);
    const __m256 x1 = _mm256_loadu_ps(x + 8);
    const __m256 x2 = _mm256_loadu_ps(x + 16);
    const __m256 x3 = _mm256_loadu_ps(x + 24);
    __m256 acc = _mm256_mul_ps(w0, x0);
    acc = _mm256_fmadd_ps(w1, x1, acc);
    acc = _mm256_fmadd_ps(w2, x2, acc);
    acc = _mm256_fmadd_ps(w3, x3, acc);
    const __m256 total = _mm256_add_ps(_mm256_add_ps(x0, x1),
                                       _mm256_add_ps(x2, x3));
    dot = hsum256(acc);
    sum = hsum256(total);
}

inline void dot32_avx2(const float* x, __m256 w0, __m256 w1,
                       __m256 w2, __m256 w3, float& dot) noexcept
{
    __m256 acc = _mm256_mul_ps(w0, _mm256_loadu_ps(x));
    acc = _mm256_fmadd_ps(w1, _mm256_loadu_ps(x + 8), acc);
    acc = _mm256_fmadd_ps(w2, _mm256_loadu_ps(x + 16), acc);
    acc = _mm256_fmadd_ps(w3, _mm256_loadu_ps(x + 24), acc);
    dot = hsum256(acc);
}

inline void dot16_avx2(const float* x, __m256 w0, __m256 w1,
                       float& dot) noexcept
{
    __m256 acc = _mm256_mul_ps(w0, _mm256_loadu_ps(x));
    acc = _mm256_fmadd_ps(w1, _mm256_loadu_ps(x + 8), acc);
    dot = hsum256(acc);
}

// Converts 32 packed int8 quants to four float vectors once.
inline void convert32_int8(const std::int8_t* q, __m256& w0, __m256& w1,
                           __m256& w2, __m256& w3) noexcept
{
    w0 = int8x8_to_f32(q);
    w1 = int8x8_to_f32(q + 8);
    w2 = int8x8_to_f32(q + 16);
    w3 = int8x8_to_f32(q + 24);
}

} // namespace

float dot_quant_row_avx2(DType dtype, const void* row, const float* x,
                         std::size_t k, const float* activation_sums)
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

    if (info.block_size == 256) {
        // K-quants: decode integer quants (no per-element float expansion) and
        // apply scale/min once per 32- or 16-element sub-block.
        alignas(32) std::int8_t q[256];
        float sum = 0.0F;
        for (std::size_t block = 0; block < k / 256; ++block) {
            const auto* src = bytes + block * info.type_size;
            const float* x_block = x + block * 256;
            if (dtype == DType::q4_k) {
                BlockQ4_K values{};
                std::memcpy(&values, src, sizeof(values));
                const float d = checked_quant_scale(values.d, "q4_k");
                const float dmin = checked_quant_scale(values.dmin, "q4_k");
                for (std::size_t group = 0; group < 4; ++group) {
                    const std::uint8_t* qs = values.qs + group * 32;
                    for (std::size_t l = 0; l < 32; ++l) {
                        q[group * 64 + l] =
                            static_cast<std::int8_t>(qs[l] & 0x0FU);
                        q[group * 64 + 32 + l] =
                            static_cast<std::int8_t>(qs[l] >> 4U);
                    }
                }
                for (std::size_t sub = 0; sub < 8; ++sub) {
                    std::uint8_t sc = 0;
                    std::uint8_t m = 0;
                    get_scale_min_k4(static_cast<int>(sub), values.scales, sc, m);
                    const std::int8_t* qs = q + sub * 32;
                    const float* xs = x_block + sub * 32;
                    const float dot = dot16_i8_f32_avx2(
                                          _mm_loadu_si128(
                                              reinterpret_cast<const __m128i*>(qs)),
                                          xs, 0) +
                                      dot16_i8_f32_avx2(
                                          _mm_loadu_si128(
                                              reinterpret_cast<const __m128i*>(qs + 16)),
                                          xs + 16, 0);
                    sum += d * static_cast<float>(sc) * dot -
                           dmin * static_cast<float>(m) *
                               (activation_sums != nullptr
                                    ? activation_sums[block * 8 + sub]
                                    : sum_f32_avx2(xs, 32));
                }
            } else if (dtype == DType::q5_k) {
                BlockQ5_K values{};
                std::memcpy(&values, src, sizeof(values));
                const float d = checked_quant_scale(values.d, "q5_k");
                const float dmin = checked_quant_scale(values.dmin, "q5_k");
                std::uint8_t u1 = 1;
                std::uint8_t u2 = 2;
                for (std::size_t group = 0; group < 4; ++group) {
                    const std::uint8_t* qs = values.qs + group * 32;
                    const std::uint8_t* qh = values.qh;
                    for (std::size_t l = 0; l < 32; ++l) {
                        const int low = static_cast<int>(qs[l] & 0x0FU) +
                                        ((qh[l] & u1) != 0 ? 16 : 0);
                        const int high = static_cast<int>(qs[l] >> 4U) +
                                         ((qh[l] & u2) != 0 ? 16 : 0);
                        q[group * 64 + l] = static_cast<std::int8_t>(low);
                        q[group * 64 + 32 + l] =
                            static_cast<std::int8_t>(high);
                    }
                    u1 = static_cast<std::uint8_t>(u1 << 2U);
                    u2 = static_cast<std::uint8_t>(u2 << 2U);
                }
                for (std::size_t sub = 0; sub < 8; ++sub) {
                    std::uint8_t sc = 0;
                    std::uint8_t m = 0;
                    get_scale_min_k4(static_cast<int>(sub), values.scales, sc, m);
                    const std::int8_t* qs = q + sub * 32;
                    const float* xs = x_block + sub * 32;
                    const float dot = dot16_i8_f32_avx2(
                                          _mm_loadu_si128(
                                              reinterpret_cast<const __m128i*>(qs)),
                                          xs, 0) +
                                      dot16_i8_f32_avx2(
                                          _mm_loadu_si128(
                                              reinterpret_cast<const __m128i*>(qs + 16)),
                                          xs + 16, 0);
                    sum += d * static_cast<float>(sc) * dot -
                           dmin * static_cast<float>(m) *
                               (activation_sums != nullptr
                                    ? activation_sums[block * 8 + sub]
                                    : sum_f32_avx2(xs, 32));
                }
            } else { // q6_k
                BlockQ6_K values{};
                std::memcpy(&values, src, sizeof(values));
                const float d = checked_quant_scale(values.d, "q6_k");
                for (std::size_t n = 0; n < 256; n += 128) {
                    const std::uint8_t* ql = values.ql + n / 2;
                    const std::uint8_t* qh = values.qh + n / 4;
                    for (std::size_t l = 0; l < 32; ++l) {
                        const int q1 =
                            static_cast<int>((ql[l] & 0x0FU) |
                                             (((qh[l] >> 0U) & 3U) << 4U)) -
                            32;
                        const int q2 =
                            static_cast<int>((ql[l + 32] & 0x0FU) |
                                             (((qh[l] >> 2U) & 3U) << 4U)) -
                            32;
                        const int q3 =
                            static_cast<int>((ql[l] >> 4U) |
                                             (((qh[l] >> 4U) & 3U) << 4U)) -
                            32;
                        const int q4 =
                            static_cast<int>((ql[l + 32] >> 4U) |
                                             (((qh[l] >> 6U) & 3U) << 4U)) -
                            32;
                        q[n + l] = static_cast<std::int8_t>(q1);
                        q[n + l + 32] = static_cast<std::int8_t>(q2);
                        q[n + l + 64] = static_cast<std::int8_t>(q3);
                        q[n + l + 96] = static_cast<std::int8_t>(q4);
                    }
                }
                for (std::size_t sub = 0; sub < 16; ++sub) {
                    const std::int8_t* qs = q + sub * 16;
                    const float* xs = x_block + sub * 16;
                    const float dot = dot16_i8_f32_avx2(
                        _mm_loadu_si128(
                            reinterpret_cast<const __m128i*>(qs)),
                        xs, 0);
                    sum += d * static_cast<float>(values.scales[sub]) * dot;
                }
            }
        }
        return sum;
    }

    if (dtype == DType::q8_0) {
        float sum = 0.0F;
        for (std::size_t block = 0; block < k / 32; ++block) {
            BlockQ8_0 values{};
            std::memcpy(&values, bytes + block * info.type_size, sizeof(values));
            const float d = checked_quant_scale(values.d, "q8_0");
            __m256 acc = _mm256_setzero_ps();
            for (std::size_t group = 0; group < 4; ++group) {
                const __m128i raw = _mm_loadl_epi64(
                    reinterpret_cast<const __m128i*>(values.qs + group * 8));
                const __m256i ints = _mm256_cvtepi8_epi32(raw);
                const __m256 floats = _mm256_cvtepi32_ps(ints);
                acc = _mm256_fmadd_ps(
                    floats, _mm256_loadu_ps(x + block * 32 + group * 8), acc);
            }
            sum += hsum256(acc) * d;
        }
        return sum;
    }

    // Q4/Q5: unpack nibbles/high bits with SSE2/AVX2 registers and use an
    // AVX2/FMA dot. No per-element scalar loop or float block expansion.
    const __m128i low_mask = _mm_set1_epi8(0x0F);
    float sum = 0.0F;
    for (std::size_t block = 0; block < k / 32; ++block) {
        const auto* src = bytes + block * info.type_size;
        const float* x_block = x + block * 32;
        float d = 0.0F;
        float m = 0.0F;
        std::uint32_t qh = 0;
        __m128i packed{};
        __m128i low{};
        __m128i high{};
        int subtract = 0;

        if (dtype == DType::q4_0) {
            BlockQ4_0 values{};
            std::memcpy(&values, src, sizeof(values));
            d = checked_quant_scale(values.d, "q4_0");
            packed = _mm_loadu_si128(
                reinterpret_cast<const __m128i*>(values.qs));
            subtract = 8;
        } else if (dtype == DType::q4_1) {
            BlockQ4_1 values{};
            std::memcpy(&values, src, sizeof(values));
            d = checked_quant_scale(values.d, "q4_1");
            m = checked_quant_scale(values.m, "q4_1");
            packed = _mm_loadu_si128(
                reinterpret_cast<const __m128i*>(values.qs));
        } else if (dtype == DType::q5_0) {
            BlockQ5_0 values{};
            std::memcpy(&values, src, sizeof(values));
            d = checked_quant_scale(values.d, "q5_0");
            std::memcpy(&qh, values.qh, sizeof(qh));
            packed = _mm_loadu_si128(
                reinterpret_cast<const __m128i*>(values.qs));
            subtract = 16;
        } else { // q5_1
            BlockQ5_1 values{};
            std::memcpy(&values, src, sizeof(values));
            d = checked_quant_scale(values.d, "q5_1");
            m = checked_quant_scale(values.m, "q5_1");
            std::memcpy(&qh, values.qh, sizeof(qh));
            packed = _mm_loadu_si128(
                reinterpret_cast<const __m128i*>(values.qs));
        }

        low = _mm_and_si128(packed, low_mask);
        high = _mm_and_si128(_mm_srli_epi16(packed, 4), low_mask);
        if (dtype == DType::q5_0 || dtype == DType::q5_1) {
            low = _mm_or_si128(low, q5_high_bit_mask(qh, 0));
            high = _mm_or_si128(high, q5_high_bit_mask(qh, 1));
        }

        const float dot =
            dot16_i8_f32_avx2(low, x_block, subtract) +
            dot16_i8_f32_avx2(high, x_block + 16, subtract);
        if (dtype == DType::q4_0 || dtype == DType::q5_0) {
            sum += d * dot;
        } else {
            sum += d * dot + m * sum_f32_avx2(x_block, 32);
        }
    }
    return sum;
}

void dot_quant_row_multi_avx2(DType dtype, const void* row, const float* x,
                              std::size_t k, std::size_t rows, float* out,
                              const float* activation_sums)
{
    if (row == nullptr || x == nullptr || out == nullptr) {
        fail(ErrorCode::invalid_argument,
             "quantized multi-dot received a null pointer");
    }
    if (!direct_quantized_compute(dtype)) {
        fail(ErrorCode::unsupported_quantization,
             "no direct quantized kernel for dtype " +
                 std::string(to_string(dtype)));
    }
    const auto& info = dtype_info(dtype);
    if (k == 0 || k % info.block_size != 0) {
        fail(ErrorCode::invalid_argument,
             "quantized row length must be a positive multiple of its block size");
    }
    if (rows == 0) {
        return;
    }

    // Q4_K/Q5_K/Q6_K are the prefill hot path. Decode each 256-element block
    // once and reuse it for every activation row. Other formats fall back to
    // the single-row kernel so behavior stays correct without a duplicate
    // implementation.
    if (dtype != DType::q4_k && dtype != DType::q5_k &&
        dtype != DType::q6_k) {
        for (std::size_t row_index = 0; row_index < rows; ++row_index) {
            out[row_index] = dot_quant_row_avx2(
                dtype, row, x + row_index * k, k);
        }
        return;
    }

    const auto* bytes = static_cast<const std::uint8_t*>(row);
    std::fill(out, out + rows, 0.0F);
    alignas(32) std::int8_t q[256];

    // Fastest prefill path for the dominant K-quant formats: scale the decoded
    // weight vectors once per sub-block, accumulate into one vector per row,
    // and horizontally sum once per 256-element block instead of once per
    // 32-element sub-block. Requires precomputed activation sums.
    if ((dtype == DType::q4_k || dtype == DType::q5_k) &&
        activation_sums != nullptr && rows <= 64) {
        const std::size_t subblocks = k / 32;
        alignas(32) __m256 accum[64][4];
        float min_total[64];
        for (std::size_t block = 0; block < k / 256; ++block) {
            const auto* src = bytes + block * info.type_size;
            const std::size_t block_offset = block * 256;
            for (std::size_t row_index = 0; row_index < rows; ++row_index) {
                accum[row_index][0] = _mm256_setzero_ps();
                accum[row_index][1] = _mm256_setzero_ps();
                accum[row_index][2] = _mm256_setzero_ps();
                accum[row_index][3] = _mm256_setzero_ps();
                min_total[row_index] = 0.0F;
            }
            float d = 0.0F;
            float dmin = 0.0F;
            if (dtype == DType::q4_k) {
                BlockQ4_K values{};
                std::memcpy(&values, src, sizeof(values));
                d = checked_quant_scale(values.d, "q4_k");
                dmin = checked_quant_scale(values.dmin, "q4_k");
                for (std::size_t group = 0; group < 4; ++group) {
                    const std::uint8_t* qs = values.qs + group * 32;
                    for (std::size_t l = 0; l < 32; ++l) {
                        q[group * 64 + l] =
                            static_cast<std::int8_t>(qs[l] & 0x0FU);
                        q[group * 64 + 32 + l] =
                            static_cast<std::int8_t>(qs[l] >> 4U);
                    }
                }
                for (std::size_t sub = 0; sub < 8; ++sub) {
                    std::uint8_t sc = 0;
                    std::uint8_t m = 0;
                    get_scale_min_k4(static_cast<int>(sub), values.scales, sc, m);
                    __m256 w0{};
                    __m256 w1{};
                    __m256 w2{};
                    __m256 w3{};
                    convert32_int8(q + sub * 32, w0, w1, w2, w3);
                    const __m256 scale =
                        _mm256_set1_ps(d * static_cast<float>(sc));
                    w0 = _mm256_mul_ps(w0, scale);
                    w1 = _mm256_mul_ps(w1, scale);
                    w2 = _mm256_mul_ps(w2, scale);
                    w3 = _mm256_mul_ps(w3, scale);
                    const float min_scale = dmin * static_cast<float>(m);
                    for (std::size_t row_index = 0; row_index < rows;
                         ++row_index) {
                        const float* xs = x + row_index * k + block_offset +
                                          sub * 32;
                        accum[row_index][0] = _mm256_fmadd_ps(
                            w0, _mm256_loadu_ps(xs), accum[row_index][0]);
                        accum[row_index][1] = _mm256_fmadd_ps(
                            w1, _mm256_loadu_ps(xs + 8), accum[row_index][1]);
                        accum[row_index][2] = _mm256_fmadd_ps(
                            w2, _mm256_loadu_ps(xs + 16), accum[row_index][2]);
                        accum[row_index][3] = _mm256_fmadd_ps(
                            w3, _mm256_loadu_ps(xs + 24), accum[row_index][3]);
                        min_total[row_index] +=
                            min_scale * activation_sums[
                                row_index * subblocks + block * 8 + sub];
                    }
                }
            } else { // q5_k
                BlockQ5_K values{};
                std::memcpy(&values, src, sizeof(values));
                d = checked_quant_scale(values.d, "q5_k");
                dmin = checked_quant_scale(values.dmin, "q5_k");
                std::uint8_t u1 = 1;
                std::uint8_t u2 = 2;
                for (std::size_t group = 0; group < 4; ++group) {
                    const std::uint8_t* qs = values.qs + group * 32;
                    const std::uint8_t* qh = values.qh;
                    for (std::size_t l = 0; l < 32; ++l) {
                        const int low = static_cast<int>(qs[l] & 0x0FU) +
                                        ((qh[l] & u1) != 0 ? 16 : 0);
                        const int high = static_cast<int>(qs[l] >> 4U) +
                                         ((qh[l] & u2) != 0 ? 16 : 0);
                        q[group * 64 + l] = static_cast<std::int8_t>(low);
                        q[group * 64 + 32 + l] =
                            static_cast<std::int8_t>(high);
                    }
                    u1 = static_cast<std::uint8_t>(u1 << 2U);
                    u2 = static_cast<std::uint8_t>(u2 << 2U);
                }
                for (std::size_t sub = 0; sub < 8; ++sub) {
                    std::uint8_t sc = 0;
                    std::uint8_t m = 0;
                    get_scale_min_k4(static_cast<int>(sub), values.scales, sc, m);
                    __m256 w0{};
                    __m256 w1{};
                    __m256 w2{};
                    __m256 w3{};
                    convert32_int8(q + sub * 32, w0, w1, w2, w3);
                    const __m256 scale =
                        _mm256_set1_ps(d * static_cast<float>(sc));
                    w0 = _mm256_mul_ps(w0, scale);
                    w1 = _mm256_mul_ps(w1, scale);
                    w2 = _mm256_mul_ps(w2, scale);
                    w3 = _mm256_mul_ps(w3, scale);
                    const float min_scale = dmin * static_cast<float>(m);
                    for (std::size_t row_index = 0; row_index < rows;
                         ++row_index) {
                        const float* xs = x + row_index * k + block_offset +
                                          sub * 32;
                        accum[row_index][0] = _mm256_fmadd_ps(
                            w0, _mm256_loadu_ps(xs), accum[row_index][0]);
                        accum[row_index][1] = _mm256_fmadd_ps(
                            w1, _mm256_loadu_ps(xs + 8), accum[row_index][1]);
                        accum[row_index][2] = _mm256_fmadd_ps(
                            w2, _mm256_loadu_ps(xs + 16), accum[row_index][2]);
                        accum[row_index][3] = _mm256_fmadd_ps(
                            w3, _mm256_loadu_ps(xs + 24), accum[row_index][3]);
                        min_total[row_index] +=
                            min_scale * activation_sums[
                                row_index * subblocks + block * 8 + sub];
                    }
                }
            }
            for (std::size_t row_index = 0; row_index < rows; ++row_index) {
                const __m256 combined = _mm256_add_ps(
                    _mm256_add_ps(accum[row_index][0], accum[row_index][1]),
                    _mm256_add_ps(accum[row_index][2], accum[row_index][3]));
                out[row_index] +=
                    hsum256(combined) - min_total[row_index];
            }
        }
        return;
    }

    for (std::size_t block = 0; block < k / 256; ++block) {
        const auto* src = bytes + block * info.type_size;
        const std::size_t block_offset = block * 256;
        if (dtype == DType::q4_k) {
            BlockQ4_K values{};
            std::memcpy(&values, src, sizeof(values));
            const float d = checked_quant_scale(values.d, "q4_k");
            const float dmin = checked_quant_scale(values.dmin, "q4_k");
            for (std::size_t group = 0; group < 4; ++group) {
                const std::uint8_t* qs = values.qs + group * 32;
                for (std::size_t l = 0; l < 32; ++l) {
                    q[group * 64 + l] =
                        static_cast<std::int8_t>(qs[l] & 0x0FU);
                    q[group * 64 + 32 + l] =
                        static_cast<std::int8_t>(qs[l] >> 4U);
                }
            }
            for (std::size_t sub = 0; sub < 8; ++sub) {
                std::uint8_t sc = 0;
                std::uint8_t m = 0;
                get_scale_min_k4(static_cast<int>(sub), values.scales, sc, m);
                const std::int8_t* qs = q + sub * 32;
                __m256 w0{};
                __m256 w1{};
                __m256 w2{};
                __m256 w3{};
                convert32_int8(qs, w0, w1, w2, w3);
                const float scale = d * static_cast<float>(sc);
                const float min_scale = dmin * static_cast<float>(m);
                const std::size_t sub_index = block * 8 + sub;
                for (std::size_t row_index = 0; row_index < rows;
                     ++row_index) {
                    const float* xs = x + row_index * k + block_offset +
                                      sub * 32;
                    float dot = 0.0F;
                    float sum = 0.0F;
                    if (activation_sums != nullptr) {
                        dot32_avx2(xs, w0, w1, w2, w3, dot);
                        sum = activation_sums[row_index * (k / 32) + sub_index];
                    } else {
                        dot32_sum32_avx2(xs, w0, w1, w2, w3, dot, sum);
                    }
                    out[row_index] += scale * dot - min_scale * sum;
                }
            }
        } else if (dtype == DType::q5_k) {
            BlockQ5_K values{};
            std::memcpy(&values, src, sizeof(values));
            const float d = checked_quant_scale(values.d, "q5_k");
            const float dmin = checked_quant_scale(values.dmin, "q5_k");
            std::uint8_t u1 = 1;
            std::uint8_t u2 = 2;
            for (std::size_t group = 0; group < 4; ++group) {
                const std::uint8_t* qs = values.qs + group * 32;
                const std::uint8_t* qh = values.qh;
                for (std::size_t l = 0; l < 32; ++l) {
                    const int low = static_cast<int>(qs[l] & 0x0FU) +
                                    ((qh[l] & u1) != 0 ? 16 : 0);
                    const int high = static_cast<int>(qs[l] >> 4U) +
                                     ((qh[l] & u2) != 0 ? 16 : 0);
                    q[group * 64 + l] = static_cast<std::int8_t>(low);
                    q[group * 64 + 32 + l] =
                        static_cast<std::int8_t>(high);
                }
                u1 = static_cast<std::uint8_t>(u1 << 2U);
                u2 = static_cast<std::uint8_t>(u2 << 2U);
            }
            for (std::size_t sub = 0; sub < 8; ++sub) {
                std::uint8_t sc = 0;
                std::uint8_t m = 0;
                get_scale_min_k4(static_cast<int>(sub), values.scales, sc, m);
                const std::int8_t* qs = q + sub * 32;
                __m256 w0{};
                __m256 w1{};
                __m256 w2{};
                __m256 w3{};
                convert32_int8(qs, w0, w1, w2, w3);
                const float scale = d * static_cast<float>(sc);
                const float min_scale = dmin * static_cast<float>(m);
                const std::size_t sub_index = block * 8 + sub;
                for (std::size_t row_index = 0; row_index < rows;
                     ++row_index) {
                    const float* xs = x + row_index * k + block_offset +
                                      sub * 32;
                    float dot = 0.0F;
                    float sum = 0.0F;
                    if (activation_sums != nullptr) {
                        dot32_avx2(xs, w0, w1, w2, w3, dot);
                        sum = activation_sums[row_index * (k / 32) + sub_index];
                    } else {
                        dot32_sum32_avx2(xs, w0, w1, w2, w3, dot, sum);
                    }
                    out[row_index] += scale * dot - min_scale * sum;
                }
            }
        } else { // q6_k
            BlockQ6_K values{};
            std::memcpy(&values, src, sizeof(values));
            const float d = checked_quant_scale(values.d, "q6_k");
            for (std::size_t n = 0; n < 256; n += 128) {
                const std::uint8_t* ql = values.ql + n / 2;
                const std::uint8_t* qh = values.qh + n / 4;
                for (std::size_t l = 0; l < 32; ++l) {
                    const int q1 =
                        static_cast<int>((ql[l] & 0x0FU) |
                                         (((qh[l] >> 0U) & 3U) << 4U)) - 32;
                    const int q2 =
                        static_cast<int>((ql[l + 32] & 0x0FU) |
                                         (((qh[l] >> 2U) & 3U) << 4U)) - 32;
                    const int q3 =
                        static_cast<int>((ql[l] >> 4U) |
                                         (((qh[l] >> 4U) & 3U) << 4U)) - 32;
                    const int q4 =
                        static_cast<int>((ql[l + 32] >> 4U) |
                                         (((qh[l] >> 6U) & 3U) << 4U)) - 32;
                    q[n + l] = static_cast<std::int8_t>(q1);
                    q[n + l + 32] = static_cast<std::int8_t>(q2);
                    q[n + l + 64] = static_cast<std::int8_t>(q3);
                    q[n + l + 96] = static_cast<std::int8_t>(q4);
                }
            }
            for (std::size_t sub = 0; sub < 16; ++sub) {
                const std::int8_t* qs = q + sub * 16;
                const __m256 w0 = int8x8_to_f32(qs);
                const __m256 w1 = int8x8_to_f32(qs + 8);
                const float scale =
                    d * static_cast<float>(values.scales[sub]);
                for (std::size_t row_index = 0; row_index < rows;
                     ++row_index) {
                    const float* xs = x + row_index * k + block_offset +
                                      sub * 16;
                    float dot = 0.0F;
                    dot16_avx2(xs, w0, w1, dot);
                    out[row_index] += scale * dot;
                }
            }
        }
    }
}

} // namespace nexus::runtime::detail::cpu
