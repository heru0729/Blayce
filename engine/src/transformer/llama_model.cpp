#include "llama_model.hpp"

#include "attention.hpp"
#include "nexus/runtime/error.h"
#include "nexus/runtime/registry.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace nexus::runtime::detail {
namespace {

std::uint32_t require_u32(const GgufFileInfo& info, const std::string& key)
{
    const auto value = info.metadata_uint(key);
    if (!value || *value == 0 ||
        *value > std::numeric_limits<std::uint32_t>::max()) {
        fail(ErrorCode::malformed_file,
             "required metadata '" + key + "' is missing or invalid");
    }
    return static_cast<std::uint32_t>(*value);
}

std::optional<std::uint32_t> optional_u32(const GgufFileInfo& info,
                                          const std::string& key)
{
    const GgufValue* value = info.find_metadata(key);
    if (value == nullptr) {
        return std::nullopt;
    }
    if (!value->is_unsigned() && !value->is_signed()) {
        fail(ErrorCode::malformed_file,
             "metadata '" + key + "' must be an integer");
    }
    const auto raw = value->as_int(key);
    if (raw <= 0 ||
        static_cast<std::uint64_t>(raw) >
            std::numeric_limits<std::uint32_t>::max()) {
        fail(ErrorCode::malformed_file,
             "metadata '" + key + "' is outside the supported range");
    }
    return static_cast<std::uint32_t>(raw);
}

float optional_float(const GgufFileInfo& info, const std::string& key,
                     float fallback)
{
    const GgufValue* value = info.find_metadata(key);
    if (value == nullptr) {
        return fallback;
    }
    if (value->type != GgufValueType::float32 &&
        value->type != GgufValueType::float64 &&
        !value->is_unsigned() && !value->is_signed()) {
        fail(ErrorCode::malformed_file,
             "metadata '" + key + "' must be numeric");
    }
    const auto result = static_cast<float>(value->as_number(key));
    if (!std::isfinite(result)) {
        fail(ErrorCode::malformed_file,
             "metadata '" + key + "' is not finite");
    }
    return result;
}

Tensor load_weight(const GgufModel& model, const std::string& name,
                   bool allow_quantized)
{
    const auto* info = model.find_tensor(name);
    if (info == nullptr) {
        fail(ErrorCode::malformed_file, "required tensor '" + name + "' is missing");
    }
    if (!info->dtype) {
        fail(ErrorCode::unsupported_quantization,
             "tensor '" + name + "' storage format is not supported");
    }
    if (*info->dtype == DType::f32) {
        return model.tensor(name);
    }
    if (allow_quantized) {
        const auto* support = find_quantization(*info->dtype);
        if (support != nullptr && support->native_compute) {
            return model.tensor(name);
        }
    }
    fail(ErrorCode::unsupported_quantization,
         "tensor '" + name + "' uses " + std::string(to_string(*info->dtype)) +
             ", which is not enabled for direct CPU inference");
}

Tensor require_weight(const GgufModel& model, const std::string& name,
                      const Shape& expected, bool allow_quantized)
{
    Tensor tensor = load_weight(model, name, allow_quantized);
    const auto* info = model.find_tensor(name);
    if (info->shape != expected) {
        fail(ErrorCode::malformed_file,
             "tensor '" + name + "' has shape " + info->shape.to_string() +
                 ", expected " + expected.to_string());
    }
    return tensor;
}

bool is_attention_bias_name(std::string_view name)
{
    constexpr std::string_view kBiasSuffix = ".bias";
    if (name.size() < kBiasSuffix.size() ||
        name.compare(name.size() - kBiasSuffix.size(), kBiasSuffix.size(),
                     kBiasSuffix) != 0) {
        return false;
    }
    const auto dot = name.find(".attn_");
    if (dot == std::string_view::npos) {
        return false;
    }
    const std::string_view rest(name.data() + dot + 6,
                                name.size() - dot - 6 - kBiasSuffix.size());
    return rest == "q" || rest == "k" || rest == "v";
}

void reject_bias_tensors(const GgufModel& model, bool allow_attention_bias)
{
    // Llama is bias-free; Qwen2 has q/k/v attention biases. Any other bias
    // tensor must fail rather than be silently ignored.
    for (const auto& tensor : model.info().tensors) {
        constexpr std::string_view kBiasSuffix = ".bias";
        if (tensor.name.size() >= kBiasSuffix.size() &&
            tensor.name.compare(tensor.name.size() - kBiasSuffix.size(),
                                kBiasSuffix.size(), kBiasSuffix) == 0) {
            if (!allow_attention_bias || !is_attention_bias_name(tensor.name)) {
                fail(ErrorCode::unsupported_architecture,
                     "bias tensor '" + tensor.name +
                         "' is not supported by this reference implementation");
            }
        }
    }
}

} // namespace

std::unique_ptr<LlamaModel> LlamaModel::load(std::shared_ptr<GgufModel> source)
{
    if (!source) {
        fail(ErrorCode::invalid_argument, "LlamaModel::load received a null model");
    }
    const auto& info = source->info();
    const bool qwen2 = info.architecture == "qwen2";
    if (!qwen2 && info.architecture != "llama") {
        fail(ErrorCode::unsupported_architecture,
             "LlamaModel only supports architectures 'llama' and 'qwen2', got '" +
                 info.architecture + "'");
    }
    if (!info.all_tensors_supported()) {
        fail(ErrorCode::unsupported_quantization,
             "model contains unsupported tensor storage formats");
    }
    reject_bias_tensors(*source, qwen2);

    const auto rope_scaling = info.find_metadata(info.architecture + ".rope.scaling.type");
    if (rope_scaling != nullptr) {
        if (!rope_scaling->is_string() ||
            rope_scaling->as_string("rope.scaling.type") != "none") {
            fail(ErrorCode::unsupported_architecture,
                 "RoPE scaling is not implemented; only unscaled Llama RoPE is "
                 "supported");
        }
    }
    if (const auto window =
            info.metadata_uint(info.architecture + ".attention.sliding_window");
        window && *window != 0) {
        fail(ErrorCode::unsupported_architecture,
             "sliding-window attention is not implemented");
    }
    if (const GgufValue* causal =
            info.find_metadata(info.architecture + ".attention.causal")) {
        if (causal->type != GgufValueType::boolean) {
            fail(ErrorCode::malformed_file,
                 "attention.causal metadata must be a bool");
        }
        if (!causal->as_bool("attention.causal")) {
            fail(ErrorCode::unsupported_architecture,
                 "non-causal attention is not supported");
        }
    }

    LlamaConfig config;
    config.attention_bias = qwen2;
    config.neox_rope = qwen2;
    config.context_length =
        require_u32(info, info.architecture + ".context_length");
    config.embedding_length =
        require_u32(info, info.architecture + ".embedding_length");
    config.feed_forward_length =
        require_u32(info, info.architecture + ".feed_forward_length");
    config.layer_count = require_u32(info, info.architecture + ".block_count");
    config.head_count =
        require_u32(info, info.architecture + ".attention.head_count");
    config.head_count_kv =
        optional_u32(info, info.architecture + ".attention.head_count_kv")
            .value_or(config.head_count);
    if (config.head_count_kv == 0) {
        fail(ErrorCode::malformed_file, "attention.head_count_kv must be > 0");
    }
    if (config.embedding_length % config.head_count != 0) {
        fail(ErrorCode::malformed_file,
             "embedding length is not divisible by attention head count");
    }
    if (config.head_count % config.head_count_kv != 0) {
        fail(ErrorCode::malformed_file,
             "query head count is not divisible by KV head count");
    }
    config.head_dim = config.embedding_length / config.head_count;
    config.rope_dimension_count =
        optional_u32(info, info.architecture + ".rope.dimension_count")
            .value_or(config.head_dim);
    if (config.rope_dimension_count == 0 ||
        (config.rope_dimension_count % 2U) != 0U ||
        config.rope_dimension_count > config.head_dim) {
        fail(ErrorCode::unsupported_architecture,
             "unsupported RoPE dimension count " +
                 std::to_string(config.rope_dimension_count));
    }
    config.rms_epsilon = optional_float(
        info, info.architecture + ".attention.layer_norm_rms_epsilon", 1.0e-5F);
    if (!(config.rms_epsilon > 0.0F)) {
        fail(ErrorCode::malformed_file, "RMS epsilon must be > 0");
    }
    config.rope_freq_base =
        optional_float(info, info.architecture + ".rope.freq_base", 10000.0F);
    if (!(config.rope_freq_base > 0.0F)) {
        fail(ErrorCode::malformed_file, "RoPE frequency base must be > 0");
    }

    if (config.embedding_length > 1'000'000 ||
        config.feed_forward_length > 16'000'000 ||
        config.layer_count > 1024 || config.head_count > 1024 ||
        config.context_length > 16'000'000) {
        fail(ErrorCode::unsupported_architecture,
             "model dimensions exceed safety limits");
    }

    auto model = std::unique_ptr<LlamaModel>(new LlamaModel());
    model->source_ = std::move(source);
    model->config_ = config;

    const auto hidden = static_cast<std::int64_t>(config.embedding_length);
    const auto vocab_from_config = optional_u32(
        info, info.architecture + ".vocab_size");
    Tensor token_embd = load_weight(*model->source_, "token_embd.weight", true);
    if (token_embd.shape().rank() != 2 || token_embd.shape().dim(1) != hidden) {
        fail(ErrorCode::malformed_file,
             "token_embd.weight must be [vocab, embedding_length], got " +
                 token_embd.shape().to_string());
    }
    const auto vocab = token_embd.shape().dim(0);
    if (vocab <= 0 ||
        static_cast<std::uint64_t>(vocab) >
            static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max())) {
        fail(ErrorCode::malformed_file, "invalid vocabulary size in token embedding");
    }
    config.vocabulary_size = static_cast<std::uint32_t>(vocab);
    if (vocab_from_config && *vocab_from_config != config.vocabulary_size) {
        fail(ErrorCode::malformed_file,
             "vocab_size metadata does not match token_embd.weight rows");
    }
    model->config_ = config;

    const auto kv_dim = static_cast<std::int64_t>(config.head_count_kv) *
                        config.head_dim;
    model->weights_.token_embd = std::move(token_embd);
    model->weights_.output_norm =
        require_weight(*model->source_, "output_norm.weight", Shape{hidden}, false);
    model->weights_.output =
        require_weight(*model->source_, "output.weight", Shape{vocab, hidden}, true);
    model->weights_.layers.resize(config.layer_count);

    for (std::uint32_t layer = 0; layer < config.layer_count; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        auto& weights = model->weights_.layers[layer];
        weights.attn_norm =
            require_weight(*model->source_, prefix + "attn_norm.weight",
                           Shape{hidden}, false);
        weights.attn_q =
            require_weight(*model->source_, prefix + "attn_q.weight",
                           Shape{hidden, hidden}, true);
        weights.attn_k =
            require_weight(*model->source_, prefix + "attn_k.weight",
                           Shape{kv_dim, hidden}, true);
        weights.attn_v =
            require_weight(*model->source_, prefix + "attn_v.weight",
                           Shape{kv_dim, hidden}, true);
        if (qwen2) {
            weights.attn_q_bias =
                require_weight(*model->source_, prefix + "attn_q.bias",
                               Shape{hidden}, false);
            weights.attn_k_bias =
                require_weight(*model->source_, prefix + "attn_k.bias",
                               Shape{kv_dim}, false);
            weights.attn_v_bias =
                require_weight(*model->source_, prefix + "attn_v.bias",
                               Shape{kv_dim}, false);
        }
        weights.attn_output =
            require_weight(*model->source_, prefix + "attn_output.weight",
                           Shape{hidden, hidden}, true);
        weights.ffn_norm =
            require_weight(*model->source_, prefix + "ffn_norm.weight",
                           Shape{hidden}, false);
        weights.ffn_gate =
            require_weight(*model->source_, prefix + "ffn_gate.weight",
                           Shape{static_cast<std::int64_t>(config.feed_forward_length),
                                 hidden},
                           true);
        weights.ffn_up =
            require_weight(*model->source_, prefix + "ffn_up.weight",
                           Shape{static_cast<std::int64_t>(config.feed_forward_length),
                                 hidden},
                           true);
        weights.ffn_down =
            require_weight(*model->source_, prefix + "ffn_down.weight",
                           Shape{hidden,
                                 static_cast<std::int64_t>(config.feed_forward_length)},
                           true);
    }

    std::unordered_set<std::string> supported_names{
        "token_embd.weight", "output_norm.weight", "output.weight"};
    for (std::uint32_t layer = 0; layer < config.layer_count; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        const char* names[] = {
            "attn_norm.weight", "attn_q.weight", "attn_k.weight",
            "attn_v.weight", "attn_output.weight", "ffn_norm.weight",
            "ffn_gate.weight", "ffn_up.weight", "ffn_down.weight",
        };
        for (const char* name : names) {
            supported_names.insert(prefix + name);
        }
        if (qwen2) {
            supported_names.insert(prefix + "attn_q.bias");
            supported_names.insert(prefix + "attn_k.bias");
            supported_names.insert(prefix + "attn_v.bias");
        }
    }
    for (const auto& tensor : info.tensors) {
        if (supported_names.find(tensor.name) == supported_names.end()) {
            fail(ErrorCode::unsupported_architecture,
                 "unexpected tensor '" + tensor.name +
                     "' is not part of the supported Llama reference graph");
        }
    }

    std::uint64_t bytes = model->weights_.token_embd.storage_bytes() +
                          model->weights_.output_norm.storage_bytes() +
                          model->weights_.output.storage_bytes();
    for (const auto& layer : model->weights_.layers) {
        bytes += layer.attn_norm.storage_bytes() + layer.attn_q.storage_bytes() +
                 layer.attn_k.storage_bytes() + layer.attn_v.storage_bytes() +
                 layer.attn_output.storage_bytes() + layer.ffn_norm.storage_bytes() +
                 layer.ffn_gate.storage_bytes() + layer.ffn_up.storage_bytes() +
                 layer.ffn_down.storage_bytes();
        if (layer.attn_q_bias.valid()) {
            bytes += layer.attn_q_bias.storage_bytes() +
                     layer.attn_k_bias.storage_bytes() +
                     layer.attn_v_bias.storage_bytes();
        }
    }
    model->weight_bytes_ = bytes;
    return model;
}

LlamaWorkspace LlamaModel::allocate_workspace(MemoryPool& pool,
                                               std::uint32_t context_capacity) const
{
    if (context_capacity == 0) {
        fail(ErrorCode::invalid_argument, "workspace context capacity must be > 0");
    }
    if (context_capacity > config_.context_length) {
        fail(ErrorCode::out_of_range,
             "workspace context capacity exceeds model context length");
    }
    const auto hidden = static_cast<std::int64_t>(config_.embedding_length);
    const auto kv_dim = static_cast<std::int64_t>(config_.head_count_kv) *
                        config_.head_dim;
    const auto ffn = static_cast<std::int64_t>(config_.feed_forward_length);
    const auto vocab = static_cast<std::int64_t>(config_.vocabulary_size);

    LlamaWorkspace workspace;
    workspace.x = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.h = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.q = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.k = Tensor::allocate(Shape{1, kv_dim}, DType::f32, pool);
    workspace.v = Tensor::allocate(Shape{1, kv_dim}, DType::f32, pool);
    workspace.attn = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.gate = Tensor::allocate(Shape{1, ffn}, DType::f32, pool);
    workspace.up = Tensor::allocate(Shape{1, ffn}, DType::f32, pool);
    workspace.ffn = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.logits = Tensor::allocate(Shape{1, vocab}, DType::f32, pool);
    workspace.scores =
        Tensor::allocate(Shape{static_cast<std::int64_t>(context_capacity)},
                         DType::f32, pool);
    return workspace;
}

LlamaBatchWorkspace LlamaModel::allocate_batch_workspace(
    MemoryPool& pool, std::uint32_t batch_capacity,
    std::uint32_t context_capacity) const
{
    if (batch_capacity == 0 || context_capacity == 0) {
        fail(ErrorCode::invalid_argument,
             "batch workspace capacity must be > 0");
    }
    if (context_capacity > config_.context_length) {
        fail(ErrorCode::out_of_range,
             "batch workspace context exceeds model context");
    }
    const auto batch = static_cast<std::int64_t>(batch_capacity);
    const auto hidden = static_cast<std::int64_t>(config_.embedding_length);
    const auto kv_dim = static_cast<std::int64_t>(config_.head_count_kv) *
                        config_.head_dim;
    const auto ffn = static_cast<std::int64_t>(config_.feed_forward_length);
    const auto vocab = static_cast<std::int64_t>(config_.vocabulary_size);

    LlamaBatchWorkspace workspace;
    workspace.batch_capacity = batch_capacity;
    workspace.x = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.h = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.q = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.k = Tensor::allocate(Shape{batch, kv_dim}, DType::f32, pool);
    workspace.v = Tensor::allocate(Shape{batch, kv_dim}, DType::f32, pool);
    workspace.attn = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.gate = Tensor::allocate(Shape{batch, ffn}, DType::f32, pool);
    workspace.up = Tensor::allocate(Shape{batch, ffn}, DType::f32, pool);
    workspace.ffn = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.last_h = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.logits = Tensor::allocate(Shape{1, vocab}, DType::f32, pool);
    workspace.scores = Tensor::allocate(
        Shape{static_cast<std::int64_t>(context_capacity)}, DType::f32, pool);
    return workspace;
}

const Tensor& LlamaModel::forward_prefill(
    const std::int32_t* tokens, std::uint32_t token_count,
    std::uint32_t start_position, KVCache& cache,
    LlamaBatchWorkspace& workspace, const ExecutionContext& ctx,
    bool produce_logits) const
{
    if (tokens == nullptr || token_count == 0) {
        fail(ErrorCode::invalid_argument,
             "batch prefill requires at least one token");
    }
    if (token_count > workspace.batch_capacity) {
        fail(ErrorCode::invalid_argument,
             "batch prefill exceeds workspace capacity");
    }
    if (start_position > cache.capacity() ||
        token_count > cache.capacity() - start_position) {
        fail(ErrorCode::out_of_range,
             "batch prefill exceeds context capacity");
    }
    if (cache.layer_count() != config_.layer_count ||
        cache.kv_dim() != config_.head_count_kv * config_.head_dim) {
        fail(ErrorCode::invalid_state,
             "KV cache dimensions do not match this model");
    }
    if (workspace.x.dim(0) < static_cast<std::int64_t>(token_count)) {
        fail(ErrorCode::invalid_state,
             "batch workspace is smaller than the requested chunk");
    }

    const std::size_t hidden =
        static_cast<std::size_t>(config_.embedding_length);
    const std::size_t kv_dim =
        static_cast<std::size_t>(config_.head_count_kv) * config_.head_dim;
    const std::size_t ffn =
        static_cast<std::size_t>(config_.feed_forward_length);
    const float attention_scale =
        1.0F / std::sqrt(static_cast<float>(config_.head_dim));
    const auto rows = static_cast<std::int64_t>(token_count);
    const std::size_t hidden_bytes =
        static_cast<std::size_t>(token_count) * hidden * sizeof(float);
    const std::size_t ffn_bytes =
        static_cast<std::size_t>(token_count) * ffn * sizeof(float);

    Tensor x = Tensor::wrap(Shape{rows, static_cast<std::int64_t>(hidden)},
                            DType::f32, workspace.x.f32_data(), hidden_bytes,
                            workspace.x.owner());
    Tensor h = Tensor::wrap(Shape{rows, static_cast<std::int64_t>(hidden)},
                            DType::f32, workspace.h.f32_data(), hidden_bytes,
                            workspace.h.owner());
    Tensor q = Tensor::wrap(Shape{rows, static_cast<std::int64_t>(hidden)},
                            DType::f32, workspace.q.f32_data(), hidden_bytes,
                            workspace.q.owner());
    Tensor k = Tensor::wrap(Shape{rows, static_cast<std::int64_t>(kv_dim)},
                            DType::f32, workspace.k.f32_data(),
                            static_cast<std::size_t>(token_count) * kv_dim *
                                sizeof(float),
                            workspace.k.owner());
    Tensor v = Tensor::wrap(Shape{rows, static_cast<std::int64_t>(kv_dim)},
                            DType::f32, workspace.v.f32_data(),
                            static_cast<std::size_t>(token_count) * kv_dim *
                                sizeof(float),
                            workspace.v.owner());
    Tensor attn = Tensor::wrap(Shape{rows, static_cast<std::int64_t>(hidden)},
                               DType::f32, workspace.attn.f32_data(),
                               hidden_bytes, workspace.attn.owner());
    Tensor gate = Tensor::wrap(Shape{rows, static_cast<std::int64_t>(ffn)},
                               DType::f32, workspace.gate.f32_data(), ffn_bytes,
                               workspace.gate.owner());
    Tensor up = Tensor::wrap(Shape{rows, static_cast<std::int64_t>(ffn)},
                             DType::f32, workspace.up.f32_data(), ffn_bytes,
                             workspace.up.owner());
    Tensor ffn_tensor =
        Tensor::wrap(Shape{rows, static_cast<std::int64_t>(hidden)},
                     DType::f32, workspace.ffn.f32_data(), hidden_bytes,
                     workspace.ffn.owner());

    for (std::uint32_t row = 0; row < token_count; ++row) {
        Tensor embedding_row = Tensor::wrap(
            Shape{1, static_cast<std::int64_t>(hidden)}, DType::f32,
            x.f32_data() + static_cast<std::size_t>(row) * hidden,
            hidden * sizeof(float), x.owner());
        embedding_token(tokens[row], embedding_row, ctx);
    }

    for (std::uint32_t layer = 0; layer < config_.layer_count; ++layer) {
        const auto& weights = weights_.layers[layer];

        cpu::rms_norm(x, weights.attn_norm, h, config_.rms_epsilon, ctx);
        project(h, weights.attn_q, q, ctx);
        project(h, weights.attn_k, k, ctx);
        project(h, weights.attn_v, v, ctx);
        if (config_.attention_bias) {
            add_row_bias(q, weights.attn_q_bias, token_count);
            add_row_bias(k, weights.attn_k_bias, token_count);
            add_row_bias(v, weights.attn_v_bias, token_count);
        }

        for (std::uint32_t row = 0; row < token_count; ++row) {
            float* q_row = q.f32_data() + row * hidden;
            float* k_row = k.f32_data() + row * kv_dim;
            apply_rope(q_row, config_.head_count, config_.head_dim,
                       config_.rope_dimension_count, start_position + row,
                       config_.rope_freq_base,
                       config_.neox_rope ? RopeLayout::neox : RopeLayout::adjacent);
            apply_rope(k_row, config_.head_count_kv, config_.head_dim,
                       config_.rope_dimension_count, start_position + row,
                       config_.rope_freq_base,
                       config_.neox_rope ? RopeLayout::neox : RopeLayout::adjacent);
            cache.write(layer, start_position + row, k_row,
                        v.f32_data() + row * kv_dim);
        }

        for (std::uint32_t row = 0; row < token_count; ++row) {
            attention_last_token(
                q.f32_data() + row * hidden, start_position + row, layer,
                cache, config_.head_count, config_.head_count_kv,
                config_.head_dim, attention_scale,
                workspace.scores.f32_data(),
                attn.f32_data() + row * hidden);
        }

        project(attn, weights.attn_output, h, ctx);
        cpu::add(x, h, x, ctx);

        cpu::rms_norm(x, weights.ffn_norm, h, config_.rms_epsilon, ctx);
        project(h, weights.ffn_gate, gate, ctx);
        project(h, weights.ffn_up, up, ctx);
        cpu::silu(gate, gate, ctx);
        cpu::mul(gate, up, gate, ctx);
        project(gate, weights.ffn_down, ffn_tensor, ctx);
        cpu::add(x, ffn_tensor, x, ctx);
    }

    cache.set_length(start_position + token_count);
    if (!produce_logits) {
        return workspace.logits;
    }

    Tensor last_x = Tensor::wrap(
        Shape{1, static_cast<std::int64_t>(hidden)}, DType::f32,
        x.f32_data() + static_cast<std::size_t>(token_count - 1) * hidden,
        hidden * sizeof(float), x.owner());
    cpu::rms_norm(last_x, weights_.output_norm, workspace.last_h,
                  config_.rms_epsilon, ctx);
    project(workspace.last_h, weights_.output, workspace.logits, ctx);
    if (workspace.logits.numel() != config_.vocabulary_size) {
        fail(ErrorCode::invalid_state, "batch logits shape is inconsistent");
    }
    return workspace.logits;
}

void LlamaModel::project(const Tensor& input, const Tensor& weight,
                         Tensor& output, const ExecutionContext& ctx) const
{
    if (weight.dtype() == DType::f32) {
        cpu::matmul(input, weight, output, MatmulLayout::nt, ctx);
    } else {
        cpu::matmul_quantized(input, weight, output, ctx);
    }
}

void LlamaModel::add_row_bias(Tensor& output, const Tensor& bias,
                              std::uint32_t rows)
{
    if (!bias.valid() || bias.dtype() != DType::f32 ||
        output.dtype() != DType::f32) {
        fail(ErrorCode::invalid_state, "attention bias must be a valid F32 tensor");
    }
    const auto cols = bias.numel();
    if (rows == 0 || output.numel() != static_cast<std::size_t>(rows) * cols) {
        fail(ErrorCode::shape_mismatch,
             "attention bias shape does not match the projection output");
    }
    const float* bias_data = bias.f32_data();
    float* output_data = output.f32_data();
    for (std::uint32_t row = 0; row < rows; ++row) {
        float* values = output_data + static_cast<std::size_t>(row) * cols;
        for (std::size_t col = 0; col < cols; ++col) {
            values[col] += bias_data[col];
        }
    }
}

void LlamaModel::embedding_token(std::int32_t token, Tensor& out,
                                 const ExecutionContext& ctx) const
{
    if (token < 0 ||
        static_cast<std::uint32_t>(token) >= config_.vocabulary_size) {
        fail(ErrorCode::out_of_range,
             "token id " + std::to_string(token) + " is outside vocabulary");
    }
    cpu::embedding_lookup(weights_.token_embd, token, out, ctx);
}

void LlamaModel::forward_layers(Tensor& x, std::uint32_t layer_begin,
                                std::uint32_t layer_end, std::uint32_t position,
                                KVCache& cache, LlamaWorkspace& workspace,
                                const ExecutionContext& ctx) const
{
    if (layer_begin > layer_end || layer_end > config_.layer_count) {
        fail(ErrorCode::invalid_argument, "layer range is outside the model");
    }
    if (position >= cache.capacity() ||
        position >= static_cast<std::uint32_t>(workspace.scores.numel())) {
        fail(ErrorCode::out_of_range, "position exceeds context capacity");
    }
    if (cache.layer_count() != config_.layer_count ||
        cache.kv_dim() != config_.head_count_kv * config_.head_dim) {
        fail(ErrorCode::invalid_state,
             "KV cache dimensions do not match this model");
    }
    if (x.numel() != config_.embedding_length) {
        fail(ErrorCode::shape_mismatch,
             "layer input must have embedding_length elements");
    }

    const auto kv_dim = static_cast<std::size_t>(config_.head_count_kv) *
                        config_.head_dim;
    const auto ffn_dim = static_cast<std::size_t>(config_.feed_forward_length);
    const float attention_scale =
        1.0F / std::sqrt(static_cast<float>(config_.head_dim));

    for (std::uint32_t layer = layer_begin; layer < layer_end; ++layer) {
        const auto& weights = weights_.layers[layer];

        cpu::rms_norm(x, weights.attn_norm, workspace.h,
                      config_.rms_epsilon, ctx);
        project(workspace.h, weights.attn_q, workspace.q, ctx);
        project(workspace.h, weights.attn_k, workspace.k, ctx);
        project(workspace.h, weights.attn_v, workspace.v, ctx);
        if (config_.attention_bias) {
            add_row_bias(workspace.q, weights.attn_q_bias, 1);
            add_row_bias(workspace.k, weights.attn_k_bias, 1);
            add_row_bias(workspace.v, weights.attn_v_bias, 1);
        }

        apply_rope(workspace.q.f32_data(), config_.head_count, config_.head_dim,
                   config_.rope_dimension_count, position, config_.rope_freq_base,
                   config_.neox_rope ? RopeLayout::neox : RopeLayout::adjacent);
        apply_rope(workspace.k.f32_data(), config_.head_count_kv, config_.head_dim,
                   config_.rope_dimension_count, position, config_.rope_freq_base,
                   config_.neox_rope ? RopeLayout::neox : RopeLayout::adjacent);

        cache.write(layer, position, workspace.k.f32_data(), workspace.v.f32_data());
        attention_last_token(
            workspace.q.f32_data(), position, layer, cache, config_.head_count,
            config_.head_count_kv, config_.head_dim, attention_scale,
            workspace.scores.f32_data(), workspace.attn.f32_data());

        project(workspace.attn, weights.attn_output, workspace.h, ctx);
        cpu::add(x, workspace.h, x, ctx);

        cpu::rms_norm(x, weights.ffn_norm, workspace.h,
                      config_.rms_epsilon, ctx);
        project(workspace.h, weights.ffn_gate, workspace.gate, ctx);
        project(workspace.h, weights.ffn_up, workspace.up, ctx);
        cpu::silu(workspace.gate, workspace.gate, ctx);
        cpu::mul(workspace.gate, workspace.up, workspace.gate, ctx);
        project(workspace.gate, weights.ffn_down, workspace.ffn, ctx);
        cpu::add(x, workspace.ffn, x, ctx);
    }

    if (workspace.k.numel() != kv_dim || workspace.gate.numel() != ffn_dim) {
        fail(ErrorCode::invalid_state, "workspace tensor shapes are inconsistent");
    }
}

const Tensor& LlamaModel::forward_final(Tensor& x, LlamaWorkspace& workspace,
                                        const ExecutionContext& ctx) const
{
    if (x.numel() != config_.embedding_length) {
        fail(ErrorCode::shape_mismatch,
             "final input must have embedding_length elements");
    }
    cpu::rms_norm(x, weights_.output_norm, workspace.h, config_.rms_epsilon,
                  ctx);
    project(workspace.h, weights_.output, workspace.logits, ctx);
    if (workspace.logits.numel() != config_.vocabulary_size) {
        fail(ErrorCode::invalid_state, "logits shape is inconsistent");
    }
    return workspace.logits;
}

const Tensor& LlamaModel::forward_token(std::int32_t token, std::uint32_t position,
                                        KVCache& cache, LlamaWorkspace& workspace,
                                        const ExecutionContext& ctx) const
{
    embedding_token(token, workspace.x, ctx);
    forward_layers(workspace.x, 0, config_.layer_count, position, cache,
                   workspace, ctx);
    forward_final(workspace.x, workspace, ctx);
    cache.set_length(position + 1);
    return workspace.logits;
}

} // namespace nexus::runtime::detail
