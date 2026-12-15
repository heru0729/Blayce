#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace nexus::runtime {

enum class ChatTemplateKind {
    none = 0,
    mistral,
    chatml,
    llama3,
    gemma,
    phi3,
    deepseek,
};

std::string_view to_string(ChatTemplateKind kind) noexcept;

struct ChatTemplateInfo {
    ChatTemplateKind kind = ChatTemplateKind::none;
    std::string name = "Raw";
    bool detected = false;
};

// Detects a known template from the GGUF tokenizer.chat_template metadata.
// `metadata` may be empty; architecture/model-name heuristics are used only as
// a fallback. Unknown templates return kind=none, never a guessed template.
ChatTemplateInfo detect_chat_template(std::string_view metadata,
                                      std::string_view architecture,
                                      std::string_view model_name);

// Formats a single system+user turn using the selected template. `none` returns
// the raw user prompt (with an optional system prefix separated by a blank
// line). BOS/EOS tokens are not added here; the tokenizer/Engine handles BOS.
std::string format_chat_prompt(ChatTemplateKind kind,
                               std::string_view system_prompt,
                               std::string_view user_prompt);

enum class ChatRole {
    system,
    user,
    assistant,
};

struct ChatTurn {
    ChatRole role = ChatRole::user;
    std::string content;
};

// Formats a multi-turn conversation and, when add_generation_prompt is true,
// leaves the assistant prefix open for the next generated turn.
std::string format_chat_messages(ChatTemplateKind kind,
                                 const std::vector<ChatTurn>& turns,
                                 bool add_generation_prompt = true);

} // namespace nexus::runtime
