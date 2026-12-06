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
    const bool qwen2 = info.architecture == "qwen2";
    if (!architecture_inference_implemented(info.architecture)) {
        std::string detail;
        if (info.architecture == "qwen2") {
            detail = " (requires GPT-2 BPE tokenizer and attention bias support; "
                     "neither is implemented)";
        } else if (info.architecture == "gemma2") {
            detail = " (requires Gemma2 attention soft-capping and its graph; "
                     "not implemented)";
        } else if (info.architecture == "gemma") {
            detail = " (requires the Gemma graph and tokenizer; not implemented)";
        } else if (info.architecture == "phi2" ||
                   info.architecture == "phi3") {
            detail = " (requires the Phi graph and tokenizer; not implemented)";
        }
        return Status{false, "architecture '" +
                                 (info.architecture.empty() ? std::string("unknown")
                                                            : info.architecture) +
                                 "' has no implemented transformer runtime" +
                                 detail};
    }
    const auto is_attention_bias = [](const std::string& name) {
        constexpr std::string_view kSuffix = ".bias";
        if (name.size() < kSuffix.size() ||
            name.compare(name.size() - kSuffix.size(), kSuffix.size(),
                         kSuffix) != 0) {
            return false;
        }
        const auto dot = name.find(".attn_");
        if (dot == std::string::npos) {
            return false;
        }
        const std::string_view rest(name.data() + dot + 6,
                                    name.size() - dot - 6 - kSuffix.size());
        return rest == "q" || rest == "k" || rest == "v";
    };

    for (const auto& tensor : info.tensors) {
        if (!tensor.supported || !tensor.dtype) {
            return Status{false, "tensor '" + tensor.name + "' uses unsupported " +
                                     std::string(ggml_type_name(tensor.ggml_type))};
        }
        constexpr std::string_view kNormSuffix = "_norm.weight";
        const bool is_norm =
            tensor.name.size() >= kNormSuffix.size() &&
            tensor.name.compare(tensor.name.size() - kNormSuffix.size(),
                                kNormSuffix.size(), kNormSuffix) == 0;
        if (is_norm) {
            if (*tensor.dtype != DType::f32) {
                return Status{false,
                              "normalization tensor '" + tensor.name +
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
        constexpr std::string_view kBiasSuffix = ".bias";
        if (tensor.name.size() >= kBiasSuffix.size() &&
            tensor.name.compare(tensor.name.size() - kBiasSuffix.size(),
                                kBiasSuffix.size(), kBiasSuffix) == 0) {
            if (!qwen2 || !is_attention_bias(tensor.name)) {
                return Status{false,
                              "bias tensor '" + tensor.name +
                                  "' is not supported by this inference implementation"};
            }
            if (*tensor.dtype != DType::f32) {
                return Status{false,
                              "attention bias tensor '" + tensor.name +
                                  "' must be F32, got " +
                                  std::string(to_string(*tensor.dtype))};
            }
        }
    }

    if (const GgufValue* scaling =
            info.find_metadata(info.architecture + ".rope.scaling.type")) {
        if (!scaling->is_string() ||
            scaling->as_string("rope.scaling.type") != "none") {
            return Status{false,
                          "RoPE scaling is not implemented by this inference path"};
        }
    }
    if (const auto window =
            info.metadata_uint(info.architecture + ".attention.sliding_window");
        window && *window != 0) {
        return Status{false,
                      "sliding-window attention is not implemented by this "
                      "inference path"};
    }
    if (const GgufValue* causal =
            info.find_metadata(info.architecture + ".attention.causal")) {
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
    if (qwen2) {
        if (!tokenizer_model || *tokenizer_model != "gpt2") {
            return Status{false,
                          "Qwen2 requires byte-level GPT-2 tokenizer metadata "
                          "(tokenizer.ggml.model=gpt2)"};
        }
        const auto pre = info.metadata_string("tokenizer.ggml.pre");
        if (!pre || *pre != "qwen2") {
            return Status{false,
                          "Qwen2 requires tokenizer.ggml.pre=qwen2 (only that "
                          "pre-tokenizer is implemented)"};
        }
        const GgufValue* merges = info.find_metadata("tokenizer.ggml.merges");
        if (merges == nullptr || !merges->is_array() ||
            merges->as_array("merges").empty()) {
            return Status{false,
                          "Qwen2 byte-level BPE requires tokenizer.ggml.merges"};
        }
    } else {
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
    if (info.architecture.empty() ||
        !require_uint(info.architecture + ".context_length") ||
        !require_uint(info.architecture + ".embedding_length") ||
        !require_uint(info.architecture + ".block_count") ||
        !require_uint(info.architecture + ".feed_forward_length") ||
        !require_uint(info.architecture + ".attention.head_count")) {
        return Status{false, "required model metadata is missing or not positive"};
    }

    const auto has_tensor = [&](const std::string& name) {
        for (const auto& tensor : info.tensors) {
            if (tensor.name == name) {
                return true;
            }
        }
        return false;
    };

    if (!has_tensor("token_embd.weight") || !has_tensor("output_norm.weight")) {
        return Status{false, "required embedding/output norm tensors are missing"};
    }
    if (!has_tensor("output.weight")) {
        return Status{false,
                      "output.weight is required by this build (unchecked tied-output "
                      "models are not enabled)"};
    }

    const auto blocks = info.metadata_uint(info.architecture + ".block_count");
    if (!blocks) {
        return Status{false, "block_count metadata is missing"};
    }
    for (std::uint64_t layer = 0; layer < *blocks; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        const char* suffixes[] = {
            "attn_q.weight", "attn_k.weight", "attn_v.weight",
            "attn_output.weight", "attn_norm.weight", "ffn_gate.weight",
            "ffn_up.weight", "ffn_down.weight", "ffn_norm.weight",
        };
        for (const char* suffix : suffixes) {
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
        "token_embd.weight", "output_norm.weight", "output.weight"};
    for (std::uint64_t layer = 0; layer < *blocks; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        const char* names[] = {
            "attn_norm.weight", "attn_q.weight", "attn_k.weight",
            "attn_v.weight", "attn_output.weight", "ffn_norm.weight",
            "ffn_gate.weight", "ffn_up.weight", "ffn_down.weight",
        };
        for (const char* name : names) {
            expected_names.push_back(prefix + name);
        }
        if (qwen2) {
            expected_names.push_back(prefix + "attn_q.bias");
            expected_names.push_back(prefix + "attn_k.bias");
            expected_names.push_back(prefix + "attn_v.bias");
        }
    }
    for (const auto& tensor : info.tensors) {
        if (std::find(expected_names.begin(), expected_names.end(), tensor.name) ==
            expected_names.end()) {
            return Status{false, "unexpected tensor '" + tensor.name +
                                     "' is not part of the supported Llama graph"};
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
                  "F32/direct-quantized transformer graph and tokenizer "
                  "metadata are structurally ready; Engine::load() validates "
                  "exact shapes"};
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

    return vocab;
}

} // namespace nexus::runtime
