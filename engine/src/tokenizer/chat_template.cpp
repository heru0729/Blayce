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

} // namespace nexus::runtime
