#include "llama_test_model.hpp"

#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/kv_cache.h"
#include "nexus/runtime/memory_pool.h"
#include "nexus/runtime/speculative.h"
#include "transformer/llama_model.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace nexus::runtime;
using namespace nexus_test;

namespace {

EngineOptions cpu_options()
{
    EngineOptions options;
    options.threads = 1;
    options.context_length = kContext;
    options.backend = BackendPreference::cpu;
    options.prefix_cache = false;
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
    config.ignore_eos = true;
    return config;
}

// Logits rows where each row's argmax is the given token.
std::vector<float> logits_for(std::vector<std::int32_t> argmaxes,
                              std::uint32_t vocab)
{
    std::vector<float> logits(argmaxes.size() * vocab, 0.0F);
    for (std::size_t row = 0; row < argmaxes.size(); ++row) {
        logits[row * vocab + static_cast<std::size_t>(argmaxes[row])] = 10.0F;
    }
    return logits;
}

} // namespace

TEST(SpeculativeTest, GreedyArgmaxTieBreaksToFirstMaximum)
{
    const std::vector<float> logits{1.0F, 3.0F, 3.0F, 2.0F};
    EXPECT_EQ(greedy_argmax(logits), 1);
    const std::vector<float> empty;
    EXPECT_THROW(greedy_argmax(empty), Error);
    const std::vector<float> nan_logits{
        0.0F, std::numeric_limits<float>::quiet_NaN()};
    EXPECT_THROW(greedy_argmax(nan_logits), Error);
}

TEST(SpeculativeTest, VerifyAcceptsAllDraftsAndAddsBonus)
{
    const std::vector<std::int32_t> draft{3, 4, 5};
    const auto logits = logits_for({3, 4, 5, 6}, 8);
    const auto result = verify_greedy_draft(draft, logits, 8);
    EXPECT_TRUE(result.all_accepted);
    EXPECT_EQ(result.draft_accepted, 3U);
    EXPECT_EQ(result.tokens, (std::vector<std::int32_t>{3, 4, 5, 6}));
}

TEST(SpeculativeTest, VerifyStopsAtFirstMismatchWithCorrection)
{
    const std::vector<std::int32_t> draft{3, 4, 5};
    // Row 1 judges draft[1]=4 and prefers 7; later rows are irrelevant.
    const auto logits = logits_for({3, 7, 5, 6}, 8);
    const auto result = verify_greedy_draft(draft, logits, 8);
    EXPECT_FALSE(result.all_accepted);
    EXPECT_EQ(result.draft_accepted, 1U);
    EXPECT_EQ(result.tokens, (std::vector<std::int32_t>{3, 7}));
}

TEST(SpeculativeTest, VerifyMismatchAtFirstDraftEmitsOnlyCorrection)
{
    const std::vector<std::int32_t> draft{3, 4};
    const auto logits = logits_for({2, 4, 6}, 8);
    const auto result = verify_greedy_draft(draft, logits, 8);
    EXPECT_FALSE(result.all_accepted);
    EXPECT_EQ(result.draft_accepted, 0U);
    EXPECT_EQ(result.tokens, (std::vector<std::int32_t>{2}));
}

TEST(SpeculativeTest, VerifyEmptyDraftEmitsBonusOnly)
{
    const std::vector<std::int32_t> draft;
    const auto logits = logits_for({6}, 8);
    const auto result = verify_greedy_draft(draft, logits, 8);
    EXPECT_TRUE(result.all_accepted);
    EXPECT_EQ(result.tokens, (std::vector<std::int32_t>{6}));
}

TEST(SpeculativeTest, VerifyRejectsWrongLogitsShape)
{
    const std::vector<std::int32_t> draft{3, 4};
    const auto logits = logits_for({3, 4}, 8); // one row short
    EXPECT_THROW(verify_greedy_draft(draft, logits, 8), Error);
    EXPECT_THROW(verify_greedy_draft(draft, logits, 0), Error);
}

TEST(SpeculativeTest, BatchLogitsMatchSequentialForwards)
{
    TempModelFile file;
    file.write(build_tiny_llama(0, true, 424242));
    auto source = GgufModel::open(file.path());
    auto model = detail::LlamaModel::load(source);
    const auto& config = model->config();
    CpuBackend backend(1);
    const auto ctx = backend.context();
    MemoryPool pool(64);

    const std::vector<std::int32_t> tokens{1, 3, 6, 3, 7};
    KVCache sequential_cache(config.layer_count, config.head_count_kv,
                             config.head_dim, config.context_length, pool);
    auto workspace =
        model->allocate_workspace(pool, config.context_length);
    std::vector<float> sequential;
    for (std::size_t position = 0; position < tokens.size(); ++position) {
        const Tensor& logits = model->forward_token(
            tokens[position], static_cast<std::uint32_t>(position),
            sequential_cache, workspace, ctx);
        sequential.insert(sequential.end(), logits.f32_data(),
                          logits.f32_data() + logits.numel());
    }

    KVCache batch_cache(config.layer_count, config.head_count_kv,
                        config.head_dim, config.context_length, pool);
    auto batch_workspace = model->allocate_batch_workspace(
        pool, static_cast<std::uint32_t>(tokens.size()),
        config.context_length);
    std::vector<float> batch(tokens.size() * config.vocabulary_size, 0.0F);
    model->forward_batch_logits(
        tokens.data(), static_cast<std::uint32_t>(tokens.size()), 0,
        batch_cache, batch_workspace, ctx, batch.data());

    ASSERT_EQ(batch.size(), sequential.size());
    double max_error = 0.0;
    for (std::size_t i = 0; i < batch.size(); ++i) {
        max_error = std::max(
            max_error, std::abs(static_cast<double>(batch[i]) - sequential[i]));
    }
    // Batched matmul may sum in a different order than the single-token
    // path, but rows must agree to float precision.
    EXPECT_LT(max_error, 1.0e-4) << "max batch/sequential logits error "
                                 << max_error;
    EXPECT_EQ(batch_cache.length(),
              static_cast<std::uint32_t>(tokens.size()));
}

// The core correctness property: with a *different* (wrong) draft model,
// speculative output must equal the target model's plain greedy output.
TEST(SpeculativeTest, EngineOutputMatchesPlainGreedyWithWrongDraft)
{
    TempModelFile target_file;
    target_file.write(build_tiny_llama(0, true, 111));
    TempModelFile draft_file;
    draft_file.write(build_tiny_llama(0, true, 222));

    auto plain = Engine::load(target_file.path(), cpu_options());
    const auto expected = plain->generate("a", greedy_config(10));

    EngineOptions options = cpu_options();
    options.speculative_draft_model_path = draft_file.path();
    options.speculative_draft_tokens = 3;
    auto speculative = Engine::load(target_file.path(), options);
    EXPECT_EQ(speculative->info().speculative_draft_tokens, 3U);
    EXPECT_FALSE(
        speculative->info().speculative_draft_model_path.empty());
    const auto result = speculative->generate("a", greedy_config(10));

    EXPECT_EQ(result.token_ids, expected.token_ids);
    EXPECT_EQ(result.text, expected.text);
    EXPECT_GT(result.stats.speculative_rounds, 0U);
    EXPECT_GT(result.stats.speculative_drafted_tokens, 0U);
    EXPECT_LE(result.stats.speculative_accepted_tokens,
              result.stats.speculative_drafted_tokens);
    // A second generation reuses the engine; draft state must reset.
    const auto again = speculative->generate("a", greedy_config(10));
    EXPECT_EQ(again.token_ids, expected.token_ids);
}

// With the draft identical to the target every proposal is correct, so
// acceptance must be (near-)total and rounds must cover multiple tokens.
TEST(SpeculativeTest, IdenticalDraftIsFullyAccepted)
{
    TempModelFile file;
    file.write(build_tiny_llama(0, true, 333));

    auto plain = Engine::load(file.path(), cpu_options());
    const auto expected = plain->generate("a", greedy_config(12));

    EngineOptions options = cpu_options();
    options.speculative_draft_model_path = file.path();
    options.speculative_draft_tokens = 4;
    auto speculative = Engine::load(file.path(), options);
    const auto result = speculative->generate("a", greedy_config(12));

    EXPECT_EQ(result.token_ids, expected.token_ids);
    EXPECT_EQ(result.stats.speculative_accepted_tokens,
              result.stats.speculative_drafted_tokens);
    // 11 tokens after the first, at up to 5 per round: at most 3 rounds
    // if every round is fully accepted (last round may be truncated).
    EXPECT_LE(result.stats.speculative_rounds, 4U);
}

TEST(SpeculativeTest, RejectsNonGreedyAndPenaltyConfigs)
{
    TempModelFile file;
    file.write(build_tiny_llama(6));
    EngineOptions options = cpu_options();
    options.speculative_draft_model_path = file.path();
    auto engine = Engine::load(file.path(), options);

    GenerationConfig sampled = greedy_config(4);
    sampled.sampling.temperature = 0.8F;
    EXPECT_THROW(engine->generate("a", sampled), Error);

    GenerationConfig penalty = greedy_config(4);
    penalty.sampling.repetition_penalty = 1.1F;
    penalty.sampling.repetition_last_n = 64;
    EXPECT_THROW(engine->generate("a", penalty), Error);

    GenerationConfig capped = greedy_config(4);
    capped.reasoning_effort = ReasoningEffort::low;
    EXPECT_THROW(engine->generate("a", capped), Error);
}

TEST(SpeculativeTest, RejectsMismatchedDraftTokenizer)
{
    TempModelFile target_file;
    target_file.write(build_tiny_llama(6));
    TempModelFile draft_file;
    draft_file.write(build_tiny_llama(6, false, 12345, false, false, 16));
    EngineOptions options = cpu_options();
    options.speculative_draft_model_path = draft_file.path();
    EXPECT_THROW(Engine::load(target_file.path(), options), Error);
}

TEST(SpeculativeTest, RejectsInvalidDraftTokenCount)
{
    TempModelFile file;
    file.write(build_tiny_llama(6));
    EngineOptions options = cpu_options();
    options.speculative_draft_model_path = file.path();
    options.speculative_draft_tokens = 0;
    EXPECT_THROW(Engine::load(file.path(), options), Error);
    options.speculative_draft_tokens = 64;
    EXPECT_THROW(Engine::load(file.path(), options), Error);
}
