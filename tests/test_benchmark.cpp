#include "nexus/runtime/benchmark.h"
#include "nexus/runtime/error.h"

#include "llama_test_model.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <string>

using namespace nexus::runtime;

namespace {

EngineOptions cpu_options()
{
    EngineOptions options;
    options.threads = 2;
    options.backend = BackendPreference::cpu;
    return options;
}

std::filesystem::path test_model()
{
    const char* value = std::getenv("NEXUS_TEST_MODEL");
    return value == nullptr ? std::filesystem::path{} : std::filesystem::path(value);
}

} // namespace

TEST(BenchmarkTest, TinyModelCoversRunsCancellationAndValidation)
{
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_llama(6));

    EngineOptions engine_options;
    engine_options.threads = 1;
    engine_options.context_length = nexus_test::kContext;
    engine_options.backend = BackendPreference::cpu;
    auto engine = Engine::load(file.path(), engine_options);

    BenchmarkOptions options;
    options.prompt = "a";
    options.max_new_tokens = 2;
    options.runs = 2;
    const BenchmarkSummary summary = run_benchmark(*engine, options);
    ASSERT_EQ(summary.runs.size(), 2U);
    EXPECT_EQ(summary.model_path, file.path().string());
    EXPECT_GT(summary.layer_count, 0U);
    EXPECT_GE(summary.mean_ttft_ms, 0.0);
    EXPECT_LE(summary.min_ttft_ms, summary.mean_ttft_ms);
    EXPECT_GE(summary.max_generation_tokens_per_second,
              summary.mean_generation_tokens_per_second);
    for (const auto& run : summary.runs) {
        EXPECT_GT(run.prompt_tokens, 0U);
        EXPECT_GT(run.generated_tokens, 0U);
        EXPECT_FALSE(run.cancelled);
        EXPECT_EQ(run.kv_cache_bytes, summary.kv_cache_bytes);
    }

    std::atomic<bool> cancel{true};
    const BenchmarkSummary cancelled = run_benchmark(*engine, options, &cancel);
    EXPECT_TRUE(cancelled.runs.empty());
    EXPECT_EQ(cancelled.mean_ttft_ms, 0.0);

    BenchmarkOptions invalid;
    invalid.runs = 0;
    EXPECT_THROW(run_benchmark(*engine, invalid), Error);
    invalid.runs = 1;
    invalid.max_new_tokens = 0;
    EXPECT_THROW(run_benchmark(*engine, invalid), Error);

    const BenchmarkSummary loaded =
        benchmark_model(file.path(), engine_options, options);
    EXPECT_EQ(loaded.runs.size(), 2U);
    EXPECT_EQ(loaded.model_path, file.path().string());
}

TEST(BenchmarkTest, MeasuresGreedyRunsWithoutEstimates)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    auto engine = Engine::load(model, cpu_options());
    BenchmarkOptions options;
    options.prompt = "Once upon a time";
    options.max_new_tokens = 8;
    options.runs = 2;
    const BenchmarkSummary summary = run_benchmark(*engine, options);
    ASSERT_EQ(summary.runs.size(), 2U);
    for (const auto& run : summary.runs) {
        EXPECT_GT(run.prompt_tokens, 0U);
        EXPECT_GT(run.generated_tokens, 0U);
        EXPECT_GE(run.ttft_ms, 0.0);
        EXPECT_GT(run.generation_tokens_per_second, 0.0);
        EXPECT_EQ(run.kv_cache_bytes, summary.kv_cache_bytes);
        EXPECT_FALSE(run.cancelled);
    }
    EXPECT_GT(summary.mean_generation_tokens_per_second, 0.0);
    EXPECT_LE(summary.min_ttft_ms, summary.mean_ttft_ms);
    EXPECT_GE(summary.max_generation_tokens_per_second,
              summary.mean_generation_tokens_per_second);
    EXPECT_EQ(summary.model_path, model.string());
}

TEST(BenchmarkTest, RejectsInvalidConfiguration)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    auto engine = Engine::load(model, cpu_options());
    BenchmarkOptions options;
    options.runs = 0;
    EXPECT_THROW(run_benchmark(*engine, options), Error);
    options.runs = 1;
    options.max_new_tokens = 0;
    EXPECT_THROW(run_benchmark(*engine, options), Error);
}
