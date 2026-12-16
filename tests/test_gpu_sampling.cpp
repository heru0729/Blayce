#include "llama_test_model.hpp"

#include "nexus/runtime/gguf.h"
#include "nexus/runtime/sampling.h"
#include "nexus/runtime/vulkan.h"
#include "transformer/gpu_llama.hpp"
#include "transformer/llama_model.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace nexus::runtime;
using namespace nexus::runtime::detail;
using namespace nexus_test;

namespace {

std::int32_t select_from_probabilities(const std::vector<float>& probabilities,
                                       double target)
{
    double cumulative = 0.0;
    for (std::size_t i = 0; i < probabilities.size(); ++i) {
        if (probabilities[i] <= 0.0F) {
            continue;
        }
        cumulative += probabilities[i];
        if (target < cumulative) {
            return static_cast<std::int32_t>(i);
        }
    }
    for (std::size_t i = probabilities.size(); i-- > 0;) {
        if (probabilities[i] > 0.0F) {
            return static_cast<std::int32_t>(i);
        }
    }
    return -1;
}

} // namespace

TEST(GpuSamplingTest, MatchesCpuSamplerOnIdenticalLogits)
{
    if (!query_preferred_vulkan_device().available) {
        GTEST_SKIP() << "Vulkan device unavailable";
    }

    TempModelFile file;
    file.write(build_tiny_llama(6));
    auto source = GgufModel::open(file.path());
    auto model = LlamaModel::load(source);
    ASSERT_NE(model, nullptr);

    std::string error;
    auto gpu = GpuLlama::create(*model, model->config().layer_count,
                                model->config().context_length, true, 0, true, 128, error);
    ASSERT_NE(gpu, nullptr) << error;

    const std::uint32_t vocabulary = model->config().vocabulary_size;
    std::vector<float> logits(vocabulary);
    for (std::uint32_t i = 0; i < vocabulary; ++i) {
        logits[i] = std::sin(static_cast<float>(i) * 0.37F) * 2.0F +
                    static_cast<float>(i % 7U) * 0.05F;
    }

    struct Case {
        float temperature;
        std::int32_t top_k;
        float top_p;
        std::uint64_t seed;
    };
    const Case cases[] = {
        {0.0F, 40, 0.95F, 1},  {0.8F, 1, 1.0F, 2},
        {1.0F, 10, 1.0F, 3},   {0.8F, 40, 0.95F, 4},
        {0.5F, 5, 0.9F, 5},    {1.2F, 20, 0.99F, 6},
        {0.7F, 64, 0.8F, 7},
    };

    for (const Case& test : cases) {
        SamplingParams params;
        params.temperature = test.temperature;
        params.top_k = test.top_k;
        params.top_p = test.top_p;
        params.repetition_penalty = 1.0F;
        params.repetition_last_n = 0;
        params.seed = test.seed;

        Sampler sampler(params);
        const bool greedy = test.temperature <= 0.0F;
        const double target = greedy ? 0.0 : sampler.next_uniform();
        const std::vector<float> probabilities =
            filter_logits(logits, {}, params);
        const std::int32_t expected =
            select_from_probabilities(probabilities, target);

        std::int32_t actual = -1;
        ASSERT_TRUE(gpu->sample_host_logits(
            logits.data(), vocabulary, test.temperature, test.top_k, test.top_p,
            static_cast<float>(target), greedy, actual, error))
            << error;
        EXPECT_EQ(actual, expected)
            << "temperature=" << test.temperature << " top_k=" << test.top_k
            << " top_p=" << test.top_p << " seed=" << test.seed;
    }
}

TEST(GpuSamplingTest, TopPKeepsAllWhenTopKMassIsBelowThreshold)
{
    if (!query_preferred_vulkan_device().available) {
        GTEST_SKIP() << "Vulkan device unavailable";
    }

    TempModelFile file;
    file.write(build_tiny_llama(6));
    auto source = GgufModel::open(file.path());
    auto model = LlamaModel::load(source);
    ASSERT_NE(model, nullptr);

    std::string error;
    auto gpu = GpuLlama::create(*model, model->config().layer_count,
                                model->config().context_length, true, 0, true, 128, error);
    ASSERT_NE(gpu, nullptr) << error;

    const std::uint32_t vocabulary = model->config().vocabulary_size;
    std::vector<float> logits(vocabulary, 0.0F);
    std::vector<std::uint32_t> counts(vocabulary, 0);
    constexpr std::uint32_t kSamples = 500;
    for (std::uint32_t i = 0; i < kSamples; ++i) {
        const float target =
            (static_cast<float>(i) + 0.5F) / static_cast<float>(kSamples);
        std::int32_t token = -1;
        ASSERT_TRUE(gpu->sample_host_logits(
            logits.data(), vocabulary, 1.0F, 10, 0.9F, target, false, token,
            error)) << error;
        ASSERT_GE(token, 0);
        ASSERT_LT(static_cast<std::uint32_t>(token), vocabulary);
        ++counts[static_cast<std::uint32_t>(token)];
    }

    // Equal logits with vocabulary 32 and top_k=10 keep a top-k mass of
    // 10/32 = 0.3125, below top_p=0.9. The CPU then keeps all ten entries;
    // the old GPU path collapsed to one entry and always returned the same
    // token. Sampling 500 stratified targets must produce multiple tokens.
    std::uint32_t distinct = 0;
    for (const auto count : counts) {
        distinct += count != 0 ? 1U : 0U;
    }
    EXPECT_GT(distinct, 1U);
}

TEST(GpuSamplingTest, MatchesCpuSamplerWithLargeVocabulary)
{
    if (!query_preferred_vulkan_device().available) {
        GTEST_SKIP() << "Vulkan device unavailable";
    }

    // Qwen2.5-sized vocabulary: far beyond the former 32768-entry shared
    // memory mask limit. Peaks sit past word 1024 of the mask so a mask
    // that is too small or not cleared between calls changes the result.
    constexpr std::uint32_t kLargeVocab = 151936;
    TempModelFile file;
    file.write(build_tiny_llama(6, false, 12345, false, false, kLargeVocab));
    auto source = GgufModel::open(file.path());
    auto model = LlamaModel::load(source);
    ASSERT_NE(model, nullptr);
    ASSERT_EQ(model->config().vocabulary_size, kLargeVocab);

    std::string error;
    auto gpu = GpuLlama::create(*model, model->config().layer_count,
                                model->config().context_length, true, 0, true,
                                128, error);
    ASSERT_NE(gpu, nullptr) << error;
    ASSERT_TRUE(gpu->sampling_available());

    // Well-separated peaks over a negligible background: with 152k entries
    // a dense pattern (e.g. sin) puts hundreds of logits within float-exp
    // error of each other, and GPU/CPU top-k order then legitimately
    // differs. Here every ranked entry is 0.05 apart and dominates the
    // mass, so exact token equality is a meaningful check. Peak indices
    // start past the old 32768 limit and stride across the whole mask.
    std::vector<float> logits(kLargeVocab, -20.0F);
    for (std::uint32_t rank = 0; rank < 200U; ++rank) {
        logits[33000U + rank * 597U] = 5.0F - static_cast<float>(rank) * 0.05F;
    }

    struct Case {
        float temperature;
        std::int32_t top_k;
        float top_p;
        std::uint64_t seed;
    };
    const Case cases[] = {
        {0.0F, 40, 0.95F, 11},  {0.8F, 40, 0.95F, 12},
        {1.0F, 128, 1.0F, 13},  {0.7F, 10, 0.9F, 14},
        {0.8F, 40, 0.95F, 15}, // repeat: mask must be cleared per call
    };

    for (const Case& test : cases) {
        SamplingParams params;
        params.temperature = test.temperature;
        params.top_k = test.top_k;
        params.top_p = test.top_p;
        params.repetition_penalty = 1.0F;
        params.repetition_last_n = 0;
        params.seed = test.seed;

        Sampler sampler(params);
        const bool greedy = test.temperature <= 0.0F;
        const double target = greedy ? 0.0 : sampler.next_uniform();
        const std::vector<float> probabilities =
            filter_logits(logits, {}, params);
        const std::int32_t expected =
            select_from_probabilities(probabilities, target);

        std::int32_t actual = -1;
        ASSERT_TRUE(gpu->sample_host_logits(
            logits.data(), kLargeVocab, test.temperature, test.top_k,
            test.top_p, static_cast<float>(target), greedy, actual, error))
            << error;
        EXPECT_EQ(actual, expected)
            << "temperature=" << test.temperature << " top_k=" << test.top_k
            << " top_p=" << test.top_p << " seed=" << test.seed;
        if (greedy) {
            EXPECT_EQ(actual, 33000);
        }
    }
}

TEST(GpuSamplingTest, RejectsUnsupportedTopK)
{
    if (!query_preferred_vulkan_device().available) {
        GTEST_SKIP() << "Vulkan device unavailable";
    }

    TempModelFile file;
    file.write(build_tiny_llama(6));
    auto source = GgufModel::open(file.path());
    auto model = LlamaModel::load(source);
    ASSERT_NE(model, nullptr);

    std::string error;
    auto gpu = GpuLlama::create(*model, model->config().layer_count,
                                model->config().context_length, true, 0, true, 128, error);
    ASSERT_NE(gpu, nullptr) << error;

    std::vector<float> logits(model->config().vocabulary_size, 0.0F);
    std::int32_t token = -1;
    EXPECT_FALSE(gpu->sample_host_logits(
        logits.data(), model->config().vocabulary_size, 1.0F, 0, 1.0F, 0.5F,
        false, token, error));
    EXPECT_FALSE(gpu->sample_host_logits(
        logits.data(), model->config().vocabulary_size, 1.0F, 129, 1.0F, 0.5F,
        false, token, error));
    EXPECT_FALSE(gpu->sample_host_logits(
        logits.data(), model->config().vocabulary_size - 1U, 1.0F, 40, 1.0F,
        0.5F, false, token, error));
}

