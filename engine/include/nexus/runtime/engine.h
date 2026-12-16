#pragma once

#include "nexus/runtime/chat_template.h"
#include "nexus/runtime/kv_cache.h"
#include "nexus/runtime/sampling.h"
#include "nexus/runtime/tokenizer.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::runtime {

enum class FinishReason {
    eos,
    stop_sequence,
    max_tokens,
    cancelled,
};

std::string_view to_string(FinishReason reason) noexcept;

enum class BackendPreference {
    automatic,
    cpu,
    vulkan,
};

std::string_view to_string(BackendPreference preference) noexcept;

struct MemoryBudgetOptions {
    // 0 = no explicit limit / use detected hardware.
    std::uint64_t ram_bytes = 0;
    std::uint64_t vram_bytes = 0;
    // Shared GPU memory is not portable to query; 0 means unmanaged/unknown.
    std::uint64_t shared_gpu_bytes = 0;
};

struct EngineOptions {
    std::size_t threads = 0;          // 0 = detected logical cores
    std::uint32_t context_length = 0; // 0 = min(model metadata, 8192)
    // nullopt: use tokenizer metadata when present, otherwise the Llama
    // SentencePiece convention (true). This is recorded in EngineInfo.
    std::optional<bool> add_bos;
    bool parse_special_tokens = true;
    BackendPreference backend = BackendPreference::automatic;
    // 0 = automatic. A value smaller than layer_count selects a hybrid CPU/GPU
    // split; the selected count is reduced if VRAM cannot hold the weights.
    std::uint32_t gpu_layers = 0;
    // Number of prompt tokens processed per CPU prefill chunk. 0 disables
    // batching and uses the original single-token loop.
    std::uint32_t prefill_batch_size = 32;
    // Positions per physical KV-cache page. Pages are allocated on first write
    // and reused after reset(). 0 selects KVCache::default_page_size.
    std::uint32_t kv_page_size = 0;
    // CPU KV storage precision. f32 (default) is exact; f16 halves the
    // CPU KV footprint but rounds stored keys/values to half precision,
    // which changes model numerics, so it is opt-in only. The Vulkan KV
    // cache stays F32 regardless (GPU F16 KV is future work); in hybrid
    // placements only the CPU layers use this setting.
    KvCacheDType kv_cache_dtype = KvCacheDType::f32;
    // Speculative decoding (greedy only, CPU only, default disabled):
    // a smaller draft model with the same vocabulary proposes
    // speculative_draft_tokens tokens per round and the target model
    // verifies them in one batched forward. Accepted output is exactly
    // the target model's greedy sequence (up to batched-vs-single
    // floating-point tie differences); a wrong draft only costs time.
    // Empty path disables it. See docs/SPECULATIVE_DECODING.md.
    std::filesystem::path speculative_draft_model_path;
    std::uint32_t speculative_draft_tokens = 4;
    // Vulkan KV paging. If the paged shaders are unavailable or this is false,
    // the GPU uses the flat preallocated KV cache.
    bool gpu_kv_paging = true;
    std::uint32_t gpu_kv_page_size = 128;
    // Compact GPU KV storage after generation, releasing unused pages.
    bool gpu_kv_trim_after_generation = true;
    // Reuse an identical token prefix from the previous generation. CPU,
    // full-GPU, and hybrid Vulkan placements use the GPU rewind path when a
    // GPU is active.
    bool prefix_cache = true;
    // 0 = bounded by the configured context. Otherwise retain at most this
    // many prefix tokens (the first tokens of the previous sequence).
    std::uint32_t prefix_cache_max_tokens = 0;
    MemoryBudgetOptions memory_budget;
    // Optional cooperative model-load hooks. Cancellation is checked at major
    // load phase boundaries, not inside a single weight copy.
    const std::atomic<bool>* cancel = nullptr;
    std::function<void(std::string_view)> load_progress;
};

struct EngineInfo {
    std::string model_path;
    std::string architecture;
    std::string storage_summary;
    std::string backend_name;
    std::string backend_reason;
    std::string simd;

    std::uint32_t vocabulary_size = 0;
    std::uint32_t context_length = 0;
    std::uint32_t layer_count = 0;
    std::uint32_t embedding_length = 0;
    std::uint32_t feed_forward_length = 0;
    std::uint32_t head_count = 0;
    std::uint32_t head_count_kv = 0;
    std::uint32_t head_dim = 0;
    std::uint32_t rope_dimension_count = 0;

    std::uint64_t model_file_bytes = 0;
    std::uint64_t weight_bytes = 0;
    // Reserved CPU KV capacity plus fully allocated GPU KV. This is the
    // capacity configured for the session, not the resident physical pages.
    std::uint64_t kv_cache_bytes = 0;
    // Resident CPU KV pages plus GPU KV storage. Updated after each generation.
    std::uint64_t kv_cache_allocated_bytes = 0;
    std::uint64_t kv_cache_peak_bytes = 0;
    std::uint32_t kv_page_size = 0;
    KvCacheDType kv_cache_dtype = KvCacheDType::f32;
    // Speculative decoding state: empty draft path = disabled.
    std::string speculative_draft_model_path;
    std::uint32_t speculative_draft_tokens = 0;
    std::uint64_t kv_page_allocations = 0;
    std::uint64_t kv_page_reuses = 0;
    std::uint64_t kv_internal_fragmentation_slots = 0;
    std::uint32_t prefill_batch_size = 0;
    double load_time_ms = 0.0;
    bool add_bos = true;
    ChatTemplateKind chat_template = ChatTemplateKind::none;
    std::string chat_template_name = "Raw";

    std::string gpu_name;
    std::uint32_t gpu_layers = 0;
    std::uint64_t gpu_weight_bytes = 0;
    std::uint64_t gpu_kv_cache_bytes = 0;
    std::uint64_t gpu_allocated_bytes = 0;
    std::uint64_t memory_budget_ram_bytes = 0;
    std::uint64_t memory_budget_vram_bytes = 0;
    std::uint64_t memory_budget_shared_gpu_bytes = 0;
    // Estimated CPU-resident memory for weights, CPU KV pages, and workspaces.
    std::uint64_t estimated_ram_bytes = 0;
    // This engine's process-wide GPU reservation and the process total.
    std::uint64_t gpu_reserved_bytes = 0;
    std::uint64_t process_gpu_reserved_bytes = 0;
    bool gpu_kv_paged = false;
    std::uint32_t gpu_kv_page_size = 0;
    std::uint32_t gpu_kv_pages_allocated = 0;
    std::uint32_t gpu_kv_pages_used = 0;
    std::uint64_t gpu_kv_page_allocations = 0;
    std::uint64_t gpu_kv_page_reuses = 0;
    std::uint64_t gpu_uploaded_bytes = 0;
    std::uint64_t gpu_downloaded_bytes = 0;
};

// Reasoning ("thinking") budget for models that emit a think block
// (DeepSeek-R1 family and similar). The engine separates reasoning from
// the answer text: GenerationResult::text / GeneratedToken::text hold
// only the answer, reasoning goes to reasoning_text. This separation
// happens at the token level because <think>/</think> are special
// tokens whose text is suppressed from the normal output stream, so
// text-level splitting downstream can never see the boundary.
enum class ReasoningEffort {
    automatic, // no reasoning-specific cap (max_new_tokens still applies)
    none,      // skip reasoning: force </think> immediately
    low,
    medium,
    high,
};

std::string_view to_string(ReasoningEffort effort) noexcept;

// Reasoning-token cap for an effort level; -1 means no cap.
constexpr std::int64_t reasoning_token_cap(ReasoningEffort effort) noexcept
{
    switch (effort) {
    case ReasoningEffort::none: return 0;
    case ReasoningEffort::low: return 128;
    case ReasoningEffort::medium: return 512;
    case ReasoningEffort::high: return 2048;
    case ReasoningEffort::automatic: break;
    }
    return -1;
}

struct GenerationConfig {
    std::uint32_t max_new_tokens = 128;
    SamplingParams sampling;
    std::vector<std::string> stop_sequences;
    bool ignore_eos = false;
    // Do not emit control/user-defined special token text (EOS still stops).
    bool suppress_special_tokens = true;
    ReasoningEffort reasoning_effort = ReasoningEffort::automatic;
    // Explicit reasoning-token cap overriding reasoning_effort.
    // -1 uses the effort level; 0 skips reasoning entirely. Models
    // without think tokens ignore both settings.
    std::int64_t max_reasoning_tokens = -1;
};

struct GeneratedToken {
    std::int32_t id = -1;
    // Answer text delta. Reasoning deltas arrive in reasoning_text.
    std::string text;
    std::string reasoning_text;
    bool is_reasoning = false;
    std::size_t index = 0; // zero-based sampled token index
    bool is_eos = false;
    bool is_stop = false;
    // Last text flush for held-back bytes; id is the last sampled token.
    bool is_final = false;
};

// Return false from the callback to cancel generation after the current token.
using TokenCallback = std::function<bool(const GeneratedToken&)>;

struct GenerationStats {
    std::uint32_t prompt_tokens = 0;
    std::uint32_t generated_tokens = 0; // sampled tokens, including EOS
    std::uint32_t reasoning_tokens = 0; // generated tokens inside think block
    bool reasoning_truncated = false;   // cap forced </think>
    // CPU prefix-cache outcome. prefill_tokens == prompt_tokens - cached.
    std::uint32_t cached_prompt_tokens = 0;
    // Speculative decoding counters (0 when disabled). drafted counts
    // draft proposals, accepted counts proposals the target confirmed;
    // rounds counts batched verification forwards. Acceptance rate is
    // accepted/drafted.
    std::uint32_t speculative_drafted_tokens = 0;
    std::uint32_t speculative_accepted_tokens = 0;
    std::uint32_t speculative_rounds = 0;
    std::uint32_t prefill_tokens = 0;
    std::uint64_t kv_cache_bytes = 0;

    double tokenization_ms = 0.0;
    double prefill_ms = 0.0; // prompt forward pass only
    double ttft_ms = 0.0;    // tokenization + prefill + first sample
    double decode_ms = 0.0;  // forward/sample time after the first token
    double total_ms = 0.0;

    double prompt_tokens_per_second = 0.0;
    double generation_tokens_per_second = 0.0; // (generated-1) / decode_ms
};

struct GenerationResult {
    // Answer text only; reasoning (think block) is separated out.
    std::string text;
    std::string reasoning_text;
    std::vector<std::int32_t> token_ids;
    FinishReason finish_reason = FinishReason::max_tokens;
    GenerationStats stats;
    bool cancelled = false;
};

struct EmbeddingOptions {
    bool normalize = true;
};

struct EmbeddingResult {
    std::vector<float> values;
    std::uint32_t prompt_tokens = 0;
    std::string method;
};

// High-level, CLI-callable inference API. Loading validates the model graph and
// weights; generation is synchronous on the calling thread and streams tokens
// through the callback. Concurrent generate() calls on one Engine are
// serialized. Cancellation is checked between tokens.
class Engine {
public:
    static std::unique_ptr<Engine> load(const std::filesystem::path& model_path,
                                        const EngineOptions& options = {});

    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    Engine(Engine&&) = delete;
    Engine& operator=(Engine&&) = delete;

    const EngineInfo& info() const noexcept;
    const Tokenizer& tokenizer() const noexcept;

    // Drops the cached prefix without unloading the model. The next generate()
    // performs a full prefill.
    void clear_prefix_cache() noexcept;

    // Throws Error(invalid_argument/out_of_range) for impossible generation
    // settings, prompts exceeding the context, or invalid sampler settings.
    // The model is unchanged on failure; the KV cache is reset for each call.
    GenerationResult generate(std::string_view prompt,
                              const GenerationConfig& config,
                              const TokenCallback& callback = {},
                              const std::atomic<bool>* cancel = nullptr);

    // Experimental pooling over the model's token-embedding weights. This is
    // not a dedicated embedding-model encoder: it is deterministic and uses
    // real model weights, but semantic quality may be lower than a purpose-
    // built embedding model. No generation or KV state is used.
    EmbeddingResult embed(std::string_view text,
                          const EmbeddingOptions& options = {});

private:
    Engine();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::runtime
