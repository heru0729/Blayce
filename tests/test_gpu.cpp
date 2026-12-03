#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/vulkan.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>

using namespace nexus::runtime;

namespace {

std::filesystem::path tinyllama_dir()
{
    const char* value = std::getenv("NEXUS_TEST_TINYLLAMA_DIR");
    return value == nullptr ? std::filesystem::path{} : std::filesystem::path(value);
}

GenerationConfig greedy_twelve()
{
    GenerationConfig config;
    config.max_new_tokens = 12;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    config.sampling.seed = 0;
    return config;
}

bool vulkan_available()
{
    return query_preferred_vulkan_device().available;
}

} // namespace

TEST(TinyLlamaGpuTest, FullGpuMatchesReferenceCompletion)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.F32.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "F32 TinyLlama test model is unavailable";
    }

    EngineOptions options;
    options.threads = 8;
    options.context_length = 512;
    options.backend = BackendPreference::vulkan;
    auto engine = Engine::load(model, options);
    const auto& info = engine->info();
    ASSERT_GT(info.gpu_layers, 0U);
    EXPECT_EQ(info.gpu_layers, info.layer_count);
    EXPECT_FALSE(info.gpu_name.empty());
    EXPECT_GT(info.gpu_weight_bytes, 0U);
    EXPECT_GT(info.gpu_kv_cache_bytes, 0U);

    const auto result = engine->generate("Once upon a time", greedy_twelve());
    EXPECT_EQ(result.text,
              ", there was a young girl named Lily. Lily");
}

TEST(TinyLlamaGpuTest, HybridGpuMatchesReferenceCompletion)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.F32.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "F32 TinyLlama test model is unavailable";
    }

    EngineOptions options;
    options.threads = 8;
    options.context_length = 512;
    options.backend = BackendPreference::vulkan;
    options.gpu_layers = 4;
    auto engine = Engine::load(model, options);
    const auto& info = engine->info();
    EXPECT_EQ(info.gpu_layers, 4U);
    EXPECT_NE(info.backend_name.find("Hybrid"), std::string::npos);

    const auto result = engine->generate("Once upon a time", greedy_twelve());
    EXPECT_EQ(result.text,
              ", there was a young girl named Lily. Lily");
}

TEST(TinyLlamaGpuTest, ProcessWideReservationPreventsSecondEngineOvercommit)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const VulkanDeviceInfo device = query_preferred_vulkan_device();
    if (device.device_local_memory_bytes < 2ULL * 1024 * 1024 * 1024) {
        GTEST_SKIP() << "device-local VRAM is too small for the reservation test";
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "Q4_K_M TinyLlama test model is unavailable";
    }

    EngineOptions options;
    options.threads = 8;
    options.context_length = 512;
    options.backend = BackendPreference::automatic;
    options.memory_budget.vram_bytes = 700ULL * 1024 * 1024;
    auto first = Engine::load(model, options);
    ASSERT_GT(first->info().gpu_layers, 0U);
    ASSERT_GT(first->info().gpu_reserved_bytes, 0U);
    const std::uint64_t first_reservation = first->info().gpu_reserved_bytes;

    auto second = Engine::load(model, options);
    EXPECT_EQ(second->info().gpu_layers, 0U);
    EXPECT_EQ(second->info().gpu_reserved_bytes, 0U);
    EXPECT_EQ(second->info().process_gpu_reserved_bytes, first_reservation);
    EXPECT_NE(second->info().backend_name.find("CPU"), std::string::npos);

    first.reset();
    auto third = Engine::load(model, options);
    EXPECT_GT(third->info().gpu_layers, 0U);
}

TEST(TinyLlamaGpuTest, QuantizedFormatsUseDirectGpuStorage)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }

    struct Case {
        const char* file;
        const char* expected;
    };
    const Case cases[] = {
        {"tinyllama-1.1b-chat-v1.0.Q4_0.output-q8.gguf",
         ", there was a young girl named Lily. Lily was a kind and gentle girl who loved"},
        {"tinyllama-1.1b-chat-v1.0.Q5_0.output-q8.gguf",
         ", there was a young girl named Lily. She lived in a small village, surrounded by fields"},
        {"tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf",
         ", there was a young girl named Lily. Lily was a kind and gentle girl who loved"},
        {"tinyllama-1.1b-chat-v1.0.Q5_K_M.gguf",
         ", there was a young girl named Lily. Lily was a kind and gentle girl, always"},
        {"tinyllama-1.1b-chat-v1.0.Q6_K.gguf",
         ", there was a young girl named Lily. Lily was a kind and gentle girl who loved"},
    };

    for (const Case& test : cases) {
        const auto model = dir / test.file;
        if (!std::filesystem::exists(model)) {
            continue;
        }
        EngineOptions options;
        options.threads = 8;
        options.context_length = 512;
        options.backend = BackendPreference::vulkan;
        auto engine = Engine::load(model, options);
        const auto& info = engine->info();
        EXPECT_EQ(info.gpu_layers, info.layer_count) << test.file;
        EXPECT_LT(info.gpu_weight_bytes, info.weight_bytes * 1.1)
            << test.file << ": GPU storage should be close to quantized size";
        EXPECT_GT(info.gpu_weight_bytes, 0U) << test.file;

        GenerationConfig config;
        config.max_new_tokens = 20;
        config.sampling.temperature = 0.0F;
        config.sampling.top_k = 0;
        config.sampling.top_p = 1.0F;
        config.sampling.repetition_penalty = 1.0F;
        config.sampling.repetition_last_n = 0;
        config.sampling.seed = 0;
        const auto result = engine->generate("Once upon a time", config);
        EXPECT_EQ(result.text, test.expected) << test.file;
    }
}
TEST(TinyLlamaGpuTest, AutomaticBackendUsesVulkanWhenAvailable)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "Q4_K_M TinyLlama test model is unavailable";
    }

    EngineOptions options;
    options.threads = 4;
    options.context_length = 256;
    options.backend = BackendPreference::automatic;
    auto engine = Engine::load(model, options);
    EXPECT_GT(engine->info().gpu_layers, 0U);
    EXPECT_NE(engine->info().backend_name.find("Vulkan"), std::string::npos);
}

TEST(TinyLlamaGpuTest, BatchedPrefillMatchesSequentialOnVulkan)
{    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "Q4_K_M TinyLlama test model is unavailable";
    }

    const std::string prompt =
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. "
        "Once upon a time there was a small robot.";

    EngineOptions sequential_options;
    sequential_options.threads = 8;
    sequential_options.context_length = 512;
    sequential_options.backend = BackendPreference::vulkan;
    sequential_options.prefill_batch_size = 0;

    EngineOptions batched_options = sequential_options;
    batched_options.prefill_batch_size = 32;

    auto sequential = Engine::load(model, sequential_options);
    auto batched = Engine::load(model, batched_options);
    EXPECT_EQ(sequential->info().prefill_batch_size, 0U);
    EXPECT_EQ(batched->info().prefill_batch_size, 32U);

    GenerationConfig config = greedy_twelve();
    const auto expected = sequential->generate(prompt, config);
    const auto actual = batched->generate(prompt, config);
    EXPECT_EQ(actual.token_ids, expected.token_ids);
    EXPECT_EQ(actual.text, expected.text);
}

TEST(TinyLlamaGpuTest, FullGpuPrefixCacheMatchesReference)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const char* generic = std::getenv("NEXUS_TEST_GPU_MODEL");
    std::filesystem::path model;
    if (generic != nullptr && *generic != '\0') {
        model = generic;
    } else {
        const auto dir = tinyllama_dir();
        if (!dir.empty()) {
            model = dir / "tinyllama-1.1b-chat-v1.0.F32.gguf";
        }
    }
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_GPU_MODEL is not set";
    }

    EngineOptions options;
    options.threads = 4;
    options.context_length = 1024;
    options.backend = BackendPreference::vulkan;
    auto engine = Engine::load(model, options);
    if (engine->info().gpu_layers != engine->info().layer_count) {
        GTEST_SKIP() << "full GPU placement is not available";
    }
    EngineOptions reference_options = options;
    reference_options.prefix_cache = false;
    auto reference = Engine::load(model, reference_options);

    const std::string base = [] {
        std::string value;
        for (int i = 0; i < 10; ++i) {
            if (i != 0) value.push_back(' ');
            value.push_back('a');
        }
        return value;
    }();
    const std::string extended = base + " a";
    const auto expected = reference->generate(extended, greedy_twelve());
    const auto first = engine->generate(base, greedy_twelve());
    EXPECT_EQ(first.stats.cached_prompt_tokens, 0U);
    const auto second = engine->generate(extended, greedy_twelve());
    EXPECT_GT(second.stats.cached_prompt_tokens, 0U);
    EXPECT_EQ(second.text, expected.text);
    EXPECT_EQ(second.token_ids, expected.token_ids);
}

TEST(TinyLlamaGpuTest, PagedKvGrowsAndMatchesFlatOnVulkan)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "Q4_K_M TinyLlama test model is unavailable";
    }
    const std::string prompt =
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. ";

    EngineOptions flat_options;
    flat_options.threads = 8;
    flat_options.context_length = 512;
    flat_options.backend = BackendPreference::vulkan;
    flat_options.gpu_kv_paging = false;
    EngineOptions paged_options = flat_options;
    paged_options.gpu_kv_paging = true;
    paged_options.gpu_kv_page_size = 16;

    auto flat = Engine::load(model, flat_options);
    auto paged = Engine::load(model, paged_options);
    GenerationConfig config = greedy_twelve();
    const auto expected = flat->generate(prompt, config);
    const auto actual = paged->generate(prompt, config);
    EXPECT_EQ(actual.token_ids, expected.token_ids);
    EXPECT_TRUE(paged->info().gpu_kv_paged);
    EXPECT_EQ(paged->info().gpu_kv_page_size, 16U);
    EXPECT_GT(paged->info().gpu_kv_pages_allocated, 4U);
    EXPECT_GT(paged->info().gpu_kv_pages_used, 4U);
    EXPECT_EQ(paged->info().gpu_kv_pages_allocated,
              std::max<std::uint32_t>(4U, paged->info().gpu_kv_pages_used));
    EXPECT_LT(paged->info().gpu_kv_cache_bytes,
              flat->info().gpu_kv_cache_bytes);
    const std::uint32_t allocated =
        paged->info().gpu_kv_pages_allocated;
    const auto second = paged->generate(prompt, config);
    EXPECT_EQ(second.token_ids, actual.token_ids);
    EXPECT_EQ(paged->info().gpu_kv_pages_allocated, allocated);
    EXPECT_GT(paged->info().gpu_kv_page_reuses, 0U);
}

TEST(TinyLlamaGpuTest, PagedKvHandlesNearContextLimit)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "Q4_K_M TinyLlama test model is unavailable";
    }

    EngineOptions options;
    options.threads = 8;
    options.context_length = 512;
    options.backend = BackendPreference::vulkan;
    options.gpu_kv_paging = true;
    options.gpu_kv_page_size = 16;
    options.gpu_kv_trim_after_generation = true;
    auto engine = Engine::load(model, options);

    std::string prompt;
    for (int i = 0; i < 30; ++i) {
        prompt += "The quick brown fox jumps over the lazy dog. ";
    }
    GenerationConfig config;
    config.max_new_tokens = 2;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    const auto result = engine->generate(prompt, config);
    ASSERT_GT(result.stats.prompt_tokens, 250U);
    ASSERT_LE(result.stats.prompt_tokens + result.stats.generated_tokens,
              512U);
    const auto& info = engine->info();
    EXPECT_EQ(info.gpu_kv_pages_allocated,
              std::max<std::uint32_t>(4U, info.gpu_kv_pages_used));
    EXPECT_GE(info.gpu_kv_pages_used, 16U);

    const auto allocated = info.gpu_kv_pages_allocated;
    const auto second = engine->generate(prompt, config);
    EXPECT_EQ(second.token_ids, result.token_ids);
    EXPECT_EQ(engine->info().gpu_kv_pages_allocated, allocated);
    EXPECT_GT(engine->info().gpu_kv_page_reuses, 0U);
}

TEST(TinyLlamaGpuTest, VramBudgetFallsBackAndExplicitFails)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "Q4_K_M TinyLlama test model is unavailable";
    }
    EngineOptions options;
    options.threads = 4;
    options.context_length = 512;
    options.backend = BackendPreference::automatic;
    options.memory_budget.vram_bytes = 10ULL * 1024 * 1024;
    auto automatic = Engine::load(model, options);
    EXPECT_EQ(automatic->info().gpu_layers, 0U);
    EXPECT_EQ(automatic->info().gpu_reserved_bytes, 0U);
    EXPECT_NE(automatic->info().backend_name.find("CPU"), std::string::npos);

    options.backend = BackendPreference::vulkan;
    try {
        (void)Engine::load(model, options);
        FAIL() << "explicit Vulkan should fail with a 10 MiB budget";
    } catch (const Error& error) {
        EXPECT_EQ(error.code(), ErrorCode::out_of_range);
        EXPECT_NE(std::string(error.what()).find("VRAM budget"),
                  std::string::npos);
    }
}

TEST(TinyLlamaGpuTest, GreedySamplingMatchesCpuTokenStream)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "Q4_K_M TinyLlama test model is unavailable";
    }

    EngineOptions cpu_options;
    cpu_options.threads = 8;
    cpu_options.context_length = 512;
    cpu_options.backend = BackendPreference::cpu;
    EngineOptions gpu_options = cpu_options;
    gpu_options.backend = BackendPreference::vulkan;
    gpu_options.prefill_batch_size = 0;

    auto cpu = Engine::load(model, cpu_options);
    auto gpu = Engine::load(model, gpu_options);

    GenerationConfig config = greedy_twelve();
    const auto expected = cpu->generate("Once upon a time", config);
    const auto actual = gpu->generate("Once upon a time", config);
    EXPECT_EQ(actual.token_ids, expected.token_ids);
    EXPECT_EQ(actual.text, expected.text);
}

TEST(TinyLlamaGpuTest, GpuSamplingIsDeterministicForSeed)
{
    if (!vulkan_available()) {
        GTEST_SKIP() << "Vulkan device unavailable";
        return;
    }
    const auto dir = tinyllama_dir();
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_TINYLLAMA_DIR is not set";
    }
    const auto model = dir / "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "Q4_K_M TinyLlama test model is unavailable";
    }

    EngineOptions options;
    options.threads = 8;
    options.context_length = 512;
    options.backend = BackendPreference::vulkan;
    options.prefill_batch_size = 0;

    GenerationConfig config;
    config.max_new_tokens = 12;
    config.sampling.temperature = 0.8F;
    config.sampling.top_k = 40;
    config.sampling.top_p = 0.95F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    config.sampling.seed = 12345;

    auto first = Engine::load(model, options);
    auto second = Engine::load(model, options);
    const auto expected = first->generate("Once upon a time", config);
    const auto actual = second->generate("Once upon a time", config);
    EXPECT_EQ(expected.finish_reason, FinishReason::max_tokens);
    EXPECT_FALSE(expected.token_ids.empty());
    EXPECT_EQ(actual.token_ids, expected.token_ids);
    EXPECT_EQ(actual.text, expected.text);
}