#include "nexus/runtime/sampling.h"

#include "nexus/runtime/error.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace nexus::runtime {
namespace {

void validate_params(const SamplingParams& params)
{
    if (!std::isfinite(params.temperature) || params.temperature < 0.0F) {
        fail(ErrorCode::invalid_argument,
             "temperature must be finite and >= 0 (0 = greedy)");
    }
    if (params.top_k < 0) {
        fail(ErrorCode::invalid_argument, "top_k must be >= 0 (0 = disabled)");
    }
    if (!std::isfinite(params.top_p) || params.top_p <= 0.0F || params.top_p > 1.0F) {
        fail(ErrorCode::invalid_argument, "top_p must be in (0, 1]");
    }
    if (!std::isfinite(params.repetition_penalty) ||
        params.repetition_penalty <= 0.0F) {
        fail(ErrorCode::invalid_argument, "repetition_penalty must be finite and > 0");
    }
    if (params.repetition_last_n < 0) {
        fail(ErrorCode::invalid_argument, "repetition_last_n must be >= 0");
    }
}

std::vector<float> apply_repetition(std::span<const float> logits,
                                    std::span<const std::int32_t> history,
                                    const SamplingParams& params)
{
    std::vector<float> adjusted(logits.begin(), logits.end());
    if (params.repetition_penalty == 1.0F || params.repetition_last_n == 0 ||
        history.empty()) {
        return adjusted;
    }

    const std::size_t window = std::min<std::size_t>(
        history.size(), static_cast<std::size_t>(params.repetition_last_n));
    std::unordered_set<std::int32_t> seen;
    seen.reserve(window);
    for (std::size_t i = history.size() - window; i < history.size(); ++i) {
        const auto token = history[i];
        if (token < 0 || static_cast<std::size_t>(token) >= adjusted.size()) {
            fail(ErrorCode::invalid_argument,
                 "history token id " + std::to_string(token) +
                     " is outside the logits range");
        }
        if (!seen.insert(token).second) {
            continue;
        }
        float& value = adjusted[static_cast<std::size_t>(token)];
        if (value > 0.0F) {
            value /= params.repetition_penalty;
        } else if (value < 0.0F) {
            value *= params.repetition_penalty;
        }
    }
    return adjusted;
}

std::vector<float> softmax(std::span<const float> logits)
{
    const auto max_it = std::max_element(logits.begin(), logits.end());
    if (max_it == logits.end() || !std::isfinite(*max_it)) {
        fail(ErrorCode::invalid_argument,
             "logits must contain at least one finite value");
    }
    const float max_value = *max_it;

    std::vector<double> exponentials(logits.size(), 0.0);
    double sum = 0.0;
    for (std::size_t i = 0; i < logits.size(); ++i) {
        if (logits[i] == -std::numeric_limits<float>::infinity()) {
            continue;
        }
        exponentials[i] = std::exp(static_cast<double>(logits[i] - max_value));
        sum += exponentials[i];
    }
    if (!std::isfinite(sum) || sum <= 0.0) {
        fail(ErrorCode::invalid_argument, "softmax normalization failed");
    }
    std::vector<float> probabilities(logits.size(), 0.0F);
    for (std::size_t i = 0; i < logits.size(); ++i) {
        probabilities[i] = static_cast<float>(exponentials[i] / sum);
    }
    return probabilities;
}

void validate_logits(std::span<const float> logits)
{
    if (logits.empty()) {
        fail(ErrorCode::invalid_argument, "cannot sample from an empty logits vector");
    }
    bool finite = false;
    for (const float value : logits) {
        if (std::isnan(value) ||
            value == std::numeric_limits<float>::infinity()) {
            fail(ErrorCode::invalid_argument,
                 "logits contain NaN or positive infinity");
        }
        finite = finite || std::isfinite(value);
    }
    if (!finite) {
        fail(ErrorCode::invalid_argument, "logits contain no finite value");
    }
}

} // namespace

std::vector<float> filter_logits(std::span<const float> logits,
                                 std::span<const std::int32_t> history,
                                 const SamplingParams& params)
{
    validate_params(params);
    validate_logits(logits);
    for (const auto token : history) {
        if (token < 0 || static_cast<std::size_t>(token) >= logits.size()) {
            fail(ErrorCode::invalid_argument,
                 "history token id " + std::to_string(token) +
                     " is outside the logits range");
        }
    }

    std::vector<float> adjusted = apply_repetition(logits, history, params);
    std::vector<float> probabilities;
    std::vector<std::pair<float, std::int32_t>> ranked;

    if (params.temperature <= 0.0F) {
        probabilities.assign(logits.size(), 0.0F);
        std::size_t best = 0;
        float best_value = -std::numeric_limits<float>::infinity();
        for (std::size_t i = 0; i < adjusted.size(); ++i) {
            if (adjusted[i] > best_value) {
                best_value = adjusted[i];
                best = i;
            }
        }
        probabilities[best] = 1.0F;
        return probabilities;
    }

    for (auto& value : adjusted) {
        value /= params.temperature;
    }
    probabilities = softmax(adjusted);
    ranked.resize(probabilities.size());
    for (std::size_t i = 0; i < probabilities.size(); ++i) {
        ranked[i] = {probabilities[i], static_cast<std::int32_t>(i)};
    }

    std::size_t keep = ranked.size();
    if (params.top_k > 0 &&
        static_cast<std::size_t>(params.top_k) < ranked.size()) {
        keep = static_cast<std::size_t>(params.top_k);
        std::partial_sort(
            ranked.begin(), ranked.begin() + static_cast<std::ptrdiff_t>(keep),
            ranked.end(), [](const auto& left, const auto& right) {
                if (left.first != right.first) {
                    return left.first > right.first;
                }
                return left.second < right.second;
            });
        ranked.resize(keep);
    } else {
        std::sort(ranked.begin(), ranked.end(),
                  [](const auto& left, const auto& right) {
                      if (left.first != right.first) {
                          return left.first > right.first;
                      }
                      return left.second < right.second;
                  });
    }

    if (params.top_p < 1.0F) {
        double cumulative = 0.0;
        std::size_t keep_p = 0;
        for (; keep_p < ranked.size(); ++keep_p) {
            cumulative += ranked[keep_p].first;
            if (cumulative >= static_cast<double>(params.top_p)) {
                ++keep_p;
                break;
            }
        }
        if (keep_p == 0) {
            keep_p = 1;
        }
        ranked.resize(keep_p);
    }

    std::fill(probabilities.begin(), probabilities.end(), 0.0F);
    double total = 0.0;
    for (const auto& entry : ranked) {
        total += entry.first;
    }
    if (!std::isfinite(total) || total <= 0.0) {
        fail(ErrorCode::invalid_argument,
             "top-k/top-p filtering produced an invalid distribution");
    }
    for (const auto& entry : ranked) {
        probabilities[static_cast<std::size_t>(entry.second)] =
            static_cast<float>(entry.first / total);
    }
    return probabilities;
}

Sampler::Sampler(SamplingParams params)
    : params_(params)
    , rng_(params.seed)
{
    validate_params(params_);
}

void Sampler::set_params(SamplingParams params)
{
    validate_params(params);
    params_ = params;
    rng_.seed(params_.seed);
}

void Sampler::reseed(std::uint64_t seed)
{
    params_.seed = seed;
    rng_.seed(seed);
}

double Sampler::next_uniform()
{
    std::uniform_real_distribution<double> distribution(0.0, 1.0);
    return distribution(rng_);
}

std::int32_t Sampler::sample(std::span<const float> logits,
                             std::span<const std::int32_t> history)
{
    const std::vector<float> probabilities = filter_logits(logits, history, params_);
    if (params_.temperature <= 0.0F) {
        return static_cast<std::int32_t>(
            std::max_element(probabilities.begin(), probabilities.end()) -
            probabilities.begin());
    }

    const double target = next_uniform();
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
    fail(ErrorCode::internal, "sampler found no positive probability");
}

} // namespace nexus::runtime
