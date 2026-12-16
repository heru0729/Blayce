#pragma once

#include "nexus/runtime/gguf.h"
#include "nexus/runtime/kv_cache.h"
#include "nexus/runtime/ops.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nexus::runtime::detail {

// Decoder families executed by this shared graph implementation. The graph
// is written from scratch in this repository; each family only flips the
// switches below, it does not delegate to any external runtime.
enum class DecoderArch {
    llama,
    qwen2,
    gemma2,
    phi3,
};

enum class FfnActivation {
    silu,       // SwiGLU (llama/qwen2/phi3)
    gelu_tanh,  // GeGLU (gemma2)
};

struct LlamaConfig {
    DecoderArch arch = DecoderArch::llama;
    std::string architecture = "llama";
    std::uint32_t vocabulary_size = 0;
    std::uint32_t context_length = 0;
    std::uint32_t embedding_length = 0;
    std::uint32_t feed_forward_length = 0;
    std::uint32_t layer_count = 0;
    std::uint32_t head_count = 0;
    std::uint32_t head_count_kv = 0;
    // Per-head dimension. This is embedding_length / head_count for
    // llama/qwen2/phi3, but Gemma2 declares it explicitly
    // (<arch>.attention.key_length, e.g. 256 with hidden 3584 / 16 heads),
    // so the query projection width q_dim can differ from the hidden size.
    std::uint32_t head_dim = 0;
    std::uint32_t q_dim = 0; // head_count * head_dim
    std::uint32_t rope_dimension_count = 0;
    float rms_epsilon = 1.0e-5F;
    float rope_freq_base = 10000.0F;
    // Qwen2 adds bias vectors to the query/key/value projections.
    bool attention_bias = false;
    // Qwen2/Gemma2/Phi-3 use GPT-NeoX style (half-split) rotary embeddings.
    bool neox_rope = false;
    FfnActivation ffn_activation = FfnActivation::silu;
    // Gemma2 scales token embeddings by sqrt(embedding_length); the tied LM
    // head uses the unscaled embedding matrix.
    float embedding_scale = 1.0F;
    // Attention score scale: 1/sqrt(head_dim) normally, or
    // 1/sqrt(query_pre_attn_scalar) when the GGUF declares that scalar.
    float attention_scale = 0.0F;
    // Gemma2 logit soft-capping; 0 disables each cap.
    float attn_logit_softcapping = 0.0F;
    float final_logit_softcapping = 0.0F;
    // Sliding-window size from metadata; 0 disables it. Gemma2 applies it
    // to even (0-based) layers only and uses global attention on odd
    // layers; Phi-3 applies a declared finite window to every layer.
    std::uint32_t sliding_window = 0;
    // Gemma2 has an extra RMSNorm after the attention output projection
    // (post_attention_norm) and after the FFN down projection
    // (post_ffw_norm), before each residual add: four norms per layer.
    bool post_attention_norm = false;
    bool post_ffn_norm = false;
    // Phi-3 stores one fused attn_qkv projection (Q rows, then K, then V)
    // and one fused gate+up projection in ffn_up (gate rows first).
    bool fused_qkv = false;
    bool fused_gate_up = false;
    // True when output.weight is absent and token_embd.weight is reused as
    // the LM head (Gemma2; also accepted for Phi-3 files without a head).
    bool tied_output = false;
    // Phi-3.5 LongRoPE: per-pair frequency factors from the
    // rope_factors_short/long tensors. The long factors (with
    // rope_attn_factor) are selected when the allocated context exceeds
    // rope_original_context_length, mirroring how the GGUF declares the
    // 128k extension of a 4k-trained model; otherwise the short factors
    // apply with an attention factor of 1.
    std::vector<float> rope_factors_short;
    std::vector<float> rope_factors_long;
    std::uint32_t rope_original_context_length = 0;
    float rope_attn_factor = 1.0F;
    // The Vulkan graph currently implements only the llama/qwen2 switches.
    // Gemma2 (soft-capping, sliding window, post norms, GeGLU, head_dim
    // 256) and Phi-3 (fused projections, LongRoPE factors) must run on CPU
    // rather than silently producing wrong GPU results.
    bool vulkan_supported = true;
};

struct LlamaLayerWeights {
    Tensor attn_norm;
    Tensor attn_q;
    Tensor attn_q_bias;
    Tensor attn_k;
    Tensor attn_k_bias;
    Tensor attn_v;
    Tensor attn_v_bias;
    // Phi-3 fused alternative to attn_q/k/v (+ optional fused bias).
    Tensor attn_qkv;
    Tensor attn_qkv_bias;
    Tensor attn_output;
    Tensor attn_output_bias;
    Tensor post_attention_norm;
    Tensor ffn_norm;
    Tensor ffn_gate;
    Tensor ffn_up; // Phi-3: fused gate+up, [2 * ffn, hidden]
    Tensor ffn_up_bias;
    Tensor ffn_down;
    Tensor ffn_down_bias;
    Tensor post_ffn_norm;
};

struct LlamaWeights {
    Tensor token_embd;
    Tensor output_norm;
    Tensor output; // may alias token_embd when tied
    Tensor output_bias;
    std::vector<LlamaLayerWeights> layers;
};

struct LlamaBatchWorkspace {
    Tensor x;       // [M, hidden]
    Tensor h;       // [M, hidden]
    Tensor tmp;     // [M, hidden] post-norm scratch
    Tensor q;       // [M, q_dim]
    Tensor k;       // [M, kv_dim]
    Tensor v;       // [M, kv_dim]
    Tensor qkv;     // [M, q_dim + 2 * kv_dim] fused-projection scratch
    Tensor attn;    // [M, q_dim]
    Tensor gate;    // [M, ffn]
    Tensor up;      // [M, ffn]
    Tensor gate_up; // [M, 2 * ffn] fused-projection scratch
    Tensor ffn;     // [M, hidden]
    Tensor last_h;  // [1, hidden]
    Tensor logits;  // [1, vocab]
    Tensor scores;  // [context_capacity]
    std::uint32_t batch_capacity = 0;
};

struct LlamaWorkspace {
    Tensor x;       // [1, hidden]
    Tensor h;       // [1, hidden]
    Tensor tmp;     // [1, hidden] post-norm scratch
    Tensor q;       // [1, q_dim]
    Tensor k;       // [1, kv_dim]
    Tensor v;       // [1, kv_dim]
    Tensor qkv;     // [1, q_dim + 2 * kv_dim] fused-projection scratch
    Tensor attn;    // [1, q_dim]
    Tensor gate;    // [1, ffn]
    Tensor up;      // [1, ffn]
    Tensor gate_up; // [1, 2 * ffn] fused-projection scratch
    Tensor ffn;     // [1, hidden]
    Tensor logits;  // [1, vocab]
    Tensor scores;  // [capacity]
};

// Decoder with F32 activations and F32 or directly-quantized weight
// storage. Weights are read-only zero-copy mmap views; the only allocations
// are the per-session workspace and KV cache. Supported weight dtypes are
// F32 and the registry's native-compute quantized types; normalization
// tensors remain F32. (The class name predates the extra architectures.)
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
    // Like forward_prefill, but writes logits for every input position
    // into out_logits[token_count * vocabulary_size] (row i = distribution
    // after tokens[i]). This is the target-side verification forward for
    // speculative decoding: one batched pass judges a whole draft.
    void forward_batch_logits(const std::int32_t* tokens,
                              std::uint32_t token_count,
                              std::uint32_t start_position, KVCache& cache,
                              LlamaBatchWorkspace& workspace,
                              const ExecutionContext& ctx,
                              float* out_logits) const;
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
