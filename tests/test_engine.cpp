#include "llama_test_model.hpp"

#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/engine.h"
#include "nexus/runtime/kv_cache.h"
#include "nexus/runtime/memory_pool.h"
#include "transformer/llama_model.hpp"
#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/vulkan.h"

#include <gtest/gtest.h>

#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace nexus::runtime;
using namespace nexus_test;

namespace {

EngineOptions test_options()
{
    EngineOptions options;
    options.threads = 1;
    options.context_length = kContext;
    options.backend = BackendPreference::cpu;
    return options;
}

GenerationConfig greedy_config(std::uint32_t max_new)
{
    GenerationConfig config;
    config.max_new_tokens = max_new;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    config.sampling.seed = 0;
    return config;
}

struct TinyEngine {
    TempModelFile file;
    std::unique_ptr<Engine> engine;

    explicit TinyEngine(std::uint32_t forced_token)
    {
        file.write(build_tiny_llama(forced_token));
        engine = Engine::load(file.path(), test_options());
    }
};

} // namespace

TEST(EngineTest, LoadsTinyModelWithValidatedWeights)
{
    TempModelFile file;
    file.write(build_tiny_llama(6));
    const GgufFileInfo info = GgufParser::inspect(file.path());
    const auto status = evaluate_inference_status(info);
    EXPECT_TRUE(status.ready) << status.reason;

    auto engine = Engine::load(file.path(), test_options());
    const auto& model = engine->info();
    EXPECT_EQ(model.architecture, "llama");
    EXPECT_EQ(model.vocabulary_size, kVocab);
    EXPECT_EQ(model.context_length, kContext);
    EXPECT_EQ(model.layer_count, kLayers);
    EXPECT_EQ(model.head_count, kHeads);
    EXPECT_EQ(model.head_count_kv, kKvHeads);
    EXPECT_EQ(model.head_dim, kHeadDim);
    EXPECT_EQ(model.kv_cache_bytes, 1ULL * 2 * kContext * 4 * sizeof(float));
    EXPECT_TRUE(model.add_bos);
    EXPECT_GT(model.load_time_ms, 0.0);
    EXPECT_GT(model.estimated_ram_bytes, 0U);
    EXPECT_EQ(model.memory_budget_ram_bytes, 0U);
    EXPECT_EQ(model.gpu_reserved_bytes, 0U);
    EXPECT_EQ(engine->tokenizer().bos_token_id(), 1);
    EXPECT_EQ(engine->tokenizer().eos_token_id(), 2);
}

TEST(EngineTest, RejectsRamBudgetBelowEstimatedRequirement)
{
    TempModelFile file;
    file.write(build_tiny_llama(6));
    auto options = test_options();
    options.memory_budget.ram_bytes = 1;
    try {
        (void)Engine::load(file.path(), options);
        FAIL() << "Engine::load should enforce the RAM budget";
    } catch (const Error& error) {
        EXPECT_EQ(error.code(), ErrorCode::out_of_range);
        EXPECT_NE(std::string(error.what()).find("RAM budget"),
                  std::string::npos);
    }
}

TEST(EngineTest, StreamsAndResetsCacheBetweenGenerations)
{
    TinyEngine tiny(6);
    auto config = greedy_config(3);
    std::vector<std::string> chunks;
    std::vector<std::int32_t> callback_tokens;

    const auto result = tiny.engine->generate(
        "a", config,
        [&](const GeneratedToken& token) {
            chunks.push_back(token.text);
            callback_tokens.push_back(token.id);
            return true;
        });

    EXPECT_EQ(result.finish_reason, FinishReason::max_tokens);
    EXPECT_FALSE(result.cancelled);
    EXPECT_EQ(result.text, "xxx");
    EXPECT_EQ(result.token_ids, (std::vector<std::int32_t>{6, 6, 6}));
    EXPECT_EQ(result.stats.prompt_tokens, 2U);
    EXPECT_EQ(result.stats.generated_tokens, 3U);
    EXPECT_EQ(result.stats.kv_cache_bytes, 512U);
    EXPECT_GT(result.stats.ttft_ms, 0.0);
    EXPECT_GT(result.stats.total_ms, 0.0);
    ASSERT_EQ(chunks.size(), 3U);
    EXPECT_EQ(chunks[0], "x");
    EXPECT_EQ(callback_tokens, (std::vector<std::int32_t>{6, 6, 6}));

    const auto second = tiny.engine->generate("a", config);
    EXPECT_EQ(second.text, "xxx");
    EXPECT_EQ(second.token_ids, result.token_ids);
}

TEST(EngineTest, SeparatesReasoningAndForcesThinkCloseAtCap)
{
    TempModelFile file;
    file.write(build_tiny_llama(6, false, 12345, false, true));
    auto engine = Engine::load(file.path(), test_options());

    // Prompt ends inside the think block (DeepSeek template shape).
    // The model always samples "x", so only the cap can end reasoning.
    auto config = greedy_config(5);
    config.max_reasoning_tokens = 2;
    std::string streamed_reasoning;
    std::string streamed_text;
    const auto result = engine->generate(
        "a<think>", config,
        [&](const GeneratedToken& token) {
            streamed_reasoning += token.reasoning_text;
            streamed_text += token.text;
            return true;
        });
    EXPECT_EQ(result.reasoning_text, "xx");
    EXPECT_EQ(result.text, "xx");
    EXPECT_EQ(streamed_reasoning, "xx");
    EXPECT_EQ(streamed_text, "xx");
    EXPECT_EQ(result.stats.reasoning_tokens, 2U);
    EXPECT_TRUE(result.stats.reasoning_truncated);
    // x, x, forced </think> (id 5), x, x
    EXPECT_EQ(result.token_ids,
              (std::vector<std::int32_t>{6, 6, 5, 6, 6}));
}

TEST(EngineTest, ReasoningEffortNoneSkipsThinking)
{
    TempModelFile file;
    file.write(build_tiny_llama(6, false, 12345, false, true));
    auto engine = Engine::load(file.path(), test_options());

    auto config = greedy_config(3);
    config.reasoning_effort = ReasoningEffort::none;
    const auto result = engine->generate("a<think>", config);
    EXPECT_EQ(result.reasoning_text, "");
    EXPECT_EQ(result.text, "xx");
    EXPECT_EQ(result.stats.reasoning_tokens, 0U);
    EXPECT_EQ(result.token_ids, (std::vector<std::int32_t>{5, 6, 6}));
}

TEST(EngineTest, ReasoningEffortCapsAndAutomaticIsUncapped)
{
    EXPECT_EQ(reasoning_token_cap(ReasoningEffort::none), 0);
    EXPECT_EQ(reasoning_token_cap(ReasoningEffort::low), 128);
    EXPECT_EQ(reasoning_token_cap(ReasoningEffort::medium), 512);
    EXPECT_EQ(reasoning_token_cap(ReasoningEffort::high), 2048);
    EXPECT_EQ(reasoning_token_cap(ReasoningEffort::automatic), -1);

    TempModelFile file;
    file.write(build_tiny_llama(6, false, 12345, false, true));
    auto engine = Engine::load(file.path(), test_options());
    const auto result = engine->generate("a<think>", greedy_config(3));
    // No cap and the model never emits </think>: all reasoning.
    EXPECT_EQ(result.reasoning_text, "xxx");
    EXPECT_EQ(result.text, "");
    EXPECT_FALSE(result.stats.reasoning_truncated);
}

TEST(EngineTest, ProducesNormalizedTokenEmbeddings)
{
    TinyEngine tiny(6);
    const auto first = tiny.engine->embed("a a");
    const auto second = tiny.engine->embed("a a");
    EXPECT_EQ(first.method, "mean_token_embedding");
    EXPECT_EQ(first.values.size(), tiny.engine->info().embedding_length);
    EXPECT_EQ(first.prompt_tokens, 2U);
    ASSERT_EQ(first.values.size(), second.values.size());
    double norm = 0.0;
    for (std::size_t index = 0; index < first.values.size(); ++index) {
        EXPECT_FLOAT_EQ(first.values[index], second.values[index]);
        norm += static_cast<double>(first.values[index]) *
                first.values[index];
    }
    EXPECT_NEAR(std::sqrt(norm), 1.0, 1.0e-5);
    const auto longer = tiny.engine->embed("a a a");
    EXPECT_EQ(longer.prompt_tokens, 3U);
    EXPECT_EQ(longer.values.size(), first.values.size());

    try {
        (void)tiny.engine->embed("");
        FAIL() << "empty embedding input should fail";
    } catch (const Error& error) {
        EXPECT_EQ(error.code(), ErrorCode::invalid_argument);
    }
}

TEST(EngineTest, ReusesCpuPromptPrefixWithoutChangingOutput)
{
    TinyEngine tiny(6);
    TempModelFile reference_file;
    reference_file.write(build_tiny_llama(6));
    auto reference_engine =
        Engine::load(reference_file.path(), test_options());
    const auto config = greedy_config(2);
    const std::string base = [] {
        std::string value;
        for (int i = 0; i < 10; ++i) {
            if (i != 0) {
                value.push_back(' ');
            }
            value.push_back('a');
        }
        return value;
    }();
    const std::string extended = base + " a";

    const auto reference = reference_engine->generate(extended, config);
    const auto first = tiny.engine->generate(base, config);
    EXPECT_EQ(first.stats.cached_prompt_tokens, 0U);
    const auto second = tiny.engine->generate(extended, config);

    EXPECT_EQ(second.text, reference.text);
    EXPECT_EQ(second.token_ids, reference.token_ids);
    EXPECT_GE(second.stats.cached_prompt_tokens, 8U);
    EXPECT_LT(second.stats.cached_prompt_tokens,
              second.stats.prompt_tokens);
    EXPECT_EQ(second.stats.prefill_tokens,
              second.stats.prompt_tokens -
                  second.stats.cached_prompt_tokens);
    EXPECT_LE(second.stats.prefill_tokens, 4U);

    tiny.engine->clear_prefix_cache();
    const auto after_clear = tiny.engine->generate(extended, config);
    EXPECT_EQ(after_clear.stats.cached_prompt_tokens, 0U);
    EXPECT_EQ(after_clear.token_ids, reference.token_ids);
}

TEST(EngineTest, PrefixCacheRespectsTokenLimit)
{
    TinyEngine tiny(6);
    TempModelFile reference_file;
    reference_file.write(build_tiny_llama(6));
    EngineOptions limited_options = test_options();
    limited_options.prefix_cache_max_tokens = 8;
    auto limited = Engine::load(reference_file.path(), limited_options);
    auto reference =
        Engine::load(reference_file.path(), test_options());
    const auto config = greedy_config(2);
    const std::string base = [] {
        std::string value;
        for (int i = 0; i < 10; ++i) {
            if (i != 0) value.push_back(' ');
            value.push_back('a');
        }
        return value;
    }();
    const std::string extended = base + " a";
    const auto expected = reference->generate(extended, config);
    const auto first = limited->generate(base, config);
    EXPECT_EQ(first.stats.cached_prompt_tokens, 0U);
    const auto second = limited->generate(extended, config);
    EXPECT_EQ(second.text, expected.text);
    EXPECT_EQ(second.token_ids, expected.token_ids);
    EXPECT_LE(second.stats.cached_prompt_tokens, 8U);
    EXPECT_GT(second.stats.cached_prompt_tokens, 0U);
}

TEST(EngineTest, PrefixCacheIsClearedByCancellation)
{
    TinyEngine tiny(6);
    TempModelFile reference_file;
    reference_file.write(build_tiny_llama(6));
    auto reference =
        Engine::load(reference_file.path(), test_options());
    const auto config = greedy_config(2);
    const std::string base = [] {
        std::string value;
        for (int i = 0; i < 10; ++i) {
            if (i != 0) value.push_back(' ');
            value.push_back('a');
        }
        return value;
    }();
    const std::string extended = base + " a";
    const auto expected = reference->generate(extended, config);

    const auto first = tiny.engine->generate(base, config);
    EXPECT_EQ(first.stats.cached_prompt_tokens, 0U);
    std::atomic<bool> cancel{true};
    const auto cancelled =
        tiny.engine->generate(extended, config, {}, &cancel);
    EXPECT_TRUE(cancelled.cancelled);
    EXPECT_EQ(cancelled.stats.generated_tokens, 0U);

    const auto after_cancel = tiny.engine->generate(extended, config);
    EXPECT_EQ(after_cancel.stats.cached_prompt_tokens, 0U);
    EXPECT_EQ(after_cancel.token_ids, expected.token_ids);
}

TEST(EngineTest, PrefixCacheSurvivesSamplingChangeForSameTokens)
{
    TinyEngine tiny(6);
    const std::string base = [] {
        std::string value;
        for (int i = 0; i < 10; ++i) {
            if (i != 0) value.push_back(' ');
            value.push_back('a');
        }
        return value;
    }();
    const std::string extended = base + " a";
    const auto first = tiny.engine->generate(base, greedy_config(2));
    EXPECT_EQ(first.stats.cached_prompt_tokens, 0U);

    auto sampled = greedy_config(2);
    sampled.sampling.temperature = 0.7F;
    sampled.sampling.top_k = 4;
    sampled.sampling.top_p = 0.9F;
    sampled.sampling.seed = 7;
    const auto second = tiny.engine->generate(extended, sampled);
    EXPECT_GT(second.stats.cached_prompt_tokens, 0U);
    EXPECT_EQ(second.stats.prefill_tokens,
              second.stats.prompt_tokens -
                  second.stats.cached_prompt_tokens);
}

TEST(EngineTest, NewEngineDoesNotSharePrefixCache)
{
    TinyEngine first(6);
    TinyEngine second(6);
    const auto config = greedy_config(2);
    const std::string base = [] {
        std::string value;
        for (int i = 0; i < 10; ++i) {
            if (i != 0) value.push_back(' ');
            value.push_back('a');
        }
        return value;
    }();
    const std::string extended = base + " a";
    const auto warm = first.engine->generate(base, config);
    EXPECT_EQ(warm.stats.cached_prompt_tokens, 0U);
    const auto cold = second.engine->generate(extended, config);
    EXPECT_EQ(cold.stats.cached_prompt_tokens, 0U);
}

TEST(EngineTest, PagedKvCacheMatchesAndReusesPages)
{
    TempModelFile file;
    file.write(build_tiny_llama(6));

    EngineOptions paged_options = test_options();
    paged_options.kv_page_size = 8;
    EngineOptions per_position_options = test_options();
    per_position_options.kv_page_size = 1;

    auto paged = Engine::load(file.path(), paged_options);
    auto per_position = Engine::load(file.path(), per_position_options);
    const auto config = greedy_config(3);

    const auto paged_result = paged->generate("a", config);
    const auto reference = per_position->generate("a", config);
    EXPECT_EQ(paged_result.token_ids, reference.token_ids);
    EXPECT_EQ(paged_result.text, reference.text);
    EXPECT_EQ(paged->info().kv_page_size, 8U);
    EXPECT_EQ(per_position->info().kv_page_size, 1U);
    EXPECT_GT(paged->info().kv_cache_allocated_bytes, 0U);
    EXPECT_LE(paged->info().kv_cache_allocated_bytes,
              paged->info().kv_cache_bytes);
    EXPECT_GE(paged->info().kv_cache_peak_bytes,
              paged->info().kv_cache_allocated_bytes);
    const std::uint64_t allocations = paged->info().kv_page_allocations;
    EXPECT_GT(allocations, 0U);

    const auto second = paged->generate("a", config);
    EXPECT_EQ(second.token_ids, paged_result.token_ids);
    EXPECT_EQ(paged->info().kv_page_allocations, allocations);
    EXPECT_GT(paged->info().kv_page_reuses, 0U);
}

TEST(EngineTest, StopsAtEosAndNotifiesCallback)
{
    TinyEngine tiny(2); // </s>
    auto config = greedy_config(4);
    bool saw_eos = false;
    const auto result = tiny.engine->generate(
        "a", config,
        [&](const GeneratedToken& token) {
            if (token.is_eos) {
                saw_eos = true;
            }
            return true;
        });

    EXPECT_EQ(result.finish_reason, FinishReason::eos);
    EXPECT_TRUE(saw_eos);
    EXPECT_TRUE(result.text.empty());
    EXPECT_EQ(result.token_ids, (std::vector<std::int32_t>{2}));
    EXPECT_EQ(result.stats.generated_tokens, 1U);
}

TEST(EngineTest, DetectsStopSequenceWithinOneToken)
{
    TinyEngine tiny(4); // "stop"
    auto config = greedy_config(4);
    config.stop_sequences.push_back("stop");
    bool saw_stop = false;
    const auto result = tiny.engine->generate(
        "a", config,
        [&](const GeneratedToken& token) {
            saw_stop = saw_stop || token.is_stop;
            return true;
        });

    EXPECT_EQ(result.finish_reason, FinishReason::stop_sequence);
    EXPECT_TRUE(saw_stop);
    EXPECT_TRUE(result.text.empty());
    EXPECT_EQ(result.stats.generated_tokens, 1U);
}

TEST(EngineTest, DetectsStopSequenceSpanningTokens)
{
    TinyEngine tiny(6); // "x"
    auto config = greedy_config(4);
    config.stop_sequences.push_back("xx");
    const auto result = tiny.engine->generate("a", config);

    EXPECT_EQ(result.finish_reason, FinishReason::stop_sequence);
    EXPECT_TRUE(result.text.empty());
    EXPECT_EQ(result.stats.generated_tokens, 2U);
}

TEST(EngineTest, FlushesHeldTextAtMaxTokens)
{
    TinyEngine tiny(6); // "x"
    auto config = greedy_config(3);
    config.stop_sequences.push_back("zz"); // never matches, forces holdback
    std::string callback_text;
    bool final_event = false;
    const auto result = tiny.engine->generate(
        "a", config,
        [&](const GeneratedToken& token) {
            callback_text.append(token.text);
            final_event = final_event || token.is_final;
            return true;
        });

    EXPECT_EQ(result.finish_reason, FinishReason::max_tokens);
    EXPECT_EQ(result.text, "xxx");
    EXPECT_EQ(callback_text, "xxx");
    EXPECT_TRUE(final_event);
}

TEST(EngineTest, CallbackCancellationStopsGeneration)
{
    TinyEngine tiny(6);
    auto config = greedy_config(5);
    int calls = 0;
    const auto result = tiny.engine->generate(
        "a", config,
        [&](const GeneratedToken&) {
            ++calls;
            return calls < 2;
        });

    EXPECT_EQ(result.finish_reason, FinishReason::cancelled);
    EXPECT_TRUE(result.cancelled);
    EXPECT_EQ(result.stats.generated_tokens, 2U);
    EXPECT_EQ(result.text, "xx");
}

TEST(EngineTest, AtomicCancellationStopsBeforeFirstToken)
{
    TinyEngine tiny(6);
    auto config = greedy_config(5);
    std::atomic<bool> cancel{true};
    int callbacks = 0;
    const auto result = tiny.engine->generate(
        "a", config,
        [&](const GeneratedToken&) {
            ++callbacks;
            return true;
        },
        &cancel);

    EXPECT_EQ(result.finish_reason, FinishReason::cancelled);
    EXPECT_TRUE(result.cancelled);
    EXPECT_EQ(result.stats.generated_tokens, 0U);
    EXPECT_TRUE(result.text.empty());
    EXPECT_EQ(callbacks, 0);
}

TEST(EngineTest, RejectsUnsupportedBiasGraph)
{
    TempModelFile file;
    file.write(build_tiny_llama(6, false, 12345, true));
    const GgufFileInfo info = GgufParser::inspect(file.path());
    const auto status = evaluate_inference_status(info);
    EXPECT_FALSE(status.ready);
    EXPECT_NE(status.reason.find("bias"), std::string::npos) << status.reason;
    EXPECT_THROW(Engine::load(file.path(), test_options()), Error);
}

TEST(EngineTest, RejectsContextOverflowAndInvalidConfig)
{
    TinyEngine tiny(6);
    auto config = greedy_config(15); // 2 prompt + 15 > 16
    EXPECT_THROW(tiny.engine->generate("a", config), Error);

    config = greedy_config(1);
    config.max_new_tokens = 0;
    EXPECT_THROW(tiny.engine->generate("a", config), Error);

    config = greedy_config(1);
    config.stop_sequences.push_back("");
    EXPECT_THROW(tiny.engine->generate("a", config), Error);
}

TEST(EngineIntegrationTest, RealModelMatchesReferenceGreedyGeneration)
{
    const char* model_path = std::getenv("NEXUS_TEST_MODEL");
    if (model_path == nullptr || *model_path == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_MODEL to run full inference comparison";
    }

    EngineOptions options;
    options.threads = 1;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model_path, options);
    auto config = greedy_config(30);
    const auto result = engine->generate("Once upon a time", config);

    // Reference: llama.cpp b12859 llama-completion, temp=0, 1 thread.
    EXPECT_EQ(result.finish_reason, FinishReason::max_tokens);
    EXPECT_EQ(result.text,
              ", there was a little girl named Lily. She loved to play outside "
              "in the park. One day,");
    EXPECT_EQ(result.stats.prompt_tokens, 5U);
    EXPECT_EQ(result.stats.generated_tokens, 30U);
    EXPECT_GT(result.stats.ttft_ms, 0.0);
    EXPECT_GT(result.stats.generation_tokens_per_second, 0.0);
    EXPECT_EQ(result.stats.kv_cache_bytes, engine->info().kv_cache_bytes);

    const auto second = engine->generate("Once upon a time", config);
    EXPECT_EQ(second.token_ids, result.token_ids);
    EXPECT_EQ(second.text, result.text);
}

TEST(EngineTest, ReportsLoadProgressAndHonorsCooperativeCancellation)
{
    TempModelFile file;
    file.write(build_tiny_llama(6));
    EngineOptions options = test_options();
    std::vector<std::string> stages;
    options.load_progress = [&](std::string_view stage) {
        stages.emplace_back(stage);
    };
    auto engine = Engine::load(file.path(), options);
    ASSERT_NE(engine, nullptr);
    EXPECT_NE(std::find(stages.begin(), stages.end(), "loading_weights"),
              stages.end());
    EXPECT_EQ(stages.back(), "ready");

    std::atomic<bool> cancel{true};
    options.cancel = &cancel;
    try {
        (void)Engine::load(file.path(), options);
        FAIL() << "cancelled load returned an engine";
    } catch (const Error& error) {
        EXPECT_EQ(error.code(), ErrorCode::cancelled);
    }
}

TEST(EngineTest, HybridVulkanPrefixCacheReusesPrefixWithoutChangingOutput)
{
    const char* model_path = std::getenv("NEXUS_TEST_MODEL");
    if (model_path == nullptr || !std::filesystem::exists(model_path)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    if (!query_preferred_vulkan_device().available) {
        GTEST_SKIP() << "Vulkan device unavailable";
    }
    EngineOptions options = test_options();
    options.context_length = 96;
    options.backend = BackendPreference::vulkan;
    options.gpu_layers = 1;
    std::unique_ptr<Engine> engine;
    try {
        engine = Engine::load(model_path, options);
    } catch (const Error& error) {
        GTEST_SKIP() << "Vulkan load unavailable: " << error.what();
    }
    if (engine->info().gpu_layers == 0 ||
        engine->info().gpu_layers >= engine->info().layer_count) {
        GTEST_SKIP() << "model did not select a hybrid GPU/CPU placement";
    }
    options.prefix_cache = false;
    auto baseline = Engine::load(model_path, options);

    GenerationConfig config;
    config.max_new_tokens = 6;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    const std::string prompt =
        "Once upon a time, there was a little girl named Lily.";
    const std::string followup = prompt + " Once upon a time";
    (void)engine->generate(prompt, config);
    const auto cached = engine->generate(followup, config);
    const auto expected = baseline->generate(followup, config);
    EXPECT_GT(cached.stats.cached_prompt_tokens, 0U);
    EXPECT_GT(cached.stats.prompt_tokens, 8U);
    EXPECT_EQ(cached.stats.prefill_tokens + cached.stats.cached_prompt_tokens,
              cached.stats.prompt_tokens);
    EXPECT_EQ(cached.token_ids, expected.token_ids);
}


// F16 KV storage is opt-in because it changes numerics. This test is the
// numerical validation: same synthetic random-weight model, same token
// sequence, F32 cache vs F16 cache, comparing logits at every position.
TEST(EngineTest, F16KvCacheLogitsStayCloseToF32)
{
    TempModelFile file;
    file.write(build_tiny_llama(0, true, 987654));
    auto source = GgufModel::open(file.path());
    auto model = detail::LlamaModel::load(source);
    const auto& config = model->config();
    CpuBackend backend(1);
    const auto ctx = backend.context();
    MemoryPool pool(64);

    const std::vector<std::int32_t> tokens{1, 3, 6, 3, 7, 6, 3, 7,
                                           6, 3, 7, 6, 3, 7, 6};
    const auto run = [&](KvCacheDType dtype) {
        KVCache cache(config.layer_count, config.head_count_kv,
                      config.head_dim, config.context_length, pool,
                      KVCache::default_page_size, dtype);
        auto workspace =
            model->allocate_workspace(pool, config.context_length);
        std::vector<float> all_logits;
        for (std::size_t position = 0; position < tokens.size();
             ++position) {
            const Tensor& logits = model->forward_token(
                tokens[position], static_cast<std::uint32_t>(position),
                cache, workspace, ctx);
            all_logits.insert(all_logits.end(), logits.f32_data(),
                              logits.f32_data() + logits.numel());
        }
        return all_logits;
    };

    const std::vector<float> f32_logits = run(KvCacheDType::f32);
    const std::vector<float> f16_logits = run(KvCacheDType::f16);
    ASSERT_EQ(f32_logits.size(), f16_logits.size());
    double max_abs_error = 0.0;
    double max_rel_error = 0.0;
    std::size_t argmax_mismatches = 0;
    const std::size_t vocab = config.vocabulary_size;
    for (std::size_t row = 0; row < tokens.size(); ++row) {
        std::size_t f32_best = 0;
        std::size_t f16_best = 0;
        for (std::size_t i = 0; i < vocab; ++i) {
            const double expected = f32_logits[row * vocab + i];
            const double actual = f16_logits[row * vocab + i];
            max_abs_error =
                std::max(max_abs_error, std::abs(actual - expected));
            if (std::abs(expected) > 0.1) {
                max_rel_error = std::max(
                    max_rel_error,
                    std::abs(actual - expected) / std::abs(expected));
            }
            if (f32_logits[row * vocab + i] >
                f32_logits[row * vocab + f32_best]) {
                f32_best = i;
            }
            if (f16_logits[row * vocab + i] >
                f16_logits[row * vocab + f16_best]) {
                f16_best = i;
            }
        }
        if (f32_best != f16_best) {
            ++argmax_mismatches;
        }
    }
    std::cerr << "F16 KV numeric check: max_abs_error=" << max_abs_error
              << " max_rel_error=" << max_rel_error
              << " argmax_mismatches=" << argmax_mismatches << " over "
              << tokens.size() << " positions\n";
    // Bounds are set from the measured synthetic-model error with wide
    // margin; they exist to catch a broken conversion path (which would
    // produce errors orders of magnitude larger), not to claim real-model
    // quality. See docs/SPECULATIVE_DECODING.md.
    EXPECT_LT(max_abs_error, 0.005)
        << "max |f16-f32| logits error " << max_abs_error;
    EXPECT_LT(max_rel_error, 0.01)
        << "max relative logits error " << max_rel_error;
    EXPECT_EQ(argmax_mismatches, 0U)
        << "greedy argmax diverged at " << argmax_mismatches
        << " positions (max abs error " << max_abs_error << ")";
}

TEST(EngineTest, F16KvCacheOptionHalvesReportedCapacity)
{
    TempModelFile file;
    file.write(build_tiny_llama(6));

    auto f32_engine = Engine::load(file.path(), test_options());
    EngineOptions options = test_options();
    options.kv_cache_dtype = KvCacheDType::f16;
    auto f16_engine = Engine::load(file.path(), options);

    EXPECT_EQ(f16_engine->info().kv_cache_dtype, KvCacheDType::f16);
    EXPECT_EQ(f16_engine->info().kv_cache_bytes * 2,
              f32_engine->info().kv_cache_bytes);
    // Deterministic forced-token model: output must be unchanged.
    const auto f32_result = f32_engine->generate("a", greedy_config(4));
    const auto f16_result = f16_engine->generate("a", greedy_config(4));
    EXPECT_EQ(f16_result.token_ids, f32_result.token_ids);
    EXPECT_EQ(f16_result.text, f32_result.text);
}
