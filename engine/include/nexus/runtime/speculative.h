#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace nexus::runtime {

// Greedy speculative decoding primitives.
//
// A draft model proposes `draft_tokens` next tokens. The target model
// verifies them in one batched forward over
// [last_committed_token, draft[0], ..., draft[k-1]], producing one logits
// row per input position. Row i is the target distribution for the token
// after input i, so row 0 judges draft[0], row 1 judges draft[1], and the
// final row (after draft[k-1]) yields a bonus token when every draft is
// accepted.
//
// Verification is exact for greedy decoding: the emitted sequence is the
// target model's own greedy sequence regardless of draft quality. A wrong
// draft only wastes the round. (Batched and single-token forwards can
// differ in floating-point summation order, so a near-tie argmax may in
// principle flip versus non-speculative decoding; that is a property of
// the batched kernel, not of this acceptance rule.)
//
// Non-greedy (temperature > 0) speculative sampling needs the draft and
// target distributions and a rejection rule; it is not implemented yet,
// and Engine rejects that combination instead of silently degrading.

struct SpeculativeVerification {
    // Tokens to emit, in order: the accepted draft prefix followed by one
    // target token (the correction at the first mismatch, or the bonus
    // token when all drafts matched). Always draft_accepted + 1 tokens.
    std::vector<std::int32_t> tokens;
    std::uint32_t draft_accepted = 0;
    bool all_accepted = false;
};

// Argmax with the same tie-breaking as the greedy Sampler (first maximum
// wins). Throws Error(invalid_argument) on empty or non-finite logits.
std::int32_t greedy_argmax(std::span<const float> logits);

// Verifies draft tokens against target logits rows. `target_logits` must
// hold draft_tokens.size() + 1 rows of `vocabulary_size` floats (see the
// layout above). Throws Error(invalid_argument) on shape mismatch.
SpeculativeVerification verify_greedy_draft(
    std::span<const std::int32_t> draft_tokens,
    std::span<const float> target_logits, std::uint32_t vocabulary_size);

} // namespace nexus::runtime
