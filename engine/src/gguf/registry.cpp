#include "nexus/runtime/registry.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace nexus::runtime {
namespace {

const std::vector<QuantizationSupport>& make_quantization_registry()
{
    static const std::vector<QuantizationSupport> registry{
        {0, DType::f32, "F32", true, true, "Native CPU F32 compute."},
        {1, DType::f16, "F16", true, false, "Converted to F32 before CPU compute; not enabled for inference."},
        {30, DType::bf16, "BF16", true, false, "Converted to F32 before CPU compute; not enabled for inference."},
        {2, DType::q4_0, "Q4_0", true, true, "Direct block-wise CPU quantized matmul; verified for Llama inference."},
        {3, DType::q4_1, "Q4_1", true, true, "Direct block-wise CPU quantized matmul; verified for Llama inference."},
        {6, DType::q5_0, "Q5_0", true, true, "Direct block-wise CPU quantized matmul; verified for Llama inference."},
        {7, DType::q5_1, "Q5_1", true, true, "Direct block-wise CPU quantized matmul; verified for Llama inference."},
        {8, DType::q8_0, "Q8_0", true, true, "Direct block-wise CPU quantized matmul; verified for Llama inference."},
        {9, DType::q8_1, "Q8_1", true, false, "Dequantized to F32; direct inference is not enabled."},
        {12, DType::q4_k, "Q4_K", true, true, "Direct 256-block CPU quantized matmul; verified for Llama inference."},
        {13, DType::q5_k, "Q5_K", true, true, "Direct 256-block CPU quantized matmul; verified for Llama inference."},
        {14, DType::q6_k, "Q6_K", true, true, "Direct 256-block CPU quantized matmul; verified for Llama inference."},
    };
    return registry;
}

const std::vector<ArchitectureSupport>& make_architecture_registry()
{
    static const std::vector<ArchitectureSupport> registry{
        {"llama", true, true,
         "CPU and Vulkan Llama inference with direct-quantized matmul "
         "weights, SentencePiece or llama-bpe tokenizer, KV cache and "
         "streaming API. Models with RoPE frequency factors (Llama 3 "
         "family) run on CPU."},
        {"mistral", true, false,
         "GGUF metadata and tensors are inspectable. Transformer inference is not "
         "implemented in 0.2.0."},
        {"qwen2", true, true,
         "CPU and Vulkan Qwen2 inference with GPT-2 byte-level BPE tokenizer, "
         "attention bias, NeoX RoPE, F32/direct-quantized weights, KV cache "
         "and streaming API."},
        {"gemma", true, false,
         "GGUF metadata and tensors are inspectable. Transformer inference is not "
         "implemented in 0.2.0."},
        {"gemma2", true, true,
         "CPU Gemma2 inference with embedding scaling, attention/final logit "
         "soft-capping, alternating sliding-window attention, GeGLU, pre/post "
         "RMSNorms, GQA, NeoX RoPE, tied embeddings and SentencePiece "
         "tokenizer. Vulkan falls back to CPU. Validated on synthetic GGUF "
         "models; the real Gemma-2-9B-it file has not been run yet."},
        {"phi2", true, false,
         "GGUF metadata and tensors are inspectable. Transformer inference is not "
         "implemented in 0.2.0."},
        {"phi3", true, true,
         "CPU Phi-3 inference with fused QKV and gate+up projections, "
         "optional biases, partial/NeoX RoPE with LongRoPE short/long "
         "factors, GQA and SentencePiece tokenizer. Vulkan falls back to "
         "CPU. Validated on synthetic GGUF models; the real "
         "Phi-3.5-mini-instruct file has not been run yet."},
    };
    return registry;
}

struct GgmlName {
    std::uint32_t type;
    std::string_view name;
};

constexpr std::array<GgmlName, 33> kGgmlNames{{
    {0, "F32"},
    {1, "F16"},
    {2, "Q4_0"},
    {3, "Q4_1"},
    {6, "Q5_0"},
    {7, "Q5_1"},
    {8, "Q8_0"},
    {9, "Q8_1"},
    {10, "Q2_K"},
    {11, "Q3_K"},
    {12, "Q4_K"},
    {13, "Q5_K"},
    {14, "Q6_K"},
    {15, "Q8_K"},
    {16, "IQ2_XXS"},
    {17, "IQ2_XS"},
    {18, "IQ3_XXS"},
    {19, "IQ1_S"},
    {20, "IQ4_NL"},
    {21, "IQ3_S"},
    {22, "IQ2_S"},
    {23, "IQ4_XS"},
    {24, "I8"},
    {25, "I16"},
    {26, "I32"},
    {27, "I64"},
    {28, "F64"},
    {29, "IQ1_M"},
    {30, "BF16"},
    {31, "Q4_0_4_4"},
    {32, "Q4_0_4_8"},
    {33, "Q4_0_8_8"},
    {34, "TQ1_0"},
}};

} // namespace

const std::vector<QuantizationSupport>& quantization_registry()
{
    return make_quantization_registry();
}

const QuantizationSupport* find_quantization(std::uint32_t ggml_type) noexcept
{
    for (const auto& entry : quantization_registry()) {
        if (entry.ggml_type == ggml_type) {
            return &entry;
        }
    }
    return nullptr;
}

const QuantizationSupport* find_quantization(DType dtype) noexcept
{
    for (const auto& entry : quantization_registry()) {
        if (entry.dtype == dtype) {
            return &entry;
        }
    }
    return nullptr;
}

std::optional<DType> dtype_from_ggml(std::uint32_t ggml_type) noexcept
{
    const auto* entry = find_quantization(ggml_type);
    if (entry == nullptr) {
        return std::nullopt;
    }
    return entry->dtype;
}

std::string_view ggml_type_name(std::uint32_t ggml_type) noexcept
{
    for (const auto& entry : kGgmlNames) {
        if (entry.type == ggml_type) {
            return entry.name;
        }
    }
    return "unknown";
}

const std::vector<ArchitectureSupport>& architecture_registry()
{
    return make_architecture_registry();
}

const ArchitectureSupport* find_architecture(std::string_view name) noexcept
{
    for (const auto& entry : architecture_registry()) {
        if (entry.name == name) {
            return &entry;
        }
    }
    return nullptr;
}

bool architecture_inference_implemented(std::string_view name) noexcept
{
    const auto* entry = find_architecture(name);
    return entry != nullptr && entry->inference_implemented;
}

} // namespace nexus::runtime
