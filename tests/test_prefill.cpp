#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <string>

using namespace nexus::runtime;

namespace {

EngineOptions cpu_options(std::uint32_t batch)
{
    EngineOptions options;
    options.threads = 2;
    options.backend = BackendPreference::cpu;
    options.prefill_batch_size = batch;
    return options;
}

GenerationConfig greedy(std::uint32_t max_tokens)
{
    GenerationConfig config;
    config.max_new_tokens = max_tokens;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    config.sampling.seed = 0;
    return config;
}

std::filesystem::path env_path(const char* name)
{
    const char* value = std::getenv(name);
    return value == nullptr ? std::filesystem::path{}
                            : std::filesystem::path(value);
}

void compare_engine_outputs(const std::filesystem::path& model,
                            const std::string& prompt,
                            std::uint32_t max_tokens)
{
    auto sequential = Engine::load(model, cpu_options(0));
    auto batched = Engine::load(model, cpu_options(32));
    EXPECT_EQ(sequential->info().prefill_batch_size, 0U);
    EXPECT_EQ(batched->info().prefill_batch_size, 32U);

    const auto expected = sequential->generate(prompt, greedy(max_tokens));
    const auto actual = batched->generate(prompt, greedy(max_tokens));
    EXPECT_EQ(actual.token_ids, expected.token_ids);
    EXPECT_EQ(actual.text, expected.text);
    EXPECT_EQ(actual.finish_reason, expected.finish_reason);
}

} // namespace

TEST(PrefillBatchTest, MatchesSequentialOnF32Model)
{
    const auto model = env_path("NEXUS_TEST_MODEL");
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    compare_engine_outputs(
        model,
        "Once upon a time there was a small robot who wanted to learn to read. "
        "It walked through the city and met a friendly librarian. ",
        8);
}

TEST(PrefillBatchTest, MatchesSequentialWithSmallChunkSize)
{
    const auto model = env_path("NEXUS_TEST_MODEL");
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    auto sequential = Engine::load(model, cpu_options(0));
    auto batched = Engine::load(model, cpu_options(5));
    const auto prompt =
        "The quick brown fox jumps over the lazy dog. "
        "The quick brown fox jumps over the lazy dog. ";
    const auto expected = sequential->generate(prompt, greedy(6));
    const auto actual = batched->generate(prompt, greedy(6));
    EXPECT_EQ(actual.token_ids, expected.token_ids);
    EXPECT_EQ(actual.text, expected.text);
}

TEST(PrefillBatchTest, MatchesSequentialOnQuantizedModel)
{
    const auto dir = env_path("NEXUS_TEST_QUANT_DIR");
    if (dir.empty()) {
        GTEST_SKIP() << "NEXUS_TEST_QUANT_DIR is not set";
    }
    const auto model = dir / "stories15M.Q4_0.gguf";
    if (!std::filesystem::exists(model)) {
        GTEST_SKIP() << "quantized test model is unavailable";
    }
    compare_engine_outputs(
        model,
        "Once upon a time there was a small robot who wanted to learn to read. ",
        8);
}
