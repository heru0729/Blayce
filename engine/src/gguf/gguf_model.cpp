#include "nexus/runtime/gguf.h"

#include "gguf_internal.hpp"
#include "nexus/runtime/error.h"
#include "nexus/runtime/mapped_file.h"
#include "nexus/runtime/registry.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>

namespace nexus::runtime {
namespace {

const GgufValue::Array* find_array(const GgufFileInfo& info, std::string_view key)
{
    const GgufValue* value = info.find_metadata(key);
    if (value == nullptr || !value->is_array()) {
        return nullptr;
    }
    return &value->as_array(key);
}

std::optional<std::int32_t> optional_token_id(const GgufFileInfo& info,
                                              std::string_view key)
{
    const GgufValue* value = info.find_metadata(key);
    if (value == nullptr) {
        return std::nullopt;
    }
    const std::int64_t id = value->as_int(key);
    // GGUF writers commonly encode "unset" uint32 token ids as 0xFFFFFFFF.
    if (id == static_cast<std::int64_t>(std::numeric_limits<std::uint32_t>::max())) {
        return -1;
    }
    if (id < std::numeric_limits<std::int32_t>::min() ||
        id > std::numeric_limits<std::int32_t>::max()) {
        fail(ErrorCode::malformed_file,
             "tokenizer id '" + std::string(key) + "' is out of range");
    }
    return static_cast<std::int32_t>(id);
}

std::optional<bool> optional_bool(const GgufFileInfo& info, std::string_view key)
{
    const GgufValue* value = info.find_metadata(key);
    if (value == nullptr) {
        return std::nullopt;
    }
    return value->as_bool(key);
}

std::vector<std::string> string_array(const GgufFileInfo& info,
                                      std::string_view key)
{
    const GgufValue::Array* values = find_array(info, key);
    if (values == nullptr) {
        return {};
    }
    std::vector<std::string> result;
    result.reserve(values->size());
    for (const auto& value : *values) {
        if (!value.is_string()) {
            fail(ErrorCode::malformed_file,
                 "tokenizer array '" + std::string(key) +
                     "' contains a non-string entry");
        }
        result.push_back(value.as_string(key));
    }
    return result;
}

} // namespace

struct GgufModel::Impl {
    std::shared_ptr<MappedFile> file;
    GgufFileInfo info;
    std::unordered_map<std::string, std::size_t> tensor_index;
};

GgufModel::GgufModel()
    : impl_(std::make_unique<Impl>())
{
}

GgufModel::~GgufModel() = default;

std::shared_ptr<GgufModel> GgufModel::open(const std::filesystem::path& path,
                                           const ModelLoadOptions& options)
{
    auto file = MappedFile::open(path);
    GgufFileInfo info = detail::parse_gguf(file->data(), file->size(), path);

    if (options.require_known_architecture) {
        if (info.architecture.empty()) {
            fail(ErrorCode::unsupported_architecture,
                 "'" + path.string() +
                     "' does not declare general.architecture; refusing to load");
        }
        const auto* architecture = find_architecture(info.architecture);
        if (architecture == nullptr) {
            fail(ErrorCode::unsupported_architecture,
                 "architecture '" + info.architecture +
                     "' is not recognised by this NEXUS Runtime build");
        }
    }

    if (options.require_supported_quantization) {
        for (const auto& tensor : info.tensors) {
            if (!tensor.supported) {
                fail(ErrorCode::unsupported_quantization,
                     "tensor '" + tensor.name + "' uses " +
                         std::string(ggml_type_name(tensor.ggml_type)) +
                         ", which this build cannot decode");
            }
        }
    }

    auto model = std::shared_ptr<GgufModel>(new GgufModel());
    model->impl_->file = std::move(file);
    model->impl_->info = std::move(info);
    model->impl_->tensor_index.reserve(model->impl_->info.tensors.size());
    for (std::size_t i = 0; i < model->impl_->info.tensors.size(); ++i) {
        model->impl_->tensor_index.emplace(model->impl_->info.tensors[i].name, i);
    }
    return model;
}

const GgufFileInfo& GgufModel::info() const noexcept
{
    return impl_->info;
}

const std::filesystem::path& GgufModel::path() const noexcept
{
    return impl_->info.path;
}

const std::string& GgufModel::architecture() const noexcept
{
    return impl_->info.architecture;
}

bool GgufModel::inference_ready() const
{
    return evaluate_inference_status(impl_->info).ready;
}

const GgufTensorInfo* GgufModel::find_tensor(std::string_view name) const noexcept
{
    const auto it = impl_->tensor_index.find(std::string(name));
    return it == impl_->tensor_index.end() ? nullptr
                                           : &impl_->info.tensors[it->second];
}

bool GgufModel::has_tensor(std::string_view name) const noexcept
{
    return find_tensor(name) != nullptr;
}

std::vector<std::string> GgufModel::tensor_names() const
{
    std::vector<std::string> names;
    names.reserve(impl_->info.tensors.size());
    for (const auto& tensor : impl_->info.tensors) {
        names.push_back(tensor.name);
    }
    return names;
}

Tensor GgufModel::tensor(std::string_view name) const
{
    const GgufTensorInfo* info = find_tensor(name);
    if (info == nullptr) {
        fail(ErrorCode::invalid_argument,
             "model has no tensor named '" + std::string(name) + "'");
    }
    if (!info->dtype) {
        fail(ErrorCode::unsupported_quantization,
             "tensor '" + info->name + "' uses " +
                 std::string(ggml_type_name(info->ggml_type)) +
                 ", which this build cannot decode");
    }

    const auto* base = impl_->file->data() + impl_->info.data_offset + info->offset;
    return Tensor::wrap(info->shape, *info->dtype, const_cast<std::uint8_t*>(base),
                        static_cast<std::size_t>(info->size_bytes), impl_->file, true);
}

Tensor GgufModel::tensor_f32(std::string_view name, MemoryPool& pool) const
{
    Tensor view = tensor(name);
    if (view.dtype() == DType::f32) {
        return view;
    }
    return view.to_f32(pool);
}

const GgufValue* GgufModel::metadata(std::string_view key) const noexcept
{
    return impl_->info.find_metadata(key);
}

std::optional<std::string> GgufModel::metadata_string(std::string_view key) const
{
    return impl_->info.metadata_string(key);
}

std::optional<std::uint64_t> GgufModel::metadata_uint(std::string_view key) const
{
    return impl_->info.metadata_uint(key);
}

std::optional<std::uint32_t> GgufModel::context_length() const
{
    return impl_->info.context_length();
}

std::size_t GgufModel::token_count() const
{
    return impl_->info.token_count();
}

GgufModel::InferenceStatus evaluate_inference_status(const GgufFileInfo& info)
{
    using Status = GgufModel::InferenceStatus;
    const std::string& arch = info.architecture;
    const bool qwen2 = arch == "qwen2";
    const bool gemma2 = arch == "gemma2";
    const bool phi3 = arch == "phi3";
    if (!architecture_inference_implemented(arch)) {
        std::string detail;
        if (arch == "gemma") {
            detail = " (requires the Gemma graph and tokenizer; not implemented)";
        } else if (arch == "phi2") {
            detail = " (requires the Phi-2 graph; not implemented)";
        } else if (arch == "mistral") {
            detail = " (Mistral weights use architecture 'llama' in GGUF)";
        }
        return Status{false, "architecture '" +
                                 (arch.empty() ? std::string("unknown") : arch) +
                                 "' has no implemented transformer runtime" +
                                 detail};
    }

    const auto has_tensor = [&](const std::string& name) {
        for (const auto& tensor : info.tensors) {
            if (tensor.name == name) {
                return true;
            }
        }
        return false;
    };
    const auto ends_with = [](const std::string& name, std::string_view suffix) {
        return name.size() >= suffix.size() &&
               name.compare(name.size() - suffix.size(), suffix.size(),
                            suffix) == 0;
    };

    // Phi-3 layout variants, mirroring the loader's layer-0 detection.
    const bool fused_qkv = phi3 && has_tensor("blk.0.attn_qkv.weight");
    const bool fused_gate_up = phi3 && !has_tensor("blk.0.ffn_gate.weight");
    const std::string post_ffn_norm =
        gemma2 && !has_tensor("blk.0.post_ffw_norm.weight") &&
                has_tensor("blk.0.post_ffn_norm.weight")
            ? "post_ffn_norm.weight"
            : "post_ffw_norm.weight";

    const auto is_supported_bias = [&](const std::string& name) {
        if (qwen2) {
            return ends_with(name, ".attn_q.bias") ||
                   ends_with(name, ".attn_k.bias") ||
                   ends_with(name, ".attn_v.bias");
        }
        if (phi3) {
            if (name == "output.bias" ||
                ends_with(name, ".attn_output.bias") ||
                ends_with(name, ".ffn_up.bias") ||
                ends_with(name, ".ffn_down.bias")) {
                return true;
            }
            if (fused_qkv) {
                return ends_with(name, ".attn_qkv.bias");
            }
            return ends_with(name, ".attn_q.bias") ||
                   ends_with(name, ".attn_k.bias") ||
                   ends_with(name, ".attn_v.bias");
        }
        return false;
    };

    for (const auto& tensor : info.tensors) {
        if (!tensor.supported || !tensor.dtype) {
            return Status{false, "tensor '" + tensor.name + "' uses unsupported " +
                                     std::string(ggml_type_name(tensor.ggml_type))};
        }
        const bool is_norm = ends_with(tensor.name, "_norm.weight");
        const bool is_rope_factors =
            tensor.name == "rope_freqs.weight" ||
            tensor.name == "rope_factors_short.weight" ||
            tensor.name == "rope_factors_long.weight" ||
            tensor.name == "rope_factors_short" ||
            tensor.name == "rope_factors_long";
        if (is_norm || is_rope_factors) {
            if (*tensor.dtype != DType::f32) {
                return Status{false,
                              "tensor '" + tensor.name +
                                  "' must be F32, got " +
                                  std::string(to_string(*tensor.dtype))};
            }
        } else if (*tensor.dtype != DType::f32) {
            const auto* support = find_quantization(*tensor.dtype);
            if (support == nullptr || !support->native_compute) {
                return Status{false,
                              "tensor '" + tensor.name + "' uses " +
                                  std::string(to_string(*tensor.dtype)) +
                                  ", which has no verified direct CPU inference "
                                  "kernel"};
            }
        }
        if (ends_with(tensor.name, ".bias")) {
            if (!is_supported_bias(tensor.name)) {
                return Status{false,
                              "bias tensor '" + tensor.name +
                                  "' is not supported by this inference implementation"};
            }
            if (*tensor.dtype != DType::f32) {
                return Status{false,
                              "bias tensor '" + tensor.name +
                                  "' must be F32, got " +
                                  std::string(to_string(*tensor.dtype))};
            }
        }
    }

    if (const GgufValue* scaling =
            info.find_metadata(arch + ".rope.scaling.type")) {
        if (!scaling->is_string()) {
            return Status{false, "rope.scaling.type metadata has an invalid type"};
        }
        const std::string type = scaling->as_string("rope.scaling.type");
        const bool phi_longrope =
            phi3 && (type == "longrope" || type == "su" || type == "linear");
        if (type != "none" && !phi_longrope) {
            return Status{false,
                          "RoPE scaling type '" + type +
                              "' is not implemented by this inference path"};
        }
    }
    if (const auto window =
            info.metadata_uint(arch + ".attention.sliding_window");
        window && *window != 0 && !gemma2 && !phi3) {
        return Status{false,
                      "sliding-window attention is not implemented for "
                      "architecture '" +
                          arch + "'"};
    }
    if (const GgufValue* causal =
            info.find_metadata(arch + ".attention.causal")) {
        if (causal->type != GgufValueType::boolean) {
            return Status{false, "attention.causal metadata has an invalid type"};
        }
        if (!causal->as_bool("attention.causal")) {
            return Status{false, "non-causal attention is not supported"};
        }
    }

    const auto tokenizer_model = info.metadata_string("tokenizer.ggml.model");
    const GgufValue* tokens = info.find_metadata("tokenizer.ggml.tokens");
    const GgufValue* types = info.find_metadata("tokenizer.ggml.token_type");
    if (tokens == nullptr || !tokens->is_array() || tokens->as_array("tokens").empty() ||
        types == nullptr || !types->is_array() ||
        types->as_array("token_type").size() != tokens->as_array("tokens").size()) {
        return Status{false,
                      "tokenizer tokens/token_type metadata is missing or "
                      "inconsistent"};
    }
    // Qwen2 always uses byte-level BPE. The llama architecture covers
    // both SentencePiece vocabularies (Mistral, Llama 2) and byte-level
    // BPE (Llama 3 family, tokenizer.ggml.pre=llama-bpe).
    const bool byte_level_bpe =
        qwen2 || (arch == "llama" && tokenizer_model &&
                  *tokenizer_model == "gpt2");
    if (byte_level_bpe) {
        if (!tokenizer_model || *tokenizer_model != "gpt2") {
            return Status{false,
                          "byte-level BPE requires tokenizer metadata "
                          "(tokenizer.ggml.model=gpt2)"};
        }
        const auto pre = info.metadata_string("tokenizer.ggml.pre");
        if (!pre || (*pre != "qwen2" && *pre != "deepseek-r1-qwen" &&
                     *pre != "llama-bpe")) {
            return Status{false,
                          "tokenizer.ggml.pre must be qwen2, "
                          "deepseek-r1-qwen or llama-bpe (only those "
                          "byte-level pre-tokenizers are implemented)"};
        }
        const GgufValue* merges = info.find_metadata("tokenizer.ggml.merges");
        if (merges == nullptr || !merges->is_array() ||
            merges->as_array("merges").empty()) {
            return Status{false,
                          "byte-level BPE requires tokenizer.ggml.merges"};
        }
    } else {
        // SentencePiece BPE vocabularies carry
        // tokenizer.ggml.model=llama with scores.
        if (!tokenizer_model || *tokenizer_model != "llama") {
            return Status{false,
                          "SentencePiece tokenizer metadata "
                          "(tokenizer.ggml.model=llama) is required"};
        }
        const GgufValue* scores = info.find_metadata("tokenizer.ggml.scores");
        if (scores == nullptr || !scores->is_array() ||
            scores->as_array("scores").size() != tokens->as_array("tokens").size()) {
            return Status{false,
                          "tokenizer tokens/scores metadata is missing or "
                          "inconsistent"};
        }
    }

    const auto require_uint = [&](const std::string& key) -> bool {
        const auto value = info.metadata_uint(key);
        return value && *value > 0;
    };
    if (arch.empty() || !require_uint(arch + ".context_length") ||
        !require_uint(arch + ".embedding_length") ||
        !require_uint(arch + ".block_count") ||
        !require_uint(arch + ".feed_forward_length") ||
        !require_uint(arch + ".attention.head_count")) {
        return Status{false, "required model metadata is missing or not positive"};
    }

    if (!has_tensor("token_embd.weight") || !has_tensor("output_norm.weight")) {
        return Status{false, "required embedding/output norm tensors are missing"};
    }
    const bool tied_output = !has_tensor("output.weight");
    if (tied_output && arch != "llama" && !gemma2 && !phi3) {
        return Status{false,
                      "output.weight is required by this build (tied-output "
                      "models are not enabled for architecture '" +
                          arch + "')"};
    }

    const auto blocks = info.metadata_uint(arch + ".block_count");
    if (!blocks) {
        return Status{false, "block_count metadata is missing"};
    }
    for (std::uint64_t layer = 0; layer < *blocks; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        std::vector<std::string> suffixes = {
            "attn_norm.weight", "attn_output.weight", "ffn_norm.weight",
            "ffn_down.weight"};
        if (fused_qkv) {
            suffixes.push_back("attn_qkv.weight");
        } else {
            suffixes.push_back("attn_q.weight");
            suffixes.push_back("attn_k.weight");
            suffixes.push_back("attn_v.weight");
        }
        if (fused_gate_up) {
            suffixes.push_back("ffn_up.weight");
        } else {
            suffixes.push_back("ffn_gate.weight");
            suffixes.push_back("ffn_up.weight");
        }
        if (gemma2) {
            suffixes.push_back("post_attention_norm.weight");
            suffixes.push_back(post_ffn_norm);
        }
        for (const auto& suffix : suffixes) {
            if (!has_tensor(prefix + suffix)) {
                return Status{false, "required tensor '" + prefix + suffix +
                                         "' is missing"};
            }
        }
        if (qwen2) {
            const char* biases[] = {
                "attn_q.bias", "attn_k.bias", "attn_v.bias",
            };
            for (const char* bias : biases) {
                if (!has_tensor(prefix + bias)) {
                    return Status{false,
                                  "required Qwen2 attention bias '" + prefix +
                                      bias + "' is missing"};
                }
            }
        }
    }

    std::vector<std::string> expected_names{
        "token_embd.weight", "output_norm.weight"};
    if (!tied_output) {
        expected_names.push_back("output.weight");
    }
    if (arch == "llama") {
        // Llama 3 family RoPE frequency factors (llama.cpp name).
        expected_names.push_back("rope_freqs.weight");
    }
    if (phi3) {
        expected_names.push_back("output.bias");
        expected_names.push_back("rope_factors_short.weight");
        expected_names.push_back("rope_factors_long.weight");
        expected_names.push_back("rope_factors_short");
        expected_names.push_back("rope_factors_long");
    }
    for (std::uint64_t layer = 0; layer < *blocks; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        expected_names.push_back(prefix + "attn_norm.weight");
        expected_names.push_back(prefix + "attn_output.weight");
        expected_names.push_back(prefix + "ffn_norm.weight");
        expected_names.push_back(prefix + "ffn_down.weight");
        if (fused_qkv) {
            expected_names.push_back(prefix + "attn_qkv.weight");
            expected_names.push_back(prefix + "attn_qkv.bias");
        } else {
            expected_names.push_back(prefix + "attn_q.weight");
            expected_names.push_back(prefix + "attn_k.weight");
            expected_names.push_back(prefix + "attn_v.weight");
            if (qwen2 || phi3) {
                expected_names.push_back(prefix + "attn_q.bias");
                expected_names.push_back(prefix + "attn_k.bias");
                expected_names.push_back(prefix + "attn_v.bias");
            }
        }
        if (phi3) {
            expected_names.push_back(prefix + "attn_output.bias");
            expected_names.push_back(prefix + "ffn_up.bias");
            expected_names.push_back(prefix + "ffn_down.bias");
        }
        if (fused_gate_up) {
            expected_names.push_back(prefix + "ffn_up.weight");
        } else {
            expected_names.push_back(prefix + "ffn_gate.weight");
            expected_names.push_back(prefix + "ffn_up.weight");
        }
        if (gemma2) {
            expected_names.push_back(prefix + "post_attention_norm.weight");
            expected_names.push_back(prefix + post_ffn_norm);
        }
    }
    for (const auto& tensor : info.tensors) {
        if (std::find(expected_names.begin(), expected_names.end(), tensor.name) ==
            expected_names.end()) {
            return Status{false, "unexpected tensor '" + tensor.name +
                                     "' is not part of the supported " + arch +
                                     " decoder graph"};
        }
        if (tensor.name == "token_embd.weight") {
            const auto count = tokens->as_array("tokens").size();
            if (tensor.shape.rank() != 2 ||
                static_cast<std::uint64_t>(tensor.shape.dim(0)) != count) {
                return Status{false,
                              "token embedding rows do not match tokenizer vocabulary"};
            }
        }
    }

    return Status{true,
                  "F32/direct-quantized " + arch +
                      " decoder graph and tokenizer metadata are "
                      "structurally ready; Engine::load() validates exact "
                      "shapes"};
}

GgufModel::InferenceStatus GgufModel::inference_status() const
{
    return evaluate_inference_status(impl_->info);
}

std::optional<GgufModel::Vocabulary> GgufModel::vocabulary() const
{
    const GgufValue::Array* tokens = find_array(impl_->info, "tokenizer.ggml.tokens");
    if (tokens == nullptr) {
        return std::nullopt;
    }

    Vocabulary vocab;
    vocab.model =
        impl_->info.metadata_string("tokenizer.ggml.model").value_or(std::string{});
    vocab.pre =
        impl_->info.metadata_string("tokenizer.ggml.pre").value_or(std::string{});
    vocab.tokens = string_array(impl_->info, "tokenizer.ggml.tokens");
    vocab.merges = string_array(impl_->info, "tokenizer.ggml.merges");

    if (const GgufValue::Array* scores =
            find_array(impl_->info, "tokenizer.ggml.scores")) {
        vocab.scores.reserve(scores->size());
        for (const auto& score : *scores) {
            vocab.scores.push_back(
                static_cast<float>(score.as_number("tokenizer.ggml.scores")));
        }
    }

    if (const GgufValue::Array* types =
            find_array(impl_->info, "tokenizer.ggml.token_type")) {
        vocab.token_types.reserve(types->size());
        for (const auto& type : *types) {
            const auto value = type.as_int("tokenizer.ggml.token_type");
            if (value < std::numeric_limits<std::int32_t>::min() ||
                value > std::numeric_limits<std::int32_t>::max()) {
                fail(ErrorCode::malformed_file,
                     "tokenizer token type is out of range");
            }
            vocab.token_types.push_back(static_cast<std::int32_t>(value));
        }
    }

    vocab.bos_token_id =
        optional_token_id(impl_->info, "tokenizer.ggml.bos_token_id").value_or(-1);
    vocab.eos_token_id =
        optional_token_id(impl_->info, "tokenizer.ggml.eos_token_id").value_or(-1);
    vocab.unk_token_id =
        optional_token_id(impl_->info, "tokenizer.ggml.unknown_token_id").value_or(-1);
    vocab.pad_token_id =
        optional_token_id(impl_->info, "tokenizer.ggml.padding_token_id").value_or(-1);
    if (const auto add_bos =
            optional_bool(impl_->info, "tokenizer.ggml.add_bos_token")) {
        vocab.add_bos = *add_bos;
        vocab.add_bos_specified = true;
    }
    if (const auto add_eos =
            optional_bool(impl_->info, "tokenizer.ggml.add_eos_token")) {
        vocab.add_eos = *add_eos;
        vocab.add_eos_specified = true;
    }
    if (const auto add_space_prefix =
            optional_bool(impl_->info, "tokenizer.ggml.add_space_prefix")) {
        vocab.add_space_prefix = *add_space_prefix;
        vocab.add_space_prefix_specified = true;
    }

    return vocab;
}

} // namespace nexus::runtime
