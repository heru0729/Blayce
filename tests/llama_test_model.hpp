#pragma once

#include "nexus/runtime/dtype.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace nexus_test {

inline std::vector<std::uint8_t> float_payload(const std::vector<float>& values)
{
    std::vector<std::uint8_t> bytes(values.size() * sizeof(float));
    if (!values.empty()) {
        std::memcpy(bytes.data(), values.data(), bytes.size());
    }
    return bytes;
}

struct ModelTensor {
    std::string name;
    std::vector<std::uint64_t> dims; // GGUF order (ne[0] first)
    std::vector<std::uint8_t> payload;
};

class ModelWriter {
public:
    std::vector<std::uint8_t> bytes;

    void u8(std::uint8_t value) { bytes.push_back(value); }

    void u16(std::uint16_t value)
    {
        u8(static_cast<std::uint8_t>(value & 0xFFU));
        u8(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    }

    void u32(std::uint32_t value)
    {
        for (unsigned int i = 0; i < 4; ++i) {
            u8(static_cast<std::uint8_t>((value >> (8U * i)) & 0xFFU));
        }
    }

    void u64(std::uint64_t value)
    {
        for (unsigned int i = 0; i < 8; ++i) {
            u8(static_cast<std::uint8_t>((value >> (8U * i)) & 0xFFU));
        }
    }

    void i32(std::int32_t value) { u32(static_cast<std::uint32_t>(value)); }

    void f32(float value)
    {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u32(bits);
    }

    void boolean(bool value) { u8(value ? 1 : 0); }

    void str(const std::string& value)
    {
        u64(value.size());
        const auto* data = reinterpret_cast<const std::uint8_t*>(value.data());
        bytes.insert(bytes.end(), data, data + value.size());
    }

    void align(std::size_t alignment)
    {
        while (bytes.size() % alignment != 0) {
            bytes.push_back(0);
        }
    }
};

using MetaWriter = std::function<void(ModelWriter&)>;

inline void add_string(std::vector<MetaWriter>& metadata, std::string key,
                       std::string value)
{
    metadata.push_back([key = std::move(key), value = std::move(value)](
                           ModelWriter& writer) {
        writer.str(key);
        writer.u32(8);
        writer.str(value);
    });
}

inline void add_u32(std::vector<MetaWriter>& metadata, std::string key,
                    std::uint32_t value)
{
    metadata.push_back([key = std::move(key), value](ModelWriter& writer) {
        writer.str(key);
        writer.u32(4);
        writer.u32(value);
    });
}

inline void add_f32(std::vector<MetaWriter>& metadata, std::string key, float value)
{
    metadata.push_back([key = std::move(key), value](ModelWriter& writer) {
        writer.str(key);
        writer.u32(6);
        writer.f32(value);
    });
}

inline void add_bool(std::vector<MetaWriter>& metadata, std::string key, bool value)
{
    metadata.push_back([key = std::move(key), value](ModelWriter& writer) {
        writer.str(key);
        writer.u32(7);
        writer.boolean(value);
    });
}

inline void add_string_array(std::vector<MetaWriter>& metadata, std::string key,
                             const std::vector<std::string>& values)
{
    metadata.push_back([key = std::move(key), values](ModelWriter& writer) {
        writer.str(key);
        writer.u32(9);
        writer.u32(8);
        writer.u64(values.size());
        for (const auto& value : values) {
            writer.str(value);
        }
    });
}

inline void add_f32_array(std::vector<MetaWriter>& metadata, std::string key,
                          const std::vector<float>& values)
{
    metadata.push_back([key = std::move(key), values](ModelWriter& writer) {
        writer.str(key);
        writer.u32(9);
        writer.u32(6);
        writer.u64(values.size());
        for (const float value : values) {
            writer.f32(value);
        }
    });
}

inline void add_i32_array(std::vector<MetaWriter>& metadata, std::string key,
                          const std::vector<std::int32_t>& values)
{
    metadata.push_back([key = std::move(key), values](ModelWriter& writer) {
        writer.str(key);
        writer.u32(9);
        writer.u32(5);
        writer.u64(values.size());
        for (const auto value : values) {
            writer.i32(value);
        }
    });
}

class TempModelFile {
public:
    explicit TempModelFile(const std::string& suffix = ".gguf")
    {
        static std::atomic<std::uint64_t> counter{0};
        const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("nexus_engine_test_" + std::to_string(id) + "_" +
                 std::to_string(counter.fetch_add(1)) + suffix);
    }

    ~TempModelFile()
    {
        std::error_code error;
        std::filesystem::remove(path_, error);
    }

    TempModelFile(const TempModelFile&) = delete;
    TempModelFile& operator=(const TempModelFile&) = delete;

    const std::filesystem::path& path() const { return path_; }

    void write(const std::vector<std::uint8_t>& bytes) const
    {
        std::ofstream stream(path_, std::ios::binary | std::ios::trunc);
        stream.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
        stream.close();
    }

private:
    std::filesystem::path path_;
};

inline constexpr std::uint32_t kHidden = 8;
inline constexpr std::uint32_t kFfn = 16;
inline constexpr std::uint32_t kHeads = 2;
inline constexpr std::uint32_t kKvHeads = 1;
inline constexpr std::uint32_t kHeadDim = 4;
inline constexpr std::uint32_t kRopeDim = 4;
inline constexpr std::uint32_t kLayers = 1;
inline constexpr std::uint32_t kContext = 16;
inline constexpr std::uint32_t kVocab = 8;

// Builds a deterministic, tiny Llama model. All weights are zero except:
//  - every token embedding row is all-ones,
//  - all RMSNorm weights are all-ones,
//  - the LM head row for `forced_token` is all-ones.
// The final hidden state is therefore all-ones and the logits are 8 for
// forced_token and 0 elsewhere. This lets the Engine streaming/stop/EOS tests
// select an exact token without depending on random weights.
inline std::vector<std::uint8_t> build_tiny_llama(std::uint32_t forced_token,
                                                  bool random_weights = false,
                                                  std::uint32_t seed = 12345,
                                                  bool add_bias = false,
                                                  bool reasoning_tokens = false,
                                                  std::uint32_t vocab = kVocab)
{
    if (vocab == 0) {
        vocab = kVocab;
    }
    std::vector<MetaWriter> metadata;
    add_string(metadata, "general.architecture", "llama");
    add_string(metadata, "general.name", "nexus-engine-test");
    add_u32(metadata, "general.alignment", 32);
    add_u32(metadata, "llama.context_length", kContext);
    add_u32(metadata, "llama.embedding_length", kHidden);
    add_u32(metadata, "llama.feed_forward_length", kFfn);
    add_u32(metadata, "llama.block_count", kLayers);
    add_u32(metadata, "llama.attention.head_count", kHeads);
    add_u32(metadata, "llama.attention.head_count_kv", kKvHeads);
    add_u32(metadata, "llama.rope.dimension_count", kRopeDim);
    add_f32(metadata, "llama.attention.layer_norm_rms_epsilon", 1.0e-5F);
    add_string(metadata, "tokenizer.ggml.model", "llama");
    std::vector<std::string> tokens =
        reasoning_tokens
            ? std::vector<std::string>{"<unk>", "<s>", "</s>", "▁a",
                                       "<think>", "</think>", "x", "▁x"}
            : std::vector<std::string>{"<unk>", "<s>", "</s>", "▁a",
                                       "stop", "▁stop", "x", "▁x"};
    std::vector<float> scores = {0.0F, 0.0F, 0.0F, -1.0F,
                                 -2.0F, -3.0F, -4.0F, -5.0F};
    std::vector<std::int32_t> token_types =
        reasoning_tokens ? std::vector<std::int32_t>{2, 3, 3, 1, 3, 3, 1, 1}
                         : std::vector<std::int32_t>{2, 3, 3, 1, 1, 1, 1, 1};
    for (std::uint32_t i = kVocab; i < vocab; ++i) {
        tokens.push_back("t" + std::to_string(i));
        scores.push_back(-static_cast<float>(i));
        token_types.push_back(1);
    }
    tokens.resize(vocab);
    scores.resize(vocab);
    token_types.resize(vocab);
    add_string_array(metadata, "tokenizer.ggml.tokens", tokens);
    add_f32_array(metadata, "tokenizer.ggml.scores", scores);
    add_i32_array(metadata, "tokenizer.ggml.token_type", token_types);
    add_u32(metadata, "tokenizer.ggml.bos_token_id", 1);
    add_u32(metadata, "tokenizer.ggml.eos_token_id", 2);
    add_bool(metadata, "tokenizer.ggml.add_bos_token", true);

    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> small(-0.25F, 0.25F);
    std::uniform_real_distribution<float> norm_variation(-0.05F, 0.05F);

    const auto make_values = [&](std::size_t count, bool is_norm) {
        std::vector<float> values(count);
        if (!random_weights) {
            return std::vector<float>(count, is_norm ? 1.0F : 0.0F);
        }
        for (auto& value : values) {
            value = is_norm ? (1.0F + norm_variation(rng)) : small(rng);
        }
        return values;
    };

    const auto make_payload = [&](std::size_t count, bool is_norm) {
        return float_payload(make_values(count, is_norm));
    };

    std::vector<ModelTensor> tensors;
    tensors.push_back(
        {"token_embd.weight", {kHidden, vocab},
         random_weights
             ? make_payload(static_cast<std::size_t>(kHidden) * vocab, false)
             : float_payload(std::vector<float>(
                   static_cast<std::size_t>(kHidden) * vocab, 1.0F))});
    tensors.push_back(
        {"output_norm.weight", {kHidden}, make_payload(kHidden, true)});

    std::vector<float> output(static_cast<std::size_t>(vocab) * kHidden, 0.0F);
    if (forced_token >= vocab) {
        forced_token = 0;
    }
    if (random_weights) {
        output = make_values(static_cast<std::size_t>(vocab) * kHidden, false);
    } else {
        for (std::uint32_t i = 0; i < kHidden; ++i) {
            output[static_cast<std::size_t>(forced_token) * kHidden + i] = 1.0F;
        }
    }
    tensors.push_back({"output.weight", {kHidden, vocab}, float_payload(output)});

    const std::string prefix = "blk.0.";
    tensors.push_back({prefix + "attn_norm.weight", {kHidden},
                       make_payload(kHidden, true)});
    tensors.push_back({prefix + "attn_q.weight", {kHidden, kHidden},
                       make_payload(kHidden * kHidden, false)});
    tensors.push_back({prefix + "attn_k.weight", {kHidden, kKvHeads * kHeadDim},
                       make_payload(kHidden * kKvHeads * kHeadDim, false)});
    tensors.push_back({prefix + "attn_v.weight", {kHidden, kKvHeads * kHeadDim},
                       make_payload(kHidden * kKvHeads * kHeadDim, false)});
    tensors.push_back({prefix + "attn_output.weight", {kHidden, kHidden},
                       make_payload(kHidden * kHidden, false)});
    tensors.push_back(
        {prefix + "ffn_norm.weight", {kHidden}, make_payload(kHidden, true)});
    tensors.push_back({prefix + "ffn_gate.weight", {kHidden, kFfn},
                       make_payload(kHidden * kFfn, false)});
    tensors.push_back(
        {prefix + "ffn_up.weight", {kHidden, kFfn}, make_payload(kHidden * kFfn, false)});
    tensors.push_back(
        {prefix + "ffn_down.weight", {kFfn, kHidden}, make_payload(kFfn * kHidden, false)});
    if (add_bias) {
        tensors.push_back(
            {prefix + "attn_q.bias", {kHidden}, make_payload(kHidden, false)});
    }

    std::uint64_t offset = 0;
    std::vector<std::uint64_t> offsets;
    offsets.reserve(tensors.size());
    for (const auto& tensor : tensors) {
        offsets.push_back(offset);
        offset += tensor.payload.size();
        offset = (offset + 31U) & ~std::uint64_t{31U};
    }

    ModelWriter writer;
    writer.u32(0x46554747U); // GGUF
    writer.u32(3);
    writer.u64(tensors.size());
    writer.u64(metadata.size());
    for (const auto& entry : metadata) {
        entry(writer);
    }
    for (std::size_t i = 0; i < tensors.size(); ++i) {
        const auto& tensor = tensors[i];
        writer.str(tensor.name);
        writer.u32(static_cast<std::uint32_t>(tensor.dims.size()));
        for (const auto dim : tensor.dims) {
            writer.u64(dim);
        }
        writer.u32(0); // F32
        writer.u64(offsets[i]);
    }
    writer.align(32);
    for (const auto& tensor : tensors) {
        writer.bytes.insert(writer.bytes.end(), tensor.payload.begin(),
                            tensor.payload.end());
        writer.align(32);
    }
    return writer.bytes;
}

inline std::vector<std::uint8_t> build_tiny_qwen2(
    std::uint32_t forced_token, bool include_biases = true,
    bool include_extra_bias = false)
{
    std::vector<MetaWriter> metadata;
    add_string(metadata, "general.architecture", "qwen2");
    add_string(metadata, "general.name", "nexus-qwen2-test");
    add_u32(metadata, "general.alignment", 32);
    add_u32(metadata, "qwen2.context_length", kContext);
    add_u32(metadata, "qwen2.embedding_length", kHidden);
    add_u32(metadata, "qwen2.feed_forward_length", kFfn);
    add_u32(metadata, "qwen2.block_count", kLayers);
    add_u32(metadata, "qwen2.attention.head_count", kHeads);
    add_u32(metadata, "qwen2.attention.head_count_kv", kKvHeads);
    add_u32(metadata, "qwen2.rope.dimension_count", kRopeDim);
    add_u32(metadata, "qwen2.rope.freq_base", 1000000);
    add_f32(metadata, "qwen2.attention.layer_norm_rms_epsilon", 1.0e-6F);

    std::vector<ModelTensor> tensors;
    tensors.push_back({"token_embd.weight", {kHidden, kVocab},
                       float_payload(std::vector<float>(kHidden * kVocab, 1.0F))});
    tensors.push_back(
        {"output_norm.weight", {kHidden},
         float_payload(std::vector<float>(kHidden, 1.0F))});

    std::vector<float> output(kVocab * kHidden, 0.0F);
    if (forced_token >= kVocab) {
        forced_token = 0;
    }
    for (std::uint32_t i = 0; i < kHidden; ++i) {
        output[static_cast<std::size_t>(forced_token) * kHidden + i] = 1.0F;
    }
    tensors.push_back({"output.weight", {kHidden, kVocab}, float_payload(output)});

    const std::string prefix = "blk.0.";
    const auto zeros = [](std::size_t count) {
        return float_payload(std::vector<float>(count, 0.0F));
    };
    const auto ones = [](std::size_t count) {
        return float_payload(std::vector<float>(count, 1.0F));
    };
    const auto bias = [](std::size_t count) {
        return float_payload(std::vector<float>(count, 0.05F));
    };
    const std::size_t kv_dim = kKvHeads * kHeadDim;

    tensors.push_back({prefix + "attn_norm.weight", {kHidden}, ones(kHidden)});
    tensors.push_back({prefix + "attn_q.weight", {kHidden, kHidden},
                       zeros(kHidden * kHidden)});
    tensors.push_back({prefix + "attn_k.weight", {kHidden, kv_dim},
                       zeros(kHidden * kv_dim)});
    tensors.push_back({prefix + "attn_v.weight", {kHidden, kv_dim},
                       zeros(kHidden * kv_dim)});
    tensors.push_back({prefix + "attn_output.weight", {kHidden, kHidden},
                       zeros(kHidden * kHidden)});
    tensors.push_back({prefix + "ffn_norm.weight", {kHidden}, ones(kHidden)});
    tensors.push_back({prefix + "ffn_gate.weight", {kHidden, kFfn},
                       zeros(kHidden * kFfn)});
    tensors.push_back({prefix + "ffn_up.weight", {kHidden, kFfn},
                       zeros(kHidden * kFfn)});
    tensors.push_back({prefix + "ffn_down.weight", {kFfn, kHidden},
                       zeros(kFfn * kHidden)});
    if (include_biases) {
        tensors.push_back({prefix + "attn_q.bias", {kHidden}, bias(kHidden)});
        tensors.push_back({prefix + "attn_k.bias", {kv_dim}, bias(kv_dim)});
        tensors.push_back({prefix + "attn_v.bias", {kv_dim}, bias(kv_dim)});
    }
    if (include_extra_bias) {
        tensors.push_back(
            {prefix + "attn_output.bias", {kHidden}, bias(kHidden)});
    }

    std::uint64_t offset = 0;
    std::vector<std::uint64_t> offsets;
    offsets.reserve(tensors.size());
    for (const auto& tensor : tensors) {
        offsets.push_back(offset);
        offset += tensor.payload.size();
        offset = (offset + 31U) & ~std::uint64_t{31U};
    }

    ModelWriter writer;
    writer.u32(0x46554747U);
    writer.u32(3);
    writer.u64(tensors.size());
    writer.u64(metadata.size());
    for (const auto& entry : metadata) {
        entry(writer);
    }
    for (std::size_t i = 0; i < tensors.size(); ++i) {
        const auto& tensor = tensors[i];
        writer.str(tensor.name);
        writer.u32(static_cast<std::uint32_t>(tensor.dims.size()));
        for (const auto dim : tensor.dims) {
            writer.u64(dim);
        }
        writer.u32(0); // F32
        writer.u64(offsets[i]);
    }
    writer.align(32);
    for (const auto& tensor : tensors) {
        writer.bytes.insert(writer.bytes.end(), tensor.payload.begin(),
                            tensor.payload.end());
        writer.align(32);
    }
    return writer.bytes;
}

// ---------------------------------------------------------------------------
// Tiny Gemma2 / Phi-3 synthetic models.
//
// These mirror the tensor names and metadata of the real GGUF files
// (Gemma-2-9B-it: tied embeddings, post norms, soft-capping keys,
// sliding window, key_length != hidden/heads; Phi-3.5-mini: fused
// attn_qkv, fused gate+up in ffn_up, rope factor tensors) at a size that
// runs instantly. They validate graph wiring only; they say nothing about
// real-model output quality.

inline std::vector<std::uint8_t> assemble_gguf(
    const std::vector<MetaWriter>& metadata,
    const std::vector<ModelTensor>& tensors)
{
    std::uint64_t offset = 0;
    std::vector<std::uint64_t> offsets;
    offsets.reserve(tensors.size());
    for (const auto& tensor : tensors) {
        offsets.push_back(offset);
        offset += tensor.payload.size();
        offset = (offset + 31U) & ~std::uint64_t{31U};
    }
    ModelWriter writer;
    writer.u32(0x46554747U); // GGUF
    writer.u32(3);
    writer.u64(tensors.size());
    writer.u64(metadata.size());
    for (const auto& entry : metadata) {
        entry(writer);
    }
    for (std::size_t i = 0; i < tensors.size(); ++i) {
        const auto& tensor = tensors[i];
        writer.str(tensor.name);
        writer.u32(static_cast<std::uint32_t>(tensor.dims.size()));
        for (const auto dim : tensor.dims) {
            writer.u64(dim);
        }
        writer.u32(0); // F32
        writer.u64(offsets[i]);
    }
    writer.align(32);
    for (const auto& tensor : tensors) {
        writer.bytes.insert(writer.bytes.end(), tensor.payload.begin(),
                            tensor.payload.end());
        writer.align(32);
    }
    return writer.bytes;
}

// Deterministic non-trivial weights in [-scale, scale].
inline std::vector<float> det_values(std::size_t count, float scale,
                                     std::size_t seed_offset)
{
    std::vector<float> values(count);
    for (std::size_t i = 0; i < count; ++i) {
        const double phase =
            static_cast<double>(i + seed_offset + 1) * 12.9898;
        values[i] = static_cast<float>(std::sin(phase)) * scale;
    }
    return values;
}

inline constexpr std::uint32_t kGemmaHeadDim = 6; // != kHidden / kHeads
inline constexpr std::uint32_t kGemmaLayers = 2;

struct TinyGemma2Options {
    float attn_softcap = 50.0F;
    float final_softcap = 30.0F;
    std::uint32_t sliding_window = 2;
    bool include_output = false;   // default: tied embeddings
    bool omit_post_norm = false;   // invalid model for rejection tests
    bool extra_bias = false;       // invalid model for rejection tests
};

inline std::vector<std::uint8_t> build_tiny_gemma2(
    const TinyGemma2Options& options = {})
{
    std::vector<MetaWriter> metadata;
    add_string(metadata, "general.architecture", "gemma2");
    add_string(metadata, "general.name", "nexus-gemma2-test");
    add_u32(metadata, "general.alignment", 32);
    add_u32(metadata, "gemma2.context_length", kContext);
    add_u32(metadata, "gemma2.embedding_length", kHidden);
    add_u32(metadata, "gemma2.feed_forward_length", kFfn);
    add_u32(metadata, "gemma2.block_count", kGemmaLayers);
    add_u32(metadata, "gemma2.attention.head_count", kHeads);
    add_u32(metadata, "gemma2.attention.head_count_kv", kKvHeads);
    add_u32(metadata, "gemma2.attention.key_length", kGemmaHeadDim);
    add_u32(metadata, "gemma2.attention.value_length", kGemmaHeadDim);
    add_f32(metadata, "gemma2.attention.layer_norm_rms_epsilon", 1.0e-6F);
    add_f32(metadata, "gemma2.attn_logit_softcapping", options.attn_softcap);
    add_f32(metadata, "gemma2.final_logit_softcapping",
            options.final_softcap);
    add_u32(metadata, "gemma2.attention.sliding_window",
            options.sliding_window);
    add_string(metadata, "tokenizer.ggml.model", "llama");
    add_string(metadata, "tokenizer.ggml.pre", "default");
    add_string_array(metadata, "tokenizer.ggml.tokens",
                     {"<pad>", "<eos>", "<bos>", "<unk>", "a", "▁a", "x",
                      "▁x"});
    add_f32_array(metadata, "tokenizer.ggml.scores",
                  std::vector<float>(kVocab, 0.0F));
    add_i32_array(metadata, "tokenizer.ggml.token_type",
                  {3, 3, 3, 3, 1, 1, 1, 1});
    add_u32(metadata, "tokenizer.ggml.bos_token_id", 2);
    add_u32(metadata, "tokenizer.ggml.eos_token_id", 1);
    add_u32(metadata, "tokenizer.ggml.unknown_token_id", 3);
    add_u32(metadata, "tokenizer.ggml.padding_token_id", 0);
    add_bool(metadata, "tokenizer.ggml.add_bos_token", true);
    add_bool(metadata, "tokenizer.ggml.add_space_prefix", false);

    const std::size_t q_dim = kHeads * kGemmaHeadDim;
    const std::size_t kv_dim = kKvHeads * kGemmaHeadDim;
    std::size_t seed = 0;
    const auto weights = [&](std::size_t count, float scale = 0.35F) {
        seed += 17;
        return float_payload(det_values(count, scale, seed));
    };
    const auto norm = [](std::size_t count) {
        // GGUF Gemma norm weights already include the +1 of the HF
        // (1 + weight) RMSNorm form.
        return float_payload(std::vector<float>(count, 1.0F));
    };

    std::vector<ModelTensor> tensors;
    tensors.push_back({"token_embd.weight", {kHidden, kVocab},
                       weights(kHidden * kVocab, 0.8F)});
    tensors.push_back({"output_norm.weight", {kHidden}, norm(kHidden)});
    if (options.include_output) {
        tensors.push_back({"output.weight", {kHidden, kVocab},
                           weights(kHidden * kVocab, 0.8F)});
    }
    for (std::uint32_t layer = 0; layer < kGemmaLayers; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        tensors.push_back({prefix + "attn_norm.weight", {kHidden}, norm(kHidden)});
        tensors.push_back(
            {prefix + "attn_q.weight", {kHidden, q_dim}, weights(q_dim * kHidden)});
        tensors.push_back(
            {prefix + "attn_k.weight", {kHidden, kv_dim}, weights(kv_dim * kHidden)});
        tensors.push_back(
            {prefix + "attn_v.weight", {kHidden, kv_dim}, weights(kv_dim * kHidden)});
        tensors.push_back({prefix + "attn_output.weight", {q_dim, kHidden},
                           weights(kHidden * q_dim)});
        if (!options.omit_post_norm) {
            tensors.push_back({prefix + "post_attention_norm.weight", {kHidden},
                               norm(kHidden)});
        }
        tensors.push_back({prefix + "ffn_norm.weight", {kHidden}, norm(kHidden)});
        tensors.push_back(
            {prefix + "ffn_gate.weight", {kHidden, kFfn}, weights(kFfn * kHidden)});
        tensors.push_back(
            {prefix + "ffn_up.weight", {kHidden, kFfn}, weights(kFfn * kHidden)});
        tensors.push_back(
            {prefix + "ffn_down.weight", {kFfn, kHidden}, weights(kHidden * kFfn)});
        if (!options.omit_post_norm) {
            tensors.push_back(
                {prefix + "post_ffw_norm.weight", {kHidden}, norm(kHidden)});
        }
        if (options.extra_bias) {
            tensors.push_back({prefix + "attn_q.bias", {q_dim},
                               float_payload(std::vector<float>(q_dim, 0.0F))});
        }
    }
    return assemble_gguf(metadata, tensors);
}

inline constexpr std::uint32_t kPhiLayers = 2;
inline constexpr std::uint32_t kPhiOriginalContext = 4;

struct TinyPhi3Options {
    bool include_biases = false;
    bool tied_output = false;
    std::uint32_t rope_dim = kHeadDim; // < head_dim exercises partial RoPE
    std::uint32_t sliding_window = 1024; // > context, like the real file
};

inline std::vector<std::uint8_t> build_tiny_phi3(
    const TinyPhi3Options& options = {})
{
    std::vector<MetaWriter> metadata;
    add_string(metadata, "general.architecture", "phi3");
    add_string(metadata, "general.name", "nexus-phi3-test");
    add_u32(metadata, "general.alignment", 32);
    add_u32(metadata, "phi3.context_length", kContext);
    add_u32(metadata, "phi3.rope.scaling.original_context_length",
            kPhiOriginalContext);
    add_u32(metadata, "phi3.embedding_length", kHidden);
    add_u32(metadata, "phi3.feed_forward_length", kFfn);
    add_u32(metadata, "phi3.block_count", kPhiLayers);
    add_u32(metadata, "phi3.attention.head_count", kHeads);
    add_u32(metadata, "phi3.attention.head_count_kv", kKvHeads);
    add_f32(metadata, "phi3.attention.layer_norm_rms_epsilon", 1.0e-5F);
    add_u32(metadata, "phi3.rope.dimension_count", options.rope_dim);
    add_f32(metadata, "phi3.rope.freq_base", 10000.0F);
    add_u32(metadata, "phi3.attention.sliding_window",
            options.sliding_window);
    add_f32(metadata, "phi3.rope.scaling.attn_factor", 1.190238F);
    add_string(metadata, "tokenizer.ggml.model", "llama");
    add_string(metadata, "tokenizer.ggml.pre", "default");
    add_string_array(
        metadata, "tokenizer.ggml.tokens",
        {"<unk>", "<s>", "</s>", "<|endoftext|>", "▁a", "a", "x", "▁x"});
    add_f32_array(metadata, "tokenizer.ggml.scores",
                  std::vector<float>(kVocab, -1000.0F));
    add_i32_array(metadata, "tokenizer.ggml.token_type",
                  {3, 3, 4, 4, 1, 1, 1, 1});
    add_u32(metadata, "tokenizer.ggml.bos_token_id", 1);
    add_u32(metadata, "tokenizer.ggml.eos_token_id", 3);
    add_u32(metadata, "tokenizer.ggml.unknown_token_id", 0);
    add_bool(metadata, "tokenizer.ggml.add_bos_token", false);

    const std::size_t q_dim = kHeads * kHeadDim;
    const std::size_t kv_dim = kKvHeads * kHeadDim;
    std::size_t seed = 1000;
    const auto weights = [&](std::size_t count, float scale = 0.35F) {
        seed += 29;
        return float_payload(det_values(count, scale, seed));
    };
    const auto norm = [](std::size_t count) {
        return float_payload(std::vector<float>(count, 1.0F));
    };
    const auto bias = [&](std::size_t count) {
        seed += 7;
        return float_payload(det_values(count, 0.05F, seed));
    };

    std::vector<ModelTensor> tensors;
    tensors.push_back({"token_embd.weight", {kHidden, kVocab},
                       weights(kHidden * kVocab, 0.8F)});
    tensors.push_back({"output_norm.weight", {kHidden}, norm(kHidden)});
    if (!options.tied_output) {
        tensors.push_back({"output.weight", {kHidden, kVocab},
                           weights(kHidden * kVocab, 0.8F)});
    }
    if (options.include_biases) {
        tensors.push_back({"output.bias", {kVocab}, bias(kVocab)});
    }
    const std::uint32_t factor_count = options.rope_dim / 2U;
    std::vector<float> short_factors(factor_count, 1.0F);
    std::vector<float> long_factors(factor_count, 1.0F);
    for (std::uint32_t i = 0; i < factor_count; ++i) {
        short_factors[i] = 1.0F + 0.5F * static_cast<float>(i);
        long_factors[i] = 1.0F + 2.0F * static_cast<float>(i);
    }
    tensors.push_back({"rope_factors_short.weight", {factor_count},
                       float_payload(short_factors)});
    tensors.push_back({"rope_factors_long.weight", {factor_count},
                       float_payload(long_factors)});

    for (std::uint32_t layer = 0; layer < kPhiLayers; ++layer) {
        const std::string prefix = "blk." + std::to_string(layer) + ".";
        const std::size_t qkv_dim = q_dim + 2 * kv_dim;
        tensors.push_back({prefix + "attn_norm.weight", {kHidden}, norm(kHidden)});
        tensors.push_back({prefix + "attn_qkv.weight", {kHidden, qkv_dim},
                           weights(qkv_dim * kHidden)});
        if (options.include_biases) {
            tensors.push_back(
                {prefix + "attn_qkv.bias", {qkv_dim}, bias(qkv_dim)});
        }
        tensors.push_back({prefix + "attn_output.weight", {q_dim, kHidden},
                           weights(kHidden * q_dim)});
        if (options.include_biases) {
            tensors.push_back(
                {prefix + "attn_output.bias", {kHidden}, bias(kHidden)});
        }
        tensors.push_back({prefix + "ffn_norm.weight", {kHidden}, norm(kHidden)});
        tensors.push_back({prefix + "ffn_up.weight", {kHidden, 2 * kFfn},
                           weights(2 * kFfn * kHidden)});
        if (options.include_biases) {
            tensors.push_back(
                {prefix + "ffn_up.bias", {2 * kFfn}, bias(2 * kFfn)});
        }
        tensors.push_back(
            {prefix + "ffn_down.weight", {kFfn, kHidden}, weights(kHidden * kFfn)});
        if (options.include_biases) {
            tensors.push_back(
                {prefix + "ffn_down.bias", {kHidden}, bias(kHidden)});
        }
    }
    return assemble_gguf(metadata, tensors);
}


} // namespace nexus_test
