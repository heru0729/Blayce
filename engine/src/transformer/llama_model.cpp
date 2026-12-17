#include "llama_model.hpp"

#include "attention.hpp"
#include "nexus/runtime/error.h"
#include "nexus/runtime/registry.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <optional>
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

std::optional<float> optional_float_present(const GgufFileInfo& info,
                                            const std::string& key)
{
    const GgufValue* value = info.find_metadata(key);
    if (value == nullptr) {
        return std::nullopt;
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

float optional_float(const GgufFileInfo& info, const std::string& key,
                     float fallback)
{
    return optional_float_present(info, key).value_or(fallback);
}

// First present key wins; used for metadata whose spelling varies between
// GGUF writers (for example the Gemma2 soft-capping keys).
std::optional<float> first_float(const GgufFileInfo& info,
                                 std::initializer_list<std::string> keys)
{
    for (const auto& key : keys) {
        if (auto value = optional_float_present(info, key)) {
            return value;
        }
    }
    return std::nullopt;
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

// Returns an invalid Tensor when the named tensor is absent.
Tensor optional_weight(const GgufModel& model, const std::string& name,
                       const Shape& expected, bool allow_quantized)
{
    if (!model.has_tensor(name)) {
        return Tensor{};
    }
    return require_weight(model, name, expected, allow_quantized);
}

std::vector<float> load_rope_factors(const GgufModel& model,
                                     const std::string& name,
                                     std::uint32_t expected_count,
                                     bool& present)
{
    present = model.has_tensor(name);
    if (!present) {
        return {};
    }
    const Tensor tensor = require_weight(
        model, name, Shape{static_cast<std::int64_t>(expected_count)}, false);
    const float* data = tensor.f32_data();
    std::vector<float> factors(data, data + expected_count);
    for (const float factor : factors) {
        if (!std::isfinite(factor) || factor <= 0.0F) {
            fail(ErrorCode::malformed_file,
                 "rope factor tensor '" + name +
                     "' must contain finite positive values");
        }
    }
    return factors;
}

void project_weight(const Tensor& input, const Tensor& weight, Tensor& output,
                    const ExecutionContext& ctx)
{
    if (weight.dtype() == DType::f32) {
        cpu::matmul(input, weight, output, MatmulLayout::nt, ctx);
    } else {
        cpu::matmul_quantized(input, weight, output, ctx);
    }
}

void add_bias_rows(Tensor& output, const Tensor& bias, std::uint32_t rows)
{
    if (!bias.valid()) {
        return;
    }
    if (bias.dtype() != DType::f32 || output.dtype() != DType::f32) {
        fail(ErrorCode::invalid_state, "bias must be a valid F32 tensor");
    }
    const auto cols = bias.numel();
    if (rows == 0 || output.numel() != static_cast<std::size_t>(rows) * cols) {
        fail(ErrorCode::shape_mismatch,
             "bias shape does not match the projection output");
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

// LongRoPE selection: the long factors (with the declared attention
// factor) apply when the allocated context exceeds the original training
// context; otherwise the short factors apply with an attention factor of
// 1. Selecting by allocated context keeps every K/V entry in one session
// on the same factor set.
RopeFactors rope_factors_for(const LlamaConfig& config,
                             std::uint32_t context_capacity)
{
    const bool use_long =
        !config.rope_factors_long.empty() &&
        (config.rope_factors_short.empty() ||
         context_capacity > config.rope_original_context_length);
    if (use_long) {
        return RopeFactors{config.rope_factors_long.data(),
                           config.rope_attn_factor};
    }
    if (!config.rope_factors_short.empty()) {
        return RopeFactors{config.rope_factors_short.data(), 1.0F};
    }
    return RopeFactors{};
}

AttentionOptions attention_options_for(const LlamaConfig& config,
                                       std::uint32_t layer)
{
    AttentionOptions options;
    options.logit_softcapping = config.attn_logit_softcapping;
    // Gemma2 alternates local (even layer) and global (odd layer)
    // attention. Other families apply a declared window to every layer.
    if (config.arch != DecoderArch::gemma2 || layer % 2U == 0U) {
        options.sliding_window = config.sliding_window;
    }
    return options;
}

void apply_final_softcap(Tensor& logits, float cap)
{
    if (cap <= 0.0F) {
        return;
    }
    float* data = logits.f32_data();
    for (std::size_t i = 0; i < logits.numel(); ++i) {
        data[i] = cap * std::tanh(data[i] / cap);
    }
}

} // namespace

std::unique_ptr<LlamaModel> LlamaModel::load(std::shared_ptr<GgufModel> source)
{
    if (!source) {
        fail(ErrorCode::invalid_argument, "LlamaModel::load received a null model");
    }
    const auto& info = source->info();
    const std::string& arch_name = info.architecture;
    DecoderArch arch;
    if (arch_name == "llama") {
        arch = DecoderArch::llama;
    } else if (arch_name == "qwen2") {
        arch = DecoderArch::qwen2;
    } else if (arch_name == "gemma2") {
        arch = DecoderArch::gemma2;
    } else if (arch_name == "phi3") {
        arch = DecoderArch::phi3;
    } else {
        fail(ErrorCode::unsupported_architecture,
             "decoder runtime supports architectures 'llama', 'qwen2', "
             "'gemma2' and 'phi3', got '" +
                 arch_name + "'");
    }
    const bool qwen2 = arch == DecoderArch::qwen2;
    const bool gemma2 = arch == DecoderArch::gemma2;
    const bool phi3 = arch == DecoderArch::phi3;
    if (!info.all_tensors_supported()) {
        fail(ErrorCode::unsupported_quantization,
             "model contains unsupported tensor storage formats");
    }

    if (const auto* rope_scaling =
            info.find_metadata(arch_name + ".rope.scaling.type")) {
        if (!rope_scaling->is_string()) {
            fail(ErrorCode::malformed_file,
                 "rope.scaling.type metadata must be a string");
        }
        const std::string type = rope_scaling->as_string("rope.scaling.type");
        // Phi-3.5 LongRoPE is expressed through the rope factor tensors
        // plus scaling.original_context_length / scaling.attn_factor;
        // writers label it longrope/su/linear or omit the type entirely.
        const bool phi_longrope = phi3 && (type == "longrope" || type == "su" ||
                                           type == "linear");
        if (type != "none" && !phi_longrope) {
            fail(ErrorCode::unsupported_architecture,
                 "RoPE scaling type '" + type +
                     "' is not implemented by this decoder runtime");
        }
    }
    if (const auto factor = optional_float_present(
            info, arch_name + ".rope.scaling.factor");
        factor && *factor != 1.0F && !phi3) {
        fail(ErrorCode::unsupported_architecture,
             "linear RoPE scaling factor is not implemented");
    }
    if (const GgufValue* causal =
            info.find_metadata(arch_name + ".attention.causal")) {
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
    config.arch = arch;
    config.architecture = arch_name;
    config.attention_bias = qwen2;
    config.neox_rope = qwen2 || gemma2 || phi3;
    config.ffn_activation =
        gemma2 ? FfnActivation::gelu_tanh : FfnActivation::silu;
    config.post_attention_norm = gemma2;
    config.post_ffn_norm = gemma2;
    config.vulkan_supported = !gemma2 && !phi3;
    config.context_length = require_u32(info, arch_name + ".context_length");
    config.embedding_length =
        require_u32(info, arch_name + ".embedding_length");
    config.feed_forward_length =
        require_u32(info, arch_name + ".feed_forward_length");
    config.layer_count = require_u32(info, arch_name + ".block_count");
    config.head_count =
        require_u32(info, arch_name + ".attention.head_count");
    config.head_count_kv =
        optional_u32(info, arch_name + ".attention.head_count_kv")
            .value_or(config.head_count);
    if (config.head_count_kv == 0) {
        fail(ErrorCode::malformed_file, "attention.head_count_kv must be > 0");
    }
    if (config.head_count % config.head_count_kv != 0) {
        fail(ErrorCode::malformed_file,
             "query head count is not divisible by KV head count");
    }
    const auto key_length =
        optional_u32(info, arch_name + ".attention.key_length");
    const auto value_length =
        optional_u32(info, arch_name + ".attention.value_length");
    if (key_length && value_length && *key_length != *value_length) {
        fail(ErrorCode::unsupported_architecture,
             "attention key_length != value_length is not supported");
    }
    if (key_length) {
        config.head_dim = *key_length;
    } else if (value_length) {
        config.head_dim = *value_length;
    } else {
        if (config.embedding_length % config.head_count != 0) {
            fail(ErrorCode::malformed_file,
                 "embedding length is not divisible by attention head count "
                 "and no attention.key_length is declared");
        }
        config.head_dim = config.embedding_length / config.head_count;
    }
    if (config.head_dim == 0 ||
        static_cast<std::uint64_t>(config.head_count) * config.head_dim >
            16'000'000ULL) {
        fail(ErrorCode::unsupported_architecture,
             "attention head dimension exceeds safety limits");
    }
    config.q_dim = config.head_count * config.head_dim;
    config.rope_dimension_count =
        optional_u32(info, arch_name + ".rope.dimension_count")
            .value_or(config.head_dim);
    if (config.rope_dimension_count == 0 ||
        (config.rope_dimension_count % 2U) != 0U ||
        config.rope_dimension_count > config.head_dim) {
        fail(ErrorCode::unsupported_architecture,
             "unsupported RoPE dimension count " +
                 std::to_string(config.rope_dimension_count));
    }
    config.rms_epsilon = optional_float(
        info, arch_name + ".attention.layer_norm_rms_epsilon", 1.0e-5F);
    if (!(config.rms_epsilon > 0.0F)) {
        fail(ErrorCode::malformed_file, "RMS epsilon must be > 0");
    }
    config.rope_freq_base =
        optional_float(info, arch_name + ".rope.freq_base", 10000.0F);
    if (!(config.rope_freq_base > 0.0F)) {
        fail(ErrorCode::malformed_file, "RoPE frequency base must be > 0");
    }

    // Attention score scale. Gemma2's query_pre_attn_scalar is not stored
    // in current GGUF files (the 9B value equals head_dim), so the
    // metadata is honoured when present and head_dim is the default.
    if (const auto scalar = first_float(
            info, {arch_name + ".attention.query_pre_attn_scalar",
                   arch_name + ".query_pre_attn_scalar"})) {
        if (!(*scalar > 0.0F)) {
            fail(ErrorCode::malformed_file,
                 "query_pre_attn_scalar must be > 0");
        }
        config.attention_scale = 1.0F / std::sqrt(*scalar);
    } else if (const auto scale = optional_float_present(
                   info, arch_name + ".attention.scale")) {
        if (!(*scale > 0.0F)) {
            fail(ErrorCode::malformed_file, "attention.scale must be > 0");
        }
        config.attention_scale = *scale;
    } else {
        config.attention_scale =
            1.0F / std::sqrt(static_cast<float>(config.head_dim));
    }

    config.embedding_scale =
        optional_float_present(info, arch_name + ".embedding_scale")
            .value_or(gemma2 ? std::sqrt(static_cast<float>(
                                   config.embedding_length))
                             : 1.0F);
    if (!(config.embedding_scale > 0.0F)) {
        fail(ErrorCode::malformed_file, "embedding_scale must be > 0");
    }

    config.attn_logit_softcapping =
        first_float(info, {arch_name + ".attn_logit_softcapping",
                           arch_name + ".attention.logit_softcapping"})
            .value_or(0.0F);
    config.final_logit_softcapping =
        first_float(info, {arch_name + ".final_logit_softcapping",
                           arch_name + ".attention.final_logit_softcapping"})
            .value_or(0.0F);
    if (config.attn_logit_softcapping < 0.0F ||
        config.final_logit_softcapping < 0.0F) {
        fail(ErrorCode::malformed_file, "logit softcapping must be >= 0");
    }

    if (const auto window =
            info.metadata_uint(arch_name + ".attention.sliding_window");
        window && *window != 0) {
        if (!gemma2 && !phi3) {
            fail(ErrorCode::unsupported_architecture,
                 "sliding-window attention is not implemented for "
                 "architecture '" +
                     arch_name + "'");
        }
        if (*window > std::numeric_limits<std::uint32_t>::max()) {
            fail(ErrorCode::malformed_file,
                 "attention.sliding_window is outside the supported range");
        }
        // Phi-3.5 GGUF declares 262144 (larger than its 131072 context),
        // which simply never masks; a smaller declared window is applied
        // to every layer.
        config.sliding_window = static_cast<std::uint32_t>(*window);
    }

    config.rope_original_context_length =
        optional_u32(info,
                     arch_name + ".rope.scaling.original_context_length")
            .value_or(0);
    config.rope_attn_factor = optional_float(
        info, arch_name + ".rope.scaling.attn_factor", 1.0F);
    if (!(config.rope_attn_factor > 0.0F)) {
        fail(ErrorCode::malformed_file,
             "rope.scaling.attn_factor must be > 0");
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
    const auto q_dim = static_cast<std::int64_t>(config.q_dim);
    const auto kv_dim = static_cast<std::int64_t>(config.head_count_kv) *
                        config.head_dim;
    const auto ffn = static_cast<std::int64_t>(config.feed_forward_length);
    const auto vocab_from_config =
        optional_u32(info, arch_name + ".vocab_size");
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

    // Phi-3 layout detection from layer 0; every other layer must match.
    if (phi3) {
        config.fused_qkv = model->source_->has_tensor("blk.0.attn_qkv.weight");
        config.fused_gate_up =
            !model->source_->has_tensor("blk.0.ffn_gate.weight");
    }
    model->config_ = config;

    model->weights_.token_embd = token_embd;
    model->weights_.output_norm =
        require_weight(*model->source_, "output_norm.weight", Shape{hidden}, false);
    if (model->source_->has_tensor("output.weight")) {
        model->weights_.output = require_weight(
            *model->source_, "output.weight", Shape{vocab, hidden}, true);
        config.tied_output = false;
    } else if (arch == DecoderArch::llama || gemma2 || phi3) {
        // Tied embeddings: the LM head reuses the (unscaled) token
        // embedding matrix. Gemma2 and Llama 3.2 GGUF files ship no
        // output.weight.
        model->weights_.output = token_embd;
        config.tied_output = true;
    } else {
        fail(ErrorCode::malformed_file,
             "required tensor 'output.weight' is missing (tied-output "
             "models are not enabled for architecture '" +
                 arch_name + "')");
    }
    if (phi3) {
        model->weights_.output_bias = optional_weight(
            *model->source_, "output.bias", Shape{vocab}, false);
    }
    model->config_ = config;

    // LongRoPE factor tensors (Phi-3.5). Other architectures carrying
    // them would be rejected below as unexpected tensors.
    bool rope_short_present = false;
    bool rope_long_present = false;
    std::string rope_short_name;
    std::string rope_long_name;
    if (phi3) {
        const std::uint32_t factor_count = config.rope_dimension_count / 2U;
        for (const char* name :
             {"rope_factors_short.weight", "rope_factors_short"}) {
            if (model->source_->has_tensor(name)) {
                rope_short_name = name;
                break;
            }
        }
        for (const char* name :
             {"rope_factors_long.weight", "rope_factors_long"}) {
            if (model->source_->has_tensor(name)) {
                rope_long_name = name;
                break;
            }
        }
        if (!rope_short_name.empty()) {
            config.rope_factors_short = load_rope_factors(
                *model->source_, rope_short_name, factor_count,
                rope_short_present);
        }
        if (!rope_long_name.empty()) {
            config.rope_factors_long = load_rope_factors(
                *model->source_, rope_long_name, factor_count,
                rope_long_present);
        }
        if (config.rope_original_context_length == 0 &&
            (!config.rope_factors_short.empty() ||
             !config.rope_factors_long.empty())) {
            // Without a declared original context there is no point at
            // which to switch factor sets; keep the short factors for
            // every allocated context.
            config.rope_original_context_length = config.context_length;
        }
        model->config_ = config;
    }

    // Llama 3 family RoPE frequency factors. They apply at every
    // context length, so they ride in the short-factor slot with the
    // original context set to the full context (never switches). The
    // Vulkan rope shader has no factor input yet, so these models run
    // on CPU rather than silently using unscaled frequencies on GPU.
    if (arch == DecoderArch::llama &&
        model->source_->has_tensor("rope_freqs.weight")) {
        bool present = false;
        config.rope_factors_short = load_rope_factors(
            *model->source_, "rope_freqs.weight",
            config.rope_dimension_count / 2U, present);
        config.rope_original_context_length = config.context_length;
        config.vulkan_supported = false;
        model->config_ = config;
    }

    model->weights_.layers.resize(config.layer_count);
    std::string post_ffn_norm_name = "post_ffw_norm.weight";
    if (gemma2 && !model->source_->has_tensor("blk.0.post_ffw_norm.weight") &&
        model->source_->has_tensor("blk.0.post_ffn_norm.weight")) {
        post_ffn_norm_name = "post_ffn_norm.weight";
    }

    for (std::uint32_t layer = 0; layer < config.layer_count; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        auto& weights = model->weights_.layers[layer];
        weights.attn_norm =
            require_weight(*model->source_, prefix + "attn_norm.weight",
                           Shape{hidden}, false);
        if (config.fused_qkv) {
            weights.attn_qkv = require_weight(
                *model->source_, prefix + "attn_qkv.weight",
                Shape{q_dim + 2 * kv_dim, hidden}, true);
            weights.attn_qkv_bias = optional_weight(
                *model->source_, prefix + "attn_qkv.bias",
                Shape{q_dim + 2 * kv_dim}, false);
        } else {
            weights.attn_q =
                require_weight(*model->source_, prefix + "attn_q.weight",
                               Shape{q_dim, hidden}, true);
            weights.attn_k =
                require_weight(*model->source_, prefix + "attn_k.weight",
                               Shape{kv_dim, hidden}, true);
            weights.attn_v =
                require_weight(*model->source_, prefix + "attn_v.weight",
                               Shape{kv_dim, hidden}, true);
            if (qwen2) {
                weights.attn_q_bias =
                    require_weight(*model->source_, prefix + "attn_q.bias",
                                   Shape{q_dim}, false);
                weights.attn_k_bias =
                    require_weight(*model->source_, prefix + "attn_k.bias",
                                   Shape{kv_dim}, false);
                weights.attn_v_bias =
                    require_weight(*model->source_, prefix + "attn_v.bias",
                                   Shape{kv_dim}, false);
            } else if (phi3) {
                weights.attn_q_bias = optional_weight(
                    *model->source_, prefix + "attn_q.bias", Shape{q_dim},
                    false);
                weights.attn_k_bias = optional_weight(
                    *model->source_, prefix + "attn_k.bias", Shape{kv_dim},
                    false);
                weights.attn_v_bias = optional_weight(
                    *model->source_, prefix + "attn_v.bias", Shape{kv_dim},
                    false);
            }
        }
        weights.attn_output =
            require_weight(*model->source_, prefix + "attn_output.weight",
                           Shape{hidden, q_dim}, true);
        if (phi3) {
            weights.attn_output_bias = optional_weight(
                *model->source_, prefix + "attn_output.bias", Shape{hidden},
                false);
        }
        if (gemma2) {
            weights.post_attention_norm = require_weight(
                *model->source_, prefix + "post_attention_norm.weight",
                Shape{hidden}, false);
        }
        weights.ffn_norm =
            require_weight(*model->source_, prefix + "ffn_norm.weight",
                           Shape{hidden}, false);
        if (config.fused_gate_up) {
            // Phi-3 gate_up_proj stored as ffn_up: gate rows first, then
            // up rows, each [feed_forward_length, hidden].
            weights.ffn_up =
                require_weight(*model->source_, prefix + "ffn_up.weight",
                               Shape{2 * ffn, hidden}, true);
            weights.ffn_up_bias = optional_weight(
                *model->source_, prefix + "ffn_up.bias", Shape{2 * ffn},
                false);
        } else {
            weights.ffn_gate =
                require_weight(*model->source_, prefix + "ffn_gate.weight",
                               Shape{ffn, hidden}, true);
            weights.ffn_up =
                require_weight(*model->source_, prefix + "ffn_up.weight",
                               Shape{ffn, hidden}, true);
            if (phi3) {
                weights.ffn_up_bias = optional_weight(
                    *model->source_, prefix + "ffn_up.bias", Shape{ffn},
                    false);
                // A separate gate bias is not part of the Phi-3 graph;
                // ffn_gate.bias stays an unexpected tensor below.
            }
        }
        weights.ffn_down =
            require_weight(*model->source_, prefix + "ffn_down.weight",
                           Shape{hidden, ffn}, true);
        if (phi3) {
            weights.ffn_down_bias = optional_weight(
                *model->source_, prefix + "ffn_down.bias", Shape{hidden},
                false);
        }
        if (gemma2) {
            weights.post_ffn_norm = require_weight(
                *model->source_, prefix + post_ffn_norm_name, Shape{hidden},
                false);
        }
    }

    std::unordered_set<std::string> supported_names{
        "token_embd.weight", "output_norm.weight"};
    if (!config.tied_output) {
        supported_names.insert("output.weight");
    }
    if (arch == DecoderArch::llama &&
        model->source_->has_tensor("rope_freqs.weight")) {
        supported_names.insert("rope_freqs.weight");
    }
    if (phi3) {
        supported_names.insert("output.bias");
        if (rope_short_present) {
            supported_names.insert(rope_short_name);
        }
        if (rope_long_present) {
            supported_names.insert(rope_long_name);
        }
    }
    for (std::uint32_t layer = 0; layer < config.layer_count; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        supported_names.insert(prefix + "attn_norm.weight");
        supported_names.insert(prefix + "attn_output.weight");
        supported_names.insert(prefix + "ffn_norm.weight");
        supported_names.insert(prefix + "ffn_down.weight");
        if (config.fused_qkv) {
            supported_names.insert(prefix + "attn_qkv.weight");
            supported_names.insert(prefix + "attn_qkv.bias");
        } else {
            supported_names.insert(prefix + "attn_q.weight");
            supported_names.insert(prefix + "attn_k.weight");
            supported_names.insert(prefix + "attn_v.weight");
            if (qwen2 || phi3) {
                supported_names.insert(prefix + "attn_q.bias");
                supported_names.insert(prefix + "attn_k.bias");
                supported_names.insert(prefix + "attn_v.bias");
            }
        }
        if (phi3) {
            supported_names.insert(prefix + "attn_output.bias");
            supported_names.insert(prefix + "ffn_up.bias");
            supported_names.insert(prefix + "ffn_down.bias");
        }
        if (config.fused_gate_up) {
            supported_names.insert(prefix + "ffn_up.weight");
        } else {
            supported_names.insert(prefix + "ffn_gate.weight");
            supported_names.insert(prefix + "ffn_up.weight");
        }
        if (gemma2) {
            supported_names.insert(prefix + "post_attention_norm.weight");
            supported_names.insert(prefix + post_ffn_norm_name);
        }
    }
    for (const auto& tensor : info.tensors) {
        if (supported_names.find(tensor.name) == supported_names.end()) {
            fail(ErrorCode::unsupported_architecture,
                 "unexpected tensor '" + tensor.name +
                     "' is not part of the supported " + arch_name +
                     " decoder graph");
        }
    }

    std::uint64_t bytes = 0;
    const auto add_bytes = [&bytes](const Tensor& tensor) {
        if (tensor.valid()) {
            bytes += tensor.storage_bytes();
        }
    };
    add_bytes(model->weights_.token_embd);
    add_bytes(model->weights_.output_norm);
    if (!config.tied_output) {
        add_bytes(model->weights_.output);
    }
    add_bytes(model->weights_.output_bias);
    for (const auto& layer : model->weights_.layers) {
        add_bytes(layer.attn_norm);
        add_bytes(layer.attn_q);
        add_bytes(layer.attn_q_bias);
        add_bytes(layer.attn_k);
        add_bytes(layer.attn_k_bias);
        add_bytes(layer.attn_v);
        add_bytes(layer.attn_v_bias);
        add_bytes(layer.attn_qkv);
        add_bytes(layer.attn_qkv_bias);
        add_bytes(layer.attn_output);
        add_bytes(layer.attn_output_bias);
        add_bytes(layer.post_attention_norm);
        add_bytes(layer.ffn_norm);
        add_bytes(layer.ffn_gate);
        add_bytes(layer.ffn_up);
        add_bytes(layer.ffn_up_bias);
        add_bytes(layer.ffn_down);
        add_bytes(layer.ffn_down_bias);
        add_bytes(layer.post_ffn_norm);
    }
    bytes += (config.rope_factors_short.size() +
              config.rope_factors_long.size()) *
             sizeof(float);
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
    const auto q_dim = static_cast<std::int64_t>(config_.q_dim);
    const auto kv_dim = static_cast<std::int64_t>(config_.head_count_kv) *
                        config_.head_dim;
    const auto ffn = static_cast<std::int64_t>(config_.feed_forward_length);
    const auto vocab = static_cast<std::int64_t>(config_.vocabulary_size);

    LlamaWorkspace workspace;
    workspace.x = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.h = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.tmp = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.q = Tensor::allocate(Shape{1, q_dim}, DType::f32, pool);
    workspace.k = Tensor::allocate(Shape{1, kv_dim}, DType::f32, pool);
    workspace.v = Tensor::allocate(Shape{1, kv_dim}, DType::f32, pool);
    workspace.qkv =
        Tensor::allocate(Shape{1, q_dim + 2 * kv_dim}, DType::f32, pool);
    workspace.attn = Tensor::allocate(Shape{1, q_dim}, DType::f32, pool);
    workspace.gate = Tensor::allocate(Shape{1, ffn}, DType::f32, pool);
    workspace.up = Tensor::allocate(Shape{1, ffn}, DType::f32, pool);
    workspace.gate_up = Tensor::allocate(Shape{1, 2 * ffn}, DType::f32, pool);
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
    const auto q_dim = static_cast<std::int64_t>(config_.q_dim);
    const auto kv_dim = static_cast<std::int64_t>(config_.head_count_kv) *
                        config_.head_dim;
    const auto ffn = static_cast<std::int64_t>(config_.feed_forward_length);
    const auto vocab = static_cast<std::int64_t>(config_.vocabulary_size);

    LlamaBatchWorkspace workspace;
    workspace.batch_capacity = batch_capacity;
    workspace.x = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.h = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.tmp = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.q = Tensor::allocate(Shape{batch, q_dim}, DType::f32, pool);
    workspace.k = Tensor::allocate(Shape{batch, kv_dim}, DType::f32, pool);
    workspace.v = Tensor::allocate(Shape{batch, kv_dim}, DType::f32, pool);
    workspace.qkv = Tensor::allocate(Shape{batch, q_dim + 2 * kv_dim},
                                     DType::f32, pool);
    workspace.attn = Tensor::allocate(Shape{batch, q_dim}, DType::f32, pool);
    workspace.gate = Tensor::allocate(Shape{batch, ffn}, DType::f32, pool);
    workspace.up = Tensor::allocate(Shape{batch, ffn}, DType::f32, pool);
    workspace.gate_up =
        Tensor::allocate(Shape{batch, 2 * ffn}, DType::f32, pool);
    workspace.ffn = Tensor::allocate(Shape{batch, hidden}, DType::f32, pool);
    workspace.last_h = Tensor::allocate(Shape{1, hidden}, DType::f32, pool);
    workspace.logits = Tensor::allocate(Shape{1, vocab}, DType::f32, pool);
    workspace.scores = Tensor::allocate(
        Shape{static_cast<std::int64_t>(context_capacity)}, DType::f32, pool);
    return workspace;
}

namespace {

// Row view [rows, cols] over the first `rows` rows of a workspace tensor
// allocated for at least that many rows.
Tensor row_view(const Tensor& tensor, std::uint32_t rows, std::int64_t cols)
{
    return Tensor::wrap(
        Shape{static_cast<std::int64_t>(rows), cols}, DType::f32,
        const_cast<float*>(tensor.f32_data()),
        static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols) *
            sizeof(float),
        tensor.owner());
}

// Runs decoder layers [layer_begin, layer_end) over `rows` positions
// starting at `start_position`. `x` is [rows, hidden], updated in place.
// The workspace tensors must be allocated for at least `rows` rows; only
// the leading rows are used, which lets the single-token and batched
// prefill paths share this implementation.
template <typename Workspace>
void run_layers(const LlamaConfig& config, const LlamaWeights& weights,
                Tensor& x, std::uint32_t layer_begin, std::uint32_t layer_end,
                std::uint32_t start_position, std::uint32_t rows,
                KVCache& cache, Workspace& workspace,
                const ExecutionContext& ctx)
{
    const auto hidden = static_cast<std::int64_t>(config.embedding_length);
    const auto q_dim = static_cast<std::int64_t>(config.q_dim);
    const auto kv_dim = static_cast<std::int64_t>(config.head_count_kv) *
                        config.head_dim;
    const auto ffn = static_cast<std::int64_t>(config.feed_forward_length);
    const RopeLayout rope_layout =
        config.neox_rope ? RopeLayout::neox : RopeLayout::adjacent;
    const RopeFactors rope_factors = rope_factors_for(config, cache.capacity());

    Tensor h = row_view(workspace.h, rows, hidden);
    Tensor tmp = row_view(workspace.tmp, rows, hidden);
    Tensor q = row_view(workspace.q, rows, q_dim);
    Tensor k = row_view(workspace.k, rows, kv_dim);
    Tensor v = row_view(workspace.v, rows, kv_dim);
    Tensor qkv = row_view(workspace.qkv, rows, q_dim + 2 * kv_dim);
    Tensor attn = row_view(workspace.attn, rows, q_dim);
    Tensor gate = row_view(workspace.gate, rows, ffn);
    Tensor up = row_view(workspace.up, rows, ffn);
    Tensor gate_up = row_view(workspace.gate_up, rows, 2 * ffn);
    Tensor ffn_tensor = row_view(workspace.ffn, rows, hidden);

    for (std::uint32_t layer = layer_begin; layer < layer_end; ++layer) {
        const auto& layer_weights = weights.layers[layer];

        cpu::rms_norm(x, layer_weights.attn_norm, h, config.rms_epsilon, ctx);
        if (config.fused_qkv) {
            project_weight(h, layer_weights.attn_qkv, qkv, ctx);
            add_bias_rows(qkv, layer_weights.attn_qkv_bias, rows);
            const std::size_t q_width = static_cast<std::size_t>(q_dim);
            const std::size_t kv_width = static_cast<std::size_t>(kv_dim);
            const std::size_t fused_width = q_width + 2 * kv_width;
            for (std::uint32_t row = 0; row < rows; ++row) {
                const float* fused =
                    qkv.f32_data() + static_cast<std::size_t>(row) * fused_width;
                std::memcpy(q.f32_data() + static_cast<std::size_t>(row) * q_width,
                            fused, q_width * sizeof(float));
                std::memcpy(k.f32_data() + static_cast<std::size_t>(row) * kv_width,
                            fused + q_width, kv_width * sizeof(float));
                std::memcpy(v.f32_data() + static_cast<std::size_t>(row) * kv_width,
                            fused + q_width + kv_width,
                            kv_width * sizeof(float));
            }
        } else {
            project_weight(h, layer_weights.attn_q, q, ctx);
            project_weight(h, layer_weights.attn_k, k, ctx);
            project_weight(h, layer_weights.attn_v, v, ctx);
            add_bias_rows(q, layer_weights.attn_q_bias, rows);
            add_bias_rows(k, layer_weights.attn_k_bias, rows);
            add_bias_rows(v, layer_weights.attn_v_bias, rows);
        }

        for (std::uint32_t row = 0; row < rows; ++row) {
            float* q_row = q.f32_data() + static_cast<std::size_t>(row) *
                                               static_cast<std::size_t>(q_dim);
            float* k_row = k.f32_data() + static_cast<std::size_t>(row) *
                                               static_cast<std::size_t>(kv_dim);
            apply_rope(q_row, config.head_count, config.head_dim,
                       config.rope_dimension_count, start_position + row,
                       config.rope_freq_base, rope_layout, rope_factors);
            apply_rope(k_row, config.head_count_kv, config.head_dim,
                       config.rope_dimension_count, start_position + row,
                       config.rope_freq_base, rope_layout, rope_factors);
            cache.write(layer, start_position + row, k_row,
                        v.f32_data() + static_cast<std::size_t>(row) *
                                           static_cast<std::size_t>(kv_dim));
        }

        const AttentionOptions options = attention_options_for(config, layer);
        for (std::uint32_t row = 0; row < rows; ++row) {
            attention_last_token(
                q.f32_data() + static_cast<std::size_t>(row) *
                                   static_cast<std::size_t>(q_dim),
                start_position + row, layer, cache, config.head_count,
                config.head_count_kv, config.head_dim, config.attention_scale,
                workspace.scores.f32_data(),
                attn.f32_data() + static_cast<std::size_t>(row) *
                                      static_cast<std::size_t>(q_dim),
                options);
        }

        project_weight(attn, layer_weights.attn_output, h, ctx);
        add_bias_rows(h, layer_weights.attn_output_bias, rows);
        if (config.post_attention_norm) {
            cpu::rms_norm(h, layer_weights.post_attention_norm, tmp,
                          config.rms_epsilon, ctx);
            cpu::add(x, tmp, x, ctx);
        } else {
            cpu::add(x, h, x, ctx);
        }

        cpu::rms_norm(x, layer_weights.ffn_norm, h, config.rms_epsilon, ctx);
        if (config.fused_gate_up) {
            project_weight(h, layer_weights.ffn_up, gate_up, ctx);
            add_bias_rows(gate_up, layer_weights.ffn_up_bias, rows);
            const std::size_t ffn_width = static_cast<std::size_t>(ffn);
            for (std::uint32_t row = 0; row < rows; ++row) {
                const float* fused = gate_up.f32_data() +
                                     static_cast<std::size_t>(row) * 2 * ffn_width;
                std::memcpy(gate.f32_data() +
                                static_cast<std::size_t>(row) * ffn_width,
                            fused, ffn_width * sizeof(float));
                std::memcpy(up.f32_data() +
                                static_cast<std::size_t>(row) * ffn_width,
                            fused + ffn_width, ffn_width * sizeof(float));
            }
        } else {
            project_weight(h, layer_weights.ffn_gate, gate, ctx);
            project_weight(h, layer_weights.ffn_up, up, ctx);
            add_bias_rows(up, layer_weights.ffn_up_bias, rows);
        }
        if (config.ffn_activation == FfnActivation::gelu_tanh) {
            cpu::gelu(gate, gate, ctx);
        } else {
            cpu::silu(gate, gate, ctx);
        }
        cpu::mul(gate, up, gate, ctx);
        project_weight(gate, layer_weights.ffn_down, ffn_tensor, ctx);
        add_bias_rows(ffn_tensor, layer_weights.ffn_down_bias, rows);
        if (config.post_ffn_norm) {
            cpu::rms_norm(ffn_tensor, layer_weights.post_ffn_norm, tmp,
                          config.rms_epsilon, ctx);
            cpu::add(x, tmp, x, ctx);
        } else {
            cpu::add(x, ffn_tensor, x, ctx);
        }
    }
}

} // namespace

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
    Tensor x = row_view(workspace.x, token_count,
                        static_cast<std::int64_t>(hidden));
    for (std::uint32_t row = 0; row < token_count; ++row) {
        Tensor embedding_row = Tensor::wrap(
            Shape{1, static_cast<std::int64_t>(hidden)}, DType::f32,
            x.f32_data() + static_cast<std::size_t>(row) * hidden,
            hidden * sizeof(float), x.owner());
        embedding_token(tokens[row], embedding_row, ctx);
    }

    run_layers(config_, weights_, x, 0, config_.layer_count, start_position,
               token_count, cache, workspace, ctx);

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
    project_weight(workspace.last_h, weights_.output, workspace.logits, ctx);
    add_bias_rows(workspace.logits, weights_.output_bias, 1);
    apply_final_softcap(workspace.logits, config_.final_logit_softcapping);
    if (workspace.logits.numel() != config_.vocabulary_size) {
        fail(ErrorCode::invalid_state, "batch logits shape is inconsistent");
    }
    return workspace.logits;
}

void LlamaModel::forward_batch_logits(const std::int32_t* tokens,
                                      std::uint32_t token_count,
                                      std::uint32_t start_position,
                                      KVCache& cache,
                                      LlamaBatchWorkspace& workspace,
                                      const ExecutionContext& ctx,
                                      float* out_logits) const
{
    if (out_logits == nullptr) {
        fail(ErrorCode::invalid_argument,
             "batch logits output buffer is null");
    }
    // forward_prefill leaves the final hidden state of every row in
    // workspace.x; the output head is then applied to all rows at once
    // (one batched matmul instead of token_count matvecs).
    (void)forward_prefill(tokens, token_count, start_position, cache,
                          workspace, ctx, false);
    const auto hidden = static_cast<std::int64_t>(config_.embedding_length);
    const auto vocab = static_cast<std::int64_t>(config_.vocabulary_size);
    Tensor x = row_view(workspace.x, token_count, hidden);
    Tensor h = row_view(workspace.h, token_count, hidden);
    cpu::rms_norm(x, weights_.output_norm, h, config_.rms_epsilon, ctx);
    Tensor logits = Tensor::wrap(
        Shape{static_cast<std::int64_t>(token_count), vocab}, DType::f32,
        out_logits,
        static_cast<std::size_t>(token_count) *
            static_cast<std::size_t>(vocab) * sizeof(float));
    project_weight(h, weights_.output, logits, ctx);
    add_bias_rows(logits, weights_.output_bias, token_count);
    apply_final_softcap(logits, config_.final_logit_softcapping);
}

void LlamaModel::project(const Tensor& input, const Tensor& weight,
                         Tensor& output, const ExecutionContext& ctx) const
{
    project_weight(input, weight, output, ctx);
}

void LlamaModel::add_row_bias(Tensor& output, const Tensor& bias,
                              std::uint32_t rows)
{
    if (!bias.valid()) {
        fail(ErrorCode::invalid_state, "attention bias must be a valid F32 tensor");
    }
    add_bias_rows(output, bias, rows);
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
    if (config_.embedding_scale != 1.0F) {
        cpu::scale_inplace(out, config_.embedding_scale, ctx);
    }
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

    run_layers(config_, weights_, x, layer_begin, layer_end, position, 1,
               cache, workspace, ctx);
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
    project_weight(workspace.h, weights_.output, workspace.logits, ctx);
    add_bias_rows(workspace.logits, weights_.output_bias, 1);
    apply_final_softcap(workspace.logits, config_.final_logit_softcapping);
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
