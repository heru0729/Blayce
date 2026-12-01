#pragma once

#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace nexus::runtime {

struct SamplingParams {
    // 0 selects greedy decoding. Values > 0 apply temperature scaling.
    float temperature = 0.8F;
    // <= 0 disables top-k filtering.
    std::int32_t top_k = 40;
    // (0, 1]; 1 disables top-p filtering. Values outside the range are errors.
    float top_p = 0.95F;
    // 1.0 disables repetition penalty. Must be > 0.
    float repetition_penalty = 1.0F;
    // Number of most recent tokens considered by the repetition penalty.
    // 0 disables history-based penalty.
    std::int32_t repetition_last_n = 64;
    std::uint64_t seed = 0x4E4558554C4C4DULL;
};

// Validates parameters and throws Error(invalid_argument) on impossible values.
class Sampler {
public:
    explicit Sampler(SamplingParams params = {});

    const SamplingParams& params() const noexcept { return params_; }
    void set_params(SamplingParams params);
    void reseed(std::uint64_t seed);

    // Samples one token. `history` is typically prompt + generated tokens; only
    // the last repetition_last_n entries are considered. Throws on empty,
    // non-finite logits or a history token outside the logits range.
    std::int32_t sample(std::span<const float> logits,
                        std::span<const std::int32_t> history);

    // Draws one uniform in [0, 1) from the sampler RNG. GPU sampling uses this
    // so that the random stream is identical to the CPU sampler's: sample()
    // consumes exactly one uniform for non-greedy decoding.
    double next_uniform();

private:
    SamplingParams params_;
    std::mt19937_64 rng_;
};

// Exposed for diagnostics and deterministic tests: applies temperature,
// repetition penalty, top-k and top-p and returns a normalized probability
// vector. Not intended for per-token hot loops outside the Sampler.
std::vector<float> filter_logits(std::span<const float> logits,
                                 std::span<const std::int32_t> history,
                                 const SamplingParams& params);

} // namespace nexus::runtime
