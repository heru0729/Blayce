#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::shared {

struct ContextMessage {
    // "user" or "assistant"; other roles are preserved as-is by callers.
    std::string role;
    std::string text;

    bool operator==(const ContextMessage&) const = default;
};

// Ratios of the model context window. They are not token counts.
struct ContextPolicy {
    double warning = 0.60;
    double prepare = 0.75;
    double compress = 0.85;
    double rebuild = 0.95;
    // Fraction of the window reserved for recent verbatim turns and summary.
    double recent_budget = 0.60;
    double summary_budget = 0.20;
    // Post-compression target as a fraction of the usable budget. The
    // remainder is headroom for the next user input and sampling overhead.
    double target_ratio = 0.80;
};

enum class ContextAction {
    none,
    warning,
    prepare,
    compress,
    rebuild,
};

std::string_view to_string(ContextAction action) noexcept;

struct ContextPlan {
    std::string system_prompt;
    std::string existing_summary;
    std::string summary;
    std::vector<ContextMessage> messages; // selected verbatim turns
    std::uint32_t original_tokens = 0;
    std::uint32_t planned_tokens = 0;
    std::uint32_t max_tokens = 0;
    // max_tokens minus the caller's generation/current-message reserve.
    std::uint32_t budget_tokens = 0;
    std::size_t removed_messages = 0;
    ContextAction action = ContextAction::none;
    bool used_extractive_summary = false;
    // False when the protected system prompt or a single message cannot fit
    // even after compression. The caller must not send the request.
    bool fits = true;
};

// A caller-supplied exact tokenizer. The shared library does not guess token
// counts; tests can inject a word counter and clients pass the Runtime
// tokenizer.
using TokenCounter = std::function<std::uint32_t(std::string_view)>;

// Plans the prompt without mutating the full history. The original messages
// remain available to the caller for persistence/display. Compression is
// extractive and deterministic: it keeps explicit constraints, decisions, and
// the newest turns, and never invents facts. A model-generated summary is not
// implemented here.
ContextPlan plan_context(std::string system_prompt,
                         std::string existing_summary,
                         const std::vector<ContextMessage>& history,
                         std::uint32_t max_tokens,
                         const TokenCounter& count_tokens,
                         std::uint32_t reserve_tokens = 0,
                         const ContextPolicy& policy = {});

// Conservative preflight: true when the full prompt should complete without
// crossing the policy warning threshold. Returns false when max is 0/unknown.
bool context_fits_without_warning(std::uint32_t used,
                                  std::uint32_t maximum,
                                  const ContextPolicy& policy = {});

} // namespace nexus::shared
