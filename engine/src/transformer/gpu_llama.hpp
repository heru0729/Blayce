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

    // Batched prefill for all GPU layers. input/output are
    // [token_count, embedding_length] F32 host buffers.
    bool forward_prefill_layers(const float* input, std::uint32_t token_count,
                                std::uint32_t start_position, float* output,
                                std::string& error);

    static std::uint64_t estimate_layer_bytes(const LlamaModel& model,
                                              std::uint32_t layer_begin,
                                              std::uint32_t layer_end);
    static std::uint64_t estimate_output_head_bytes(const LlamaModel& model);

private:
    GpuLlama();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::runtime::detail
