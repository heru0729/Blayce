#pragma once

#include "nexus/runtime/kv_cache.h"

#include <cstdint>

namespace nexus::runtime::detail {

enum class RopeLayout {
    // Llama: rotates adjacent pairs (x[2i], x[2i+1]).
    adjacent,
    // Qwen2/Gemma2/Phi-3 (GPT-NeoX style): rotates the two halves
    // (x[i], x[i + rope_dim/2]).
    neox,
};

// Optional LongRoPE-style frequency factors (Phi-3.5). When `factors` is
// non-null it must hold rope_dim/2 positive values; the angle for pair i is
// divided by factors[i]. `attn_factor` multiplies both cos and sin (the
// long-context attention scaling used together with the long factors).
struct RopeFactors {
    const float* factors = nullptr;
    float attn_factor = 1.0F;
};

// Rotates each head in place.
// adjacent (Llama):
//   out[2i]   = x[2i]   * cos - x[2i+1] * sin
//   out[2i+1] = x[2i]   * sin + x[2i+1] * cos
// neox (Qwen2/Gemma2/Phi-3):
//   out[i]         = x[i]         * cos - x[i+h] * sin
//   out[i+h]       = x[i+h]       * cos + x[i]   * sin,  h = rope_dim/2
// with angle(position, i) = position * freq_base^(-2*i/rope_dim), optionally
// divided by a per-pair LongRoPE factor. Channels >= rope_dim are copied
// unchanged (partial RoPE).
void apply_rope(float* data, std::uint32_t head_count, std::uint32_t head_dim,
                std::uint32_t rope_dim, std::uint32_t position, float freq_base,
                RopeLayout layout = RopeLayout::adjacent,
                const RopeFactors& rope_factors = {});

// Optional attention modifiers. `logit_softcapping` > 0 applies
// cap * tanh(score / cap) to every scaled score (Gemma2). `sliding_window`
// > 0 restricts attention to the most recent `sliding_window` positions
// including the current one: positions p with position - p >= window are
// masked out (Gemma2 local layers, Phi-3 when a finite window is declared).
struct AttentionOptions {
    float logit_softcapping = 0.0F;
    std::uint32_t sliding_window = 0;
};

// Causal single-query attention over cache positions [0, position], further
// restricted by AttentionOptions when set.
// query: [head_count][head_dim]. out: [head_count][head_dim].
// scores: workspace of at least position+1 floats.
// GQA repeats KV heads group-wise: group = head_count / head_count_kv.
void attention_last_token(const float* query, std::uint32_t position,
                          std::uint32_t layer, const KVCache& cache,
                          std::uint32_t head_count, std::uint32_t head_count_kv,
                          std::uint32_t head_dim, float scale, float* scores,
                          float* out,
                          const AttentionOptions& options = {});

} // namespace nexus::runtime::detail
