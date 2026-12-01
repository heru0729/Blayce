#include "attention.hpp"

#include "nexus/runtime/error.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <string>

namespace nexus::runtime::detail {
namespace {

void check_rope(const float* data, std::uint32_t head_count,
                std::uint32_t head_dim, std::uint32_t rope_dim, float freq_base)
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
}

} // namespace

void apply_rope(float* data, std::uint32_t head_count, std::uint32_t head_dim,
                std::uint32_t rope_dim, std::uint32_t position, float freq_base)
{
    check_rope(data, head_count, head_dim, rope_dim, freq_base);
    const float theta_scale =
        std::pow(freq_base, -2.0F / static_cast<float>(rope_dim));

    for (std::uint32_t head = 0; head < head_count; ++head) {
        float* values = data + static_cast<std::size_t>(head) * head_dim;
        float theta = static_cast<float>(position);
        for (std::uint32_t i = 0; i < rope_dim; i += 2U) {
            const float cosine = std::cos(theta);
            const float sine = std::sin(theta);
            const float x0 = values[i];
            const float x1 = values[i + 1U];
            values[i] = x0 * cosine - x1 * sine;
            values[i + 1U] = x0 * sine + x1 * cosine;
            theta *= theta_scale;
        }
    }
}

void attention_last_token(const float* query, std::uint32_t position,
                          std::uint32_t layer, const KVCache& cache,
                          std::uint32_t head_count, std::uint32_t head_count_kv,
                          std::uint32_t head_dim, float scale, float* scores,
                          float* out)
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

    const std::uint32_t group = head_count / head_count_kv;
    const std::size_t row = head_dim;
    for (std::uint32_t head = 0; head < head_count; ++head) {
        const std::uint32_t kv_head = head / group;
        const float* query_head = query + static_cast<std::size_t>(head) * head_dim;

        float max_score = -std::numeric_limits<float>::infinity();
        for (std::uint32_t pos = 0; pos <= position; ++pos) {
            const float* key = cache.key(layer, pos) +
                               static_cast<std::size_t>(kv_head) * head_dim;
            float dot = 0.0F;
            for (std::size_t i = 0; i < row; ++i) {
                dot += query_head[i] * key[i];
            }
            scores[pos] = dot * scale;
            if (scores[pos] > max_score) {
                max_score = scores[pos];
            }
        }

        double denominator = 0.0;
        for (std::uint32_t pos = 0; pos <= position; ++pos) {
            const float exponential = std::exp(scores[pos] - max_score);
            scores[pos] = exponential;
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
        for (std::uint32_t pos = 0; pos <= position; ++pos) {
            const float weight = scores[pos] * inverse;
            const float* value = cache.value(layer, pos) +
                                 static_cast<std::size_t>(kv_head) * head_dim;
            for (std::size_t i = 0; i < row; ++i) {
                out_head[i] += weight * value[i];
            }
        }
    }
}

} // namespace nexus::runtime::detail
