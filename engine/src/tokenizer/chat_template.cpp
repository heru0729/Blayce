#include "nexus/runtime/chat_template.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace nexus::runtime {
namespace {

bool contains(std::string_view text, std::string_view needle)
{
    return text.find(needle) != std::string_view::npos;
}

std::string lower_ascii(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return value;
}

} // namespace

std::string_view to_string(ChatTemplateKind kind) noexcept
{
    switch (kind) {
    case ChatTemplateKind::none: return "none";
    case ChatTemplateKind::mistral: return "mistral";
    case ChatTemplateKind::chatml: return "chatml";
    case ChatTemplateKind::llama3: return "llama3";
    case ChatTemplateKind::gemma: return "gemma";
    case ChatTemplateKind::phi3: return "phi3";
    case ChatTemplateKind::deepseek: return "deepseek";
    }
    return "unknown";
}

ChatTemplateInfo detect_chat_template(std::string_view metadata,
                                      std::string_view architecture,
                                      std::string_view model_name)
{
    ChatTemplateInfo result;
    if (contains(metadata, "[INST]") || contains(metadata, "[/INST]")) {
        result.kind = ChatTemplateKind::mistral;
        result.name = "Mistral";
        result.detected = true;
        return result;
    }
    if (contains(metadata, "<｜User｜>") ||
        contains(metadata, "<｜Assistant｜>")) {
        result.kind = ChatTemplateKind::deepseek;
        result.name = "DeepSeek";
        result.detected = true;
        return result;
    }
    if (contains(metadata, "<|im_start|>")) {
        result.kind = ChatTemplateKind::chatml;
        result.name = "ChatML";
        result.detected = true;
        return result;
    }
    if (contains(metadata, "<|start_header_id|>")) {
        result.kind = ChatTemplateKind::llama3;
        result.name = "Llama 3";
        result.detected = true;
        return result;
    }
    if (contains(metadata, "<start_of_turn>")) {
        result.kind = ChatTemplateKind::gemma;
        result.name = "Gemma";
        result.detected = true;
        return result;
    }
    if (contains(metadata, "<|system|>") || contains(metadata, "<|user|>")) {
        result.kind = ChatTemplateKind::phi3;
        result.name = "Phi-3";
        result.detected = true;
        return result;
    }
    if (!metadata.empty()) {
        // The model declares a template that this build does not implement.
        result.name = "Custom (raw)";
        return result;
    }

    const std::string architecture_lower = lower_ascii(std::string(architecture));
    const std::string name_lower = lower_ascii(std::string(model_name));
    if (architecture_lower == "qwen2" || architecture_lower == "qwen") {
        result.kind = ChatTemplateKind::chatml;
        result.name = "ChatML (architecture default)";
        result.detected = true;
    } else if (architecture_lower == "gemma" ||
               architecture_lower == "gemma2") {
        result.kind = ChatTemplateKind::gemma;
        result.name = "Gemma (architecture default)";
        result.detected = true;
    } else if (architecture_lower == "phi3") {
        result.kind = ChatTemplateKind::phi3;
        result.name = "Phi-3 (architecture default)";
        result.detected = true;
    } else if (name_lower.find("llama-3") != std::string::npos ||
               name_lower.find("llama 3") != std::string::npos ||
               name_lower.find("llama3") != std::string::npos) {
        result.kind = ChatTemplateKind::llama3;
        result.name = "Llama 3 (name default)";
        result.detected = true;
    } else if (name_lower.find("mistral") != std::string::npos) {
        result.kind = ChatTemplateKind::mistral;
        result.name = "Mistral (name default)";
        result.detected = true;
    }
    return result;
}

std::string format_chat_prompt(ChatTemplateKind kind,
                               std::string_view system_prompt,
                               std::string_view user_prompt)
{
    const bool has_system = !system_prompt.empty();
    std::string result;
    switch (kind) {
    case ChatTemplateKind::mistral:
        result += "[INST] ";
        if (has_system) {
            result.append(system_prompt);
            result += "\n\n";
        }
        result.append(user_prompt);
        result += " [/INST]";
        return result;
    case ChatTemplateKind::chatml:
        if (has_system) {
            result += "<|im_start|>system\n";
            result.append(system_prompt);
            result += "<|im_end|>\n";
        }
        result += "<|im_start|>user\n";
        result.append(user_prompt);
        result += "<|im_end|>\n<|im_start|>assistant\n";
        return result;
    case ChatTemplateKind::llama3:
        if (has_system) {
            result += "<|start_header_id|>system<|end_header_id|>\n\n";
            result.append(system_prompt);
            result += "<|eot_id|>";
        }
        result += "<|start_header_id|>user<|end_header_id|>\n\n";
        result.append(user_prompt);
        result += "<|eot_id|><|start_header_id|>assistant<|end_header_id|>\n\n";
        return result;
    case ChatTemplateKind::gemma:
        result += "<start_of_turn>user\n";
        if (has_system) {
            result.append(system_prompt);
            result += "\n\n";
        }
        result.append(user_prompt);
        result += "<end_of_turn>\n<start_of_turn>model\n";
        return result;
    case ChatTemplateKind::phi3:
        if (has_system) {
            result += "<|system|>\n";
            result.append(system_prompt);
            result += "<|end|>\n";
        }
        result += "<|user|>\n";
        result.append(user_prompt);
        result += "<|end|>\n<|assistant|>\n";
        return result;
    case ChatTemplateKind::deepseek:
        // BOS is added by the tokenizer/Engine, not spelled out here.
        if (has_system) {
            result.append(system_prompt);
        }
        result += "<｜User｜>";
        result.append(user_prompt);
        result += "<｜Assistant｜><think>\n";
        return result;
    case ChatTemplateKind::none:
        break;
    }
    if (has_system) {
        result.append(system_prompt);
        result += "\n\n";
    }
    result.append(user_prompt);
    return result;
}

std::string format_chat_messages(ChatTemplateKind kind,
                                 const std::vector<ChatTurn>& turns,
                                 bool add_generation_prompt)
{
    if (turns.empty()) {
        return {};
    }
    if (turns.size() == 2 && turns[0].role == ChatRole::system &&
        turns[1].role == ChatRole::user) {
        return format_chat_prompt(kind, turns[0].content, turns[1].content);
    }

    const auto is_system = [](const ChatTurn& turn) {
        return turn.role == ChatRole::system;
    };
    const auto is_user = [](const ChatTurn& turn) {
        return turn.role == ChatRole::user;
    };
    const auto is_assistant = [](const ChatTurn& turn) {
        return turn.role == ChatRole::assistant;
    };
    std::string system;
    for (const ChatTurn& turn : turns) {
        if (is_system(turn)) {
            if (!system.empty()) {
                system += "\n\n";
            }
            system += turn.content;
        }
    }
    const auto last_role = turns.back().role;

    std::string result;
    switch (kind) {
    case ChatTemplateKind::mistral: {
        bool first_instruction = true;
        for (const ChatTurn& turn : turns) {
            if (is_system(turn)) {
                continue;
            }
            if (is_user(turn)) {
                result += "[INST] ";
                if (first_instruction && !system.empty()) {
                    result += system;
                    result += "\n\n";
                }
                result += turn.content;
                result += " [/INST]";
                first_instruction = false;
            } else if (is_assistant(turn)) {
                result += " ";
                result += turn.content;
                result += "</s>";
            }
        }
        break;
    }
    case ChatTemplateKind::chatml: {
        if (!system.empty()) {
            result += "<|im_start|>system\n";
            result += system;
            result += "<|im_end|>\n";
        }
        for (const ChatTurn& turn : turns) {
            if (is_user(turn)) {
                result += "<|im_start|>user\n";
                result += turn.content;
                result += "<|im_end|>\n";
            } else if (is_assistant(turn)) {
                result += "<|im_start|>assistant\n";
                result += turn.content;
                result += "<|im_end|>\n";
            }
        }
        break;
    }
    case ChatTemplateKind::llama3: {
        if (!system.empty()) {
            result += "<|start_header_id|>system<|end_header_id|>\n\n";
            result += system;
            result += "<|eot_id|>";
        }
        for (const ChatTurn& turn : turns) {
            if (is_user(turn)) {
                result += "<|start_header_id|>user<|end_header_id|>\n\n";
                result += turn.content;
                result += "<|eot_id|>";
            } else if (is_assistant(turn)) {
                result += "<|start_header_id|>assistant<|end_header_id|>\n\n";
                result += turn.content;
                result += "<|eot_id|>";
            }
        }
        break;
    }
    case ChatTemplateKind::gemma: {
        bool first_user = true;
        for (const ChatTurn& turn : turns) {
            if (is_system(turn)) {
                continue;
            }
            if (is_user(turn)) {
                result += "<start_of_turn>user\n";
                if (first_user && !system.empty()) {
                    result += system;
                    result += "\n\n";
                }
                result += turn.content;
                result += "<end_of_turn>\n";
                first_user = false;
            } else if (is_assistant(turn)) {
                result += "<start_of_turn>model\n";
                result += turn.content;
                result += "<end_of_turn>\n";
            }
        }
        break;
    }
    case ChatTemplateKind::phi3: {
        if (!system.empty()) {
            result += "<|system|>\n";
            result += system;
            result += "<|end|>\n";
        }
        for (const ChatTurn& turn : turns) {
            if (is_user(turn)) {
                result += "<|user|>\n";
                result += turn.content;
                result += "<|end|>\n";
            } else if (is_assistant(turn)) {
                result += "<|assistant|>\n";
                result += turn.content;
                result += "<|end|>\n";
            }
        }
        break;
    }
    case ChatTemplateKind::deepseek: {
        if (!system.empty()) {
            result += system;
        }
        for (const ChatTurn& turn : turns) {
            if (is_user(turn)) {
                result += "<｜User｜>";
                result += turn.content;
            } else if (is_assistant(turn)) {
                // The reference template keeps only the part after
                // </think> for past assistant turns.
                std::string_view content = turn.content;
                const std::size_t think_end = content.rfind("</think>");
                if (think_end != std::string_view::npos) {
                    content = content.substr(think_end + 8);
                }
                result += "<｜Assistant｜>";
                result.append(content);
                result += "<｜end▁of▁sentence｜>";
            }
        }
        break;
    }
    case ChatTemplateKind::none: {
        if (!system.empty()) {
            result += system;
            result += "\n\n";
        }
        for (const ChatTurn& turn : turns) {
            if (is_user(turn)) {
                result += "User: ";
                result += turn.content;
                result += "\n";
            } else if (is_assistant(turn)) {
                result += "Assistant: ";
                result += turn.content;
                result += "\n";
            }
        }
        break;
    }
    }

    if (add_generation_prompt) {
        switch (kind) {
        case ChatTemplateKind::chatml:
            if (last_role != ChatRole::assistant) {
                result += "<|im_start|>assistant\n";
            }
            break;
        case ChatTemplateKind::llama3:
            if (last_role != ChatRole::assistant) {
                result +=
                    "<|start_header_id|>assistant<|end_header_id|>\n\n";
            }
            break;
        case ChatTemplateKind::gemma:
            if (last_role != ChatRole::assistant) {
                result += "<start_of_turn>model\n";
            }
            break;
        case ChatTemplateKind::phi3:
            if (last_role != ChatRole::assistant) {
                result += "<|assistant|>\n";
            }
            break;
        case ChatTemplateKind::deepseek:
            if (last_role != ChatRole::assistant) {
                result += "<｜Assistant｜><think>\n";
            }
            break;
        case ChatTemplateKind::none:
            if (last_role != ChatRole::assistant) {
                result += "Assistant:";
            }
            break;
        case ChatTemplateKind::mistral:
            break;
        }
    }
    return result;
}

} // namespace nexus::runtime
