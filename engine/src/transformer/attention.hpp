#pragma once

#include "nexus/runtime/kv_cache.h"

#include <cstdint>

namespace nexus::runtime::detail {

// GGML_ROPE_TYPE_NORMAL / Llama: rotates adjacent pairs in each head:
//   out[2i]   = x[2i]   * cos - x[2i+1] * sin
//   out[2i+1] = x[2i]   * sin + x[2i+1] * cos
// with angle(position, i) = position * freq_base^(-2*i/rope_dim).
// Channels >= rope_dim are copied unchanged.
void apply_rope(float* data, std::uint32_t head_count, std::uint32_t head_dim,
                std::uint32_t rope_dim, std::uint32_t position, float freq_base);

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
