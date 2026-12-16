#include "nexus/runtime/speculative.h"

#include "nexus/runtime/error.h"

#include <cmath>
#include <limits>
#include <string>

namespace nexus::runtime {

std::int32_t greedy_argmax(std::span<const float> logits)
{
    if (logits.empty()) {
        fail(ErrorCode::invalid_argument,
             "greedy_argmax received empty logits");
    }
    std::size_t best = 0;
    float best_value = -std::numeric_limits<float>::infinity();
    for (std::size_t i = 0; i < logits.size(); ++i) {
        const float value = logits[i];
        if (std::isnan(value) ||
            value == std::numeric_limits<float>::infinity()) {
            fail(ErrorCode::invalid_argument,
                 "logits contain NaN or positive infinity");
        }
        if (value > best_value) {
            best_value = value;
            best = i;
        }
    }
    if (!std::isfinite(best_value)) {
        fail(ErrorCode::invalid_argument,
             "logits contain no finite value");
    }
    return static_cast<std::int32_t>(best);
}

SpeculativeVerification verify_greedy_draft(
    std::span<const std::int32_t> draft_tokens,
    std::span<const float> target_logits, std::uint32_t vocabulary_size)
{
    if (vocabulary_size == 0) {
        fail(ErrorCode::invalid_argument,
             "speculative verification vocabulary must be > 0");
    }
    const std::size_t rows = draft_tokens.size() + 1;
    if (target_logits.size() != rows * vocabulary_size) {
        fail(ErrorCode::invalid_argument,
             "speculative verification expected " +
                 std::to_string(rows * vocabulary_size) + " logits (" +
                 std::to_string(rows) + " rows x " +
                 std::to_string(vocabulary_size) + "), got " +
                 std::to_string(target_logits.size()));
    }

    SpeculativeVerification result;
    result.tokens.reserve(rows);
    for (std::size_t i = 0; i < draft_tokens.size(); ++i) {
        const std::int32_t target_token = greedy_argmax(
            target_logits.subspan(i * vocabulary_size, vocabulary_size));
        if (target_token != draft_tokens[i]) {
            // First mismatch: emit the target's token instead of the
            // draft and stop; later drafts were conditioned on a token
            // that never happens.
            result.tokens.push_back(target_token);
            result.draft_accepted = static_cast<std::uint32_t>(i);
            result.all_accepted = false;
            return result;
        }
        result.tokens.push_back(draft_tokens[i]);
    }
    // Every draft matched; the last logits row is a free bonus token.
    result.tokens.push_back(greedy_argmax(target_logits.subspan(
        draft_tokens.size() * vocabulary_size, vocabulary_size)));
    result.draft_accepted =
        static_cast<std::uint32_t>(draft_tokens.size());
    result.all_accepted = true;
    return result;
}

} // namespace nexus::runtime
