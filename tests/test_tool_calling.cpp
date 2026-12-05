#include "json.hpp"
#include "tool_calling.hpp"

#include <gtest/gtest.h>

#include <string>

namespace {

using nexus::server::JsonValue;
using nexus::server::ParsedToolResponse;
using nexus::server::ToolRequest;

JsonValue parse_json(const std::string& text)
{
    std::string error;
    const JsonValue value = JsonValue::parse(text, error, 64);
    EXPECT_TRUE(error.empty()) << error;
    return value;
}

ToolRequest request_for(const JsonValue& body)
{
    ToolRequest request;
    std::string error;
    EXPECT_TRUE(nexus::server::parse_tool_request(body, request, error))
        << error;
    return request;
}

} // namespace

TEST(ToolCallingTest, EnforcesStringLengthNumberBoundsEnumAndExtraFields)
{
    const JsonValue body = parse_json(R"({
        "tools":[{"type":"function","function":{
            "name":"weather",
            "parameters":{
                "type":"object",
                "properties":{
                    "location":{"type":"string","minLength":3},
                    "value":{"type":"number","minimum":1},
                    "unit":{"type":"string","enum":["celsius","fahrenheit"]}
                },
                "required":["location"],
                "additionalProperties":false
            }
        }}]
    })");
    const ToolRequest request = request_for(body);
    const auto parse = [&](const std::string& arguments) {
        return nexus::server::parse_tool_response(
            "{\"tool_calls\":[{\"name\":\"weather\",\"arguments\":" +
                arguments + "}]}",
            request, "call-9-");
    };
    EXPECT_TRUE(parse(R"({"location":"Tokyo","value":1,"unit":"celsius"})")
                    .error.empty());
    EXPECT_NE(parse(R"({"location":"","value":1})").error.find("minLength"),
              std::string::npos);
    EXPECT_NE(parse(R"({"location":"Tokyo","value":0})").error.find("minimum"),
              std::string::npos);
    EXPECT_NE(parse(R"({"location":"Tokyo","unit":"kelvin"})")
                  .error.find("enum"),
              std::string::npos);
    EXPECT_NE(parse(R"({"location":"Tokyo","extra":true})")
                  .error.find("additional property"),
              std::string::npos);
}

TEST(ToolCallingTest, ParsesDefinitionsAndLimits)
{
    const JsonValue body = parse_json(R"({
        "tools":[{
            "type":"function",
            "function":{
                "name":"weather",
                "description":"Read a forecast",
                "parameters":{
                    "type":"object",
                    "properties":{"city":{"type":"string"}},
                    "required":["city"]
                }
            }
        }],
        "tool_choice":"auto",
        "parallel_tool_calls":false,
        "max_tool_calls":3
    })");
    const ToolRequest request = request_for(body);
    ASSERT_TRUE(request.enabled);
    ASSERT_EQ(request.definitions.size(), 1U);
    EXPECT_EQ(request.definitions[0].name, "weather");
    EXPECT_EQ(request.selection.max_calls, 1U);
    EXPECT_FALSE(request.selection.parallel);
}

TEST(ToolCallingTest, RejectsDuplicateAndInvalidDefinitions)
{
    ToolRequest request;
    std::string error;
    EXPECT_FALSE(nexus::server::parse_tool_request(
        parse_json(R"({"tools":[{"type":"function","function":{"name":"x"}},
                               {"type":"function","function":{"name":"x"}}]})"),
        request, error));
    EXPECT_NE(error.find("duplicate"), std::string::npos);

    EXPECT_FALSE(nexus::server::parse_tool_request(
        parse_json(R"({"tools":[{"type":"function","function":{
            "name":"bad name","parameters":{"type":"object"}}}]})"),
        request, error));

    EXPECT_FALSE(nexus::server::parse_tool_request(
        parse_json(R"({"tools":[{"type":"function","function":{
            "name":"x","parameters":{"type":"object","anyOf":[]}}}]})"),
        request, error));
}

TEST(ToolCallingTest, ValidatesForcedChoice)
{
    ToolRequest request;
    std::string error;
    EXPECT_FALSE(nexus::server::parse_tool_request(
        parse_json(R"({"tools":[{"type":"function","function":{"name":"x"}}],
                       "tool_choice":{"type":"function","function":{"name":"y"}}})"),
        request, error));
    EXPECT_NE(error.find("undeclared"), std::string::npos);

    const ToolRequest forced = request_for(parse_json(
        R"({"tools":[{"type":"function","function":{"name":"x"}}],
             "tool_choice":{"type":"function","function":{"name":"x"}}})"));
    EXPECT_TRUE(forced.enabled);
    EXPECT_EQ(forced.selection.max_calls, 1U);
    EXPECT_EQ(forced.selection.forced_name, "x");
    EXPECT_NE(nexus::server::build_tool_instructions(forced).find(
                  "must request the tool \"x\""),
              std::string::npos);
    EXPECT_NE(nexus::server::build_tool_reminder(forced).find(
                  "You must call \"x\" and no other tool"),
              std::string::npos);
}

TEST(ToolCallingTest, ParsesValidCallsAndStringArguments)
{
    const ToolRequest request = request_for(parse_json(R"({
        "tools":[{
            "type":"function",
            "function":{"name":"weather","parameters":{
                "type":"object","properties":{"city":{"type":"string"}},
                "required":["city"]
            }}
        }]
    })"));
    const ParsedToolResponse parsed = nexus::server::parse_tool_response(
        R"({"tool_calls":[{"name":"weather","arguments":{"city":"Tokyo"}}]})",
        request, "call-7-");
    ASSERT_TRUE(parsed.error.empty()) << parsed.error;
    ASSERT_TRUE(parsed.is_tool_call);
    ASSERT_EQ(parsed.calls.size(), 1U);
    EXPECT_EQ(parsed.calls[0].id, "call-7-0");
    EXPECT_EQ(parsed.calls[0].arguments.find("city")->string, "Tokyo");

    const ParsedToolResponse string_arguments =
        nexus::server::parse_tool_response(
            R"({"tool_calls":[{"name":"weather","arguments":"{\"city\":\"Oslo\"}"}]})",
            request, "call-8-");
    ASSERT_TRUE(string_arguments.error.empty()) << string_arguments.error;
    ASSERT_TRUE(string_arguments.is_tool_call);
    EXPECT_EQ(string_arguments.calls[0].arguments.find("city")->string, "Oslo");

    const ParsedToolResponse trailing = nexus::server::parse_tool_response(
        R"({"tool_calls":[{"name":"weather","arguments":{"city":"Rome"}}]})"
        R"({"trailing":"ignored"})",
        request, "call-9-");
    ASSERT_TRUE(trailing.error.empty()) << trailing.error;
    ASSERT_TRUE(trailing.is_tool_call);
    EXPECT_EQ(trailing.calls[0].arguments.find("city")->string, "Rome");
}

TEST(ToolCallingTest, ValidatesArgumentSchema)
{
    const ToolRequest request = request_for(parse_json(R"({
        "tools":[{
            "type":"function",
            "function":{"name":"weather","parameters":{
                "type":"object","properties":{"city":{"type":"string"}},
                "required":["city"]
            }}
        }]
    })"));
    const ParsedToolResponse missing = nexus::server::parse_tool_response(
        R"({"tool_calls":[{"name":"weather","arguments":{}}]})", request,
        "call-1-");
    EXPECT_TRUE(missing.calls.empty());
    EXPECT_NE(missing.error.find("missing required field city"),
              std::string::npos);

    const ParsedToolResponse wrong_type = nexus::server::parse_tool_response(
        R"({"tool_calls":[{"name":"weather","arguments":{"city":4}}]})",
        request, "call-2-");
    EXPECT_NE(wrong_type.error.find("expected string"), std::string::npos);
}

TEST(ToolCallingTest, EnforcesCountAndForcedChoice)
{
    const ToolRequest request = request_for(parse_json(R"({
        "tools":[{"type":"function","function":{"name":"x","parameters":{
            "type":"object","properties":{}}}}],
        "max_tool_calls":1
    })"));
    const ParsedToolResponse too_many = nexus::server::parse_tool_response(
        R"({"tool_calls":[{"name":"x","arguments":{}},{"name":"x","arguments":{}}]})",
        request, "call-1-");
    EXPECT_NE(too_many.error.find("limit is 1"), std::string::npos);

    const ToolRequest forced = request_for(parse_json(R"({
        "tools":[{"type":"function","function":{"name":"x","parameters":{
            "type":"object","properties":{}}}}],
        "tool_choice":"required"
    })"));
    const ParsedToolResponse prose = nexus::server::parse_tool_response(
        "plain answer", forced, "call-2-");
    EXPECT_NE(prose.error.find("did not return a tool call"), std::string::npos);

    const ParsedToolResponse undeclared = nexus::server::parse_tool_response(
        R"({"tool_calls":[{"name":"y","arguments":{}}]})", request, "call-3-");
    EXPECT_NE(undeclared.error.find("undeclared tool"), std::string::npos);
}

TEST(ToolCallingTest, HandlesProseAndFencedJson)
{
    const ToolRequest request = request_for(parse_json(R"({
        "tools":[{"type":"function","function":{"name":"x","parameters":{
            "type":"object","properties":{}}}}]
    })"));
    const ParsedToolResponse prose =
        nexus::server::parse_tool_response("Hello locally.", request, "call-1-");
    ASSERT_TRUE(prose.error.empty());
    EXPECT_FALSE(prose.is_tool_call);
    EXPECT_EQ(prose.content, "Hello locally.");

    const ParsedToolResponse fenced = nexus::server::parse_tool_response(
        "```json\n{\"tool_calls\":[{\"name\":\"x\",\"arguments\":{}}]}\n```",
        request, "call-2-");
    ASSERT_TRUE(fenced.error.empty()) << fenced.error;
    EXPECT_TRUE(fenced.is_tool_call);
    EXPECT_EQ(fenced.calls.size(), 1U);
}

TEST(ToolCallingTest, RejectsMalformedEnvelope)
{
    const ToolRequest request = request_for(parse_json(R"({
        "tools":[{"type":"function","function":{"name":"x","parameters":{
            "type":"object","properties":{}}}}]
    })"));
    const ParsedToolResponse malformed = nexus::server::parse_tool_response(
        R"({"tool_calls":[)" , request, "call-1-");
    EXPECT_NE(malformed.error.find("invalid tool-call JSON"),
              std::string::npos);
}
