#include "nexus/runtime/error.h"
#include "nexus/runtime/sampling.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace nexus::runtime;

namespace {

float log_probability(float probability)
{
    return std::log(probability);
}

double sum(const std::vector<float>& values)
{
    double total = 0.0;
    for (const float value : values) {
        total += value;
    }
    return total;
}

SamplingParams greedy_params()
{
    SamplingParams params;
    params.temperature = 0.0F;
    params.top_k = 0;
    params.top_p = 1.0F;
    params.repetition_penalty = 1.0F;
    params.repetition_last_n = 0;
    return params;
}

} // namespace

TEST(SamplingTest, GreedySelectsMaximum)
{
    Sampler sampler(greedy_params());
    const std::vector<float> logits{0.0F, 2.0F, 1.0F, -1.0F};
    EXPECT_EQ(sampler.sample(logits, {}), 1);
}

TEST(SamplingTest, GreedyTieChoosesFirst)
{
    Sampler sampler(greedy_params());
    const std::vector<float> logits{1.0F, 1.0F, 0.0F};
    EXPECT_EQ(sampler.sample(logits, {}), 0);
}

TEST(SamplingTest, TopKFiltering)
{
    SamplingParams params = greedy_params();
    params.temperature = 1.0F;
    params.top_k = 2;
    params.top_p = 1.0F;
    params.seed = 42;
    const std::vector<float> logits{log_probability(0.5F), log_probability(0.3F),
                                    log_probability(0.15F), log_probability(0.05F)};
    const auto probabilities = filter_logits(logits, {}, params);
    EXPECT_FLOAT_EQ(probabilities[0], 0.625F);
    EXPECT_FLOAT_EQ(probabilities[1], 0.375F);
    EXPECT_FLOAT_EQ(probabilities[2], 0.0F);
    EXPECT_FLOAT_EQ(probabilities[3], 0.0F);
    EXPECT_NEAR(sum(probabilities), 1.0, 1.0e-6);

    Sampler sampler(params);
    for (int i = 0; i < 100; ++i) {
        const auto token = sampler.sample(logits, {});
        EXPECT_TRUE(token == 0 || token == 1);
    }
}

TEST(SamplingTest, TopPFiltering)
{
    SamplingParams params = greedy_params();
    params.temperature = 1.0F;
    params.top_k = 0;
    params.top_p = 0.5F;
    const std::vector<float> logits{log_probability(0.6F), log_probability(0.3F),
                                    log_probability(0.1F)};
    auto probabilities = filter_logits(logits, {}, params);
    EXPECT_FLOAT_EQ(probabilities[0], 1.0F);
    EXPECT_FLOAT_EQ(probabilities[1], 0.0F);
    EXPECT_FLOAT_EQ(probabilities[2], 0.0F);

    params.top_p = 0.8F;
    probabilities = filter_logits(logits, {}, params);
    EXPECT_NEAR(probabilities[0], 0.6F / 0.9F, 1.0e-6);
    EXPECT_NEAR(probabilities[1], 0.3F / 0.9F, 1.0e-6);
    EXPECT_FLOAT_EQ(probabilities[2], 0.0F);
}

TEST(SamplingTest, TemperatureChangesDistribution)
{
    SamplingParams params = greedy_params();
    params.temperature = 0.5F;
    params.top_k = 0;
    const std::vector<float> logits{1.0F, 0.0F};
    const auto sharp = filter_logits(logits, {}, params);
    params.temperature = 2.0F;
    const auto flat = filter_logits(logits, {}, params);
    EXPECT_GT(sharp[0] - sharp[1], flat[0] - flat[1]);
}

TEST(SamplingTest, RepetitionPenaltyChangesGreedyChoice)
{
    SamplingParams params = greedy_params();
    params.repetition_penalty = 2.0F;
    params.repetition_last_n = 4;
    Sampler sampler(params);

    const std::vector<float> positive{10.0F, 9.0F};
    EXPECT_EQ(sampler.sample(positive, {}), 0);
    EXPECT_EQ(sampler.sample(positive, std::vector<std::int32_t>{0}), 1);

    const std::vector<float> negative{-2.0F, -3.0F};
    EXPECT_EQ(sampler.sample(negative, {}), 0);
    EXPECT_EQ(sampler.sample(negative, std::vector<std::int32_t>{0}), 1);
}

TEST(SamplingTest, SeedIsDeterministic)
{
    SamplingParams params;
    params.temperature = 0.9F;
    params.top_k = 0;
    params.top_p = 1.0F;
    params.seed = 123456;
    Sampler first(params);
    Sampler second(params);

    const std::vector<float> logits{0.5F, 0.2F, -0.1F, 0.0F};
    for (int i = 0; i < 50; ++i) {
        EXPECT_EQ(first.sample(logits, {}), second.sample(logits, {}));
    }
}

TEST(SamplingTest, StatisticalDistributionIsSane)
{
    SamplingParams params = greedy_params();
    params.temperature = 1.0F;
    params.top_k = 0;
    params.top_p = 1.0F;
    params.seed = 7;
    Sampler sampler(params);
    std::vector<float> logits{log_probability(0.8F), log_probability(0.2F)};
    int counts[2]{};
    constexpr int kSamples = 5000;
    for (int i = 0; i < kSamples; ++i) {
        ++counts[sampler.sample(logits, {})];
    }
    EXPECT_NEAR(static_cast<double>(counts[0]) / kSamples, 0.8, 0.03);
    EXPECT_NEAR(static_cast<double>(counts[1]) / kSamples, 0.2, 0.03);
}

TEST(SamplingTest, InvalidLogitsRejected)
{
    Sampler sampler(greedy_params());
    EXPECT_THROW(sampler.sample({}, {}), Error);
    EXPECT_THROW(sampler.sample(std::vector<float>{
                     std::numeric_limits<float>::quiet_NaN(), 0.0F}, {}),
                 Error);
    EXPECT_THROW(sampler.sample(std::vector<float>{
                     std::numeric_limits<float>::infinity(), 0.0F}, {}),
                 Error);
    EXPECT_THROW(sampler.sample(std::vector<float>{
                     -std::numeric_limits<float>::infinity(),
                     -std::numeric_limits<float>::infinity()}, {}),
                 Error);
}

TEST(SamplingTest, InvalidParametersRejected)
{
    SamplingParams params;
    params.temperature = -1.0F;
    EXPECT_THROW(Sampler{params}, Error);

    params = SamplingParams{};
    params.top_k = -1;
    EXPECT_THROW(Sampler{params}, Error);

    params = SamplingParams{};
    params.top_p = 0.0F;
    EXPECT_THROW(Sampler{params}, Error);

    params = SamplingParams{};
    params.top_p = 1.5F;
    EXPECT_THROW(Sampler{params}, Error);

    params = SamplingParams{};
    params.repetition_penalty = 0.0F;
    EXPECT_THROW(Sampler{params}, Error);

    params = SamplingParams{};
    params.repetition_last_n = -1;
    EXPECT_THROW(Sampler{params}, Error);
}

TEST(SamplingTest, InvalidHistoryRejected)
{
    Sampler sampler(SamplingParams{});
    const std::vector<float> logits{0.0F, 1.0F};
    EXPECT_THROW(sampler.sample(logits, std::vector<std::int32_t>{2}), Error);
    EXPECT_THROW(sampler.sample(logits, std::vector<std::int32_t>{-1}), Error);
}
