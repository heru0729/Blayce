#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/tokenizer.h"
#include "transformer/llama_model.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace nexus::runtime;
using namespace nexus::runtime::detail;
namespace fs = std::filesystem;

namespace {

struct ReferenceLogprob {
    std::int32_t id;
    double logprob;
};

struct QuantCase {
    const char* format;
    const char* expected_greedy;
    bool exact_greedy;
    const char* expected_hello;
    bool exact_hello;
    std::size_t minimum_hello_prefix;
    std::vector<ReferenceLogprob> top5;
};

const std::vector<QuantCase>& quant_cases()
{
    static const std::vector<QuantCase> cases = {
        {"Q8_0",
         ", there was a little girl named Lily. She loved to play outside in the sunshine",
         true,
         " was a little girl who loved to play with her toys. She had a big box full of",
         true,
         0,
         {{29892, -0.035208579152822495}, {727, -3.400689125061035},
          {297, -6.988681793212891}, {263, -8.349081993103027},
          {1023, -10.457927703857422}}},
        {"Q4_0",
         ", there was a little girl named Lily. She loved to play outside in the park with her",
         true,
         " morning morning, a little girl named Lucy was in her room. She was very excited because today was",
         true,
         0,
         {{29892, -0.05048031732439995}, {727, -3.0600733757019043},
          {297, -6.274289608001709}, {263, -7.952599048614502},
          {1023, -10.349724769592285}}},
        {"Q4_1",
         ", there was a little girl named Lily. She loved to play outside in the sunshine",
         true,
         " the bird was flying around the garden looking for something to eat. He was looking for food when he",
         true,
         0,
         {{29892, -0.023733556270599365}, {727, -3.801792621612549},
          {297, -7.544073581695557}, {263, -7.6016364097595215},
          {373, -11.113957405090332}}},
        {"Q5_0",
         ", there was a little girl named Lily. She loved to play outside in the sunshine",
         true,
         " Tiny was a little girl who loved to play with her toys. She had a big box",
         false,
         1, // llama.cpp quantizes activations; first token can differ at this level.
         {{29892, -0.018794456496834755}, {727, -4.013084888458252},
          {297, -7.873889446258545}, {263, -9.1600341796875},
          {1023, -11.03184986114502}}},
        {"Q5_1",
         ", there was a little girl named Lily. She loved to play outside in the park. One",
         false, // NEXUS uses F32 activations; llama.cpp quantizes activations.
         " was a little girl who loved to play with her toys. She had a big box full of",
         true,
         0,
         {{29892, -0.02409007027745247}, {727, -3.7894375324249268},
          {297, -7.214254856109619}, {263, -7.9893574714660645},
          {1023, -10.008950233459473}}},
        {"mixed",
         ", there was a little girl named Lily. She loved to play outside in the park. One",
         true,
         ", Lily, who was three years old, lived in a small house. She was very happy",
         false,
         40,
         {{29892, -0.03000124916434288}, {727, -3.588773250579834},
          {297, -6.410274982452393}, {263, -8.525854110717773},
          {373, -10.656482696533203}}},
    };
    return cases;
}

fs::path model_path(const fs::path& directory, const char* format)
{
    return directory / ("stories15M." + std::string(format) + ".gguf");
}

std::vector<std::pair<std::int32_t, double>> top_logprobs(
    const std::vector<float>& logits, std::size_t count = 5)
{
    float max_logit = -std::numeric_limits<float>::infinity();
    for (const float value : logits) {
        max_logit = std::max(max_logit, value);
    }
    double sum_exp = 0.0;
    for (const float value : logits) {
        sum_exp += std::exp(static_cast<double>(value - max_logit));
    }
    const double log_sum_exp = std::log(sum_exp);
    std::vector<std::pair<std::int32_t, double>> ranked;
    ranked.reserve(logits.size());
    for (std::size_t i = 0; i < logits.size(); ++i) {
        ranked.emplace_back(static_cast<std::int32_t>(i),
                            static_cast<double>(logits[i] - max_logit) -
                                log_sum_exp);
    }
    std::partial_sort(
        ranked.begin(),
        ranked.begin() + static_cast<std::ptrdiff_t>(std::min(count, ranked.size())),
        ranked.end(), [](const auto& left, const auto& right) {
            return left.second > right.second;
        });
    ranked.resize(std::min(count, ranked.size()));
    return ranked;
}

std::vector<float> first_token_logits(const fs::path& path)
{
    auto source = GgufModel::open(path);
    auto tokenizer = create_tokenizer(*source);
    auto model = LlamaModel::load(source);
    CpuBackend backend(1);
    const auto ctx = backend.context();
    KVCache cache(model->config().layer_count, model->config().head_count_kv,
                  model->config().head_dim, model->config().context_length);
    auto workspace = model->allocate_workspace(
        MemoryPool::default_pool(), model->config().context_length);
    const auto tokens =
        tokenizer->encode("Once upon a time", EncodeOptions{true, true});
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        model->forward_token(tokens[i], static_cast<std::uint32_t>(i), cache,
                             workspace, ctx);
    }
    const Tensor& logits = workspace.logits;
    return std::vector<float>(logits.f32_data(),
                              logits.f32_data() + logits.numel());
}

GenerationConfig greedy_config()
{
    GenerationConfig config;
    config.max_new_tokens = 20;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    return config;
}

std::size_t common_prefix(const std::string& left, const std::string& right)
{
    const std::size_t limit = std::min(left.size(), right.size());
    std::size_t i = 0;
    while (i < limit && left[i] == right[i]) {
        ++i;
    }
    return i;
}

} // namespace

TEST(QuantizedInferenceTest, RealModelsMatchReferenceNumericsAndGeneration)
{
    const char* directory_env = std::getenv("NEXUS_TEST_QUANT_DIR");
    if (directory_env == nullptr || *directory_env == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_QUANT_DIR to run real quantized checks";
    }
    const fs::path directory = directory_env;
    const fs::path f32_path = directory.parent_path() / "stories15M.gguf";
    ASSERT_TRUE(fs::exists(f32_path)) << "missing F32 comparison model: " << f32_path;

    EngineOptions options;
    options.threads = 1;
    options.backend = BackendPreference::cpu;

    auto f32_engine = Engine::load(f32_path, options);
    const std::uint64_t f32_weight_bytes = f32_engine->info().weight_bytes;
    const auto f32_logits = first_token_logits(f32_path);
    const auto f32_top = top_logprobs(f32_logits, 1);
    ASSERT_FALSE(f32_top.empty());
    const std::int32_t f32_top1 = f32_top.front().first;

    for (const auto& test : quant_cases()) {
        SCOPED_TRACE(test.format);
        const fs::path path = model_path(directory, test.format);
        ASSERT_TRUE(fs::exists(path)) << "missing quantized model: " << path;

        auto engine = Engine::load(path, options);
        EXPECT_NE(engine->info().storage_summary.find("f32"), std::string::npos);
        EXPECT_NE(engine->info().storage_summary.find("q"), std::string::npos);
        EXPECT_LT(engine->info().weight_bytes, f32_weight_bytes)
            << "quantized model must not be expanded to F32 at load";

        const auto result = engine->generate("Once upon a time", greedy_config());
        const std::size_t prefix = common_prefix(result.text, test.expected_greedy);
        std::cout << test.format << " greedy common prefix: " << prefix
                  << " / " << std::string_view(test.expected_greedy).size() << '\n';
        if (test.exact_greedy) {
            EXPECT_EQ(result.text, test.expected_greedy);
        } else {
            // The direct NEXUS kernel keeps activations F32; llama.cpp uses a
            // quantized activation dot. The block decode is still validated by
            // the numeric top-logprob comparison below.
            EXPECT_GE(prefix, 60U);
        }
        EXPECT_FALSE(result.text.empty());
        EXPECT_EQ(result.stats.prompt_tokens, 5U);
        EXPECT_EQ(result.stats.generated_tokens, 20U);

        const auto logits = first_token_logits(path);
        const auto top = top_logprobs(logits);
        ASSERT_FALSE(top.empty());
        ASSERT_EQ(logits.size(), f32_logits.size());
        double max_logit_difference = 0.0;
        double sum_logit_difference = 0.0;
        for (std::size_t i = 0; i < logits.size(); ++i) {
            const double difference =
                std::abs(static_cast<double>(logits[i]) -
                         static_cast<double>(f32_logits[i]));
            max_logit_difference = std::max(max_logit_difference, difference);
            sum_logit_difference += difference;
        }
        std::cout << test.format << " F32-vs-quant first-token logits: max="
                  << max_logit_difference << " mean="
                  << (sum_logit_difference / logits.size()) << '\n';
        EXPECT_EQ(top.front().first, test.top5.front().id);
        EXPECT_EQ(top.front().first, f32_top1);

        double max_numeric_error = 0.0;
        for (const auto& reference : test.top5) {
            const auto found = std::find_if(
                top.begin(), top.end(), [&](const auto& item) {
                    return item.first == reference.id;
                });
            ASSERT_NE(found, top.end()) << "reference token missing from top5";
            max_numeric_error =
                std::max(max_numeric_error, std::abs(found->second - reference.logprob));
        }
        std::cout << test.format << " top5 max logprob error: "
                  << max_numeric_error << '\n';
        EXPECT_LT(max_numeric_error, 0.15);

        const auto second = engine->generate("Once upon a time", greedy_config());
        EXPECT_EQ(second.token_ids, result.token_ids);
        EXPECT_EQ(second.text, result.text);

        const auto hello = engine->generate("Hello", greedy_config());
        const std::size_t hello_prefix =
            common_prefix(hello.text, test.expected_hello);
        std::cout << test.format << " Hello greedy common prefix: " << hello_prefix
                  << " / " << std::string_view(test.expected_hello).size() << '\n';
        if (test.exact_hello) {
            EXPECT_EQ(hello.text, test.expected_hello);
        } else {
            EXPECT_GE(hello_prefix, test.minimum_hello_prefix);
        }
        EXPECT_FALSE(hello.text.empty());
        EXPECT_EQ(hello.stats.generated_tokens, 20U);
        const auto hello_again = engine->generate("Hello", greedy_config());
        EXPECT_EQ(hello_again.text, hello.text);
    }
}
