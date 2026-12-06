#pragma once

#include "nexus/runtime/kv_cache.h"

#include <cstdint>

namespace nexus::runtime::detail {

enum class RopeLayout {
    // Llama: rotates adjacent pairs (x[2i], x[2i+1]).
    adjacent,
    // Qwen2/GPT-NeoX: rotates the two halves (x[i], x[i + rope_dim/2]).
    neox,
};

// Rotates each head in place.
// adjacent (Llama):
//   out[2i]   = x[2i]   * cos - x[2i+1] * sin
//   out[2i+1] = x[2i]   * sin + x[2i+1] * cos
// neox (Qwen2):
//   out[i]         = x[i]         * cos - x[i+h] * sin
//   out[i+h]       = x[i+h]       * cos + x[i]   * sin,  h = rope_dim/2
// with angle(position, i) = position * freq_base^(-2*i/rope_dim).
// Channels >= rope_dim are copied unchanged.
void apply_rope(float* data, std::uint32_t head_count, std::uint32_t head_dim,
                std::uint32_t rope_dim, std::uint32_t position, float freq_base,
                RopeLayout layout = RopeLayout::adjacent);

// Causal single-query attention over cache positions [0, position].
// query: [head_count][head_dim]. out: [head_count][head_dim].
// scores: workspace of at least position+1 floats.
// GQA repeats KV heads group-wise: group = head_count / head_count_kv.
void attention_last_token(const float* query, std::uint32_t position,
                          std::uint32_t layer, const KVCache& cache,
                          std::uint32_t head_count, std::uint32_t head_count_kv,
                          std::uint32_t head_dim, float scale, float* scores,
                          float* out);

} // namespace nexus::runtime::detail
