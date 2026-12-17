#include "nexus/runtime/engine.h"

#include "core/gpu_memory.hpp"
#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/kv_cache.h"
#include "nexus/runtime/log.h"
#include "nexus/runtime/speculative.h"
#include "../transformer/llama_model.hpp"
#if defined(NEXUS_HAS_VULKAN)
#include "../transformer/gpu_llama.hpp"
#endif
#include "nexus/runtime/vulkan.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace nexus::runtime {
namespace {

using Clock = std::chrono::steady_clock;

double elapsed_ms(Clock::time_point start, Clock::time_point end)
{
    return std::chrono::duration<double, std::milli>(end - start).count();
}

bool valid_utf8_continuation(unsigned char byte)
{
    return (byte & 0xC0U) == 0x80U;
}

// Largest prefix of `text` no longer than `limit` that ends on a complete
// UTF-8 sequence boundary. Invalid bytes are treated as one-byte units so a
// stream cannot stall on malformed model output.
std::size_t complete_utf8_prefix(std::string_view text, std::size_t limit)
{
    std::size_t index = 0;
    while (index < text.size()) {
        const auto lead = static_cast<unsigned char>(text[index]);
        std::size_t length = 1;
        if (lead < 0x80U) {
            length = 1;
        } else if (lead >= 0xC2U && lead <= 0xDFU) {
            length = 2;
        } else if (lead >= 0xE0U && lead <= 0xEFU) {
            length = 3;
        } else if (lead >= 0xF0U && lead <= 0xF4U) {
            length = 4;
        } else {
            length = 1; // invalid lead, emit one byte
        }

        if (length > 1) {
            if (index + length > text.size()) {
                break; // incomplete sequence at end of buffer
            }
            bool valid = true;
            for (std::size_t j = 1; j < length; ++j) {
                if (!valid_utf8_continuation(
                        static_cast<unsigned char>(text[index + j]))) {
                    valid = false;
                    break;
                }
            }
            if (valid && length == 3) {
                const auto second = static_cast<unsigned char>(text[index + 1]);
                if ((lead == 0xE0U && second < 0xA0U) ||
                    (lead == 0xEDU && second > 0x9FU)) {
                    valid = false;
                }
            }
            if (valid && length == 4) {
                const auto second = static_cast<unsigned char>(text[index + 1]);
                if ((lead == 0xF0U && second < 0x90U) ||
                    (lead == 0xF4U && second > 0x8FU)) {
                    valid = false;
                }
            }
            if (!valid) {
                length = 1;
            }
        }

        if (index + length > limit) {
            break;
        }
        index += length;
    }
    return index;
}

class StopTextBuffer {
public:
    explicit StopTextBuffer(std::vector<std::string> stop_sequences)
        : stops_(std::move(stop_sequences))
    {
        for (const auto& stop : stops_) {
            if (stop.empty()) {
                fail(ErrorCode::invalid_argument, "stop sequences must not be empty");
            }
            max_stop_length_ = std::max(max_stop_length_, stop.size());
        }
    }

    struct Feed {
        std::string text;
        bool stopped = false;
    };

    Feed feed(std::string_view raw)
    {
        pending_.append(raw);
        std::size_t earliest = std::string::npos;
        std::size_t earliest_length = 0;
        for (const auto& stop : stops_) {
            const auto found = pending_.find(stop);
            if (found == std::string::npos) {
                continue;
            }
            if (found < earliest ||
                (found == earliest && stop.size() > earliest_length)) {
                earliest = found;
                earliest_length = stop.size();
            }
        }
        if (earliest != std::string::npos) {
            std::string text = pending_.substr(0, earliest);
            pending_.clear();
            return Feed{std::move(text), true};
        }

        const std::size_t holdback =
            max_stop_length_ > 1 ? max_stop_length_ - 1 : 0;
        const std::size_t limit =
            pending_.size() > holdback ? pending_.size() - holdback : 0;
        const std::size_t emit = complete_utf8_prefix(pending_, limit);
        if (emit == 0) {
            return {};
        }
        std::string text = pending_.substr(0, emit);
        pending_.erase(0, emit);
        return Feed{std::move(text), false};
    }

    std::string flush()
    {
        // A max-token cutoff can land in the middle of a multi-byte UTF-8
        // sequence. Never emit a truncated sequence; clients would render it
        // as a replacement character.
        const std::size_t complete =
            complete_utf8_prefix(pending_, pending_.size());
        std::string text = pending_.substr(0, complete);
        pending_.clear();
        return text;
    }

private:
    std::vector<std::string> stops_;
    std::string pending_;
    std::size_t max_stop_length_ = 0;
};

std::uint64_t tensor_storage_bytes(const Tensor& tensor)
{
    return tensor.storage_bytes();
}

std::uint64_t workspace_bytes(const detail::LlamaWorkspace& workspace)
{
    return tensor_storage_bytes(workspace.x) +
           tensor_storage_bytes(workspace.h) +
           tensor_storage_bytes(workspace.tmp) +
           tensor_storage_bytes(workspace.q) +
           tensor_storage_bytes(workspace.k) +
           tensor_storage_bytes(workspace.v) +
           tensor_storage_bytes(workspace.qkv) +
           tensor_storage_bytes(workspace.attn) +
           tensor_storage_bytes(workspace.gate) +
           tensor_storage_bytes(workspace.up) +
           tensor_storage_bytes(workspace.gate_up) +
           tensor_storage_bytes(workspace.ffn) +
           tensor_storage_bytes(workspace.logits) +
           tensor_storage_bytes(workspace.scores);
}

std::uint64_t batch_workspace_bytes(const detail::LlamaBatchWorkspace& workspace)
{
    return tensor_storage_bytes(workspace.x) +
           tensor_storage_bytes(workspace.h) +
           tensor_storage_bytes(workspace.tmp) +
           tensor_storage_bytes(workspace.q) +
           tensor_storage_bytes(workspace.k) +
           tensor_storage_bytes(workspace.v) +
           tensor_storage_bytes(workspace.qkv) +
           tensor_storage_bytes(workspace.attn) +
           tensor_storage_bytes(workspace.gate) +
           tensor_storage_bytes(workspace.up) +
           tensor_storage_bytes(workspace.gate_up) +
           tensor_storage_bytes(workspace.ffn) +
           tensor_storage_bytes(workspace.last_h) +
           tensor_storage_bytes(workspace.logits) +
           tensor_storage_bytes(workspace.scores);
}

} // namespace

std::string_view to_string(FinishReason reason) noexcept
{
    switch (reason) {
    case FinishReason::eos: return "eos";
    case FinishReason::stop_sequence: return "stop_sequence";
    case FinishReason::max_tokens: return "max_tokens";
    case FinishReason::cancelled: return "cancelled";
    }
    return "unknown";
}

std::string_view to_string(ReasoningEffort effort) noexcept
{
    switch (effort) {
    case ReasoningEffort::automatic: return "automatic";
    case ReasoningEffort::none: return "none";
    case ReasoningEffort::low: return "low";
    case ReasoningEffort::medium: return "medium";
    case ReasoningEffort::high: return "high";
    }
    return "unknown";
}

std::string_view to_string(BackendPreference preference) noexcept
{
    switch (preference) {
    case BackendPreference::automatic: return "automatic";
    case BackendPreference::cpu: return "cpu";
    case BackendPreference::vulkan: return "vulkan";
    }
    return "unknown";
}

struct Engine::Impl {
    std::shared_ptr<GgufModel> gguf;
    std::unique_ptr<CpuBackend> backend;
    std::unique_ptr<Tokenizer> tokenizer;
    std::unique_ptr<detail::LlamaModel> model;
    std::unique_ptr<KVCache> cache;
#if defined(NEXUS_HAS_VULKAN)
    std::unique_ptr<detail::GpuLlama> gpu;
#endif
    detail::GpuMemoryReservation gpu_reservation;
    std::uint32_t gpu_layers = 0;
    bool gpu_has_head = false;
    std::vector<float> gpu_hidden;
    std::vector<float> gpu_prefill_hidden;

    MemoryPool workspace_pool{64};
    detail::LlamaWorkspace workspace;
    detail::LlamaBatchWorkspace batch_workspace;
    // Speculative decoding draft model (null when disabled). The draft
    // runs on CPU with its own KV cache; the target verifies drafts with
    // verify_workspace in one batched forward per round.
    std::shared_ptr<GgufModel> draft_gguf;
    std::unique_ptr<detail::LlamaModel> draft_model;
    std::unique_ptr<KVCache> draft_cache;
    detail::LlamaWorkspace draft_workspace;
    detail::LlamaBatchWorkspace draft_batch_workspace;
    detail::LlamaBatchWorkspace verify_workspace;
    std::uint32_t speculative_draft_tokens = 0;
    std::vector<float> verify_logits;
    std::uint32_t prefill_batch_size = 0;
    bool gpu_kv_trim_after_generation = true;
    bool prefix_cache = true;
    std::uint32_t prefix_cache_max_tokens = 0;
    std::vector<std::int32_t> reusable_tokens;
    EngineInfo info;
    bool add_bos = true;
    bool parse_special_tokens = true;
    std::mutex generation_mutex;

    const Tensor& forward(std::int32_t token, std::uint32_t position,
                          bool read_gpu_logits = true)
    {
        (void)read_gpu_logits;
#if defined(NEXUS_HAS_VULKAN)
        if (gpu && gpu_layers != 0) {
            const auto& config = model->config();
            model->embedding_token(token, workspace.x, backend->context());
            std::memcpy(gpu_hidden.data(), workspace.x.f32_data(),
                        gpu_hidden.size() * sizeof(float));
            std::string gpu_error;
            if (gpu_has_head) {
                if (!gpu->forward_token_full(gpu_hidden.data(), position, true,
                                             gpu_error)) {
                    fail(ErrorCode::internal,
                         "Vulkan forward failed: " + gpu_error);
                }
                if (read_gpu_logits &&
                    !gpu->read_logits(workspace.logits.f32_data(), gpu_error)) {
                    fail(ErrorCode::internal,
                         "Vulkan logits readback failed: " + gpu_error);
                }
                cache->set_length(position + 1);
                return workspace.logits;
            }
            if (!gpu->forward_layers(gpu_hidden.data(), 0, gpu_layers,
                                     position, gpu_hidden.data(), gpu_error)) {
                fail(ErrorCode::internal,
                     "Vulkan forward failed: " + gpu_error);
            }
            std::memcpy(workspace.x.f32_data(), gpu_hidden.data(),
                        gpu_hidden.size() * sizeof(float));
            model->forward_layers(workspace.x, gpu_layers,
                                  config.layer_count, position, *cache,
                                  workspace, backend->context());
            model->forward_final(workspace.x, workspace,
                                 backend->context());
            cache->set_length(position + 1);
            return workspace.logits;
        }
#endif
        return model->forward_token(token, position, *cache, workspace,
                                    backend->context());
    }
};

Engine::Engine()
    : impl_(std::make_unique<Impl>())
{
}

Engine::~Engine() = default;

std::unique_ptr<Engine> Engine::load(const std::filesystem::path& model_path,
                                     const EngineOptions& options)
{
    const auto load_start = Clock::now();
    auto engine = std::unique_ptr<Engine>(new Engine());
    auto& impl = *engine->impl_;
    const auto report = [&](std::string_view stage) {
        if (options.load_progress) {
            options.load_progress(stage);
        }
    };
    const auto checkpoint = [&]() {
        if (options.cancel != nullptr && options.cancel->load()) {
            fail(ErrorCode::cancelled, "model load cancelled");
        }
    };

    report("opening_model");
    checkpoint();

#if !defined(NEXUS_HAS_VULKAN)
    if (options.backend == BackendPreference::vulkan) {
        fail(ErrorCode::backend_unavailable,
             "Vulkan was requested but this build has no Vulkan backend");
    }
#endif
    impl.gguf = GgufModel::open(model_path);
    impl.backend = std::make_unique<CpuBackend>(options.threads);
    report("loading_tokenizer");
    checkpoint();
    impl.tokenizer = create_tokenizer(*impl.gguf);
    report("loading_weights");
    checkpoint();
    impl.model = detail::LlamaModel::load(impl.gguf);
    checkpoint();

    if (options.memory_budget.ram_bytes != 0 &&
        impl.model->weight_bytes() > options.memory_budget.ram_bytes) {
        fail(ErrorCode::out_of_range,
             "RAM budget exceeded by model weights: " +
                 std::to_string(impl.model->weight_bytes()) +
                 " bytes required, " +
                 std::to_string(options.memory_budget.ram_bytes) +
                 " bytes budgeted");
    }

    const auto& config = impl.model->config();
    if (impl.tokenizer->vocabulary_size() != config.vocabulary_size) {
        fail(ErrorCode::malformed_file,
             "tokenizer vocabulary size " +
                 std::to_string(impl.tokenizer->vocabulary_size()) +
                 " does not match token embedding rows " +
                 std::to_string(config.vocabulary_size));
    }

    // Default (0) caps at 8192: using the model maximum (131072 for
    // 7B-class Qwen2/DeepSeek/Phi-3.5) inflates the KV-cache estimate
    // enough to push GPU placement into a slow hybrid/CPU split and
    // wastes workspace. An explicit context_length is honoured as-is.
    constexpr std::uint32_t kDefaultContextCap = 8192;
    std::uint32_t context =
        options.context_length == 0
            ? std::min(config.context_length, kDefaultContextCap)
            : options.context_length;
    if (context == 0) {
        fail(ErrorCode::invalid_argument, "context length must be > 0");
    }
    if (context > config.context_length) {
        fail(ErrorCode::out_of_range,
             "requested context " + std::to_string(context) +
                 " exceeds model context " + std::to_string(config.context_length));
    }

    impl.add_bos = options.add_bos.value_or(
        impl.tokenizer->metadata_add_bos().value_or(true));
    impl.parse_special_tokens = options.parse_special_tokens;
    if (impl.add_bos && impl.tokenizer->bos_token_id() < 0) {
        fail(ErrorCode::invalid_argument,
             "add_bos is enabled but the tokenizer has no BOS token; set "
             "EngineOptions::add_bos=false");
    }

    report("allocating_workspace");
    checkpoint();
    impl.cache = std::make_unique<KVCache>(
        config.layer_count, config.head_count_kv, config.head_dim, context,
        impl.workspace_pool,
        options.kv_page_size == 0 ? KVCache::default_page_size
                                  : options.kv_page_size,
        options.kv_cache_dtype);
    impl.workspace =
        impl.model->allocate_workspace(impl.workspace_pool, context);
    checkpoint();
    impl.gpu_kv_trim_after_generation =
        options.gpu_kv_trim_after_generation;
    impl.prefix_cache = options.prefix_cache;
    impl.prefix_cache_max_tokens = options.prefix_cache_max_tokens;
    if (options.prefill_batch_size != 0) {
        impl.prefill_batch_size =
            std::min(options.prefill_batch_size, context);
        if (impl.prefill_batch_size > 0) {
            impl.batch_workspace = impl.model->allocate_batch_workspace(
                impl.workspace_pool, impl.prefill_batch_size, context);
        }
    }

    if (!options.speculative_draft_model_path.empty()) {
        // Speculative decoding is CPU-only in this version: the batched
        // verification forward and the draft model both run through the
        // CPU graph. Refuse an explicit Vulkan request instead of
        // silently ignoring either setting.
        if (options.backend == BackendPreference::vulkan) {
            fail(ErrorCode::invalid_argument,
                 "speculative decoding currently requires the CPU backend; "
                 "remove speculative_draft_model_path or use "
                 "BackendPreference::cpu/automatic");
        }
        if (options.speculative_draft_tokens == 0 ||
            options.speculative_draft_tokens > 32) {
            fail(ErrorCode::invalid_argument,
                 "speculative_draft_tokens must be in [1, 32]");
        }
        report("loading_draft_model");
        checkpoint();
        impl.draft_gguf =
            GgufModel::open(options.speculative_draft_model_path);
        impl.draft_model = detail::LlamaModel::load(impl.draft_gguf);
        const auto& draft_config = impl.draft_model->config();
        if (draft_config.vocabulary_size != config.vocabulary_size) {
            fail(ErrorCode::invalid_argument,
                 "draft model vocabulary size " +
                     std::to_string(draft_config.vocabulary_size) +
                     " does not match target vocabulary size " +
                     std::to_string(config.vocabulary_size) +
                     "; speculative decoding needs the same tokenizer");
        }
        {
            // Same vocabulary size is not enough: token ids must mean the
            // same text in both models.
            auto draft_tokenizer = create_tokenizer(*impl.draft_gguf);
            if (draft_tokenizer->spec().tokens !=
                impl.tokenizer->spec().tokens) {
                fail(ErrorCode::invalid_argument,
                     "draft model tokenizer tokens differ from the target "
                     "model; speculative decoding needs the same tokenizer");
            }
        }
        if (draft_config.context_length < context) {
            fail(ErrorCode::invalid_argument,
                 "draft model context length " +
                     std::to_string(draft_config.context_length) +
                     " is smaller than the target context " +
                     std::to_string(context));
        }
        impl.speculative_draft_tokens = options.speculative_draft_tokens;
        impl.draft_cache = std::make_unique<KVCache>(
            draft_config.layer_count, draft_config.head_count_kv,
            draft_config.head_dim, context, impl.workspace_pool,
            options.kv_page_size == 0 ? KVCache::default_page_size
                                      : options.kv_page_size,
            options.kv_cache_dtype);
        impl.draft_workspace =
            impl.draft_model->allocate_workspace(impl.workspace_pool, context);
        impl.draft_batch_workspace =
            impl.draft_model->allocate_batch_workspace(
                impl.workspace_pool, std::min<std::uint32_t>(32, context),
                context);
        impl.verify_workspace = impl.model->allocate_batch_workspace(
            impl.workspace_pool,
            std::min(context, impl.speculative_draft_tokens + 1), context);
        impl.verify_logits.assign(
            static_cast<std::size_t>(impl.speculative_draft_tokens + 1) *
                config.vocabulary_size,
            0.0F);
        checkpoint();
    }

#if defined(NEXUS_HAS_VULKAN)
    report("selecting_backend");
    checkpoint();
    if (options.backend != BackendPreference::cpu &&
        !config.vulkan_supported) {
        // Gemma2/Phi-3 graph features (soft-capping, sliding window,
        // post norms, GeGLU, fused projections, LongRoPE factors) are not
        // implemented by the Vulkan shaders. Run on CPU and say so,
        // rather than silently producing wrong GPU results.
        impl.info.backend_reason =
            "Vulkan graph does not implement this model's features "
            "(architecture '" +
            config.architecture + "'; CPU inference selected";
        if (options.backend == BackendPreference::vulkan) {
            fail(ErrorCode::backend_unavailable,
                 "Vulkan was requested but the Vulkan graph does not "
                 "implement this model's features (architecture '" +
                     config.architecture + "'; use the CPU backend");
        }
        log_warn(impl.info.backend_reason);
    }
    if (options.backend != BackendPreference::cpu &&
        config.vulkan_supported && impl.draft_model == nullptr) {
        const VulkanDeviceInfo device = query_preferred_vulkan_device();
        const bool explicit_vulkan =
            options.backend == BackendPreference::vulkan;
        if (!device.available) {
            impl.info.backend_reason = "Vulkan unavailable: " + device.error;
            if (explicit_vulkan) {
                fail(ErrorCode::backend_unavailable,
                     "Vulkan was requested but is unavailable: " + device.error);
            }
        } else {
            const std::uint64_t reserve = std::max<std::uint64_t>(
                512ULL * 1024 * 1024,
                device.device_local_memory_bytes / 10);
            std::uint64_t usable =
                device.device_local_memory_bytes > reserve
                    ? device.device_local_memory_bytes - reserve
                    : 0;
            // Heap size alone cannot see other processes (desktop,
            // browser, a resident engine). When the driver reports a
            // memory budget, cap placement by it: on an 8 GiB card the
            // full 7B placement estimates ~5.4 GiB, which fits the heap
            // but still OOMs if ~2.5 GiB is already in use elsewhere.
            if (device.device_local_budget_bytes != 0) {
                usable = std::min(usable, device.device_local_budget_bytes);
            }
            const std::uint64_t budgeted_usable =
                options.memory_budget.vram_bytes == 0
                    ? usable
                    : std::min(usable, options.memory_budget.vram_bytes);
            const std::uint64_t kv_per_layer =
                static_cast<std::uint64_t>(2) * context *
                config.head_count_kv * config.head_dim * sizeof(float);
            const auto runtime_estimate = [&](bool include_head) {
                return detail::GpuLlama::estimate_runtime_bytes(
                    *impl.model, context, include_head,
                    include_head ? impl.prefill_batch_size : 0);
            };
            const auto estimated_gpu_bytes = [&](std::uint32_t layers,
                                                 bool include_head) {
                std::uint64_t bytes =
                    detail::GpuLlama::estimate_layer_bytes(
                        *impl.model, 0, layers) +
                    kv_per_layer * layers + runtime_estimate(include_head);
                if (options.gpu_kv_paging) {
                    // Paged KV growth allocates the doubled pool before
                    // freeing the old one, so peak KV is 1.5x the final
                    // size. Budget the peak, not the steady state,
                    // otherwise growth OOMs mid-generation.
                    bytes += kv_per_layer * layers / 2;
                }
                if (include_head) {
                    bytes +=
                        detail::GpuLlama::estimate_output_head_bytes(*impl.model);
                }
                return bytes;
            };
            // Other engines in this process may already hold reservations.
            const std::uint64_t available_usable =
                detail::GpuMemoryManager::instance().available_bytes(
                    budgeted_usable);
            const std::uint64_t base_overhead = runtime_estimate(false);
            const std::uint64_t available_for_layers =
                available_usable > base_overhead
                    ? available_usable - base_overhead
                    : 0;
            const std::uint64_t full_need =
                estimated_gpu_bytes(config.layer_count, true);
            const std::uint64_t per_layer =
                detail::GpuLlama::estimate_layer_bytes(*impl.model, 0, 1) +
                kv_per_layer +
                (options.gpu_kv_paging ? kv_per_layer / 2 : 0);

            std::uint32_t selected_layers = 0;
            bool include_head = false;
            if (full_need <= available_usable) {
                selected_layers = config.layer_count;
                include_head = true;
            } else if (per_layer != 0 && available_for_layers >= per_layer) {
                const std::uint64_t fit = available_for_layers / per_layer;
                selected_layers = static_cast<std::uint32_t>(
                    std::min<std::uint64_t>(fit, config.layer_count - 1));
                include_head = false;
            }
            if (options.gpu_layers != 0) {
                selected_layers = std::min(options.gpu_layers,
                                           config.layer_count);
                include_head =
                    selected_layers == config.layer_count &&
                    estimated_gpu_bytes(selected_layers, true) <= available_usable;
                if (!include_head && selected_layers == config.layer_count) {
                    --selected_layers;
                }
                if (selected_layers != 0 && per_layer != 0) {
                    const std::uint64_t need =
                        estimated_gpu_bytes(selected_layers, include_head);
                    if (need > available_usable) {
                        const std::uint64_t fit =
                            available_for_layers / per_layer;
                        selected_layers = static_cast<std::uint32_t>(
                            std::min<std::uint64_t>(
                                fit, std::max<std::uint32_t>(
                                         selected_layers - 1, 0)));
                        include_head = false;
                    }
                }
            }

            // Placement breakdown, always logged: hybrid placement is
            // otherwise impossible to diagnose after the fact (which
            // term ate the budget: reserve, KV, staging, or another
            // engine's reservation?).
            log_info(
                "Vulkan placement: heap=" +
                std::to_string(device.device_local_memory_bytes) +
                " reserve=" + std::to_string(reserve) +
                " usable=" + std::to_string(budgeted_usable) +
                " other_reservations=" +
                std::to_string(budgeted_usable > available_usable
                                   ? budgeted_usable - available_usable
                                   : 0) +
                " available=" + std::to_string(available_usable) +
                " full_need=" + std::to_string(full_need) +
                " per_layer=" + std::to_string(per_layer) +
                " kv_per_layer=" + std::to_string(kv_per_layer) +
                " runtime_overhead=" + std::to_string(base_overhead) +
                " selected_layers=" + std::to_string(selected_layers) +
                "/" + std::to_string(config.layer_count) +
                " include_head=" + (include_head ? "true" : "false"));
            if (selected_layers == 0) {
                impl.info.backend_reason =
                    "Vulkan available but the VRAM budget cannot hold one layer";
                if (explicit_vulkan) {
                    fail(ErrorCode::out_of_range,
                         "Vulkan is available but the VRAM budget cannot hold "
                         "one layer of this model");
                }
            } else {
                // Reserve, then create. If creation still runs out of
                // device memory (the estimate cannot see every other
                // process, and WDDM budgets shift), halve the GPU layer
                // count and retry as a hybrid placement instead of
                // failing the load. Only non-OOM errors are fatal for an
                // explicit Vulkan request.
                std::string gpu_error;
                std::string oom_note;
                for (;;) {
                    std::string reserve_error;
                    const std::uint64_t need =
                        estimated_gpu_bytes(selected_layers, include_head);
                    if (!impl.gpu_reservation.reserve(need, budgeted_usable,
                                                      reserve_error)) {
                        gpu_error = "GPU memory reservation failed: " +
                                    reserve_error;
                        if (selected_layers <= 1) {
                            break;
                        }
                        selected_layers = std::max<std::uint32_t>(
                            1U, selected_layers / 2U);
                        include_head = false;
                        continue;
                    }
                    impl.gpu = detail::GpuLlama::create(
                        *impl.model, selected_layers, context, include_head,
                        include_head ? impl.prefill_batch_size : 0,
                        options.gpu_kv_paging, options.gpu_kv_page_size,
                        gpu_error);
                    if (impl.gpu) {
                        break;
                    }
                    impl.gpu_reservation.release();
                    const bool oom =
                        gpu_error.find("OUT_OF_DEVICE_MEMORY") !=
                        std::string::npos;
                    if (!oom || selected_layers <= 1) {
                        break;
                    }
                    oom_note = "GPU out of memory at " +
                               std::to_string(selected_layers) +
                               " layer(s); retrying with fewer";
                    log_warn(oom_note + ": " + gpu_error);
                    selected_layers = std::max<std::uint32_t>(
                        1U, selected_layers / 2U);
                    include_head = false;
                }
                if (!impl.gpu) {
                    const bool oom =
                        gpu_error.find("OUT_OF_DEVICE_MEMORY") !=
                        std::string::npos;
                    if (explicit_vulkan && !oom) {
                        fail(ErrorCode::backend_unavailable,
                             "Vulkan initialization failed: " + gpu_error);
                    }
                    impl.info.backend_reason =
                        "Vulkan placement fell back to CPU: " + gpu_error;
                    log_warn(impl.info.backend_reason);
                } else {
                    impl.gpu_layers = selected_layers;
                    impl.gpu_has_head = include_head;
                    impl.gpu_hidden.assign(config.embedding_length, 0.0F);
                    impl.info.gpu_name = impl.gpu->info().device;
                    impl.info.gpu_layers = selected_layers;
                    impl.info.gpu_weight_bytes =
                        impl.gpu->info().weight_bytes;
                    impl.info.gpu_kv_cache_bytes =
                        impl.gpu->info().kv_cache_bytes;
                    impl.info.gpu_allocated_bytes =
                        impl.gpu->info().allocated_bytes;
                    impl.info.gpu_reserved_bytes =
                        impl.gpu_reservation.bytes();
                    impl.info.process_gpu_reserved_bytes =
                        detail::GpuMemoryManager::instance().reserved_bytes();
                    impl.info.gpu_kv_paged = impl.gpu->info().kv_paged;
                    impl.info.gpu_kv_page_size = impl.gpu->info().kv_page_size;
                    impl.info.gpu_kv_pages_allocated =
                        impl.gpu->info().kv_pages_allocated;
                    impl.info.gpu_kv_pages_used = impl.gpu->info().kv_pages_used;
                    impl.info.gpu_kv_page_allocations =
                        impl.gpu->info().kv_page_allocations;
                    impl.info.gpu_kv_page_reuses =
                        impl.gpu->info().kv_page_reuses;
                    impl.info.gpu_uploaded_bytes =
                        impl.gpu->info().uploaded_bytes;
                    impl.info.gpu_downloaded_bytes =
                        impl.gpu->info().downloaded_bytes;
                    if (include_head) {
                        impl.info.backend_name =
                            "NEXUS Vulkan Backend (full GPU)";
                        impl.info.backend_reason =
                            "Weights and KV cache fit device-local VRAM; full GPU";
                    } else {
                        impl.info.backend_name =
                            "NEXUS Vulkan Hybrid Backend (" +
                            std::to_string(selected_layers) + "/" +
                            std::to_string(config.layer_count) + " layers)";
                        impl.info.backend_reason =
                            "Partial VRAM fit; first " +
                            std::to_string(selected_layers) +
                            " layer(s) on GPU, remainder on CPU";
                    }
                    if (!oom_note.empty()) {
                        impl.info.backend_reason +=
                            " (" + oom_note + ")";
                    }
                    log_info("Vulkan inference enabled: " +
                             impl.info.gpu_name + ", layers=" +
                             std::to_string(selected_layers) + "/" +
                             std::to_string(config.layer_count) +
                             ", weights=" +
                             std::to_string(impl.info.gpu_weight_bytes) +
                             " bytes, allocated=" +
                             std::to_string(impl.info.gpu_allocated_bytes) +
                             " bytes, heap=" +
                             std::to_string(
                                 device.device_local_memory_bytes) +
                             " bytes, budget=" +
                             std::to_string(
                                 device.device_local_budget_bytes) +
                             " bytes");
                }
            }
        }
    }
#endif

    impl.info.model_path = model_path.string();
    impl.info.architecture = impl.gguf->architecture();
    impl.info.storage_summary = impl.gguf->info().quantization_summary();
    {
        const std::string template_metadata =
            impl.gguf->metadata_string("tokenizer.chat_template").value_or("");
        const std::string model_name =
            impl.gguf->metadata_string("general.name").value_or("");
        const ChatTemplateInfo chat = detect_chat_template(
            template_metadata, impl.info.architecture, model_name);
        impl.info.chat_template = chat.kind;
        impl.info.chat_template_name = chat.name;
    }
    checkpoint();
    if (impl.info.backend_name.empty()) {
        impl.info.backend_name = impl.backend->info().name;
        if (impl.info.backend_reason.empty()) {
            impl.info.backend_reason =
                "CPU backend selected; no GPU placement was requested or available";
        }
    }
    impl.info.simd = std::string(to_string(impl.backend->simd()));
    impl.info.vocabulary_size = config.vocabulary_size;
    impl.info.context_length = context;
    impl.info.layer_count = config.layer_count;
    impl.info.embedding_length = config.embedding_length;
    impl.info.feed_forward_length = config.feed_forward_length;
    impl.info.head_count = config.head_count;
    impl.info.head_count_kv = config.head_count_kv;
    impl.info.head_dim = config.head_dim;
    impl.info.rope_dimension_count = config.rope_dimension_count;
    impl.info.model_file_bytes = impl.gguf->info().file_size;
    impl.info.weight_bytes = impl.model->weight_bytes();
    const auto kv_pages = impl.cache->page_stats();
    impl.info.kv_cache_bytes =
        impl.cache->capacity_bytes() + impl.info.gpu_kv_cache_bytes;
    impl.info.kv_cache_allocated_bytes =
        impl.cache->memory_bytes() + impl.info.gpu_kv_cache_bytes;
    impl.info.kv_cache_peak_bytes =
        impl.cache->peak_memory_bytes() + impl.info.gpu_kv_cache_bytes;
    impl.info.kv_page_size = kv_pages.page_size;
    impl.info.kv_cache_dtype = options.kv_cache_dtype;
    if (impl.draft_model != nullptr) {
        impl.info.speculative_draft_model_path =
            options.speculative_draft_model_path.string();
        impl.info.speculative_draft_tokens = impl.speculative_draft_tokens;
        const std::string speculative_note =
            "speculative decoding with draft model '" +
            impl.info.speculative_draft_model_path + "' (" +
            std::to_string(impl.speculative_draft_tokens) +
            " draft tokens/round, greedy only, CPU placement)";
        if (impl.info.backend_reason.empty()) {
            impl.info.backend_reason =
                "CPU backend selected; " + speculative_note;
        } else {
            impl.info.backend_reason += "; " + speculative_note;
        }
    }
    impl.info.kv_page_allocations = kv_pages.allocation_count;
    impl.info.kv_page_reuses = kv_pages.reuse_count;
    impl.info.kv_internal_fragmentation_slots =
        kv_pages.internal_fragmentation_slots;
    impl.info.prefill_batch_size =
        (impl.gpu_layers == 0 || impl.gpu_has_head)
            ? impl.prefill_batch_size
            : 0;
    impl.info.memory_budget_ram_bytes = options.memory_budget.ram_bytes;
    impl.info.memory_budget_vram_bytes = options.memory_budget.vram_bytes;
    impl.info.memory_budget_shared_gpu_bytes =
        options.memory_budget.shared_gpu_bytes;
    impl.info.gpu_reserved_bytes = impl.gpu_reservation.bytes();
    impl.info.process_gpu_reserved_bytes =
        detail::GpuMemoryManager::instance().reserved_bytes();
    {
        const std::uint64_t cpu_kv_per_layer =
            static_cast<std::uint64_t>(2) * context * config.head_count_kv *
            config.head_dim * impl.cache->element_bytes();
        const std::uint64_t cpu_layers =
            config.layer_count - std::min(impl.gpu_layers, config.layer_count);
        const std::uint64_t cpu_kv_bytes = cpu_kv_per_layer * cpu_layers;
        const std::uint64_t workspace_ram =
            workspace_bytes(impl.workspace) +
            batch_workspace_bytes(impl.batch_workspace) +
            impl.cache->metadata_bytes();
        // Weights placed on the GPU live in VRAM, not RAM; counting the
        // whole model here overestimated RAM for full-GPU loads and
        // could reject them against --ram-budget-mib. CPU-resident
        // weights are the remainder (mmap pages the CPU actually reads).
        const std::uint64_t gpu_weight_bytes =
            std::min(impl.info.gpu_weight_bytes,
                     impl.model->weight_bytes());
        const std::uint64_t cpu_weight_bytes =
            impl.model->weight_bytes() - gpu_weight_bytes;
        std::uint64_t draft_ram_bytes = 0;
        if (impl.draft_model != nullptr) {
            draft_ram_bytes = impl.draft_model->weight_bytes() +
                              impl.draft_cache->capacity_bytes() +
                              workspace_bytes(impl.draft_workspace) +
                              batch_workspace_bytes(
                                  impl.draft_batch_workspace) +
                              batch_workspace_bytes(impl.verify_workspace) +
                              impl.verify_logits.size() * sizeof(float);
        }
        impl.info.estimated_ram_bytes =
            cpu_weight_bytes + cpu_kv_bytes + workspace_ram + draft_ram_bytes;
        if (options.memory_budget.ram_bytes != 0 &&
            impl.info.estimated_ram_bytes > options.memory_budget.ram_bytes) {
            const auto gib = [](std::uint64_t bytes) {
                const double value =
                    static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
                char buffer[32];
                std::snprintf(buffer, sizeof(buffer), "%.2f GiB", value);
                return std::string(buffer);
            };
            fail(ErrorCode::out_of_range,
                 "RAM budget exceeded: estimated " +
                     gib(impl.info.estimated_ram_bytes) + " required, " +
                     gib(options.memory_budget.ram_bytes) +
                     " budgeted (CPU weights " + gib(cpu_weight_bytes) +
                     ", CPU KV " + gib(cpu_kv_bytes) + ", workspace " +
                     gib(workspace_ram) +
                     "). Reduce --context, use a smaller quantization, "
                     "or raise --ram-budget-mib.");
        }
    }
    impl.info.add_bos = impl.add_bos;
    impl.info.load_time_ms = elapsed_ms(load_start, Clock::now());

    report("ready");
    checkpoint();
    log_info("NEXUS Engine loaded: " + impl.info.model_path + ", architecture=" +
             impl.info.architecture + ", backend=" + impl.info.backend_name +
             ", gpu_layers=" + std::to_string(impl.info.gpu_layers) + "/" +
             std::to_string(impl.info.layer_count) + ", context=" +
             std::to_string(impl.info.context_length) +
             ", estimated_ram_bytes=" +
             std::to_string(impl.info.estimated_ram_bytes) + ", load_ms=" +
             std::to_string(impl.info.load_time_ms));
    return engine;
}

const EngineInfo& Engine::info() const noexcept
{
    return impl_->info;
}

const Tokenizer& Engine::tokenizer() const noexcept
{
    return *impl_->tokenizer;
}

void Engine::clear_prefix_cache() noexcept
{
    if (impl_) {
        impl_->reusable_tokens.clear();
    }
}

EmbeddingResult Engine::embed(std::string_view text,
                              const EmbeddingOptions& options)
{
    if (text.empty()) {
        fail(ErrorCode::invalid_argument, "embedding input must not be empty");
    }
    std::unique_lock lock(impl_->generation_mutex);
    const auto tokens = impl_->tokenizer->encode(
        text, EncodeOptions{false, impl_->parse_special_tokens});
    if (tokens.empty()) {
        fail(ErrorCode::invalid_argument,
             "embedding input produced no tokens");
    }
    const std::uint32_t hidden =
        impl_->model->config().embedding_length;
    if (hidden == 0 || impl_->workspace.x.numel() < hidden) {
        fail(ErrorCode::invalid_state,
             "model has no usable token embedding workspace");
    }
    std::vector<double> sum(hidden, 0.0);
    std::uint32_t used = 0;
    for (const std::int32_t token : tokens) {
        if (impl_->tokenizer->is_special(token)) {
            continue;
        }
        impl_->model->embedding_token(
            token, impl_->workspace.x, impl_->backend->context());
        const float* row = impl_->workspace.x.f32_data();
        for (std::uint32_t index = 0; index < hidden; ++index) {
            sum[index] += row[index];
        }
        ++used;
    }
    if (used == 0) {
        fail(ErrorCode::invalid_argument,
             "embedding input contained only special tokens");
    }
    EmbeddingResult result;
    result.values.resize(hidden);
    double norm = 0.0;
    for (std::uint32_t index = 0; index < hidden; ++index) {
        const double mean = sum[index] / used;
        result.values[index] = static_cast<float>(mean);
        norm += mean * mean;
    }
    if (options.normalize) {
        norm = std::sqrt(norm);
        if (!(norm > 0.0)) {
            fail(ErrorCode::internal,
                 "embedding vector has zero norm");
        }
        for (float& value : result.values) {
            value = static_cast<float>(value / norm);
        }
    }
    result.prompt_tokens = static_cast<std::uint32_t>(tokens.size());
    result.method = "mean_token_embedding";
    return result;
}

GenerationResult Engine::generate(std::string_view prompt,
                                  const GenerationConfig& config,
                                  const TokenCallback& callback,
                                  const std::atomic<bool>* cancel)
{
    if (config.max_new_tokens == 0) {
        fail(ErrorCode::invalid_argument, "max_new_tokens must be > 0");
    }
    if (config.max_reasoning_tokens < -1) {
        fail(ErrorCode::invalid_argument,
             "max_reasoning_tokens must be -1 or >= 0");
    }
    for (const auto& stop : config.stop_sequences) {
        if (stop.empty()) {
            fail(ErrorCode::invalid_argument, "stop sequences must not be empty");
        }
    }

    std::unique_lock lock(impl_->generation_mutex);
    const auto start = Clock::now();

    Sampler sampler(config.sampling); // validates sampling settings
    const bool speculative_enabled = impl_->draft_model != nullptr;
    if (speculative_enabled) {
        // Exactness argument only holds for greedy argmax verification.
        // Reject combinations we cannot verify exactly instead of
        // silently falling back or emitting unverified draft tokens.
        if (config.sampling.temperature > 0.0F) {
            fail(ErrorCode::invalid_argument,
                 "speculative decoding currently supports greedy decoding "
                 "only (temperature 0); non-greedy speculative sampling "
                 "is not implemented yet");
        }
        if (config.sampling.repetition_penalty != 1.0F &&
            config.sampling.repetition_last_n != 0) {
            fail(ErrorCode::invalid_argument,
                 "speculative decoding does not support repetition "
                 "penalty yet; set repetition_penalty=1 or "
                 "repetition_last_n=0");
        }
        if (config.reasoning_effort != ReasoningEffort::automatic ||
            config.max_reasoning_tokens >= 0) {
            fail(ErrorCode::invalid_argument,
                 "speculative decoding does not support a reasoning "
                 "token cap yet (forced </think> injection)");
        }
        if (impl_->gpu_layers != 0) {
            fail(ErrorCode::internal,
                 "speculative decoding requires CPU placement");
        }
    }
    const auto gpu_sampling_supported = [&]() {
#if defined(NEXUS_HAS_VULKAN)
        const auto& sampling = config.sampling;
        // No vocabulary cap: the sampling shader keeps its top-k mask in a
        // global buffer, so Qwen2.5/DeepSeek-sized vocabularies (~152k)
        // stay on the GPU instead of reading back ~608 KiB of logits per
        // token. Repetition penalty and top_k outside [1, 128] (non-greedy)
        // still fall back to CPU sampling below.
        if (!impl_->gpu || !impl_->gpu_has_head ||
            impl_->gpu_layers != impl_->model->config().layer_count ||
            !impl_->gpu->sampling_available()) {
            return false;
        }
        if (sampling.repetition_penalty != 1.0F &&
            sampling.repetition_last_n != 0) {
            return false;
        }
        if (sampling.temperature <= 0.0F) {
            return true;
        }
        return sampling.top_k > 0 && sampling.top_k <= 128;
#else
        (void)config;
        return false;
#endif
    }();
    const auto gpu_sample = [&](std::int32_t& token) {
#if defined(NEXUS_HAS_VULKAN)
        const bool greedy = config.sampling.temperature <= 0.0F;
        const float target =
            greedy ? 0.0F : static_cast<float>(sampler.next_uniform());
        std::string gpu_error;
        if (!impl_->gpu->sample_logits(
                config.sampling.temperature, config.sampling.top_k,
                config.sampling.top_p, target, greedy, token, gpu_error)) {
            fail(ErrorCode::internal, "Vulkan sampling failed: " + gpu_error);
        }
#else
        (void)token;
        fail(ErrorCode::internal, "Vulkan sampling is unavailable");
#endif
    };
    std::vector<std::int32_t> prompt_tokens;
    const auto tokenize_start = Clock::now();
    prompt_tokens = impl_->tokenizer->encode(
        prompt, EncodeOptions{impl_->add_bos, impl_->parse_special_tokens});
    const auto tokenize_end = Clock::now();
    if (prompt_tokens.empty()) {
        fail(ErrorCode::invalid_argument,
             "prompt produced no tokens; empty input with add_bos disabled");
    }
    const auto& cache = *impl_->cache;
    if (prompt_tokens.size() + config.max_new_tokens > cache.capacity()) {
        fail(ErrorCode::out_of_range,
             "prompt tokens (" + std::to_string(prompt_tokens.size()) +
                 ") + max_new_tokens (" + std::to_string(config.max_new_tokens) +
                 ") exceed context capacity " + std::to_string(cache.capacity()));
    }

#if defined(NEXUS_HAS_VULKAN)
    bool full_gpu = false;
    if (impl_->gpu != nullptr) {
        full_gpu = impl_->gpu_has_head &&
                   impl_->gpu_layers == impl_->model->config().layer_count;
    }
#endif
    std::uint32_t cached_prefix = 0;
    if (impl_->prefix_cache && !impl_->reusable_tokens.empty()) {
        const std::size_t limit =
            std::min(prompt_tokens.size(), impl_->reusable_tokens.size());
        std::size_t common = 0;
        while (common < limit &&
               prompt_tokens[common] == impl_->reusable_tokens[common]) {
            ++common;
        }
        // At least one new token must be forwarded to produce fresh logits.
        if (common > 0 && common < prompt_tokens.size() &&
            common >= 8) {
            cached_prefix = static_cast<std::uint32_t>(common);
        }
    }
    // Any exception below leaves no reusable prefix; the next call resets.
    impl_->reusable_tokens.clear();
    if (impl_->draft_cache != nullptr) {
        // The draft cache is rebuilt from the prompt on the first round;
        // it does not participate in prefix-cache reuse.
        impl_->draft_cache->reset();
    }
    if (cached_prefix == 0) {
        impl_->cache->reset();
#if defined(NEXUS_HAS_VULKAN)
        if (impl_->gpu) {
            impl_->gpu->reset_kv_cache();
        }
#endif
    } else {
        impl_->cache->set_length(cached_prefix);
#if defined(NEXUS_HAS_VULKAN)
        if (impl_->gpu) {
            std::string rewind_error;
            if (!impl_->gpu->rewind_kv_cache(cached_prefix, rewind_error)) {
                log_warn("GPU KV rewind failed, using full prefill: " +
                         rewind_error);
                cached_prefix = 0;
                impl_->cache->reset();
                impl_->gpu->reset_kv_cache();
            }
        }
#endif
    }
    const auto prefill_start = Clock::now();
    const Tensor* logits = nullptr;
    bool prefill_cancelled = cancel != nullptr && cancel->load();
    const auto cancel_requested = [cancel]() {
        return cancel != nullptr && cancel->load();
    };
#if defined(NEXUS_HAS_VULKAN)
    if (!prefill_cancelled && full_gpu &&
        impl_->prefill_batch_size > 1 &&
        prompt_tokens.size() > cached_prefix) {
        const auto& model_config = impl_->model->config();
        const std::size_t hidden = model_config.embedding_length;
        const std::size_t batch_limit = std::min<std::size_t>(
            impl_->prefill_batch_size,
            prompt_tokens.size() - cached_prefix);
        impl_->gpu_prefill_hidden.resize(batch_limit * hidden);
        std::size_t offset = cached_prefix;
        while (offset < prompt_tokens.size()) {
            if (cancel_requested()) {
                prefill_cancelled = true;
                break;
            }
            const std::size_t count = std::min<std::size_t>(
                batch_limit, prompt_tokens.size() - offset);
            for (std::size_t i = 0; i < count; ++i) {
                impl_->model->embedding_token(
                    prompt_tokens[offset + i], impl_->workspace.x,
                    impl_->backend->context());
                std::memcpy(impl_->gpu_prefill_hidden.data() + i * hidden,
                            impl_->workspace.x.f32_data(),
                            hidden * sizeof(float));
            }
            std::string gpu_error;
            if (!impl_->gpu->forward_prefill_layers(
                    impl_->gpu_prefill_hidden.data(),
                    static_cast<std::uint32_t>(count),
                    static_cast<std::uint32_t>(offset), nullptr, false,
                    gpu_error)) {
                fail(ErrorCode::internal,
                     "Vulkan batched prefill failed: " + gpu_error);
            }
            offset += count;
            if (offset == prompt_tokens.size()) {
                if (!impl_->gpu->forward_head_from_batch(
                        static_cast<std::uint32_t>(count - 1), gpu_error)) {
                    fail(ErrorCode::internal,
                         "Vulkan output head failed: " + gpu_error);
                }
                if (!gpu_sampling_supported &&
                    !impl_->gpu->read_logits(
                        impl_->workspace.logits.f32_data(), gpu_error)) {
                    fail(ErrorCode::internal,
                         "Vulkan logits readback failed: " + gpu_error);
                }
                impl_->cache->set_length(
                    static_cast<std::uint32_t>(prompt_tokens.size()));
                logits = &impl_->workspace.logits;
            }
        }
    } else
#endif
    if (!prefill_cancelled && impl_->prefill_batch_size > 1 &&
        impl_->gpu_layers == 0 &&
        prompt_tokens.size() > cached_prefix) {
        std::size_t offset = cached_prefix;
        while (offset < prompt_tokens.size()) {
            if (cancel_requested()) {
                prefill_cancelled = true;
                break;
            }
            const std::size_t remaining = prompt_tokens.size() - offset;
            const std::size_t count = std::min<std::size_t>(
                impl_->prefill_batch_size, remaining);
            const bool final_chunk = offset + count == prompt_tokens.size();
            logits = &impl_->model->forward_prefill(
                prompt_tokens.data() + offset,
                static_cast<std::uint32_t>(count),
                static_cast<std::uint32_t>(offset), *impl_->cache,
                impl_->batch_workspace, impl_->backend->context(),
                final_chunk);
            offset += count;
        }
    } else if (!prefill_cancelled) {
        for (std::size_t i = cached_prefix; i < prompt_tokens.size(); ++i) {
            if (cancel_requested()) {
                prefill_cancelled = true;
                break;
            }
            logits = &impl_->forward(
                prompt_tokens[i], static_cast<std::uint32_t>(i),
                !gpu_sampling_supported);
        }
    }
    const auto prefill_end = Clock::now();

    GenerationResult result;
    result.stats.prompt_tokens =
        static_cast<std::uint32_t>(prompt_tokens.size());
    result.stats.cached_prompt_tokens = cached_prefix;
    result.stats.prefill_tokens = static_cast<std::uint32_t>(
        prompt_tokens.size() - cached_prefix);
    result.stats.kv_cache_bytes = impl_->info.kv_cache_bytes;
    result.stats.tokenization_ms = elapsed_ms(tokenize_start, tokenize_end);
    result.stats.prefill_ms = elapsed_ms(prefill_start, prefill_end);
    if (prefill_cancelled) {
        result.finish_reason = FinishReason::cancelled;
        result.cancelled = true;
        result.stats.ttft_ms = elapsed_ms(start, prefill_end);
        result.stats.total_ms = result.stats.ttft_ms;
        return result;
    }

    std::vector<std::int32_t> history = prompt_tokens;
    const auto history_span = [&history]() {
        return std::span<const std::int32_t>(history.data(), history.size());
    };
    std::int32_t next_token = 0;
    if (gpu_sampling_supported) {
        gpu_sample(next_token);
    } else {
        next_token = sampler.sample(
            std::span<const float>(logits->f32_data(), logits->numel()),
            history_span());
    }
    const auto first_sample_end = Clock::now();

    result.stats.ttft_ms = elapsed_ms(start, first_sample_end);
    if (result.stats.prefill_ms > 0.0) {
        result.stats.prompt_tokens_per_second =
            static_cast<double>(result.stats.prefill_tokens) * 1000.0 /
            result.stats.prefill_ms;
    }

    // Reasoning separation. <think>/</think> are special tokens whose
    // text is suppressed below, so the boundary only exists at the
    // token level; splitting the output text downstream cannot work
    // (that was the GUI bug: thinking and answer arrived as one blob).
    const auto find_token = [&](std::string_view text) {
        const auto& tokens = impl_->tokenizer->spec().tokens;
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            if (tokens[i] == text) {
                return static_cast<std::int32_t>(i);
            }
        }
        return std::int32_t{-1};
    };
    const std::int32_t think_open = find_token("<think>");
    const std::int32_t think_close = find_token("</think>");
    const bool reasoning_supported = think_close >= 0;
    const std::int64_t reasoning_cap = config.max_reasoning_tokens >= 0
        ? config.max_reasoning_tokens
        : reasoning_token_cap(config.reasoning_effort);
    bool in_reasoning = false;
    if (reasoning_supported) {
        // The chat template ends the prompt inside the think block
        // ("<|Assistant|><think>\n" for DeepSeek), so generation starts
        // in reasoning. The last think token in the prompt decides.
        for (const std::int32_t token : prompt_tokens) {
            if (token == think_open) {
                in_reasoning = true;
            } else if (token == think_close) {
                in_reasoning = false;
            }
        }
    }
    std::uint32_t reasoning_tokens = 0;
    bool reasoning_truncated = false;

    StopTextBuffer stream(config.stop_sequences);
    StopTextBuffer reasoning_stream({});
    const std::int32_t eos = impl_->tokenizer->eos_token_id();
    std::uint32_t generated = 0;
    std::uint32_t position = static_cast<std::uint32_t>(prompt_tokens.size());
    bool finished = false;

    const auto finish_with = [&](FinishReason reason) {
        result.finish_reason = reason;
        finished = true;
    };
    // Flush held-back bytes of both streams into the result and report
    // them as one final event. Returns false when the callback cancels.
    const auto flush_streams = [&](std::int32_t token_id,
                                   std::uint32_t index, bool is_eos) {
        const std::string tail = stream.flush();
        const std::string reasoning_tail = reasoning_stream.flush();
        result.text.append(tail);
        result.reasoning_text.append(reasoning_tail);
        GeneratedToken event;
        event.id = token_id;
        event.text = tail;
        event.reasoning_text = reasoning_tail;
        event.is_reasoning = !reasoning_tail.empty();
        event.index = index;
        event.is_eos = is_eos;
        event.is_final = !is_eos;
        if (callback && (!tail.empty() || !reasoning_tail.empty() ||
                         is_eos)) {
            return callback(event);
        }
        return true;
    };

    // Speculative decoding state. Invariants at the top of the loop:
    // `position` is the index of next_token in the full sequence, the
    // target KV cache holds every committed token before the first
    // not-yet-forwarded one, and speculative_queue holds verified tokens
    // after next_token that have not been emitted yet.
    std::vector<std::int32_t> speculative_queue;
    std::size_t speculative_queue_index = 0;
    std::uint32_t draft_length = 0; // valid draft-KV prefix length
    const auto speculative_round = [&](std::int32_t last_token) {
        const std::uint32_t capacity = cache.capacity();
        const std::uint32_t remaining = config.max_new_tokens - generated;
        std::uint32_t draft_count = impl_->speculative_draft_tokens;
        draft_count = std::min(draft_count, remaining);
        if (position + 1 >= capacity) {
            draft_count = 0;
        } else {
            draft_count = std::min(draft_count, capacity - position - 1);
        }
        draft_count = std::min(
            draft_count, impl_->verify_workspace.batch_capacity - 1);
        if (draft_count == 0) {
            // No room to speculate; one ordinary target step.
            const Tensor& step_logits =
                impl_->forward(last_token, position, true);
            ++position;
            speculative_queue.assign(
                1, greedy_argmax(std::span<const float>(
                       step_logits.f32_data(), step_logits.numel())));
            speculative_queue_index = 0;
            return;
        }
        // Sync the draft KV cache to the committed prefix before
        // last_token. Usually already synced; the first round forwards
        // the prompt, and after an all-accepted round the last accepted
        // draft token still needs forwarding in the draft model.
        if (draft_length < position) {
            std::uint32_t offset = draft_length;
            while (offset < position) {
                const std::uint32_t count = std::min(
                    impl_->draft_batch_workspace.batch_capacity,
                    position - offset);
                (void)impl_->draft_model->forward_prefill(
                    history.data() + offset, count, offset,
                    *impl_->draft_cache, impl_->draft_batch_workspace,
                    impl_->backend->context(), false);
                offset += count;
            }
        } else if (draft_length > position) {
            impl_->draft_cache->set_length(position);
        }
        // Draft proposal: k sequential small-model forwards.
        std::vector<std::int32_t> draft_tokens;
        draft_tokens.reserve(draft_count);
        std::int32_t draft_current = last_token;
        for (std::uint32_t i = 0; i < draft_count; ++i) {
            const Tensor& draft_logits = impl_->draft_model->forward_token(
                draft_current, position + i, *impl_->draft_cache,
                impl_->draft_workspace, impl_->backend->context());
            draft_current = greedy_argmax(std::span<const float>(
                draft_logits.f32_data(), draft_logits.numel()));
            draft_tokens.push_back(draft_current);
        }
        // Target verification: one batched forward over
        // [last_token, draft...] judges every draft token at once.
        std::vector<std::int32_t> verify_inputs;
        verify_inputs.reserve(draft_count + 1);
        verify_inputs.push_back(last_token);
        verify_inputs.insert(verify_inputs.end(), draft_tokens.begin(),
                             draft_tokens.end());
        const std::uint32_t vocabulary =
            impl_->model->config().vocabulary_size;
        impl_->model->forward_batch_logits(
            verify_inputs.data(), draft_count + 1, position, *impl_->cache,
            impl_->verify_workspace, impl_->backend->context(),
            impl_->verify_logits.data());
        const SpeculativeVerification verification = verify_greedy_draft(
            draft_tokens,
            std::span<const float>(
                impl_->verify_logits.data(),
                static_cast<std::size_t>(draft_count + 1) * vocabulary),
            vocabulary);
        result.stats.speculative_drafted_tokens += draft_count;
        result.stats.speculative_accepted_tokens +=
            verification.draft_accepted;
        result.stats.speculative_rounds += 1;
        // KV lengths: the target cache now physically holds
        // [last_token, draft...], but only the accepted prefix plus
        // last_token is committed; the correction/bonus token is
        // forwarded by the next round at its own position, overwriting
        // the rejected draft row. The draft cache holds
        // [last_token, draft[0..k-2]]; after a mismatch the committed
        // prefix ends at the correction position, after all-accept it
        // is one token short (draft[k-1] not yet forwarded there).
        impl_->cache->set_length(position + verification.draft_accepted +
                                 1);
        draft_length = position + verification.draft_accepted +
                       (verification.all_accepted ? 0U : 1U);
        impl_->draft_cache->set_length(draft_length);
        position += verification.draft_accepted + 1;
        speculative_queue = verification.tokens;
        speculative_queue_index = 0;
    };

    while (!finished) {
        if (cancel != nullptr && cancel->load()) {
            finish_with(FinishReason::cancelled);
            break;
        }

        // Reasoning budget: once the cap is reached, force </think> so
        // the model moves on to the answer. Cap 0 therefore skips
        // reasoning entirely. The forced token is forwarded like a
        // sampled one, so the answer continues from a valid state.
        if (in_reasoning && reasoning_supported && reasoning_cap >= 0 &&
            static_cast<std::int64_t>(reasoning_tokens) >= reasoning_cap) {
            next_token = think_close;
            reasoning_truncated = true;
        }

        const std::uint32_t index = generated;
        ++generated;
        result.token_ids.push_back(next_token);
        history.push_back(next_token);

        const bool is_eos = next_token == eos && !config.ignore_eos;
        if (is_eos) {
            (void)flush_streams(next_token, index, true);
            finish_with(FinishReason::eos);
            break;
        }

        GeneratedToken event;
        event.id = next_token;
        event.index = index;
        bool stopped = false;
        if (reasoning_supported && next_token == think_open) {
            in_reasoning = true;
            event.is_reasoning = true;
        } else if (reasoning_supported && next_token == think_close) {
            // Flush reasoning bytes held back for UTF-8 completion
            // before the answer starts, keeping stream order.
            const std::string reasoning_tail = reasoning_stream.flush();
            result.reasoning_text.append(reasoning_tail);
            event.reasoning_text = reasoning_tail;
            event.is_reasoning = true;
            in_reasoning = false;
        } else {
            std::string raw_piece;
            if (!(config.suppress_special_tokens &&
                  impl_->tokenizer->is_special(next_token))) {
                raw_piece = impl_->tokenizer->token_to_piece(next_token);
            }
            if (in_reasoning) {
                ++reasoning_tokens;
                auto fed = reasoning_stream.feed(raw_piece);
                result.reasoning_text.append(fed.text);
                event.reasoning_text = fed.text;
                event.is_reasoning = true;
            } else {
                auto fed = stream.feed(raw_piece);
                result.text.append(fed.text);
                event.text = fed.text;
                stopped = fed.stopped;
            }
        }
        event.is_stop = stopped;
        if (callback && !callback(event)) {
            result.cancelled = true;
            finish_with(FinishReason::cancelled);
            break;
        }
        if (stopped) {
            (void)flush_streams(next_token, index, false);
            finish_with(FinishReason::stop_sequence);
            break;
        }
        if (generated >= config.max_new_tokens) {
            (void)flush_streams(next_token, index, false);
            finish_with(FinishReason::max_tokens);
            break;
        }
        if (cancel != nullptr && cancel->load()) {
            finish_with(FinishReason::cancelled);
            break;
        }

        if (position >= cache.capacity()) {
            fail(ErrorCode::internal, "generation exceeded context capacity");
        }
        if (speculative_enabled) {
            if (speculative_queue_index >= speculative_queue.size()) {
                speculative_round(next_token);
            }
            next_token =
                speculative_queue[speculative_queue_index++];
        } else {
            logits = &impl_->forward(next_token, position,
                                     !gpu_sampling_supported);
            ++position;
            if (gpu_sampling_supported) {
                gpu_sample(next_token);
            } else {
                next_token = sampler.sample(
                    std::span<const float>(logits->f32_data(), logits->numel()),
                    history_span());
            }
        }
    }

    const auto end = Clock::now();
    result.stats.generated_tokens = generated;
    result.stats.reasoning_tokens = reasoning_tokens;
    result.stats.reasoning_truncated = reasoning_truncated;
    result.stats.decode_ms = elapsed_ms(first_sample_end, end);
    result.stats.total_ms = elapsed_ms(start, end);
    if (generated > 1 && result.stats.decode_ms > 0.0) {
        result.stats.generation_tokens_per_second =
            static_cast<double>(generated - 1) * 1000.0 / result.stats.decode_ms;
    }
    result.cancelled = result.cancelled ||
                       result.finish_reason == FinishReason::cancelled;
    if (impl_->prefix_cache && !result.cancelled && generated > 0) {
        std::size_t limit = impl_->cache->capacity();
        if (impl_->prefix_cache_max_tokens != 0) {
            limit = std::min<std::size_t>(
                limit, impl_->prefix_cache_max_tokens);
        }
        const std::size_t reusable = std::min<std::size_t>(
            std::min<std::size_t>(history.size(), impl_->cache->length()),
            limit);
        impl_->reusable_tokens.assign(history.begin(),
                                      history.begin() +
                                          static_cast<std::ptrdiff_t>(
                                              reusable));
    }
#if defined(NEXUS_HAS_VULKAN)
    if (impl_->gpu && impl_->gpu_kv_trim_after_generation) {
        std::string trim_error;
        if (!impl_->gpu->trim_kv_cache(trim_error)) {
            log_warn("GPU KV trim failed: " + trim_error);
        }
    }
#endif
    const auto kv_pages = impl_->cache->page_stats();
    impl_->info.kv_cache_allocated_bytes =
        impl_->cache->memory_bytes() + impl_->info.gpu_kv_cache_bytes;
    impl_->info.kv_cache_peak_bytes =
        impl_->cache->peak_memory_bytes() + impl_->info.gpu_kv_cache_bytes;
    impl_->info.kv_page_allocations = kv_pages.allocation_count;
    impl_->info.kv_page_reuses = kv_pages.reuse_count;
    impl_->info.kv_internal_fragmentation_slots =
        kv_pages.internal_fragmentation_slots;
#if defined(NEXUS_HAS_VULKAN)
    if (impl_->gpu) {
        impl_->info.gpu_uploaded_bytes = impl_->gpu->info().uploaded_bytes;
        impl_->info.gpu_downloaded_bytes = impl_->gpu->info().downloaded_bytes;
        impl_->info.gpu_allocated_bytes = impl_->gpu->info().allocated_bytes;
        impl_->info.gpu_kv_cache_bytes = impl_->gpu->info().kv_cache_bytes;
        impl_->info.gpu_kv_paged = impl_->gpu->info().kv_paged;
        impl_->info.gpu_kv_page_size = impl_->gpu->info().kv_page_size;
        impl_->info.gpu_kv_pages_allocated =
            impl_->gpu->info().kv_pages_allocated;
        impl_->info.gpu_kv_pages_used = impl_->gpu->info().kv_pages_used;
        impl_->info.gpu_kv_page_allocations =
            impl_->gpu->info().kv_page_allocations;
        impl_->info.gpu_kv_page_reuses =
            impl_->gpu->info().kv_page_reuses;
    }
#endif
    return result;
}

} // namespace nexus::runtime
