#include "llama_test_model.hpp"

#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "transformer/llama_model.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace nexus::runtime;
using namespace nexus::runtime::detail;
using namespace nexus_test;

namespace {

using Vec = std::vector<double>;

Vec rms_norm(const Vec& x, const Tensor& weight, double epsilon)
{
    double squares = 0.0;
    for (const double value : x) {
        squares += value * value;
    }
    const double scale =
        1.0 / std::sqrt(squares / static_cast<double>(x.size()) + epsilon);
    if (weight.numel() != x.size()) {
        throw std::runtime_error("reference RMSNorm weight size mismatch");
    }
    const float* weights = weight.f32_data();
    Vec result(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        result[i] = x[i] * scale * weights[i];
    }
    return result;
}

Vec matvec(const Vec& x, const Tensor& weights)
{
    if (weights.shape().rank() != 2) {
        throw std::runtime_error("reference matvec requires a rank-2 tensor");
    }
    const auto rows = static_cast<std::size_t>(weights.dim(0));
    const auto cols = static_cast<std::size_t>(weights.dim(1));
    if (cols != x.size()) {
        throw std::runtime_error("reference matvec inner dimension mismatch");
    }
    const float* data = weights.f32_data();
    Vec result(rows, 0.0);
    for (std::size_t row = 0; row < rows; ++row) {
        double sum = 0.0;
        for (std::size_t col = 0; col < cols; ++col) {
            sum += x[col] * data[row * cols + col];
        }
        result[row] = sum;
    }
    return result;
}

void rope(Vec& values, std::uint32_t heads, std::uint32_t head_dim,
          std::uint32_t rope_dim, std::uint32_t position, double freq_base)
{
    const double theta_scale =
        std::pow(freq_base, -2.0 / static_cast<double>(rope_dim));
    for (std::uint32_t head = 0; head < heads; ++head) {
        double theta = position;
        const std::size_t base = static_cast<std::size_t>(head) * head_dim;
        for (std::uint32_t i = 0; i < rope_dim; i += 2) {
            const double c = std::cos(theta);
            const double s = std::sin(theta);
            const double x0 = values[base + i];
            const double x1 = values[base + i + 1];
            values[base + i] = x0 * c - x1 * s;
            values[base + i + 1] = x0 * s + x1 * c;
            theta *= theta_scale;
        }
    }
}

std::vector<float> reference_logits(const LlamaWeights& weights,
                                    const LlamaConfig& config,
                                    const std::vector<std::int32_t>& tokens)
{
    const auto hidden = static_cast<std::size_t>(config.embedding_length);
    const auto kv_dim = static_cast<std::size_t>(config.head_count_kv) *
                        config.head_dim;
    const auto group = config.head_count / config.head_count_kv;

    std::vector<std::vector<Vec>> keys(config.layer_count);
    std::vector<std::vector<Vec>> values(config.layer_count);
    Vec x;

    for (std::size_t position = 0; position < tokens.size(); ++position) {
        const auto token = static_cast<std::size_t>(tokens[position]);
        const float* embedding = weights.token_embd.f32_data();
        x.assign(embedding + token * hidden, embedding + (token + 1) * hidden);

        for (std::uint32_t layer = 0; layer < config.layer_count; ++layer) {
            const auto& layer_weights = weights.layers[layer];
            const Vec h = rms_norm(x, layer_weights.attn_norm, config.rms_epsilon);
            Vec q = matvec(h, layer_weights.attn_q);
            Vec k = matvec(h, layer_weights.attn_k);
            Vec v = matvec(h, layer_weights.attn_v);
            rope(q, config.head_count, config.head_dim,
                 config.rope_dimension_count, static_cast<std::uint32_t>(position),
                 config.rope_freq_base);
            rope(k, config.head_count_kv, config.head_dim,
                 config.rope_dimension_count, static_cast<std::uint32_t>(position),
                 config.rope_freq_base);
            EXPECT_EQ(k.size(), kv_dim);
            keys[layer].push_back(k);
            values[layer].push_back(v);

            Vec attention(hidden, 0.0);
            const double scale = 1.0 / std::sqrt(static_cast<double>(config.head_dim));
            for (std::uint32_t head = 0; head < config.head_count; ++head) {
                const std::uint32_t kv_head = head / group;
                const std::size_t q_base =
                    static_cast<std::size_t>(head) * config.head_dim;
                const std::size_t kv_base =
                    static_cast<std::size_t>(kv_head) * config.head_dim;

                std::vector<double> scores(position + 1);
                double max_score = -1.0e300;
                for (std::size_t p = 0; p <= position; ++p) {
                    double sum = 0.0;
                    for (std::uint32_t d = 0; d < config.head_dim; ++d) {
                        sum += q[q_base + d] * keys[layer][p][kv_base + d];
                    }
                    scores[p] = sum * scale;
                    max_score = std::max(max_score, scores[p]);
                }
                double denominator = 0.0;
                for (auto& score : scores) {
                    score = std::exp(score - max_score);
                    denominator += score;
                }
                for (std::size_t p = 0; p <= position; ++p) {
                    const double weight = scores[p] / denominator;
                    for (std::uint32_t d = 0; d < config.head_dim; ++d) {
                        attention[q_base + d] +=
                            weight * values[layer][p][kv_base + d];
                    }
                }
            }
            const Vec projected = matvec(attention, layer_weights.attn_output);
            for (std::size_t i = 0; i < hidden; ++i) {
                x[i] += projected[i];
            }

            const Vec ffn_input =
                rms_norm(x, layer_weights.ffn_norm, config.rms_epsilon);
            Vec gate = matvec(ffn_input, layer_weights.ffn_gate);
            const Vec up = matvec(ffn_input, layer_weights.ffn_up);
            for (std::size_t i = 0; i < gate.size(); ++i) {
                gate[i] = (gate[i] / (1.0 + std::exp(-gate[i]))) * up[i];
            }
            const Vec down = matvec(gate, layer_weights.ffn_down);
            for (std::size_t i = 0; i < hidden; ++i) {
                x[i] += down[i];
            }
        }
    }

    const Vec final_hidden =
        rms_norm(x, weights.output_norm, config.rms_epsilon);
    const Vec logits = matvec(final_hidden, weights.output);
    std::vector<float> result(logits.size());
    for (std::size_t i = 0; i < logits.size(); ++i) {
        result[i] = static_cast<float>(logits[i]);
    }
    return result;
}

} // namespace

TEST(LlamaLayerTest, MatchesIndependentReferenceForward)
{
    TempModelFile file;
    file.write(build_tiny_llama(0, true, 20261130));

    auto source = GgufModel::open(file.path());
    auto model = LlamaModel::load(source);
    ASSERT_NE(model, nullptr);
    EXPECT_EQ(model->config().layer_count, 1U);

    CpuBackend backend(1);
    const auto ctx = backend.context();
    KVCache cache(model->config().layer_count, model->config().head_count_kv,
                  model->config().head_dim, model->config().context_length);
    auto workspace = model->allocate_workspace(
        MemoryPool::default_pool(), model->config().context_length);

    const std::vector<std::int32_t> tokens{1, 3};
    for (std::size_t position = 0; position < tokens.size(); ++position) {
        model->forward_token(tokens[position], static_cast<std::uint32_t>(position),
                             cache, workspace, ctx);
    }

    const auto expected = reference_logits(model->weights(), model->config(), tokens);
    ASSERT_EQ(workspace.logits.numel(), expected.size());
    double max_error = 0.0;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        max_error = std::max(
            max_error,
            std::abs(static_cast<double>(workspace.logits.f32_data()[i]) - expected[i]));
    }
    EXPECT_LT(max_error, 2.0e-4) << "max logits error " << max_error;
    EXPECT_EQ(cache.length(), static_cast<std::uint32_t>(tokens.size()));
}
