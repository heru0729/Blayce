#pragma once

#include "nexus/runtime/dtype.h"

#include <atomic>
#include <chrono>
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
                                                  bool add_bias = false)
{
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
    add_string_array(metadata, "tokenizer.ggml.tokens",
                     {"<unk>", "<s>", "</s>", "▁a", "stop", "▁stop", "x", "▁x"});
    add_f32_array(metadata, "tokenizer.ggml.scores",
                  {0.0F, 0.0F, 0.0F, -1.0F, -2.0F, -3.0F, -4.0F, -5.0F});
    add_i32_array(metadata, "tokenizer.ggml.token_type",
                  {2, 3, 3, 1, 1, 1, 1, 1});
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
    tensors.push_back({"token_embd.weight", {kHidden, kVocab},
                       random_weights
                           ? make_payload(kHidden * kVocab, false)
                           : float_payload(std::vector<float>(kHidden * kVocab, 1.0F))});
    tensors.push_back(
        {"output_norm.weight", {kHidden}, make_payload(kHidden, true)});

    std::vector<float> output(kVocab * kHidden, 0.0F);
    if (forced_token >= kVocab) {
        forced_token = 0;
    }
    if (random_weights) {
        output = make_values(kVocab * kHidden, false);
    } else {
        for (std::uint32_t i = 0; i < kHidden; ++i) {
            output[static_cast<std::size_t>(forced_token) * kHidden + i] = 1.0F;
        }
    }
    tensors.push_back({"output.weight", {kHidden, kVocab}, float_payload(output)});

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

} // namespace nexus_test
