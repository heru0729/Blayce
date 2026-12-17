#include "nexus/shared/model_catalog.h"

#include <algorithm>
#include <cctype>

namespace nexus::shared {
namespace {

constexpr std::uint64_t giB = 1024ULL * 1024ULL * 1024ULL;

std::string lower_ascii(std::string_view text)
{
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return result;
}

} // namespace

const std::vector<CatalogModel>& builtin_catalog()
{
    // Repositories and licenses verified against their Hugging Face model
    // cards on 2026-12-04. Runtime findings come from NEXUS's own architecture
    // registry; a repository existing never implies NEXUS can run it.
    // The Gemma-2-9B-it and Phi-3.5-mini file sizes and SHA-256 values were
    // verified against their Hugging Face LFS pointer files on 2026-12-15,
    // so every entry now carries a downloadable file. Downloading a
    // runtime-unsupported entry still does not make it runnable.
    // The five entries added on 2026-12-16 (Qwen2.5-3B-Instruct,
    // Qwen2.5-Coder-3B-Instruct, DeepSeek-R1-Distill-Qwen-1.5B,
    // Gemma-2-2b-it, Phi-3-mini-4k-instruct) were verified the same day
    // against the Hugging Face API LFS metadata (size + SHA-256) and by
    // range-fetching each GGUF header to confirm general.architecture and
    // tokenizer.ggml.model/pre match an inference path this Runtime
    // implements (qwen2/gpt2, gemma2/llama, phi3/llama). Qwen3 (arch
    // qwen3) and Llama 3.1 (tokenizer.ggml.model=gpt2, pre=llama-bpe)
    // were checked the same way and deliberately not added: the Runtime
    // rejects both today.
    static const std::vector<CatalogModel> catalog{
        {
            "mistral-7b-instruct-v0.3-q4km",
            "Mistral-7B-Instruct-v0.3",
            "Mistral AI",
            "Mistral",
            7.25,
            "Q4_K_M",
            4372812000ULL,
            32768,
            "Apache-2.0",
            "https://huggingface.co/bartowski/Mistral-7B-Instruct-v0.3-GGUF",
            "GGUF architecture llama with llama-bpe tokenizer; loads on "
            "CPU (RoPE frequency factors are not on the Vulkan path yet). "
            "This exact file was not run in this environment.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "Mistral-7B-Instruct-v0.3-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/Mistral-7B-Instruct-v0.3-GGUF/resolve/main/Mistral-7B-Instruct-v0.3-Q4_K_M.gguf",
            "1270d22c0fbb3d092fb725d4d96c457b7b687a5f5a715abe1e818da303e562b6",
        },
        {
            "llama-3.2-3b-instruct-q4km",
            "Llama-3.2-3B-Instruct",
            "Meta",
            "Llama",
            3.21,
            "Q4_K_M",
            2019377696ULL,
            131072,
            "Llama 3.2 Community License",
            "https://huggingface.co/bartowski/Llama-3.2-3B-Instruct-GGUF",
            "GGUF architecture llama; NEXUS loads llama-family GGUF. This exact "
            "file was not run in this environment.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "Llama-3.2-3B-Instruct-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/Llama-3.2-3B-Instruct-GGUF/resolve/main/Llama-3.2-3B-Instruct-Q4_K_M.gguf",
            "6c1a2b41161032677be168d354123594c0e6e67d2b9227c84f296ad037c728ff",
        },
        {
            "qwen2.5-1.5b-instruct-q4km",
            "Qwen2.5-1.5B-Instruct",
            "Alibaba Cloud",
            "Qwen",
            1.54,
            "Q4_K_M",
            1117320736ULL,
            32768,
            "Apache-2.0",
            "https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF",
            "GGUF architecture qwen2; NEXUS Qwen2 CPU/Vulkan inference is "
            "validated on Qwen2.5-1.5B. This exact file was not run here.",
            "Japanese prompts were verified on CPU and Vulkan for this family.",
            true,
            "qwen2.5-1.5b-instruct-q4_k_m.gguf",
            "https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF/resolve/main/qwen2.5-1.5b-instruct-q4_k_m.gguf",
            "6a1a2eb6d15622bf3c96857206351ba97e1af16c30d7a74ee38970e434e9407e",
        },
        {
            "qwen2.5-7b-instruct-q4km",
            "Qwen2.5-7B-Instruct",
            "Alibaba Cloud",
            "Qwen",
            7.61,
            "Q4_K_M",
            4683074240ULL,
            32768,
            "Apache-2.0",
            "https://huggingface.co/bartowski/Qwen2.5-7B-Instruct-GGUF",
            "GGUF architecture qwen2; NEXUS Qwen2 CPU/Vulkan inference is "
            "implemented and validated on Qwen2.5-1.5B. This exact file was "
            "not run here.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "Qwen2.5-7B-Instruct-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/Qwen2.5-7B-Instruct-GGUF/resolve/main/Qwen2.5-7B-Instruct-Q4_K_M.gguf",
            "65b8fcd92af6b4fefa935c625d1ac27ea29dcb6ee14589c55a8f115ceaaa1423",
        },
        {
            "qwen2.5-coder-7b-instruct-q4km",
            "Qwen2.5-Coder-7B-Instruct",
            "Alibaba Cloud",
            "Qwen",
            7.61,
            "Q4_K_M",
            4683073536ULL,
            32768,
            "Apache-2.0",
            "https://huggingface.co/Qwen/Qwen2.5-Coder-7B-Instruct-GGUF",
            "GGUF architecture qwen2; NEXUS Qwen2 CPU/Vulkan inference is "
            "implemented and validated on Qwen2.5-1.5B. This exact file was "
            "not run here.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "qwen2.5-coder-7b-instruct-q4_k_m.gguf",
            "https://huggingface.co/Qwen/Qwen2.5-Coder-7B-Instruct-GGUF/resolve/main/qwen2.5-coder-7b-instruct-q4_k_m.gguf",
            "509287f78cb4d4cf6b3843734733b914b2c158e43e22a7f4bf5e963800894d3c",
        },
        {
            "gemma-2-9b-it-q4km",
            "Gemma-2-9B-it",
            "Google",
            "Gemma",
            9.24,
            "Q4_K_M",
            5761057728ULL,
            8192,
            "Gemma Terms of Use",
            "https://huggingface.co/bartowski/gemma-2-9b-it-GGUF",
            "GGUF architecture gemma2; NEXUS CPU Gemma2 inference is "
            "implemented (soft-capping, sliding window, GeGLU, post norms, "
            "tied embeddings) and validated on synthetic GGUF models. "
            "Vulkan falls back to CPU. This exact file was not run here.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "gemma-2-9b-it-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/gemma-2-9b-it-GGUF/resolve/main/gemma-2-9b-it-Q4_K_M.gguf",
            "13b2a7b4115bbd0900162edcebe476da1ba1fc24e718e8b40d32f6e300f56dfe",
        },
        {
            "phi-3.5-mini-instruct-q4km",
            "Phi-3.5-mini-instruct",
            "Microsoft",
            "Phi",
            3.82,
            "Q4_K_M",
            2393232672ULL,
            131072,
            "MIT",
            "https://huggingface.co/bartowski/Phi-3.5-mini-instruct-GGUF",
            "GGUF architecture phi3; NEXUS CPU Phi-3 inference is "
            "implemented (fused QKV/gate+up, LongRoPE factors) and "
            "validated on synthetic GGUF models. Vulkan falls back to "
            "CPU. This exact file was not run here.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "Phi-3.5-mini-instruct-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/Phi-3.5-mini-instruct-GGUF/resolve/main/Phi-3.5-mini-instruct-Q4_K_M.gguf",
            "e4165e3a71af97f1b4820da61079826d8752a2088e313af0c7d346796c38eff5",
        },
        {
            "deepseek-r1-distill-qwen-7b-q4km",
            "DeepSeek-R1-Distill-Qwen-7B",
            "DeepSeek",
            "DeepSeek",
            7.62,
            "Q4_K_M",
            4683073504ULL,
            131072,
            "MIT",
            "https://huggingface.co/bartowski/DeepSeek-R1-Distill-Qwen-7B-GGUF",
            "GGUF architecture qwen2; NEXUS Qwen2 CPU/Vulkan inference is "
            "implemented and validated on Qwen2.5-1.5B. This exact file was "
            "not run here.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "DeepSeek-R1-Distill-Qwen-7B-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/DeepSeek-R1-Distill-Qwen-7B-GGUF/resolve/main/DeepSeek-R1-Distill-Qwen-7B-Q4_K_M.gguf",
            "731ece8d06dc7eda6f6572997feb9ee1258db0784827e642909d9b565641937b",
        },
        {
            "qwen2.5-0.5b-instruct-q4km",
            "Qwen2.5-0.5B-Instruct",
            "Alibaba Cloud",
            "Qwen",
            0.49,
            "Q4_K_M",
            491400032ULL,
            32768,
            "Apache-2.0",
            "https://huggingface.co/Qwen/Qwen2.5-0.5B-Instruct-GGUF",
            "GGUF architecture qwen2; NEXUS Qwen2 CPU/Vulkan inference is "
            "implemented and validated on Qwen2.5-1.5B. This exact file was "
            "not run here.",
            "Lightweight Qwen2.5 entry; answer quality must be measured.",
            true,
            "qwen2.5-0.5b-instruct-q4_k_m.gguf",
            "https://huggingface.co/Qwen/Qwen2.5-0.5B-Instruct-GGUF/resolve/main/qwen2.5-0.5b-instruct-q4_k_m.gguf",
            "74a4da8c9fdbcd15bd1f6d01d621410d31c6fc00986f5eb687824e7b93d7a9db",
        },
        {
            "tinyllama-1.1b-chat-v1.0-q4km",
            "TinyLlama-1.1B-Chat-v1.0",
            "TinyLlama",
            "Llama",
            1.10,
            "Q4_K_M",
            668788096ULL,
            2048,
            "Apache-2.0",
            "https://huggingface.co/TheBloke/TinyLlama-1.1B-Chat-v1.0-GGUF",
            "GGUF architecture llama; NEXUS loads llama-family GGUF. This exact "
            "file was not run in this environment.",
            "English-focused compact model; answer quality must be measured.",
            true,
            "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf",
            "https://huggingface.co/TheBloke/TinyLlama-1.1B-Chat-v1.0-GGUF/resolve/main/tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf",
            "9fecc3b3cd76bba89d504f29b616eedf7da85b96540e490ca5824d3f7d2776a0",
        },
        {
            "qwen2.5-3b-instruct-q4km",
            "Qwen2.5-3B-Instruct",
            "Alibaba Cloud",
            "Qwen",
            3.09,
            "Q4_K_M",
            2104932768ULL,
            32768,
            "Qwen Research License",
            "https://huggingface.co/Qwen/Qwen2.5-3B-Instruct-GGUF",
            "GGUF architecture qwen2 with tokenizer.ggml.pre=qwen2 "
            "(header verified 2026-12-16); NEXUS Qwen2 CPU/Vulkan "
            "inference is implemented and validated on Qwen2.5-1.5B. "
            "This exact file was not run here.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "qwen2.5-3b-instruct-q4_k_m.gguf",
            "https://huggingface.co/Qwen/Qwen2.5-3B-Instruct-GGUF/resolve/main/qwen2.5-3b-instruct-q4_k_m.gguf",
            "626b4a6678b86442240e33df819e00132d3ba7dddfe1cdc4fbb18e0a9615c62d",
        },
        {
            "qwen2.5-coder-3b-instruct-q4km",
            "Qwen2.5-Coder-3B-Instruct",
            "Alibaba Cloud",
            "Qwen",
            3.09,
            "Q4_K_M",
            2104932800ULL,
            32768,
            "Qwen Research License",
            "https://huggingface.co/Qwen/Qwen2.5-Coder-3B-Instruct-GGUF",
            "GGUF architecture qwen2 with tokenizer.ggml.pre=qwen2 "
            "(header verified 2026-12-16); NEXUS Qwen2 CPU/Vulkan "
            "inference is implemented and validated on Qwen2.5-1.5B. "
            "This exact file was not run here.",
            "Code-focused model; answer quality must be measured.",
            true,
            "qwen2.5-coder-3b-instruct-q4_k_m.gguf",
            "https://huggingface.co/Qwen/Qwen2.5-Coder-3B-Instruct-GGUF/resolve/main/qwen2.5-coder-3b-instruct-q4_k_m.gguf",
            "724fb256bec1ff062b2f65e4569e871ad2e95ab2a3989723d1769c54294730b7",
        },
        {
            "deepseek-r1-distill-qwen-1.5b-q4km",
            "DeepSeek-R1-Distill-Qwen-1.5B",
            "DeepSeek",
            "DeepSeek",
            1.78,
            "Q4_K_M",
            1117320800ULL,
            131072,
            "MIT",
            "https://huggingface.co/bartowski/DeepSeek-R1-Distill-Qwen-1.5B-GGUF",
            "GGUF architecture qwen2 with "
            "tokenizer.ggml.pre=deepseek-r1-qwen (header verified "
            "2026-12-16); NEXUS Qwen2 CPU/Vulkan inference is "
            "implemented and validated on Qwen2.5-1.5B. This exact "
            "file was not run here.",
            "Reasoning model; answer quality must be measured.",
            true,
            "DeepSeek-R1-Distill-Qwen-1.5B-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/DeepSeek-R1-Distill-Qwen-1.5B-GGUF/resolve/main/DeepSeek-R1-Distill-Qwen-1.5B-Q4_K_M.gguf",
            "1741e5b2d062b07acf048bf0d2c514dadf2a48f94e2b4aa0cfe069af3838ee2f",
        },
        {
            "gemma-2-2b-it-q4km",
            "Gemma-2-2b-it",
            "Google",
            "Gemma",
            2.61,
            "Q4_K_M",
            1708582752ULL,
            8192,
            "Gemma Terms of Use",
            "https://huggingface.co/bartowski/gemma-2-2b-it-GGUF",
            "GGUF architecture gemma2 with SentencePiece tokenizer "
            "(header verified 2026-12-16); NEXUS CPU Gemma2 inference "
            "is implemented and validated on synthetic GGUF models. "
            "Vulkan falls back to CPU. This exact file was not run here.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "gemma-2-2b-it-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/gemma-2-2b-it-GGUF/resolve/main/gemma-2-2b-it-Q4_K_M.gguf",
            "e0aee85060f168f0f2d8473d7ea41ce2f3230c1bc1374847505ea599288a7787",
        },
        {
            "phi-3-mini-4k-instruct-q4km",
            "Phi-3-mini-4k-instruct",
            "Microsoft",
            "Phi",
            3.82,
            "Q4_K_M",
            2393231360ULL,
            4096,
            "MIT",
            "https://huggingface.co/bartowski/Phi-3-mini-4k-instruct-GGUF",
            "GGUF architecture phi3 with SentencePiece tokenizer "
            "(header verified 2026-12-16); NEXUS CPU Phi-3 inference "
            "is implemented and validated on synthetic GGUF models. "
            "Vulkan falls back to CPU. This exact file was not run here.",
            "Untested in this environment; answer quality must be measured.",
            true,
            "Phi-3-mini-4k-instruct-Q4_K_M.gguf",
            "https://huggingface.co/bartowski/Phi-3-mini-4k-instruct-GGUF/resolve/main/Phi-3-mini-4k-instruct-Q4_K_M.gguf",
            "28a89b4ddb5766355f24e362ae4078b4c35b9ca9568df5fc9e6d9aeee4dee834",
        },
    };
    return catalog;
}

std::vector<const CatalogModel*> search_catalog(std::string_view query)
{
    const std::string needle = lower_ascii(query);
    std::vector<const CatalogModel*> result;
    for (const auto& model : builtin_catalog()) {
        if (!needle.empty()) {
            const std::string haystack = lower_ascii(
                model.id + " " + model.name + " " + model.developer + " " +
                model.family + " " + model.license + " " +
                model.quantization);
            if (haystack.find(needle) == std::string::npos) {
                continue;
            }
        }
        result.push_back(&model);
    }
    return result;
}

bool catalog_matches_local_name(const CatalogModel& model,
                                std::string_view local_name)
{
    const std::string name = lower_ascii(local_name);
    const std::string family = lower_ascii(model.family);
    if (!family.empty() && name.find(family) != std::string::npos) {
        return true;
    }
    const std::string developer = lower_ascii(model.developer);
    return !developer.empty() && name.find(developer) != std::string::npos;
}

bool catalog_matches_query(const CatalogModel& model, std::string_view query)
{
    const std::string needle = lower_ascii(query);
    if (needle.empty()) {
        return true;
    }
    const std::string haystack = lower_ascii(
        model.id + " " + model.name + " " + model.developer + " " +
        model.family + " " + model.license + " " + model.quantization);
    return haystack.find(needle) != std::string::npos;
}

std::string_view to_string(CatalogFit fit) noexcept
{
    switch (fit) {
    case CatalogFit::fits_ram: return "fits RAM (estimated)";
    case CatalogFit::offload_or_gpu: return "needs GPU/offload (estimated)";
    case CatalogFit::too_large: return "too large for detected memory";
    case CatalogFit::unknown: return "memory unknown";
    }
    return "memory unknown";
}

CatalogFit estimate_fit(const CatalogModel& model, std::uint64_t ram_bytes,
                        std::uint64_t vram_bytes)
{
    if (ram_bytes == 0) {
        return CatalogFit::unknown;
    }
    const std::uint64_t required =
        model.file_size_bytes + giB; // weights plus workspace allowance
    if (required <= ram_bytes) {
        return CatalogFit::fits_ram;
    }
    if (required <= ram_bytes + vram_bytes) {
        return CatalogFit::offload_or_gpu;
    }
    return CatalogFit::too_large;
}

} // namespace nexus::shared
