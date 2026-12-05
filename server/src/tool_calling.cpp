#include "tool_calling.hpp"

#include "json_schema.hpp"

#include <algorithm>
#include <cctype>
#include <set>

namespace nexus::server {
namespace {

std::string trim_copy(std::string_view text)
{
    std::size_t begin = 0;
    while (begin < text.size() &&
           std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return std::string(text.substr(begin, end - begin));
}

bool valid_tool_name(std::string_view name)
{
    if (name.empty() || name.size() > 64) {
        return false;
    }
    for (const unsigned char character : name) {
        if (!std::isalnum(character) && character != '_' &&
            character != '-') {
            return false;
        }
    }
    return true;
}

const ToolDefinition* find_definition(const ToolRequest& request,
                                      std::string_view name)
{
    for (const auto& definition : request.definitions) {
        if (definition.name == name) {
            return &definition;
        }
    }
    return nullptr;
}

JsonValue empty_object_schema()
{
    JsonValue schema = JsonValue::make_object();
    schema.object["type"] = JsonValue::make_string("object");
    schema.object["properties"] = JsonValue::make_object();
    return schema;
}

bool parse_arguments(const JsonValue& value, JsonValue& arguments,
                     std::string& error)
{
    if (value.is_object()) {
        arguments = value;
        return true;
    }
    if (value.is_string()) {
        const std::string trimmed = trim_copy(value.string);
        if (trimmed.empty()) {
            arguments = JsonValue::make_object();
            return true;
        }
        std::string parse_error;
        const JsonValue parsed = JsonValue::parse(trimmed, parse_error, 32);
        if (!parse_error.empty()) {
            error = "arguments is not valid JSON: " + parse_error;
            return false;
        }
        if (!parsed.is_object()) {
            error = "arguments must decode to a JSON object";
            return false;
        }
        arguments = parsed;
        return true;
    }
    error = "arguments must be a JSON object or an object string";
    return false;
}

bool parse_tool_definitions(const JsonValue* tools, ToolRequest& request,
                            std::string& error)
{
    if (tools == nullptr) {
        return true;
    }
    if (!tools->is_array() || tools->array.empty()) {
        error = "tools must be a non-empty array";
        return false;
    }
    if (tools->array.size() > 32) {
        error = "at most 32 tools are supported";
        return false;
    }
    std::set<std::string> names;
    for (std::size_t index = 0; index < tools->array.size(); ++index) {
        const JsonValue& entry = tools->array[index];
        if (!entry.is_object()) {
            error = "tools[" + std::to_string(index) + "] must be an object";
            return false;
        }
        const JsonValue* type = entry.find("type");
        if (type != nullptr &&
            (!type->is_string() || type->string != "function")) {
            error = "only function tools are supported";
            return false;
        }
        const JsonValue* function = entry.find("function");
        if (function == nullptr && entry.find("name") != nullptr) {
            function = &entry;
        }
        if (function == nullptr || !function->is_object()) {
            error = "tools[" + std::to_string(index) +
                    "].function must be an object";
            return false;
        }
        const JsonValue* name = function->find("name");
        if (name == nullptr || !name->is_string() ||
            !valid_tool_name(name->string)) {
            error = "tool names must match [A-Za-z0-9_-]{1,64}";
            return false;
        }
        if (!names.insert(name->string).second) {
            error = "duplicate tool name: " + name->string;
            return false;
        }
        ToolDefinition definition;
        definition.name = name->string;
        if (const JsonValue* description = function->find("description");
            description != nullptr) {
            if (!description->is_string() || description->string.size() > 4096) {
                error = "tool description must be a string of at most 4096 "
                        "bytes";
                return false;
            }
            definition.description = description->string;
        }
        const JsonValue* parameters = function->find("parameters");
        if (parameters == nullptr) {
            definition.parameters = empty_object_schema();
        } else if (!parameters->is_object()) {
            error = "tool parameters must be a JSON schema object";
            return false;
        } else {
            definition.parameters = *parameters;
        }
        std::string schema_error;
        if (!validate_schema_definition(definition.parameters, schema_error)) {
            error = "invalid parameters for tool " + definition.name + ": " +
                    schema_error;
            return false;
        }
        request.definitions.push_back(std::move(definition));
    }
    return true;
}

std::size_t balanced_object_end(std::string_view text, std::size_t begin)
{
    int depth = 0;
    bool in_string = false;
    bool escaped = false;
    for (std::size_t index = begin; index < text.size(); ++index) {
        const char character = text[index];
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (character == '\\') {
                escaped = true;
            } else if (character == '"') {
                in_string = false;
            }
            continue;
        }
        if (character == '"') {
            in_string = true;
        } else if (character == '{') {
            ++depth;
        } else if (character == '}') {
            --depth;
            if (depth == 0) {
                return index;
            }
        }
    }
    return std::string_view::npos;
}

} // namespace

bool parse_tool_request(const JsonValue& body, ToolRequest& request,
                        std::string& error)
{
    request = ToolRequest{};
    const JsonValue* tools = body.find("tools");
    const JsonValue* choice = body.find("tool_choice");
    if (tools == nullptr) {
        if (choice != nullptr) {
            if (choice->is_string() && choice->string == "none") {
                return true;
            }
            error = "tool_choice requires a non-empty tools array";
            return false;
        }
        return true;
    }
    if (!parse_tool_definitions(tools, request, error)) {
        return false;
    }

    if (const JsonValue* parallel = body.find("parallel_tool_calls");
        parallel != nullptr) {
        if (!parallel->is_bool()) {
            error = "parallel_tool_calls must be a boolean";
            return false;
        }
        request.selection.parallel = parallel->boolean;
        if (!request.selection.parallel) {
            request.selection.max_calls = 1;
        }
    }
    if (const JsonValue* max_calls = body.find("max_tool_calls");
        max_calls != nullptr) {
        if (!max_calls->is_number()) {
            error = "max_tool_calls must be an integer";
            return false;
        }
        const std::int64_t value = max_calls->as_int(0);
        if (value < 1 || value > 8) {
            error = "max_tool_calls must be between 1 and 8";
            return false;
        }
        request.selection.max_calls = static_cast<std::size_t>(value);
        if (!request.selection.parallel && request.selection.max_calls > 1) {
            request.selection.max_calls = 1;
        }
    }

    if (choice != nullptr) {
        if (choice->is_string()) {
            if (choice->string == "none") {
                request.selection.mode = ToolChoiceMode::none;
            } else if (choice->string == "auto") {
                request.selection.mode = ToolChoiceMode::automatic;
            } else if (choice->string == "required") {
                request.selection.mode = ToolChoiceMode::required;
            } else {
                error = "tool_choice must be auto, none, required, or a "
                        "function object";
                return false;
            }
        } else if (choice->is_object()) {
            const JsonValue* type = choice->find("type");
            const JsonValue* function = choice->find("function");
            const JsonValue* name =
                function != nullptr ? function->find("name") : nullptr;
            if (type == nullptr || !type->is_string() ||
                type->string != "function" || name == nullptr ||
                !name->is_string()) {
                error = "tool_choice object must select a function by name";
                return false;
            }
            if (find_definition(request, name->string) == nullptr) {
                error = "tool_choice names an undeclared tool: " +
                        name->string;
                return false;
            }
            request.selection.mode = ToolChoiceMode::required;
            request.selection.forced_name = name->string;
            request.selection.max_calls = 1;
        } else {
            error = "tool_choice must be a string or object";
            return false;
        }
    }
    request.enabled = request.selection.mode != ToolChoiceMode::none;
    return true;
}

JsonValue tool_definition_json(const ToolDefinition& definition)
{
    JsonValue function = JsonValue::make_object();
    function.object["name"] = JsonValue::make_string(definition.name);
    if (!definition.description.empty()) {
        function.object["description"] =
            JsonValue::make_string(definition.description);
    }
    function.object["parameters"] = definition.parameters;
    JsonValue entry = JsonValue::make_object();
    entry.object["type"] = JsonValue::make_string("function");
    entry.object["function"] = std::move(function);
    return entry;
}

std::string build_tool_instructions(const ToolRequest& request)
{
    JsonValue definitions = JsonValue::make_array();
    for (const auto& definition : request.definitions) {
        definitions.array.push_back(tool_definition_json(definition));
    }
    std::string result =
        "Tools (JSON):\n";
    result += definitions.dump();
    result +=
        "\nTo call tools, return ONLY "
        "{\"tool_calls\":[{\"name\":\"tool_name\",\"arguments\":{}}]}.\n"
        "Use only declared tools and schema-valid arguments. Never claim a "
        "tool ran; the client executes after approval.\n"
        "Call a tool only when the user asks for it or when the answer needs "
        "live or external data. Answer general knowledge directly.\n"
        "Do not call a tool just to repeat or format your answer.\n"
        "Never invent a missing required argument; ask the user instead.\n"
        "Never coerce a wrong-typed or invalid value; ask for correction.\n"
        "For a numeric field, never replace a non-numeric user value with 0, "
        "1, or any other number; ask for a valid number.\n"
        "Examples:\n"
        "User: \"What is the capital of France?\" -> answer directly; no tool "
        "call.\n"
        "User: \"Look up the weather\" when a required location is missing -> "
        "ask for the location; do not invent a placeholder.\n"
        "User: \"Convert banana kilometers to miles\" when a number is required "
        "-> explain that the value is invalid; do not substitute a number.\n";
    if (request.selection.max_calls == 1 || !request.selection.parallel) {
        result += "Request at most one tool call.\n";
    } else {
        result += "Request at most " +
                  std::to_string(request.selection.max_calls) +
                  " tool calls.\n";
    }
    if (request.selection.mode == ToolChoiceMode::required) {
        if (!request.selection.forced_name.empty()) {
            result += "You must request the tool \"" +
                      request.selection.forced_name +
                      "\" and no other tool.\n";
            result += "Even a greeting or a question that normally needs no "
                      "tool must return {\"tool_calls\":[{\"name\":\"" +
                      request.selection.forced_name +
                      "\",\"arguments\":{}}]} for this forced choice.\n";
        } else {
            result += "You must request at least one tool.\n";
        }
    } else {
        result += "If no tool is needed, answer normally.\n";
    }
    return result;
}

std::string build_tool_reminder(const ToolRequest& request)
{
    std::string result =
        "Tool policy reminder: call a tool only if the user explicitly asked "
        "for it or the answer needs live or external data. Answer general "
        "knowledge directly. Never invent a missing required argument or "
        "coerce a wrong-typed or invalid value; ask the user. When calling a "
        "tool, return ONLY the JSON tool-call envelope.";
    if (!request.selection.forced_name.empty()) {
        result += " You must call \"" + request.selection.forced_name +
                  "\" and no other tool.";
    }
    return result;
}

ParsedToolResponse parse_tool_response(std::string_view text,
                                       const ToolRequest& request,
                                       std::string_view id_prefix)
{
    ParsedToolResponse result;
    const std::string original = trim_copy(text);
    std::string candidate = original;
    if (candidate.rfind("```", 0) == 0) {
        const std::size_t line_end = candidate.find('\n');
        if (line_end != std::string::npos) {
            candidate = candidate.substr(line_end + 1);
        }
        const std::string trimmed = trim_copy(candidate);
        if (trimmed.size() >= 3 &&
            trimmed.compare(trimmed.size() - 3, 3, "```") == 0) {
            candidate = trimmed.substr(0, trimmed.size() - 3);
        }
    }
    candidate = trim_copy(candidate);
    const std::size_t begin = candidate.find('{');
    const std::size_t end = begin == std::string::npos
                                ? std::string::npos
                                : balanced_object_end(candidate, begin);
    if (begin == std::string::npos || end == std::string::npos ||
        end < begin) {
        const bool looks_like_envelope =
            (!original.empty() && original.front() == '{') ||
            original.rfind("```", 0) == 0;
        if (looks_like_envelope &&
            original.find("tool_calls") != std::string::npos) {
            result.error = "invalid tool-call JSON: incomplete object";
        } else if (request.selection.mode == ToolChoiceMode::required) {
            result.error = "model did not return a tool call";
        } else {
            result.content = original;
        }
        return result;
    }
    std::string parse_error;
    const JsonValue parsed = JsonValue::parse(
        std::string_view(candidate).substr(begin, end - begin + 1),
        parse_error, 64);
    if (!parse_error.empty()) {
        if (original.find("tool_calls") != std::string::npos) {
            result.error = "invalid tool-call JSON: " + parse_error;
        } else if (request.selection.mode == ToolChoiceMode::required) {
            result.error = "model did not return a tool call";
        } else {
            result.content = original;
        }
        return result;
    }
    const JsonValue* calls = parsed.find("tool_calls");
    if (calls == nullptr) {
        if (request.selection.mode == ToolChoiceMode::required) {
            result.error = "model did not return a tool call";
        } else {
            result.content = original;
        }
        return result;
    }
    if (!calls->is_array() || calls->array.empty()) {
        result.error = "tool_calls must be a non-empty array";
        return result;
    }
    if (calls->array.size() > request.selection.max_calls) {
        result.error = "model requested " +
                       std::to_string(calls->array.size()) +
                       " tool calls; limit is " +
                       std::to_string(request.selection.max_calls);
        return result;
    }
    if (!request.selection.parallel && calls->array.size() > 1) {
        result.error = "parallel tool calls are disabled";
        return result;
    }
    for (std::size_t index = 0; index < calls->array.size(); ++index) {
        const JsonValue& entry = calls->array[index];
        if (!entry.is_object()) {
            result.error = "tool_calls entries must be objects";
            return result;
        }
        const JsonValue* name = entry.find("name");
        if (name == nullptr || !name->is_string()) {
            result.error = "tool call name must be a string";
            return result;
        }
        if (!request.selection.forced_name.empty() &&
            name->string != request.selection.forced_name) {
            result.error = "model requested an unforced tool: " + name->string;
            return result;
        }
        const ToolDefinition* definition = find_definition(request, name->string);
        if (definition == nullptr) {
            result.error = "model requested an undeclared tool: " + name->string;
            return result;
        }
        const JsonValue* raw_arguments = entry.find("arguments");
        JsonValue arguments = JsonValue::make_object();
        if (raw_arguments != nullptr &&
            !parse_arguments(*raw_arguments, arguments, result.error)) {
            return result;
        }
        std::string schema_error;
        if (!validate_schema_value(definition->parameters, arguments,
                                   "$." + name->string, schema_error)) {
            result.error = "invalid arguments for tool " + name->string +
                           ": " + schema_error;
            return result;
        }
        ToolCall call;
        call.id = std::string(id_prefix) + std::to_string(index);
        call.name = name->string;
        call.arguments = std::move(arguments);
        result.calls.push_back(std::move(call));
    }
    result.is_tool_call = true;
    return result;
}

JsonValue tool_call_json(const ToolCall& call)
{
    JsonValue function = JsonValue::make_object();
    function.object["name"] = JsonValue::make_string(call.name);
    function.object["arguments"] = JsonValue::make_string(call.arguments.dump());
    JsonValue entry = JsonValue::make_object();
    entry.object["id"] = JsonValue::make_string(call.id);
    entry.object["type"] = JsonValue::make_string("function");
    entry.object["function"] = std::move(function);
    return entry;
}

} // namespace nexus::server
