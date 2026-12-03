#pragma once

#include "llama_model.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace nexus::runtime::detail {

struct GpuLlamaInfo {
    bool available = false;
    std::string device;
    std::string error;
    std::uint32_t layer_count = 0;
    std::uint32_t context_length = 0;
    std::uint64_t weight_bytes = 0;
    std::uint64_t kv_cache_bytes = 0;
    std::uint64_t allocated_bytes = 0;
    // GPU KV paging state. When kv_paged is false the KV cache is flat and
    // kv_cache_bytes is the full context allocation.
    bool kv_paged = false;
    std::uint32_t kv_page_size = 0;
    std::uint32_t kv_pages_allocated = 0;
    std::uint32_t kv_pages_used = 0;
    std::uint64_t kv_page_allocations = 0;
    std::uint64_t kv_page_reuses = 0;
    // Host <-> device traffic for token/prefill data (weights excluded).
    std::uint64_t uploaded_bytes = 0;
    std::uint64_t downloaded_bytes = 0;
    bool output_head_on_gpu = false;
};

// GPU Llama decoder for the first N layers. Weights are expanded to F32 in
// device-local memory, so VRAM use is roughly 4 bytes per parameter. CPU remains
// responsible for token embedding and, in hybrid mode, the remaining layers.
// Attention and KV cache stay on the GPU for the offloaded layers.
class GpuLlama {
public:
    static std::unique_ptr<GpuLlama> create(const LlamaModel& model,
                                            std::uint32_t layer_count,
                                            std::uint32_t context_length,
                                            bool include_output_head,
                                            std::uint32_t prefill_batch_size,
                                            bool gpu_kv_paging,
                                            std::uint32_t gpu_kv_page_size,
                                            std::string& error);

    ~GpuLlama();

    GpuLlama(const GpuLlama&) = delete;
    GpuLlama& operator=(const GpuLlama&) = delete;

    const GpuLlamaInfo& info() const noexcept;

    // input/output are [embedding_length] F32 on the host. Layers are executed
    // in order [layer_begin, layer_end), using absolute RoPE positions and
    // per-layer KV cache storage.
    bool forward_layers(const float* input, std::uint32_t layer_begin,
                        std::uint32_t layer_end, std::uint32_t position,
                        float* output, std::string& error);

    // Final RMSNorm + output projection, writing [vocabulary_size] logits.
    bool forward_head(const float* input, float* logits, std::string& error);

    // Full-GPU fast path: uploads the embedding once, runs every layer and,
    // when produce_logits is true, the output head. Nothing is downloaded.
    bool forward_token_full(const float* input, std::uint32_t position,
                            bool produce_logits, std::string& error);

    // Copies row `row` of the last batched prefill result into the single-token
    // buffer and runs the output head on the GPU without a host round-trip.
    bool forward_head_from_batch(std::uint32_t row, std::string& error);

    // Downloads the last GPU logits into a host buffer.
    bool read_logits(float* output, std::string& error);

    // Releases logical KV pages for a new generation; storage is retained for
    // reuse. No-op in flat KV mode.
    void reset_kv_cache() noexcept;

    // Rewinds the sequence to `length` positions. In paged mode, logical pages
    // beyond the requested length are returned to the free list. In flat mode
    // no page table exists; the caller simply prefills from the new position.
    bool rewind_kv_cache(std::uint32_t length, std::string& error);

    // Compacts paged GPU KV storage to the pages used by the last sequence,
    // releasing unused driver allocations. No-op in flat mode.
    bool trim_kv_cache(std::string& error);

    // Samples one token from the last GPU logits buffer. The caller supplies the
    // uniform target for stochastic sampling so the CPU and GPU random streams
    // stay identical. Returns false when unsupported; the caller must fall back
    // to CPU sampling.
    bool sample_logits(float temperature, std::int32_t top_k, float top_p,
                       float target, bool greedy, std::int32_t& token,
                       std::string& error);
    bool sampling_available() const;

    // Diagnostic entry point: uploads host logits and samples them on the GPU.
    bool sample_host_logits(const float* values, std::uint32_t count,
                            float temperature, std::int32_t top_k,
                            float top_p, float target, bool greedy,
                            std::int32_t& token, std::string& error);

    // Batched prefill for all GPU layers. input/output are
    // [token_count, embedding_length] F32 host buffers.
    bool forward_prefill_layers(const float* input, std::uint32_t token_count,
                                std::uint32_t start_position, float* output,
                                bool download_output, std::string& error);

    static std::uint64_t estimate_layer_bytes(const LlamaModel& model,
                                              std::uint32_t layer_begin,
                                              std::uint32_t layer_end);
    static std::uint64_t estimate_output_head_bytes(const LlamaModel& model);
    // Activations, staging, and small control buffers. KV storage is excluded
    // because the caller budgets it from the configured context length.
    static std::uint64_t estimate_runtime_bytes(const LlamaModel& model,
                                                std::uint32_t context_length,
                                                bool include_output_head,
                                                std::uint32_t prefill_batch_size);

private:
    GpuLlama();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::runtime::detail
