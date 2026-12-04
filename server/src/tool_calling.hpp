#pragma once

#include "json.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::server {

struct ToolDefinition {
    std::string name;
    std::string description;
    JsonValue parameters;
};

enum class ToolChoiceMode {
    automatic,
    none,
    required,
};

struct ToolSelection {
    ToolChoiceMode mode = ToolChoiceMode::automatic;
    std::string forced_name;
    bool parallel = true;
    std::size_t max_calls = 4;
};

struct ToolRequest {
    bool enabled = false;
    std::vector<ToolDefinition> definitions;
    ToolSelection selection;
};

struct ToolCall {
    std::string id;
    std::string name;
    JsonValue arguments;
};

struct ParsedToolResponse {
    bool is_tool_call = false;
    std::string content;
    std::vector<ToolCall> calls;
    std::string error;
};

// Parses and validates the OpenAI-style request fields `tools`, `tool_choice`,
// `parallel_tool_calls`, and `max_tool_calls`. Tool execution is never implied
// by this request.
bool parse_tool_request(const JsonValue& body, ToolRequest& request,
                        std::string& error);

// Prompt instructions for the JSON-envelope protocol. This is prompt-based
// tool selection, not grammar-constrained native tool tokens.
std::string build_tool_instructions(const ToolRequest& request);

// Compact reminder appended to the final user turn. Real small instruct
// models can over-call tools when the full policy is only in the system
// prefix; this puts the decision rule next to the actual question.
std::string build_tool_reminder(const ToolRequest& request);

// Parses a model output. A valid envelope sets is_tool_call; ordinary prose is
// returned as content. Invalid envelopes set error and never fabricate calls.
ParsedToolResponse parse_tool_response(std::string_view text,
                                       const ToolRequest& request,
                                       std::string_view id_prefix);

JsonValue tool_definition_json(const ToolDefinition& definition);
JsonValue tool_call_json(const ToolCall& call);

} // namespace nexus::server
