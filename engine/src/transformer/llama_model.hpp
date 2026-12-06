#pragma once

#include "nexus/runtime/gguf.h"
#include "nexus/runtime/kv_cache.h"
#include "nexus/runtime/ops.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace nexus::runtime::detail {

struct LlamaConfig {
    std::uint32_t vocabulary_size = 0;
    std::uint32_t context_length = 0;
    std::uint32_t embedding_length = 0;
    std::uint32_t feed_forward_length = 0;
    std::uint32_t layer_count = 0;
    std::uint32_t head_count = 0;
    std::uint32_t head_count_kv = 0;
    std::uint32_t head_dim = 0;
    std::uint32_t rope_dimension_count = 0;
    float rms_epsilon = 1.0e-5F;
    float rope_freq_base = 10000.0F;
    // Qwen2 adds bias vectors to the query/key/value projections. The rest of
    // the decoder graph is identical to Llama.
    bool attention_bias = false;
    // Qwen2 uses GPT-NeoX style (half-split) rotary embeddings.
    bool neox_rope = false;
};

struct LlamaLayerWeights {
    Tensor attn_norm;
    Tensor attn_q;
    Tensor attn_q_bias;
    Tensor attn_k;
    Tensor attn_k_bias;
    Tensor attn_v;
    Tensor attn_v_bias;
    Tensor attn_output;
    Tensor ffn_norm;
    Tensor ffn_gate;
    Tensor ffn_up;
    Tensor ffn_down;
};

struct LlamaWeights {
    Tensor token_embd;
    Tensor output_norm;
    Tensor output;
    std::vector<LlamaLayerWeights> layers;
};

struct LlamaBatchWorkspace {
    Tensor x;      // [M, hidden]
    Tensor h;      // [M, hidden]
    Tensor q;      // [M, hidden]
    Tensor k;      // [M, kv_dim]
    Tensor v;      // [M, kv_dim]
    Tensor attn;   // [M, hidden]
    Tensor gate;   // [M, ffn]
    Tensor up;     // [M, ffn]
    Tensor ffn;    // [M, hidden]
    Tensor last_h; // [1, hidden]
    Tensor logits; // [1, vocab]
    Tensor scores; // [context_capacity]
    std::uint32_t batch_capacity = 0;
};

struct LlamaWorkspace {
    Tensor x;      // [1, hidden]
    Tensor h;      // [1, hidden]
    Tensor q;      // [1, hidden]
    Tensor k;      // [1, kv_dim]
    Tensor v;      // [1, kv_dim]
    Tensor attn;   // [1, hidden]
    Tensor gate;   // [1, ffn]
    Tensor up;     // [1, ffn]
    Tensor ffn;    // [1, hidden]
    Tensor logits; // [1, vocab]
    Tensor scores; // [capacity]
};

// Llama decoder with F32 activations and F32 or directly-quantized weight
// storage. Weights are read-only zero-copy mmap views; the only allocations are
// the per-session workspace and KV cache. Supported weight dtypes are F32 and
// Q8_0/Q4_0/Q4_1/Q5_0/Q5_1; normalization tensors remain F32.
class LlamaModel {
public:
    static std::unique_ptr<LlamaModel> load(std::shared_ptr<GgufModel> source);

    const LlamaConfig& config() const noexcept { return config_; }
    const LlamaWeights& weights() const noexcept { return weights_; }
    std::uint64_t weight_bytes() const noexcept { return weight_bytes_; }

    LlamaWorkspace allocate_workspace(MemoryPool& pool,
                                      std::uint32_t context_capacity) const;

    // Processes one token at an absolute position, appends K/V to cache, and
    // returns [1, vocab] logits. Does not reset the cache.
    const Tensor& forward_token(std::int32_t token, std::uint32_t position,
                                KVCache& cache, LlamaWorkspace& workspace,
                                const ExecutionContext& ctx) const;

    // Layer-range building blocks used by the hybrid Vulkan path. `x` is
    // [1, embedding_length] and is updated in place. The CPU KV cache must be
    // sized for the full layer count; only [layer_begin, layer_end) is touched.
    void embedding_token(std::int32_t token, Tensor& out,
                         const ExecutionContext& ctx) const;
    LlamaBatchWorkspace allocate_batch_workspace(MemoryPool& pool,
                                                  std::uint32_t batch_capacity,
                                                  std::uint32_t context_capacity) const;
    const Tensor& forward_prefill(const std::int32_t* tokens,
                                  std::uint32_t token_count,
                                  std::uint32_t start_position,
                                  KVCache& cache, LlamaBatchWorkspace& workspace,
                                  const ExecutionContext& ctx,
                                  bool produce_logits) const;
    void forward_layers(Tensor& x, std::uint32_t layer_begin,
                        std::uint32_t layer_end, std::uint32_t position,
                        KVCache& cache, LlamaWorkspace& workspace,
                        const ExecutionContext& ctx) const;
    const Tensor& forward_final(Tensor& x, LlamaWorkspace& workspace,
                                const ExecutionContext& ctx) const;

private:
    LlamaModel() = default;

    void project(const Tensor& input, const Tensor& weight, Tensor& output,
                 const ExecutionContext& ctx) const;

    // Adds a [cols] bias row to every row of a [rows, cols] F32 tensor.
    static void add_row_bias(Tensor& output, const Tensor& bias,
                             std::uint32_t rows);

    std::shared_ptr<GgufModel> source_;
    LlamaConfig config_;
    LlamaWeights weights_;
    std::uint64_t weight_bytes_ = 0;
};

} // namespace nexus::runtime::detail
