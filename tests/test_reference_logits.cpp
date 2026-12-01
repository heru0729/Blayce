#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/tokenizer.h"
#include "transformer/llama_model.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace nexus::runtime;
using namespace nexus::runtime::detail;

TEST(ReferenceLogitsTest, MatchesLlamaCppTopLogprobs)
{
    const char* model_path = std::getenv("NEXUS_TEST_MODEL");
    if (model_path == nullptr || *model_path == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_MODEL to run logits comparison";
    }

    auto source = GgufModel::open(model_path);
    auto tokenizer = create_tokenizer(*source);
    auto model = LlamaModel::load(source);
    CpuBackend backend(1);
    const auto ctx = backend.context();
    KVCache cache(model->config().layer_count, model->config().head_count_kv,
                  model->config().head_dim, model->config().context_length);
    auto workspace = model->allocate_workspace(
        MemoryPool::default_pool(), model->config().context_length);

    const auto tokens = tokenizer->encode(
        "Once upon a time", EncodeOptions{true, true});
    ASSERT_EQ(tokens, (std::vector<std::int32_t>{1, 403, 407, 261, 378}));
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        model->forward_token(tokens[i], static_cast<std::uint32_t>(i), cache,
                             workspace, ctx);
    }

    const auto& logits = workspace.logits;
    const auto* values = logits.f32_data();
    const auto count = logits.numel();

    float max_logit = -std::numeric_limits<float>::infinity();
    for (std::size_t i = 0; i < count; ++i) {
        max_logit = std::max(max_logit, values[i]);
    }
    double sum_exp = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        sum_exp += std::exp(static_cast<double>(values[i] - max_logit));
    }
    const double log_sum_exp = std::log(sum_exp);

    // Reference: llama.cpp b12859 llama-server /completion, prompt
    // "Once upon a time", BOS added, temperature 1, top_k 0, top_p 1,
    // n_probs 8, 1 thread.
    struct Reference {
        std::int32_t id;
        double logprob;
    };
    const Reference reference[] = {
        {432, -0.03174678981304169},
        {383, -3.5484018325805664},
        {322, -8.119852066040039},
        {353, -8.243416786193848},
        {323, -8.694901466369629},
        {298, -8.895803451538086},
        {387, -9.195646286010742},
        {426, -9.206506729125977},
    };

    EXPECT_EQ(static_cast<std::size_t>(std::max_element(
                  values, values + count) - values),
              432U);

    double max_error = 0.0;
    for (const auto& entry : reference) {
        ASSERT_GE(entry.id, 0);
        ASSERT_LT(static_cast<std::size_t>(entry.id), count);
        const double actual =
            static_cast<double>(values[entry.id] - max_logit) - log_sum_exp;
        const double error = std::abs(actual - entry.logprob);
        max_error = std::max(max_error, error);
        EXPECT_NEAR(actual, entry.logprob, 2.0e-3)
            << "token id " << entry.id << " max_error=" << max_error;
    }
    std::cout << "reference logprob max absolute error: " << max_error << '\n';
    EXPECT_LT(max_error, 2.0e-3);
}
