#include "nexus/shared/context.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace nexus::shared {
namespace {

std::string lower_ascii(std::string_view text)
{
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return result;
}

std::string collapse_whitespace(std::string_view text, std::size_t limit)
{
    std::string result;
    bool space = false;
    for (const char character : text) {
        const unsigned char value = static_cast<unsigned char>(character);
        if (std::isspace(value) != 0) {
            space = true;
            continue;
        }
        if (space && !result.empty()) {
            result.push_back(' ');
        }
        space = false;
        result.push_back(character);
        if (result.size() >= limit) {
            result += "...";
            break;
        }
    }
    return result;
}

bool contains_any(const std::string& lowered,
                  std::initializer_list<std::string_view> needles)
{
    for (const auto needle : needles) {
        if (lowered.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool is_important(std::string_view text)
{
    const std::string lowered = lower_ascii(text);
    return contains_any(lowered,
                        {"must", "should", "need", "requirement", "constraint",
                         "important", "decide", "decision", "todo", "next",
                         "fix", "error", "do not", "don't", "never", "always",
                         "project", "must not", "重要", "決定", "制約", "要件",
                         "次", "修正", "禁止", "必ず", "してはいけない"});
}

std::string truncate_to_tokens(std::string text,
                               std::uint32_t budget,
                               const TokenCounter& counter)
{
    if (budget == 0) {
        return {};
    }
    while (!text.empty() && counter(text) > budget) {
        const std::size_t next = text.size() > 32 ? text.size() * 9 / 10 : 0;
        text.resize(next);
    }
    if (text.size() < 4) {
        return {};
    }
    return text;
}

std::string build_summary(const std::string& existing_summary,
                          const std::vector<ContextMessage>& removed,
                          std::uint32_t budget,
                          const TokenCounter& counter)
{
    if (budget == 0) {
        return {};
    }
    std::vector<std::string> bullets;
    if (!existing_summary.empty()) {
        bullets.push_back("- Earlier summary: " + existing_summary);
    }
    std::size_t first_user = removed.size();
    std::size_t last_user = removed.size();
    for (std::size_t index = 0; index < removed.size(); ++index) {
        if (removed[index].role == "user") {
            if (first_user == removed.size()) {
                first_user = index;
            }
            last_user = index;
        }
    }
    for (std::size_t index = 0; index < removed.size(); ++index) {
        const auto& message = removed[index];
        const bool first = index == first_user;
        const bool last = index == last_user;
        const bool important = is_important(message.text);
        if (!first && !last && !important) {
            continue;
        }
        const std::string excerpt =
            collapse_whitespace(message.text, important ? 320 : 180);
        if (excerpt.empty()) {
            continue;
        }
        bullets.push_back("- [" + message.role + "] " + excerpt);
        if (bullets.size() >= 10) {
            break;
        }
    }
    std::string summary =
        "[Extractive conversation summary; original turns remain in the saved "
        "history]";
    for (const auto& bullet : bullets) {
        const std::string candidate = summary + "\n" + bullet;
        if (counter(candidate) > budget) {
            break;
        }
        summary = candidate;
    }
    if (counter(summary) > budget) {
        summary = truncate_to_tokens(std::move(summary), budget, counter);
    }
    return summary;
}

std::uint32_t joined_tokens(const std::string& system_prompt,
                            const std::string& summary,
                            const std::vector<ContextMessage>& messages,
                            const TokenCounter& counter)
{
    std::uint64_t total = counter(system_prompt);
    total += counter(summary);
    for (const auto& message : messages) {
        total += counter(message.text) + 4U; // role/template overhead
    }
    return static_cast<std::uint32_t>(
        std::min<std::uint64_t>(total, 0xFFFFFFFFULL));
}

ContextPolicy sanitize(ContextPolicy policy)
{
    const auto clamp = [](double value, double fallback) {
        if (!(value > 0.0) || value > 1.0) {
            return fallback;
        }
        return value;
    };
    policy.warning = clamp(policy.warning, 0.60);
    policy.prepare = clamp(policy.prepare, 0.75);
    policy.compress = clamp(policy.compress, 0.85);
    policy.rebuild = clamp(policy.rebuild, 0.95);
    if (policy.prepare < policy.warning) {
        policy.prepare = policy.warning;
    }
    if (policy.compress < policy.prepare) {
        policy.compress = policy.prepare;
    }
    if (policy.rebuild < policy.compress) {
        policy.rebuild = policy.compress;
    }
    policy.recent_budget = clamp(policy.recent_budget, 0.60);
    policy.summary_budget = clamp(policy.summary_budget, 0.20);
    policy.target_ratio = clamp(policy.target_ratio, 0.80);
    if (policy.target_ratio < 0.10) {
        policy.target_ratio = 0.10;
    }
    return policy;
}

} // namespace

std::string_view to_string(ContextAction action) noexcept
{
    switch (action) {
    case ContextAction::none: return "none";
    case ContextAction::warning: return "warning";
    case ContextAction::prepare: return "prepare";
    case ContextAction::compress: return "compress";
    case ContextAction::rebuild: return "rebuild";
    }
    return "none";
}

bool context_fits_without_warning(std::uint32_t used,
                                  std::uint32_t maximum,
                                  const ContextPolicy& policy)
{
    if (maximum == 0) {
        return false;
    }
    const ContextPolicy clean = sanitize(policy);
    return static_cast<double>(used) <
           static_cast<double>(maximum) * clean.warning;
}

ContextPlan plan_context(std::string system_prompt,
                         std::string existing_summary,
                         const std::vector<ContextMessage>& history,
                         std::uint32_t max_tokens,
                         const TokenCounter& count_tokens,
                         std::uint32_t reserve_tokens,
                         const ContextPolicy& policy_in)
{
    ContextPlan plan;
    plan.system_prompt = std::move(system_prompt);
    plan.existing_summary = std::move(existing_summary);
    plan.max_tokens = max_tokens;
    plan.messages = history;
    if (max_tokens == 0 || !count_tokens) {
        plan.original_tokens = 0;
        plan.planned_tokens = 0;
        return plan;
    }

    const ContextPolicy policy = sanitize(policy_in);
    const std::uint32_t budget =
        reserve_tokens < max_tokens ? max_tokens - reserve_tokens : 0;
    plan.budget_tokens = budget;
    plan.original_tokens =
        joined_tokens(plan.system_prompt, plan.existing_summary, history,
                      count_tokens);
    plan.planned_tokens = plan.original_tokens;
    if (budget == 0) {
        plan.fits = false;
        return plan;
    }
    const double ratio =
        static_cast<double>(plan.original_tokens) / budget;
    if (ratio < policy.warning) {
        plan.fits = plan.original_tokens <= budget;
        return plan;
    }
    if (ratio < policy.prepare) {
        plan.action = ContextAction::warning;
        plan.fits = plan.original_tokens <= budget;
        return plan;
    }
    if (ratio < policy.compress && plan.original_tokens <= budget) {
        plan.action = ContextAction::prepare;
        return plan;
    }

    // Keep a contiguous newest window, then summarize the removed prefix.
    const std::uint32_t recent_limit = std::max<std::uint32_t>(
        1, static_cast<std::uint32_t>(budget * policy.recent_budget));
    std::size_t keep_from = history.size();
    std::uint32_t recent_tokens = 0;
    if (!history.empty()) {
        keep_from = history.size() - 1;
        recent_tokens = count_tokens(history.back().text) + 4U;
        while (keep_from > 0) {
            const auto& candidate = history[keep_from - 1];
            const std::uint32_t cost = count_tokens(candidate.text) + 4U;
            if (recent_tokens + cost > recent_limit) {
                break;
            }
            recent_tokens += cost;
            --keep_from;
        }
    }
    std::vector<ContextMessage> removed(history.begin(),
                                        history.begin() +
                                            static_cast<std::ptrdiff_t>(
                                                keep_from));
    plan.messages.assign(
        history.begin() + static_cast<std::ptrdiff_t>(keep_from),
        history.end());
    plan.removed_messages = removed.size();

    const std::uint32_t summary_budget = std::max<std::uint32_t>(
        32, static_cast<std::uint32_t>(budget * policy.summary_budget));
    plan.summary = build_summary(plan.existing_summary, removed,
                                 summary_budget, count_tokens);
    plan.used_extractive_summary = !plan.summary.empty();

    plan.planned_tokens =
        joined_tokens(plan.system_prompt, plan.summary, plan.messages,
                      count_tokens);
    const std::uint32_t target = std::max<std::uint32_t>(
        1, static_cast<std::uint32_t>(budget * policy.target_ratio));
    const auto trim_to = [&](std::uint32_t limit) {
        if (plan.planned_tokens <= limit) {
            return;
        }
        const std::uint32_t reserved =
            joined_tokens(plan.system_prompt, {}, plan.messages, count_tokens);
        const std::uint32_t available =
            reserved < limit ? limit - reserved : 0;
        plan.summary =
            truncate_to_tokens(std::move(plan.summary), available, count_tokens);
        plan.planned_tokens =
            joined_tokens(plan.system_prompt, plan.summary, plan.messages,
                          count_tokens);
        while (plan.planned_tokens > limit && plan.messages.size() > 1) {
            plan.messages.erase(plan.messages.begin());
            ++plan.removed_messages;
            plan.planned_tokens =
                joined_tokens(plan.system_prompt, plan.summary, plan.messages,
                              count_tokens);
        }
    };
    // First reach the configurable post-compression target, then enforce the
    // hard budget. The newest message is never removed here; if it alone does
    // not fit, the plan reports fits=false and the caller refuses.
    trim_to(target);
    if (plan.planned_tokens > budget) {
        plan.summary.clear();
        plan.used_extractive_summary = false;
        plan.planned_tokens =
            joined_tokens(plan.system_prompt, plan.summary, plan.messages,
                          count_tokens);
        while (plan.planned_tokens > budget && plan.messages.size() > 1) {
            plan.messages.erase(plan.messages.begin());
            ++plan.removed_messages;
            plan.planned_tokens =
                joined_tokens(plan.system_prompt, plan.summary, plan.messages,
                              count_tokens);
        }
    }
    plan.fits = plan.planned_tokens <= budget;
    if (ratio >= policy.rebuild || !plan.fits) {
        plan.action = ContextAction::rebuild;
    } else {
        plan.action = ContextAction::compress;
    }
    return plan;
}

} // namespace nexus::shared
