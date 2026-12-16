#include "attention.hpp"

#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>

namespace nexus::runtime::detail {
namespace {

void check_rope(const float* data, std::uint32_t head_count,
                std::uint32_t head_dim, std::uint32_t rope_dim, float freq_base,
                const RopeFactors& rope_factors)
{
    if (data == nullptr) {
        fail(ErrorCode::invalid_argument, "apply_rope received null data");
    }
    if (head_count == 0 || head_dim == 0) {
        fail(ErrorCode::invalid_argument, "RoPE head count/dimension must be > 0");
    }
    if (rope_dim == 0 || rope_dim > head_dim || (rope_dim % 2U) != 0U) {
        fail(ErrorCode::invalid_argument,
             "RoPE dimension must be even and in (0, head_dim]");
    }
    if (!std::isfinite(freq_base) || freq_base <= 0.0F) {
        fail(ErrorCode::invalid_argument, "RoPE frequency base must be > 0");
    }
    if (!std::isfinite(rope_factors.attn_factor) ||
        rope_factors.attn_factor <= 0.0F) {
        fail(ErrorCode::invalid_argument,
             "RoPE attention factor must be finite and > 0");
    }
    if (rope_factors.factors != nullptr) {
        for (std::uint32_t i = 0; i < rope_dim / 2U; ++i) {
            const float factor = rope_factors.factors[i];
            if (!std::isfinite(factor) || factor <= 0.0F) {
                fail(ErrorCode::invalid_argument,
                     "RoPE frequency factors must be finite and > 0");
            }
        }
    }
}

} // namespace

void apply_rope(float* data, std::uint32_t head_count, std::uint32_t head_dim,
                std::uint32_t rope_dim, std::uint32_t position, float freq_base,
                RopeLayout layout, const RopeFactors& rope_factors)
{
    check_rope(data, head_count, head_dim, rope_dim, freq_base, rope_factors);
    const float theta_scale =
        std::pow(freq_base, -2.0F / static_cast<float>(rope_dim));
    const float attn_factor = rope_factors.attn_factor;

    for (std::uint32_t head = 0; head < head_count; ++head) {
        float* values = data + static_cast<std::size_t>(head) * head_dim;
        float theta = static_cast<float>(position);
        if (layout == RopeLayout::neox) {
            const std::uint32_t half = rope_dim / 2U;
            for (std::uint32_t i = 0; i < half; ++i) {
                const float angle =
                    rope_factors.factors != nullptr
                        ? theta / rope_factors.factors[i]
                        : theta;
                const float cosine = std::cos(angle) * attn_factor;
                const float sine = std::sin(angle) * attn_factor;
                const float x0 = values[i];
                const float x1 = values[i + half];
                values[i] = x0 * cosine - x1 * sine;
                values[i + half] = x1 * cosine + x0 * sine;
                theta *= theta_scale;
            }
            continue;
        }
        std::uint32_t pair = 0;
        for (std::uint32_t i = 0; i < rope_dim; i += 2U, ++pair) {
            const float angle = rope_factors.factors != nullptr
                                    ? theta / rope_factors.factors[pair]
                                    : theta;
            const float cosine = std::cos(angle) * attn_factor;
            const float sine = std::sin(angle) * attn_factor;
            const float x0 = values[i];
            const float x1 = values[i + 1U];
            values[i] = x0 * cosine - x1 * sine;
            values[i + 1U] = x0 * sine + x1 * cosine;
            theta *= theta_scale;
        }
    }
}

namespace {

// F16 storage converts each key/value element on the fly; the arithmetic
// (dot product, softmax, weighted sum) stays F32 either way, so the only
// numerical difference from the F32 cache is the stored-row rounding.
template <bool F16>
void attention_last_token_impl(const float* query, std::uint32_t position,
                          std::uint32_t layer, const KVCache& cache,
                          std::uint32_t head_count, std::uint32_t head_count_kv,
                          std::uint32_t head_dim, float scale, float* scores,
                          float* out, const AttentionOptions& options)
{
    if (query == nullptr || scores == nullptr || out == nullptr) {
        fail(ErrorCode::invalid_argument, "attention received a null buffer");
    }
    if (head_count == 0 || head_count_kv == 0 || head_dim == 0) {
        fail(ErrorCode::invalid_argument, "attention head count/dimension must be > 0");
    }
    if (head_count % head_count_kv != 0U) {
        fail(ErrorCode::invalid_argument,
             "query heads must be divisible by KV heads for GQA");
    }
    if (position >= cache.capacity()) {
        fail(ErrorCode::out_of_range,
             "attention position exceeds KV cache capacity");
    }
    if (!std::isfinite(scale)) {
        fail(ErrorCode::invalid_argument, "attention scale must be finite");
    }
    if (!std::isfinite(options.logit_softcapping) ||
        options.logit_softcapping < 0.0F) {
        fail(ErrorCode::invalid_argument,
             "attention logit softcapping must be finite and >= 0");
    }

    // Sliding window: keep the most recent `sliding_window` positions
    // including the current one (mask when position - p >= window).
    const std::uint32_t begin =
        options.sliding_window != 0 &&
                position + 1U > options.sliding_window
            ? position + 1U - options.sliding_window
            : 0U;
    const float softcap = options.logit_softcapping;

    const std::uint32_t group = head_count / head_count_kv;
    const std::size_t row = head_dim;
    const std::uint32_t page_size = cache.page_size();
    const std::size_t kv_stride = cache.kv_dim();
    for (std::uint32_t head = 0; head < head_count; ++head) {
        const std::uint32_t kv_head = head / group;
        const float* query_head = query + static_cast<std::size_t>(head) * head_dim;

        float max_score = -std::numeric_limits<float>::infinity();
        std::uint32_t pos = begin;
        while (pos <= position) {
            const std::uint32_t page = pos / page_size;
            const std::uint32_t offset_begin = pos - page * page_size;
            const auto* key_base = F16 ? nullptr : cache.key_page(layer, page);
            const std::uint16_t* key_base_f16 =
                F16 ? cache.key_page_f16(layer, page) : nullptr;
            const std::uint32_t count =
                std::min(page_size - offset_begin, position - pos + 1U);
            for (std::uint32_t offset = 0; offset < count; ++offset) {
                const std::size_t key_offset =
                    static_cast<std::size_t>(offset_begin + offset) *
                        kv_stride +
                    static_cast<std::size_t>(kv_head) * head_dim;
                float dot = 0.0F;
                if constexpr (F16) {
                    const std::uint16_t* key = key_base_f16 + key_offset;
                    for (std::size_t i = 0; i < row; ++i) {
                        dot += query_head[i] * half_to_float(key[i]);
                    }
                } else {
                    const float* key = key_base + key_offset;
                    for (std::size_t i = 0; i < row; ++i) {
                        dot += query_head[i] * key[i];
                    }
                }
                float score = dot * scale;
                if (softcap > 0.0F) {
                    score = softcap * std::tanh(score / softcap);
                }
                scores[pos + offset] = score;
                if (score > max_score) {
                    max_score = score;
                }
            }
            pos += count;
        }

        double denominator = 0.0;
        for (std::uint32_t softmax_pos = begin; softmax_pos <= position;
             ++softmax_pos) {
            const float exponential =
                std::exp(scores[softmax_pos] - max_score);
            scores[softmax_pos] = exponential;
            denominator += exponential;
        }
        if (!std::isfinite(denominator) || denominator <= 0.0) {
            fail(ErrorCode::internal, "attention softmax normalization failed");
        }
        const float inverse = static_cast<float>(1.0 / denominator);

        float* out_head = out + static_cast<std::size_t>(head) * head_dim;
        for (std::size_t i = 0; i < row; ++i) {
            out_head[i] = 0.0F;
        }
        pos = begin;
        while (pos <= position) {
            const std::uint32_t page = pos / page_size;
            const std::uint32_t offset_begin = pos - page * page_size;
            const auto* value_base =
                F16 ? nullptr : cache.value_page(layer, page);
            const std::uint16_t* value_base_f16 =
                F16 ? cache.value_page_f16(layer, page) : nullptr;
            const std::uint32_t count =
                std::min(page_size - offset_begin, position - pos + 1U);
            for (std::uint32_t offset = 0; offset < count; ++offset) {
                const float weight = scores[pos + offset] * inverse;
                const std::size_t value_offset =
                    static_cast<std::size_t>(offset_begin + offset) *
                        kv_stride +
                    static_cast<std::size_t>(kv_head) * head_dim;
                if constexpr (F16) {
                    const std::uint16_t* value =
                        value_base_f16 + value_offset;
                    for (std::size_t i = 0; i < row; ++i) {
                        out_head[i] += weight * half_to_float(value[i]);
                    }
                } else {
                    const float* value = value_base + value_offset;
                    for (std::size_t i = 0; i < row; ++i) {
                        out_head[i] += weight * value[i];
                    }
                }
            }
            pos += count;
        }
    }
}


} // namespace

void attention_last_token(const float* query, std::uint32_t position,
                          std::uint32_t layer, const KVCache& cache,
                          std::uint32_t head_count, std::uint32_t head_count_kv,
                          std::uint32_t head_dim, float scale, float* scores,
                          float* out, const AttentionOptions& options)
{
    if (cache.dtype() == KvCacheDType::f16) {
        attention_last_token_impl<true>(query, position, layer, cache,
                                        head_count, head_count_kv, head_dim,
                                        scale, scores, out, options);
    } else {
        attention_last_token_impl<false>(query, position, layer, cache,
                                         head_count, head_count_kv, head_dim,
                                         scale, scores, out, options);
    }
}

} // namespace nexus::runtime::detail
