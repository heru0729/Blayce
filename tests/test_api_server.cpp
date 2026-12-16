#include "app_update.hpp"
#include "catalog_download.hpp"
#include "gui_api.hpp"
#include "http_server.hpp"
#include "json.hpp"

#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

using namespace nexus::server;
using namespace nexus::runtime;

namespace {

std::filesystem::path test_model()
{
    const char* value = std::getenv("NEXUS_TEST_MODEL");
    return value == nullptr ? std::filesystem::path{}
                            : std::filesystem::path(value);
}

HttpRequest request(const std::string& method, const std::string& path,
                    std::string body = {})
{
    HttpRequest value;
    value.method = method;
    value.path = path;
    value.body = std::move(body);
    return value;
}

} // namespace

TEST(ServerJsonTest, ParsesAndDumpsValues)
{
    std::string error;
    const JsonValue value = JsonValue::parse(
        R"({"prompt":"hello","max_tokens":4,"stream":false,"stop":["x","y"]})",
        error);
    ASSERT_TRUE(error.empty()) << error;
    ASSERT_TRUE(value.is_object());
    ASSERT_NE(value.find("prompt"), nullptr);
    EXPECT_EQ(value.find("prompt")->as_string(), "hello");
    EXPECT_EQ(value.find("max_tokens")->as_int(), 4);
    EXPECT_FALSE(value.find("stream")->as_bool(true));
    ASSERT_NE(value.find("stop"), nullptr);
    ASSERT_TRUE(value.find("stop")->is_array());
    EXPECT_EQ(value.find("stop")->array.size(), 2U);
    EXPECT_EQ(value.find("missing"), nullptr);
}

TEST(ServerJsonTest, RejectsMalformedJson)
{
    std::string error;
    EXPECT_TRUE(JsonValue::parse("", error).is_null());
    EXPECT_FALSE(error.empty());
    error.clear();
    JsonValue::parse(R"({"a":})", error);
    EXPECT_FALSE(error.empty());
    error.clear();
    JsonValue::parse(R"({"a":1} trailing)", error);
    EXPECT_FALSE(error.empty());
    error.clear();
    JsonValue::parse(R"({"a":"\uD800"})", error);
    EXPECT_FALSE(error.empty());
}

TEST(ServerJsonTest, DumpEscapesStrings)
{
    const JsonValue value = JsonValue::make_string("a\"b\nc");
    EXPECT_EQ(value.dump(), "\"a\\\"b\\nc\"");
}

TEST(ServerHttpTest, ParsesGetAndPostRequests)
{
    HttpRequest parsed;
    std::string error;
    ASSERT_TRUE(parse_http_request(
        "GET /health HTTP/1.1\r\nHost: localhost\r\n\r\n", 1024, parsed,
        error)) << error;
    EXPECT_EQ(parsed.method, "GET");
    EXPECT_EQ(parsed.path, "/health");

    const std::string body = R"({"prompt":"hi"})";
    const std::string raw = "POST /v1/completions?x=1 HTTP/1.1\r\n"
                            "Content-Length: " +
                            std::to_string(body.size()) +
                            "\r\nContent-Type: application/json\r\n\r\n" + body;
    ASSERT_TRUE(parse_http_request(raw, 1024, parsed, error)) << error;
    EXPECT_EQ(parsed.path, "/v1/completions");
    EXPECT_EQ(parsed.body, body);
    EXPECT_EQ(parsed.headers.at("content-type"), "application/json");

    ASSERT_TRUE(parse_http_request(
        "DELETE /v1/sessions/sess-1 HTTP/1.1\r\nHost: localhost\r\n\r\n",
        1024, parsed, error)) << error;
    EXPECT_EQ(parsed.method, "DELETE");
    EXPECT_EQ(parsed.path, "/v1/sessions/sess-1");
}

TEST(ServerHttpTest, RejectsBadOrOversizedRequests)
{
    HttpRequest parsed;
    std::string error;
    EXPECT_FALSE(parse_http_request(
        "POST / HTTP/1.1\r\nContent-Length: 5\r\n\r\nhello", 4, parsed,
        error));
    EXPECT_FALSE(error.empty());
    error.clear();
    EXPECT_FALSE(parse_http_request("POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n",
                                    1024, parsed, error));
    EXPECT_FALSE(error.empty());
    error.clear();
    EXPECT_FALSE(parse_http_request("NOPE / HTTP/1.1\r\n\r\n", 1024, parsed,
                                    error));
}

TEST(ServerHttpTest, RandomInputsDoNotCrash)
{
    std::mt19937 rng(0x4E455855U);
    for (int iteration = 0; iteration < 1000; ++iteration) {
        const std::size_t length = rng() % 256U;
        std::string input;
        input.resize(length);
        for (char& c : input) {
            c = static_cast<char>(rng() & 0xFFU);
        }
        HttpRequest request;
        std::string error;
        (void)parse_http_request(input, 1024, request, error);
        error.clear();
        (void)JsonValue::parse(input, error);
    }
    SUCCEED();
}

TEST(ServerHttpTest, SerializesResponse)
{
    HttpResponse response;
    response.status = 200;
    response.body = "{}";
    const std::string encoded = serialize_http_response(response);
    EXPECT_NE(encoded.find("HTTP/1.1 200 OK"), std::string::npos);
    EXPECT_NE(encoded.find("Content-Length: 2"), std::string::npos);
    EXPECT_NE(encoded.find("Connection: close"), std::string::npos);
}

TEST(ServerApiTest, HealthIsOpenAndOtherRoutesRequireKey)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    ApiServer server(*engine, model.string(), config);

    const auto health = server.handle_request(request("GET", "/health"));
    EXPECT_EQ(health.status, 200);
    EXPECT_NE(health.body.find("ok"), std::string::npos);

    const auto models = server.handle_request(request("GET", "/v1/models"));
    EXPECT_EQ(models.status, 401);

    HttpRequest authorized = request("GET", "/v1/models");
    authorized.headers["authorization"] = "Bearer secret";
    const auto authorized_response = server.handle_request(authorized);
    EXPECT_EQ(authorized_response.status, 200);
    EXPECT_NE(authorized_response.body.find("model"), std::string::npos);

    HttpRequest model_info = request(
        "GET", "/v1/models/" +
                   std::filesystem::path(model).filename().string());
    model_info.headers["authorization"] = "Bearer secret";
    const auto model_info_response = server.handle_request(model_info);
    EXPECT_EQ(model_info_response.status, 200);
    EXPECT_NE(model_info_response.body.find("context_length"),
              std::string::npos);
    EXPECT_NE(model_info_response.body.find("architecture"),
              std::string::npos);

    HttpRequest missing = request("GET", "/v1/models/not-this-model");
    missing.headers["authorization"] = "Bearer secret";
    EXPECT_EQ(server.handle_request(missing).status, 404);

    HttpRequest status = request(
        "GET", "/v1/models/" +
                   std::filesystem::path(model).filename().string() +
                   "/status");
    status.headers["authorization"] = "Bearer secret";
    const auto status_response = server.handle_request(status);
    EXPECT_EQ(status_response.status, 200);
    EXPECT_NE(status_response.body.find("\"loaded\":true"),
              std::string::npos);

    HttpRequest load = request("POST", "/v1/models/load", "{}");
    load.headers["authorization"] = "Bearer secret";
    const auto load_response = server.handle_request(load);
    EXPECT_EQ(load_response.status, 501);
    EXPECT_NE(load_response.body.find("not_implemented"), std::string::npos);
}

TEST(ServerApiTest, EmbeddingsRequireExplicitOptIn)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);

    ApiServer::Config disabled;
    disabled.api_key = "secret";
    ApiServer off_server(*engine, model.string(), disabled);
    HttpRequest request;
    request.method = "POST";
    request.path = "/v1/embeddings";
    request.headers["authorization"] = "Bearer secret";
    request.body = R"({"input":"hello"})";
    const auto disabled_response = off_server.handle_request(request);
    EXPECT_EQ(disabled_response.status, 501);
    EXPECT_NE(disabled_response.body.find("--embeddings pooled"),
              std::string::npos);

    ApiServer::Config pooled;
    pooled.api_key = "secret";
    pooled.embeddings = "pooled";
    ApiServer server(*engine, model.string(), pooled);
    const auto single = server.handle_request(request);
    EXPECT_EQ(single.status, 200);
    EXPECT_NE(single.body.find("\"embedding\""), std::string::npos);
    EXPECT_NE(single.body.find("mean_token_embedding"), std::string::npos);
    EXPECT_NE(single.body.find("\"usage\""), std::string::npos);

    request.body = R"({"input":["hello","world"]})";
    const auto batch = server.handle_request(request);
    EXPECT_EQ(batch.status, 200);
    EXPECT_NE(batch.body.find("\"index\":1"), std::string::npos);

    request.body = R"({"input":42})";
    EXPECT_EQ(server.handle_request(request).status, 400);
    request.body = R"({"model":"other.gguf","input":"hello"})";
    EXPECT_EQ(server.handle_request(request).status, 404);
}

TEST(ServerApiTest, StructuredOutputIsValidatedNotConstrained)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 512;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    ApiServer server(*engine, model.string(), config);

    HttpRequest request;
    request.method = "POST";
    request.path = "/v1/chat/completions";
    request.headers["authorization"] = "Bearer secret";
    request.body =
        R"({"messages":[{"role":"user","content":"a"}],)"
        R"("max_tokens":2,"response_format":{"type":"json_object"}})";
    const auto invalid_output = server.handle_request(request);
    EXPECT_EQ(invalid_output.status, 422);
    EXPECT_NE(invalid_output.body.find("structured_output_error"),
              std::string::npos);

    request.body =
        R"({"messages":[{"role":"user","content":"a"}],"max_tokens":2,)"
        R"("response_format":{"type":"json_schema","json_schema":{)"
        R"("name":"x","schema":{"type":"object","required":["x"],)"
        R"("properties":{"x":{"type":"string"}}}}}})";
    const auto invalid_schema_output = server.handle_request(request);
    EXPECT_EQ(invalid_schema_output.status, 422)
        << invalid_schema_output.body;

    request.body =
        R"({"messages":[{"role":"user","content":"a"}],"max_tokens":2,)"
        R"("response_format":{"type":"json_schema","json_schema":{)"
        R"("schema":{"type":"object","anyOf":[]}}}})";
    EXPECT_EQ(server.handle_request(request).status, 400);

    request.body =
        R"({"messages":[{"role":"user","content":"a"}],"max_tokens":2,)"
        R"("stream":true,"response_format":{"type":"json_object"}})";
    EXPECT_EQ(server.handle_request(request).status, 501);
}

TEST(ServerApiTest, StatefulSessionsKeepHistoryIsolated)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 512;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    ApiServer server(*engine, model.string(), config);

    const auto call = [&](const std::string& method,
                          const std::string& path,
                          const std::string& body) {
        HttpRequest request;
        request.method = method;
        request.path = path;
        request.headers["authorization"] = "Bearer secret";
        request.body = body;
        return server.handle_request(request);
    };
    const auto parse = [](const HttpResponse& response) {
        std::string error;
        JsonValue value = JsonValue::parse(response.body, error, 64);
        EXPECT_TRUE(error.empty()) << error << " body=" << response.body;
        return value;
    };

    HttpResponse created = call("POST", "/v1/sessions", R"({})");
    ASSERT_EQ(created.status, 200) << created.body;
    const JsonValue create_json = parse(created);
    const std::string id = create_json.find("id")->string;
    ASSERT_FALSE(id.empty());

    const auto list = call("GET", "/v1/sessions", "");
    ASSERT_EQ(list.status, 200);
    EXPECT_NE(list.body.find(id), std::string::npos);

    ASSERT_EQ(call("POST", "/v1/sessions/" + id + "/messages",
                   R"({"role":"user","content":"hello"})")
                  .status,
              200);
    const auto completion =
        call("POST", "/v1/sessions/" + id + "/completions",
             R"({"prompt":"a","max_tokens":2})");
    ASSERT_EQ(completion.status, 200) << completion.body;
    EXPECT_NE(completion.body.find("\"session_id\":\"" + id + "\""),
              std::string::npos);
    EXPECT_NE(completion.body.find("\"context\""), std::string::npos);

    const auto fetched = call("GET", "/v1/sessions/" + id, "");
    ASSERT_EQ(fetched.status, 200);
    const JsonValue fetched_json = parse(fetched);
    EXPECT_EQ(fetched_json.find("message_count")->as_int(), 3);

    EXPECT_EQ(call("DELETE", "/v1/sessions/" + id, "").status, 200);
    EXPECT_EQ(call("GET", "/v1/sessions/" + id, "").status, 404);
    EXPECT_EQ(call("POST", "/v1/sessions",
                   R"({"model":"other.gguf"})")
                  .status,
              404);
}

TEST(ServerApiTest, ToolCallingValidatesAndNeverAutoExecutes)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 512;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    ApiServer server(*engine, model.string(), config);

    const auto call = [&](const std::string& path,
                          const std::string& body) {
        HttpRequest value = request("POST", path, body);
        value.headers["authorization"] = "Bearer secret";
        return server.handle_request(value);
    };
    const std::string tool =
        R"("tools":[{"type":"function","function":{
            "name":"clock","description":"Read the local clock",
            "parameters":{"type":"object","properties":{}}}}])";
    const std::string base =
        R"({"messages":[{"role":"user","content":"a"}],"max_tokens":1)";

    // Streaming tool calls are supported over the socket (buffered
    // tool_calls deltas); the in-process handle_request path has no
    // streaming sink and reports 501 like any other stream request.
    auto response = call("/v1/chat/completions",
                         base + "," + tool + R"(,"stream":true})");
    EXPECT_EQ(response.status, 501);

    // Multimodal content arrays are rejected explicitly instead of being
    // silently treated as text. NEXUS has no image encoder or projector.
    response = call(
        "/v1/chat/completions",
        R"({"messages":[{"role":"user","content":[
            {"type":"text","text":"describe"},
            {"type":"image_url","image_url":{"url":"data:image/png;base64,AAAA"}}
        ]}],"max_tokens":1})");
    EXPECT_EQ(response.status, 400);
    EXPECT_NE(response.body.find("text-only"), std::string::npos)
        << response.body;

    response = call("/v1/chat/completions",
                    base + "," + tool +
                        R"(,"response_format":{"type":"json_object"}})");
    EXPECT_EQ(response.status, 400);

    response = call("/v1/chat/completions",
                    base +
                        R"(,"tools":[{"type":"function","function":{
                            "name":"x"}},{"type":"function","function":{
                            "name":"x"}}]})");
    EXPECT_EQ(response.status, 400);

    response = call("/v1/completions",
                    R"({"prompt":"a","max_tokens":1,)" + tool + "}");
    EXPECT_EQ(response.status, 400);

    response = call(
        "/v1/chat/completions",
        base + "," + tool +
            R"(,"tool_choice":{"type":"function","function":{"name":"clock"}}})");
    if (response.status == 200) {
        EXPECT_NE(response.body.find("\"finish_reason\":\"tool_calls\""),
                  std::string::npos) << response.body;
        EXPECT_NE(response.body.find("\"name\":\"clock\""),
                  std::string::npos) << response.body;
        EXPECT_NE(response.body.find("\"auto_executed\":false"),
                  std::string::npos) << response.body;
    } else {
        EXPECT_EQ(response.status, 422) << response.body;
        const bool clear_error =
            response.body.find("tool_call_error") != std::string::npos ||
            response.body.find("context_error") != std::string::npos;
        EXPECT_TRUE(clear_error) << response.body;
    }

    response = call(
        "/v1/chat/completions",
        R"({"messages":[
            {"role":"user","content":"a"},
            {"role":"assistant","content":null,"tool_calls":[
                {"id":"call-1","type":"function","function":{
                    "name":"clock","arguments":"{}"}}]},
            {"role":"tool","tool_call_id":"call-1","content":"12:00"},
            {"role":"user","content":"b"}],
            "max_tokens":1,"temperature":0})");
    EXPECT_EQ(response.status, 200) << response.body;

    response = call(
        "/v1/chat/completions",
        R"({"messages":[
            {"role":"tool","content":"12:00"},
            {"role":"user","content":"b"}],"max_tokens":1})");
    EXPECT_EQ(response.status, 400);
}

TEST(ServerApiTest, PersistentSessionsSurviveRestartAndRecover)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 512;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() /
        ("nexus-sessions-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()));
    std::filesystem::remove_all(directory);

    ApiServer::Config config;
    config.api_key = "secret";
    config.session_dir = directory.string();
    config.session_max_count = 2;
    const auto call = [&](ApiServer& server, const std::string& method,
                          const std::string& path,
                          const std::string& body = {}) {
        HttpRequest value = request(method, path, body);
        value.headers["authorization"] = "Bearer secret";
        return server.handle_request(value);
    };
    const auto parse = [](const HttpResponse& response) {
        std::string error;
        JsonValue value = JsonValue::parse(response.body, error, 64);
        EXPECT_TRUE(error.empty()) << error << " body=" << response.body;
        return value;
    };

    std::string id;
    {
        ApiServer server(*engine, model.string(), config);
        const auto created = call(server, "POST", "/v1/sessions", "{}");
        ASSERT_EQ(created.status, 200) << created.body;
        id = parse(created).find("id")->string;
        ASSERT_FALSE(id.empty());
        EXPECT_TRUE(std::filesystem::exists(directory / (id + ".json")));
        EXPECT_EQ(call(server, "POST", "/v1/sessions/" + id + "/messages",
                       R"({"role":"user","content":"one"})")
                      .status,
                  200);
        EXPECT_EQ(call(server, "POST", "/v1/sessions/" + id + "/messages",
                       R"({"role":"assistant","content":"two"})")
                      .status,
                  200);
        EXPECT_TRUE(std::filesystem::exists(directory / (id + ".json.bak")));
        const auto list = call(server, "GET", "/v1/sessions");
        EXPECT_NE(list.body.find("\"persistence\":\"file\""),
                  std::string::npos);
    }
    {
        ApiServer server(*engine, model.string(), config);
        const auto fetched = call(server, "GET", "/v1/sessions/" + id);
        ASSERT_EQ(fetched.status, 200) << fetched.body;
        const JsonValue body = parse(fetched);
        EXPECT_EQ(body.find("message_count")->as_int(), 2);
        EXPECT_EQ(body.find("persistence")->string, "file");

        ASSERT_EQ(call(server, "POST", "/v1/sessions", "{}").status, 200);
        const auto limited = call(server, "POST", "/v1/sessions", "{}");
        EXPECT_EQ(limited.status, 507);
        EXPECT_NE(limited.body.find("session_limit_error"), std::string::npos);

        EXPECT_EQ(call(server, "DELETE", "/v1/sessions/" + id).status, 200);
        EXPECT_FALSE(std::filesystem::exists(directory / (id + ".json")));
    }
    {
        ApiServer server(*engine, model.string(), config);
        EXPECT_EQ(call(server, "GET", "/v1/sessions/" + id).status, 404);
    }

    // Corrupt the primary file after a backup exists. The next server must
    // recover the last good snapshot and preserve the corrupt file.
    std::string recover_id;
    {
        ApiServer server(*engine, model.string(), config);
        const auto created = call(server, "POST", "/v1/sessions", "{}");
        ASSERT_EQ(created.status, 200);
        recover_id = parse(created).find("id")->string;
        ASSERT_EQ(call(server, "POST",
                       "/v1/sessions/" + recover_id + "/messages",
                       R"({"role":"user","content":"one"})")
                      .status,
                  200);
        ASSERT_EQ(call(server, "POST",
                       "/v1/sessions/" + recover_id + "/messages",
                       R"({"role":"user","content":"two"})")
                      .status,
                  200);
    }
    {
        std::ofstream file(directory / (recover_id + ".json"),
                           std::ios::binary | std::ios::trunc);
        file << "{broken";
    }
    {
        ApiServer server(*engine, model.string(), config);
        const auto recovered =
            call(server, "GET", "/v1/sessions/" + recover_id);
        ASSERT_EQ(recovered.status, 200) << recovered.body;
        EXPECT_EQ(parse(recovered).find("message_count")->as_int(), 1);
        bool corrupt_file = false;
        for (const auto& entry :
             std::filesystem::directory_iterator(directory)) {
            if (entry.path().string().find(".corrupt-") !=
                std::string::npos) {
                corrupt_file = true;
            }
        }
        EXPECT_TRUE(corrupt_file);
    }
    std::filesystem::remove_all(directory);
}

TEST(ServerApiTest, RestModelLifecycleLoadSwitchUnload)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() /
        ("nexus-model-lifecycle-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()));
    std::filesystem::create_directories(directory);
    const std::filesystem::path second = directory / "second.gguf";
    std::filesystem::copy_file(model, second,
                               std::filesystem::copy_options::overwrite_existing);

    EngineOptions options;
    options.threads = 1;
    options.context_length = 128;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    ApiServer server(std::move(engine), model.string(), config, options);
    const auto call = [&](const std::string& method,
                          const std::string& path,
                          const std::string& body = {}) {
        HttpRequest value = request(method, path, body);
        value.headers["authorization"] = "Bearer secret";
        return server.handle_request(value);
    };
    const auto parse = [](const HttpResponse& response) {
        std::string error;
        JsonValue value = JsonValue::parse(response.body, error, 64);
        EXPECT_TRUE(error.empty()) << error << " body=" << response.body;
        return value;
    };
    const auto wait_for_state = [&](const std::string& id,
                                    const std::string& expected) {
        HttpResponse response;
        for (int attempt = 0; attempt < 300; ++attempt) {
            response = call("GET", "/v1/models/" + id + "/status");
            if (response.status == 200) {
                const JsonValue body = parse(response);
                const JsonValue* state = body.find("state");
                if (state != nullptr && state->is_string() &&
                    state->string == expected) {
                    return body;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return parse(response);
    };
    const auto load_body = [](const std::string& path) {
        JsonValue body = JsonValue::make_object();
        body.object["path"] = JsonValue::make_string(path);
        return body.dump();
    };

    EXPECT_EQ(call("POST", "/v1/models/unload").status, 200);
    EXPECT_EQ(parse(call("GET", "/health")).find("model_loaded")->as_bool(),
              false);
    EXPECT_EQ(call("POST", "/v1/chat/completions",
                   R"({"messages":[{"role":"user","content":"a"}],)"
                   R"("max_tokens":1})")
                  .status,
              503);

    HttpResponse loaded =
        call("POST", "/v1/models/load", load_body(second.string()));
    ASSERT_EQ(loaded.status, 202) << loaded.body;
    const JsonValue loaded_json = parse(loaded);
    const std::string id = loaded_json.find("id")->string;
    ASSERT_EQ(id, "second.gguf");
    const JsonValue ready = wait_for_state(id, "loaded");
    ASSERT_EQ(ready.find("state")->string, "loaded") << ready.dump();
    EXPECT_TRUE(ready.find("loaded")->as_bool());
    EXPECT_NE(call("GET", "/v1/models").body.find("second.gguf"),
              std::string::npos);
    EXPECT_EQ(call("POST", "/v1/chat/completions",
                   R"({"messages":[{"role":"user","content":"a"}],)"
                   R"("max_tokens":1,"temperature":0})")
                  .status,
              200);

    EXPECT_EQ(call("POST", "/v1/models/unload").status, 200);
    EXPECT_EQ(call("GET", "/v1/models/second.gguf/status").status, 404);
    EXPECT_EQ(call("POST", "/v1/models/load/cancel").status, 409);
    EXPECT_EQ(call("POST", "/v1/models/load",
                   R"({"path":"does-not-exist.gguf"})")
                  .status,
              400);

    const std::filesystem::path bad = directory / "bad.gguf";
    {
        std::ofstream file(bad, std::ios::binary);
        file << "not a gguf";
    }
    loaded = call("POST", "/v1/models/load", load_body(bad.string()));
    ASSERT_EQ(loaded.status, 202);
    const JsonValue failed = wait_for_state("bad.gguf", "error");
    EXPECT_EQ(failed.find("state")->string, "error");
    EXPECT_NE(failed.find("error")->string.find("GGUF"),
              std::string::npos);

    std::filesystem::remove_all(directory);
}

TEST(ServerApiTest, NonOwningServerKeepsLifecycleExplicit501)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer server(*engine, model.string(), ApiServer::Config{});
    JsonValue load = JsonValue::make_object();
    load.object["path"] = JsonValue::make_string(model.string());
    EXPECT_EQ(server.handle_request(
                  request("POST", "/v1/models/load", load.dump()))
                  .status,
              501);
    EXPECT_EQ(server.handle_request(
                  request("POST", "/v1/models/unload"))
                  .status,
              501);
}

TEST(ServerApiTest, ToolContextBudgetReturnsClearError)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    ApiServer server(*engine, model.string(), config);
    HttpRequest value = request(
        "POST", "/v1/chat/completions",
        R"({"messages":[{"role":"user","content":"time?"}],"max_tokens":1,)"
        R"("tools":[{"type":"function","function":{"name":"clock",)"
        R"("parameters":{"type":"object","properties":{}}}}]})");
    value.headers["authorization"] = "Bearer secret";
    const HttpResponse response = server.handle_request(value);
    EXPECT_EQ(response.status, 422) << response.body;
    EXPECT_NE(response.body.find("context_error"), std::string::npos);
    EXPECT_NE(response.body.find("raise the model context"),
              std::string::npos);
}

TEST(ServerApiTest, PersistentSessionStoreLockRejectsConcurrentServer)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() /
        ("nexus-session-lock-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()));
    std::filesystem::remove_all(directory);
    ApiServer::Config config;
    config.api_key = "secret";
    config.session_dir = directory.string();
    const auto call = [&](ApiServer& server, const std::string& method,
                          const std::string& path,
                          const std::string& body = {}) {
        HttpRequest value = request(method, path, body);
        value.headers["authorization"] = "Bearer secret";
        return server.handle_request(value);
    };
    {
        ApiServer first(*engine, model.string(), config);
        EXPECT_EQ(call(first, "POST", "/v1/sessions", "{}").status, 200);
        ApiServer second(*engine, model.string(), config);
        const auto rejected = call(second, "POST", "/v1/sessions", "{}");
        EXPECT_EQ(rejected.status, 503) << rejected.body;
        EXPECT_NE(rejected.body.find("already open"),
                  std::string::npos);
        EXPECT_EQ(call(second, "GET", "/v1/sessions").status, 503);
    }
    {
        ApiServer third(*engine, model.string(), config);
        EXPECT_EQ(call(third, "POST", "/v1/sessions", "{}").status, 200);
    }
    std::filesystem::remove_all(directory);
}

TEST(ServerApiTest, PersistentSessionsConcurrentWritesRemainReadable)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() /
        ("nexus-session-concurrent-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()));
    std::filesystem::remove_all(directory);
    ApiServer::Config config;
    config.api_key = "secret";
    config.session_dir = directory.string();
    config.session_max_count = 16;
    const auto call = [&](const std::string& method,
                          const std::string& path,
                          const std::string& body = {}) {
        HttpRequest value = request(method, path, body);
        value.headers["authorization"] = "Bearer secret";
        return value;
    };
    std::vector<std::string> ids(6);
    std::atomic<int> failures{0};
    {
        ApiServer server(*engine, model.string(), config);
        std::vector<std::thread> writers;
        for (int index = 0; index < 6; ++index) {
            writers.emplace_back([&, index]() {
                const auto created = server.handle_request(
                    call("POST", "/v1/sessions", "{}"));
                if (created.status != 200) {
                    ++failures;
                    return;
                }
                std::string error;
                const JsonValue body =
                    JsonValue::parse(created.body, error, 64);
                if (!error.empty()) {
                    ++failures;
                    return;
                }
                const std::string id = body.find("id")->string;
                ids[static_cast<std::size_t>(index)] = id;
                for (int message = 0; message < 4; ++message) {
                    const auto response = server.handle_request(call(
                        "POST", "/v1/sessions/" + id + "/messages",
                        "{\"role\":\"user\",\"content\":\"m" +
                            std::to_string(message) + "\"}"));
                    if (response.status != 200) {
                        ++failures;
                    }
                }
            });
        }
        for (auto& writer : writers) {
            writer.join();
        }
    }
    EXPECT_EQ(failures.load(), 0);
    {
        ApiServer restored(*engine, model.string(), config);
        const auto list = restored.handle_request(call("GET", "/v1/sessions"));
        ASSERT_EQ(list.status, 200);
        std::string error;
        const JsonValue body = JsonValue::parse(list.body, error, 64);
        ASSERT_TRUE(error.empty());
        EXPECT_EQ(body.find("data")->array.size(), 6U);
        for (const auto& id : ids) {
            const auto fetched = restored.handle_request(
                call("GET", "/v1/sessions/" + id));
            ASSERT_EQ(fetched.status, 200);
            const JsonValue session =
                JsonValue::parse(fetched.body, error, 64);
            EXPECT_EQ(session.find("message_count")->as_int(), 4);
        }
    }
    std::filesystem::remove_all(directory);
}

TEST(ServerApiTest, RestModelLifecycleRetriesAndFailureKeepOldModel)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() /
        ("nexus-model-reliability-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()));
    std::filesystem::create_directories(directory);
    const std::filesystem::path second = directory / "second.gguf";
    std::filesystem::copy_file(model, second,
                               std::filesystem::copy_options::overwrite_existing);
    const std::filesystem::path bad = directory / "bad.gguf";
    {
        std::ofstream file(bad, std::ios::binary);
        file << "not a gguf";
    }

    EngineOptions options;
    options.threads = 1;
    options.context_length = 128;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    ApiServer server(std::move(engine), model.string(), config, options);
    const auto call = [&](const std::string& method,
                          const std::string& path,
                          const std::string& body = {}) {
        HttpRequest value = request(method, path, body);
        value.headers["authorization"] = "Bearer secret";
        return server.handle_request(value);
    };
    const auto load_body = [](const std::filesystem::path& path) {
        JsonValue body = JsonValue::make_object();
        body.object["path"] = JsonValue::make_string(path.string());
        return body.dump();
    };
    const auto parse = [](const HttpResponse& response) {
        std::string error;
        JsonValue value = JsonValue::parse(response.body, error, 64);
        EXPECT_TRUE(error.empty()) << error << " body=" << response.body;
        return value;
    };
    const auto wait_loaded = [&](const std::string& id) {
        for (int attempt = 0; attempt < 400; ++attempt) {
            const auto response = call("GET", "/v1/models/" + id + "/status");
            if (response.status == 200) {
                const JsonValue body = parse(response);
                if (body.find("state") != nullptr &&
                    body.find("state")->string == "loaded") {
                    return true;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    };
    const auto wait_error = [&](const std::string& id) {
        for (int attempt = 0; attempt < 400; ++attempt) {
            const auto response = call("GET", "/v1/models/" + id + "/status");
            if (response.status == 200) {
                const JsonValue body = parse(response);
                if (body.find("state") != nullptr &&
                    body.find("state")->string == "error") {
                    return true;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    };

    ASSERT_EQ(call("POST", "/v1/models/unload").status, 200);
    for (int cycle = 0; cycle < 3; ++cycle) {
        ASSERT_EQ(call("POST", "/v1/models/load", load_body(second)).status,
                  202);
        ASSERT_TRUE(wait_loaded("second.gguf")) << "cycle " << cycle;
        ASSERT_EQ(call("POST", "/v1/chat/completions",
                       R"({"messages":[{"role":"user","content":"a"}],)"
                       R"("max_tokens":2,"temperature":0})")
                      .status,
                  200);
        ASSERT_EQ(call("POST", "/v1/models/unload").status, 200);
        ASSERT_EQ(call("POST", "/v1/chat/completions",
                       R"({"messages":[{"role":"user","content":"a"}],)"
                       R"("max_tokens":1})")
                      .status,
                  503);
    }

    ASSERT_EQ(call("POST", "/v1/models/load", load_body(second)).status, 202);
    ASSERT_TRUE(wait_loaded("second.gguf"));
    ASSERT_EQ(call("POST", "/v1/models/load", load_body(bad)).status, 202);
    ASSERT_TRUE(wait_error("bad.gguf"));
    EXPECT_EQ(call("POST", "/v1/chat/completions",
                   R"({"messages":[{"role":"user","content":"a"}],)"
                   R"("max_tokens":2,"temperature":0})")
                  .status,
              200);
    EXPECT_NE(call("GET", "/v1/models").body.find("second.gguf"),
              std::string::npos);

    std::atomic<int> status_failures{0};
    ASSERT_EQ(call("POST", "/v1/models/load", load_body(model)).status, 202);
    std::vector<std::thread> readers;
    for (int thread = 0; thread < 4; ++thread) {
        readers.emplace_back([&]() {
            for (int request_index = 0; request_index < 10;
                 ++request_index) {
                const auto response =
                    call("GET", "/v1/models/stories260K.gguf/status");
                if (response.status != 200 &&
                    response.status != 404) {
                    ++status_failures;
                }
            }
        });
    }
    for (auto& reader : readers) {
        reader.join();
    }
    EXPECT_EQ(status_failures.load(), 0);
    EXPECT_TRUE(wait_loaded("stories260K.gguf"));

    std::filesystem::remove_all(directory);
}

TEST(ServerApiTest, ToolContextBudgetAcrossSupportedSizes)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    for (std::uint32_t context : {256U, 512U, 1024U, 2048U}) {
        EngineOptions options;
        options.threads = 1;
        options.context_length = context;
        options.backend = BackendPreference::cpu;
        auto engine = Engine::load(model, options);
        ApiServer server(*engine, model.string(), ApiServer::Config{});
        HttpRequest value = request(
            "POST", "/v1/chat/completions",
            R"({"messages":[{"role":"user","content":"a"}],"max_tokens":1,)"
            R"("tools":[{"type":"function","function":{"name":"clock",)"
            R"("parameters":{"type":"object","properties":{}}}}],)"
            R"("tool_choice":{"type":"function","function":{"name":"clock"}}})");
        const HttpResponse response = server.handle_request(value);
        if (response.status == 200) {
            EXPECT_NE(response.body.find("\"name\":\"clock\""),
                      std::string::npos) << "context " << context
                                         << " body=" << response.body;
            EXPECT_NE(response.body.find("\"auto_executed\":false"),
                      std::string::npos) << "context " << context
                                         << " body=" << response.body;
        } else {
            EXPECT_EQ(response.status, 422) << "context " << context
                                            << " body=" << response.body;
            const bool clear_error =
                response.body.find("context_error") != std::string::npos ||
                response.body.find("tool_call_error") != std::string::npos;
            EXPECT_TRUE(clear_error) << response.body;
        }
    }
    EngineOptions oversized;
    oversized.threads = 1;
    oversized.context_length = 4096;
    oversized.backend = BackendPreference::cpu;
    EXPECT_THROW((void)Engine::load(model, oversized), Error);
}

TEST(ServerApiTest, CompletionValidationAndGeneration)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer server(*engine, model.string(), ApiServer::Config{});

    auto response = server.handle_request(
        request("POST", "/v1/completions", R"({"prompt":""})"));
    EXPECT_EQ(response.status, 400);

    response = server.handle_request(request(
        "POST", "/v1/completions",
        R"({"prompt":"a","stream":true})"));
    EXPECT_EQ(response.status, 501);

    response = server.handle_request(request(
        "POST", "/v1/completions",
        R"({"prompt":"a","max_tokens":1,"temperature":0})"));
    EXPECT_EQ(response.status, 200) << response.body;
    EXPECT_NE(response.body.find("\"choices\""), std::string::npos);
    EXPECT_NE(response.body.find("\"usage\""), std::string::npos);

    response = server.handle_request(request(
        "POST", "/v1/chat/completions",
        R"({"messages":[{"role":"user","content":"a"}],"max_tokens":1,"temperature":0})"));
    EXPECT_EQ(response.status, 200) << response.body;
    EXPECT_NE(response.body.find("assistant"), std::string::npos);
}

TEST(ServerApiTest, NodeReportsApiLimits)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.worker_threads = 3;
    config.max_queue = 7;
    config.max_generation_inflight = 2;
    config.generation_queue_capacity = 5;
    config.generation_queue_timeout_ms = 2500;
    config.max_requests_per_second = 42;
    config.request_timeout_ms = 1234;
    ApiServer server(*engine, model.string(), config);
    const auto response = server.handle_request(request("GET", "/v1/node"));
    ASSERT_EQ(response.status, 200) << response.body;
    std::string error;
    const JsonValue body = JsonValue::parse(response.body, error);
    ASSERT_TRUE(error.empty()) << error;
    EXPECT_EQ(body.find("api_worker_threads")->as_int(), 3);
    EXPECT_EQ(body.find("api_max_queue")->as_int(), 7);
    EXPECT_EQ(body.find("generation_max_inflight")->as_int(), 2);
    EXPECT_EQ(body.find("generation_queue_capacity")->as_int(), 5);
    EXPECT_EQ(body.find("api_rate_limit_per_second")->as_int(), 42);
    EXPECT_EQ(body.find("api_request_timeout_ms")->as_int(), 1234);
}

TEST(ServerApiTest, PrometheusMetricsExposeRuntimeAndAdmission)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer server(*engine, model.string(), ApiServer::Config{});
    const auto response = server.handle_request(request("GET", "/metrics"));
    EXPECT_EQ(response.status, 200) << response.body;
    EXPECT_NE(response.content_type.find("text/plain"), std::string::npos);
    EXPECT_NE(response.body.find("nexus_generation_active"),
              std::string::npos);
    EXPECT_NE(response.body.find("nexus_generation_rejected_total"),
              std::string::npos);
    EXPECT_NE(response.body.find("nexus_generation_disconnected_total"),
              std::string::npos);
    EXPECT_NE(response.body.find("nexus_http_requests_total"),
              std::string::npos);
    EXPECT_NE(response.body.find("nexus_ram_total_bytes"),
              std::string::npos);
}

TEST(ServerApiTest, SerializesCorsPreflightHeaders)
{
    HttpResponse response;
    response.status = 204;
    response.body.clear();
    response.cors_origin = "http://127.0.0.1:4174";
    response.cors_preflight = true;
    const std::string serialized = serialize_http_response(response);
    EXPECT_NE(serialized.find("HTTP/1.1 204 No Content"), std::string::npos);
    EXPECT_NE(serialized.find(
                  "Access-Control-Allow-Origin: http://127.0.0.1:4174"),
              std::string::npos);
    EXPECT_NE(serialized.find("Access-Control-Allow-Methods:"),
              std::string::npos);
    EXPECT_NE(serialized.find("Access-Control-Allow-Headers:"),
              std::string::npos);
}

TEST(ServerApiTest, SerializesRetryAfterHeader)
{
    HttpResponse response;
    response.status = 503;
    response.body = R"({"error":{"type":"server_busy"}})";
    response.retry_after = "3";
    const std::string serialized = serialize_http_response(response);
    EXPECT_NE(serialized.find("HTTP/1.1 503 Service Unavailable"),
              std::string::npos);
    EXPECT_NE(serialized.find("Retry-After: 3\r\n"), std::string::npos);
    EXPECT_NE(serialized.find("\"server_busy\""), std::string::npos);
}

TEST(ServerApiTest, LanBindRequiresApiKey)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.host = "0.0.0.0";
    config.port = 0;
    config.allow_insecure_lan = true;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    EXPECT_FALSE(server.start(error));
    EXPECT_NE(error.find("API key"), std::string::npos) << error;
}

TEST(ServerApiTest, StreamsSseCompletionChunks)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer server(*engine, model.string(), ApiServer::Config{});

    std::string output;
    HttpResponse early;
    const bool handled = server.handle_stream_request(
        request("POST", "/v1/completions",
                R"({"prompt":"a","max_tokens":2,"temperature":0,"stream":true})"),
        [&](std::string_view chunk) {
            output.append(chunk);
            return true;
        },
        early);
    ASSERT_TRUE(handled);
    EXPECT_NE(output.find("HTTP/1.1 200 OK"), std::string::npos);
    EXPECT_NE(output.find("Content-Type: text/event-stream"), std::string::npos);
    EXPECT_NE(output.find("\"object\":\"text_completion\""), std::string::npos);
    EXPECT_NE(output.find("data: [DONE]"), std::string::npos);
    EXPECT_NE(output.find("\"usage\""), std::string::npos);

    std::string chat_output;
    const bool chat_handled = server.handle_stream_request(
        request("POST", "/v1/chat/completions",
                R"({"messages":[{"role":"user","content":"a"}],"max_tokens":1,"temperature":0,"stream":true})"),
        [&](std::string_view chunk) {
            chat_output.append(chunk);
            return true;
        },
        early);
    ASSERT_TRUE(chat_handled);
    EXPECT_NE(chat_output.find("chat.completion.chunk"), std::string::npos);
    EXPECT_NE(chat_output.find("\"role\":\"assistant\""), std::string::npos);
    EXPECT_NE(chat_output.find("data: [DONE]"), std::string::npos);

    // Non-streaming direct calls still reject stream=true explicitly.
    const auto response = server.handle_request(request(
        "POST", "/v1/completions",
        R"({"prompt":"a","stream":true})"));
    EXPECT_EQ(response.status, 501);
}

TEST(ServerApiTest, GenerationAdmissionRejectsSecondRequestAndRecovers)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 256;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.max_generation_inflight = 1;
    config.generation_queue_capacity = 0;
    config.generation_queue_timeout_ms = 0;
    ApiServer server(*engine, model.string(), config);

    std::promise<void> first_token;
    std::promise<void> release_first;
    std::atomic<bool> token_signaled{false};
    std::thread first([&]() {
        HttpResponse early;
        (void)server.handle_stream_request(
            request("POST", "/v1/chat/completions",
                    R"({"messages":[{"role":"user","content":"Once upon a time"}],)"
                    R"("max_tokens":16,"temperature":0,"stream":true})"),
            [&](std::string_view chunk) {
                if (!token_signaled.load() &&
                    chunk.find("\"content\":\"") != std::string_view::npos &&
                    chunk.find("\"content\":\"\"") == std::string_view::npos) {
                    token_signaled.store(true);
                    first_token.set_value();
                    release_first.get_future().wait();
                }
                return true;
            },
            early);
    });
    ASSERT_EQ(first_token.get_future().wait_for(std::chrono::seconds(10)),
              std::future_status::ready);
    const auto busy = server.handle_request(request(
        "POST", "/v1/chat/completions",
        R"({"messages":[{"role":"user","content":"a"}],)"
        R"("max_tokens":4,"temperature":0})"));
    EXPECT_EQ(busy.status, 503) << busy.body;
    EXPECT_NE(busy.body.find("server_busy"), std::string::npos);
    EXPECT_FALSE(busy.retry_after.empty());
    release_first.set_value();
    first.join();
    const auto after = server.handle_request(request(
        "POST", "/v1/chat/completions",
        R"({"messages":[{"role":"user","content":"a"}],)"
        R"("max_tokens":4,"temperature":0})"));
    EXPECT_EQ(after.status, 200) << after.body;
}

#if defined(_WIN32)
namespace {

std::string http_roundtrip(std::uint16_t port, const std::string& request)
{
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return {};
    }
    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client == INVALID_SOCKET) {
        WSACleanup();
        return {};
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    if (connect(client, reinterpret_cast<sockaddr*>(&address),
                sizeof(address)) == SOCKET_ERROR) {
        closesocket(client);
        WSACleanup();
        return {};
    }
    send(client, request.data(), static_cast<int>(request.size()), 0);
    std::string response;
    char buffer[4096];
    while (true) {
        const int received = recv(client, buffer, sizeof(buffer), 0);
        if (received <= 0) {
            break;
        }
        response.append(buffer, static_cast<std::size_t>(received));
    }
    closesocket(client);
    WSACleanup();
    return response;
}

} // namespace

TEST(ServerSocketTest, DeletesSessionOverLoopback)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    config.port = 0;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;
    HttpRequest create = request("POST", "/v1/sessions", "{}");
    create.headers["authorization"] = "Bearer secret";
    const auto created = server.handle_request(create);
    ASSERT_EQ(created.status, 200) << created.body;
    std::string parse_error;
    const JsonValue body = JsonValue::parse(created.body, parse_error, 64);
    ASSERT_TRUE(parse_error.empty());
    const std::string id = body.find("id")->string;
    const std::string raw =
        "DELETE /v1/sessions/" + id + " HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "Authorization: Bearer secret\r\n"
        "Content-Length: 0\r\n\r\n";
    const std::string response = http_roundtrip(server.port(), raw);
    EXPECT_NE(response.find("HTTP/1.1 200 OK"), std::string::npos)
        << response;
    EXPECT_NE(response.find("\"deleted\":true"), std::string::npos)
        << response;
    server.stop();
}

TEST(ServerSocketTest, ChatAfterUnloadReturns503OverLoopback)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.api_key = "secret";
    config.port = 0;
    ApiServer server(std::move(engine), model.string(), config, options);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;

    const std::string unload = http_roundtrip(
        server.port(),
        "POST /v1/models/unload HTTP/1.1\r\nHost: 127.0.0.1\r\n"
        "Authorization: Bearer secret\r\nContent-Length: 2\r\n\r\n{}");
    ASSERT_NE(unload.find("HTTP/1.1 200 OK"), std::string::npos) << unload;

    const std::string chat_body =
        R"({"messages":[{"role":"user","content":"a"}],"max_tokens":1})";
    const std::string chat = http_roundtrip(
        server.port(),
        "POST /v1/chat/completions HTTP/1.1\r\nHost: 127.0.0.1\r\n"
        "Authorization: Bearer secret\r\nContent-Type: application/json\r\n"
        "Content-Length: " + std::to_string(chat_body.size()) + "\r\n\r\n" +
            chat_body);
    server.stop();
    EXPECT_NE(chat.find("HTTP/1.1 503 Service Unavailable"),
              std::string::npos) << chat;
    EXPECT_NE(chat.find("model_not_loaded"), std::string::npos) << chat;
}

TEST(ServerSocketTest, StreamsSseCompletionOverLoopback)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.host = "127.0.0.1";
    config.port = 0;
    config.request_timeout_ms = 10000;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;
    const std::uint16_t port = server.port();
    const std::string body =
        R"({"prompt":"a","max_tokens":2,"temperature":0,"stream":true})";
    const std::string response = http_roundtrip(
        port,
        "POST /v1/completions HTTP/1.1\r\nHost: localhost\r\n"
        "Content-Type: application/json\r\nContent-Length: " +
            std::to_string(body.size()) + "\r\n\r\n" + body);
    server.stop();
    EXPECT_NE(response.find("HTTP/1.1 200 OK"), std::string::npos);
    EXPECT_NE(response.find("Content-Type: text/event-stream"), std::string::npos);
    EXPECT_NE(response.find("data: "), std::string::npos);
    EXPECT_NE(response.find("data: [DONE]"), std::string::npos);
    EXPECT_EQ(response.find("Content-Length:"), std::string::npos);
}

TEST(ServerSocketTest, ServesConcurrentHealthClients)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.host = "127.0.0.1";
    config.port = 0;
    config.request_timeout_ms = 5000;
    config.worker_threads = 4;
    config.max_queue = 4;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;
    const std::uint16_t port = server.port();

    std::vector<std::string> responses(8);
    std::vector<std::thread> clients;
    for (std::size_t i = 0; i < responses.size(); ++i) {
        clients.emplace_back([port, &responses, i]() {
            responses[i] = http_roundtrip(
                port, "GET /health HTTP/1.1\r\nHost: localhost\r\n\r\n");
        });
    }
    for (auto& client : clients) {
        client.join();
    }
    server.stop();
    for (const auto& response : responses) {
        EXPECT_NE(response.find("HTTP/1.1 200 OK"), std::string::npos)
            << response;
    }
}

TEST(ServerSocketTest, RejectsWhenClientPoolIsFull)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.host = "127.0.0.1";
    config.port = 0;
    config.request_timeout_ms = 5000;
    config.worker_threads = 1;
    config.max_queue = 0;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;
    const std::uint16_t port = server.port();

    WSADATA wsa{};
    ASSERT_EQ(WSAStartup(MAKEWORD(2, 2), &wsa), 0);
    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_NE(client, INVALID_SOCKET);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    ASSERT_NE(connect(client, reinterpret_cast<sockaddr*>(&address),
                      sizeof(address)), SOCKET_ERROR);
    const std::string partial = "GET /health HTTP/1.1\r\nHost: localhost\r\n";
    ASSERT_GT(send(client, partial.data(), static_cast<int>(partial.size()), 0),
              0);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    const std::string response = http_roundtrip(
        port, "GET /health HTTP/1.1\r\nHost: localhost\r\n\r\n");
    closesocket(client);
    server.stop();
    WSACleanup();
    EXPECT_NE(response.find("503 Service Unavailable"), std::string::npos)
        << response;
    EXPECT_NE(response.find("client limit"), std::string::npos) << response;
}

TEST(ServerSocketTest, RejectsRequestsAboveRateLimit)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.host = "127.0.0.1";
    config.port = 0;
    config.request_timeout_ms = 5000;
    config.worker_threads = 2;
    config.max_queue = 2;
    config.max_requests_per_second = 1;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;
    const std::uint16_t port = server.port();
    const std::string first = http_roundtrip(
        port, "GET /health HTTP/1.1\r\nHost: localhost\r\n\r\n");
    const std::string second = http_roundtrip(
        port, "GET /health HTTP/1.1\r\nHost: localhost\r\n\r\n");
    server.stop();
    EXPECT_NE(first.find("HTTP/1.1 200 OK"), std::string::npos) << first;
    EXPECT_NE(second.find("429 Too Many Requests"), std::string::npos)
        << second;
}

TEST(ServerSocketTest, ClientDisconnectReleasesWorker)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 64;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.host = "127.0.0.1";
    config.port = 0;
    config.request_timeout_ms = 30000;
    config.worker_threads = 1;
    config.max_queue = 0;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;
    const std::uint16_t port = server.port();

    WSADATA wsa{};
    ASSERT_EQ(WSAStartup(MAKEWORD(2, 2), &wsa), 0);
    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_NE(client, INVALID_SOCKET);
    DWORD timeout = 5000;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    ASSERT_NE(connect(client, reinterpret_cast<sockaddr*>(&address),
                      sizeof(address)), SOCKET_ERROR);
    const std::string body =
        R"({"prompt":"Once upon a time","max_tokens":64,"temperature":0,"stream":true})";
    const std::string request =
        "POST /v1/completions HTTP/1.1\r\nHost: localhost\r\n"
        "Content-Type: application/json\r\nContent-Length: " +
        std::to_string(body.size()) + "\r\n\r\n" + body;
    ASSERT_GT(send(client, request.data(), static_cast<int>(request.size()), 0),
              0);
    char buffer[512];
    ASSERT_GT(recv(client, buffer, sizeof(buffer), 0), 0);
    closesocket(client);
    WSACleanup();
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    const std::string health = http_roundtrip(
        port, "GET /health HTTP/1.1\r\nHost: localhost\r\n\r\n");
    server.stop();
    EXPECT_NE(health.find("HTTP/1.1 200 OK"), std::string::npos) << health;
}

TEST(ServerSocketTest, SlowRequestTimesOutAndReleasesWorker)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.host = "127.0.0.1";
    config.port = 0;
    config.request_timeout_ms = 200;
    config.worker_threads = 1;
    config.max_queue = 0;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;
    const std::uint16_t port = server.port();

    WSADATA wsa{};
    ASSERT_EQ(WSAStartup(MAKEWORD(2, 2), &wsa), 0);
    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_NE(client, INVALID_SOCKET);
    DWORD timeout = 2000;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    ASSERT_NE(connect(client, reinterpret_cast<sockaddr*>(&address),
                      sizeof(address)), SOCKET_ERROR);
    const std::string partial = "GET /health HTTP/1.1\r\nHost: localhost\r\n";
    ASSERT_GT(send(client, partial.data(), static_cast<int>(partial.size()), 0),
              0);
    char buffer[1024];
    const int received = recv(client, buffer, sizeof(buffer), 0);
    closesocket(client);
    WSACleanup();
    server.stop();
    EXPECT_GE(received, 0);
    if (received > 0) {
        const std::string response(buffer, static_cast<std::size_t>(received));
        EXPECT_NE(response.find("400"), std::string::npos) << response;
    }
}

TEST(ServerSocketTest, ServesHealthOverLoopback)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    EngineOptions options;
    options.threads = 1;
    options.context_length = 32;
    options.backend = BackendPreference::cpu;
    auto engine = Engine::load(model, options);
    ApiServer::Config config;
    config.host = "127.0.0.1";
    config.port = 0;
    config.request_timeout_ms = 5000;
    ApiServer server(*engine, model.string(), config);
    std::string error;
    ASSERT_TRUE(server.start(error)) << error;
    const std::uint16_t port = server.port();
    EXPECT_NE(port, 0);
    const std::string response = http_roundtrip(
        port, "GET /health HTTP/1.1\r\nHost: localhost\r\n\r\n");
    server.stop();
    EXPECT_NE(response.find("HTTP/1.1 200 OK"), std::string::npos);
    EXPECT_NE(response.find("\"status\":\"ok\""), std::string::npos);
}

TEST(ServerGuiTest, ServesStaticFilesAndRejectsTraversal)
{
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() /
        ("nexus-gui-test-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()));
    std::filesystem::create_directories(dir);
    {
        std::ofstream(dir / "index.html") << "<h1>NEXUS</h1>";
        std::ofstream(dir / "styles.css") << "body{}";
        std::ofstream(dir / "secret.txt") << "inside";
    }
    const std::string gui_dir = dir.string();
    HttpResponse response;

    EXPECT_TRUE(gui_static_response(gui_dir, "/", response));
    EXPECT_EQ(response.status, 200);
    EXPECT_EQ(response.content_type, "text/html; charset=utf-8");
    EXPECT_NE(response.body.find("NEXUS"), std::string::npos);

    EXPECT_TRUE(gui_static_response(gui_dir, "/gui/", response));
    EXPECT_EQ(response.status, 200);

    EXPECT_TRUE(gui_static_response(gui_dir, "/styles.css", response));
    EXPECT_EQ(response.status, 200);
    EXPECT_EQ(response.content_type, "text/css; charset=utf-8");

    EXPECT_TRUE(gui_static_response(gui_dir, "/gui/styles.css", response));
    EXPECT_EQ(response.status, 200);

    // Traversal attempts are handled (not passed through) and rejected.
    EXPECT_TRUE(gui_static_response(gui_dir, "/gui/../secret.txt", response));
    EXPECT_EQ(response.status, 404);
    EXPECT_TRUE(
        gui_static_response(gui_dir, "/gui/%2e%2e/secret.txt", response));
    EXPECT_EQ(response.status, 404);
    EXPECT_TRUE(
        gui_static_response(gui_dir, "/gui/..%5csecret.txt", response));
    EXPECT_EQ(response.status, 404);

    // Missing files and non-servable extensions 404 on GUI routes.
    EXPECT_TRUE(gui_static_response(gui_dir, "/gui/missing.js", response));
    EXPECT_EQ(response.status, 404);
    EXPECT_TRUE(gui_static_response(gui_dir, "/gui/index.html.bak", response));
    EXPECT_EQ(response.status, 404);

    // API routes and unknown root paths are not GUI routes.
    EXPECT_FALSE(gui_static_response(gui_dir, "/v1/models", response));
    EXPECT_FALSE(gui_static_response(gui_dir, "/health", response));
    EXPECT_FALSE(gui_static_response(gui_dir, "/unknown", response));

    // Empty gui_dir disables serving entirely.
    EXPECT_FALSE(gui_static_response("", "/", response));

    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}
TEST(ServerGuiApiTest, ParsesSavedConversationFormat)
{
    const SavedConversation parsed = parse_saved_conversation(
        "# NEXUS CLI session\n# name: test\n# created: 2026-12-01\n"
        "You: hello\ncontinued\n\\You: not a role line\n"
        "NEXUS: hi\n\nAssistant: saved\n\\\\backslash\n",
        "fallback");
    EXPECT_EQ(parsed.name, "test");
    EXPECT_EQ(parsed.created, "2026-12-01");
    ASSERT_EQ(parsed.messages.size(), 3U);
    EXPECT_EQ(parsed.messages[0].role, "user");
    EXPECT_EQ(parsed.messages[0].content,
              "hello\ncontinued\nYou: not a role line");
    EXPECT_EQ(parsed.messages[1].content, "hi");
    EXPECT_EQ(parsed.messages[2].content, "saved\n\\backslash");
}

TEST(ServerGuiApiTest, SavedConversationListReadAndTraversal)
{
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() /
        ("nexus-saved-test-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()));
    std::filesystem::create_directories(dir / "conversations");
    {
        std::ofstream(dir / "conversations" / "a.txt")
            << "# NEXUS CLI session\n# name: A\nYou: q\nNEXUS: a\n";
        std::ofstream(dir / "secret.txt") << "You: secret\n";
    }
    const JsonValue list = saved_conversations_list(dir / "conversations");
    ASSERT_NE(list.find("data"), nullptr);
    ASSERT_EQ(list.find("data")->array.size(), 1U);
    EXPECT_EQ(list.find("data")->array[0].find("message_count")->as_int(), 2);

    JsonValue result;
    int status = 0;
    std::string error;
    EXPECT_TRUE(saved_conversation_read(dir / "conversations", "a.txt",
                                         result, status, error));
    EXPECT_EQ(result.find("messages")->array.size(), 2U);
    EXPECT_FALSE(saved_conversation_read(dir / "conversations",
                                          "../secret.txt", result, status,
                                          error));
    EXPECT_FALSE(saved_conversation_read(dir / "conversations", "a.md",
                                          result, status, error));
    EXPECT_EQ(status, 400);
    {
        std::ofstream(dir / "conversations" / "b.txt") << "You: b\n";
        std::ofstream(dir / "conversations" / "keep.md") << "keep\n";
    }
    const JsonValue deleted =
        saved_conversations_delete_all(dir / "conversations");
    EXPECT_EQ(deleted.find("deleted")->as_int(), 2);
    EXPECT_EQ(deleted.find("failed")->as_int(), 0);
    EXPECT_FALSE(std::filesystem::exists(dir / "conversations" / "a.txt"));
    EXPECT_FALSE(std::filesystem::exists(dir / "conversations" / "b.txt"));
    EXPECT_TRUE(std::filesystem::exists(dir / "conversations" / "keep.md"));
    EXPECT_TRUE(std::filesystem::exists(dir / "secret.txt"));
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerGuiApiTest, CatalogAndPreferences)
{
    const JsonValue catalog = catalog_list({});
    ASSERT_NE(catalog.find("data"), nullptr);
    EXPECT_FALSE(catalog.find("data")->array.empty());
    EXPECT_TRUE(catalog.find("download_supported")->as_bool(false));

    const std::filesystem::path file =
        std::filesystem::temp_directory_path() /
        ("nexus-preferences-test-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()) +
         ".ini");
    {
        std::ofstream(file) << "# keep\nother=1\nresponse_language=en\n";
    }
    EXPECT_EQ(preferences_get(file).find("response_language")->as_string(),
              "en");
    std::string parse_error;
    const JsonValue body =
        JsonValue::parse(R"({"response_language":"ja"})", parse_error);
    JsonValue result;
    int status = 0;
    std::string error;
    ASSERT_TRUE(preferences_update(file, body, result, status, error))
        << error;
    EXPECT_EQ(result.find("response_language")->as_string(), "ja");
    std::ifstream input(file);
    const std::string contents((std::istreambuf_iterator<char>(input)),
                               std::istreambuf_iterator<char>());
    EXPECT_NE(contents.find("# keep"), std::string::npos);
    EXPECT_NE(contents.find("other=1"), std::string::npos);
    const JsonValue bad =
        JsonValue::parse(R"({"response_language":"xx"})", parse_error);
    EXPECT_FALSE(preferences_update(file, bad, result, status, error));
    EXPECT_EQ(status, 400);
    std::error_code error_code;
    std::filesystem::remove(file, error_code);
}

TEST(ServerCatalogDownloadTest, Sha256KnownVectorsAndPercent)
{
    EXPECT_EQ(sha256_hex("", 0),
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(sha256_hex("abc", 3),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(download_percent(0, 0), 0);
    EXPECT_EQ(download_percent(50, 200), 25);
    EXPECT_EQ(download_percent(300, 200), 100);
}

namespace {

std::filesystem::path download_test_dir(const char* name)
{
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() /
        (std::string("nexus-") + name + "-test-" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count()));
    std::filesystem::create_directories(dir);
    return dir;
}

nexus::shared::CatalogModel fake_catalog_model(const std::string& payload)
{
    nexus::shared::CatalogModel model;
    model.id = "test-model";
    model.file_name = "test.gguf";
    model.download_url = "https://example.invalid/test.gguf";
    model.file_size_bytes = payload.size();
    model.sha256 = sha256_hex(payload.data(), payload.size());
    return model;
}

bool wait_download_state(CatalogDownloader& downloader,
                         const nexus::shared::CatalogModel& model,
                         DownloadState expected)
{
    for (int attempt = 0; attempt < 300; ++attempt) {
        if (downloader.status(model).state == expected) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

} // namespace

TEST(ServerCatalogDownloadTest, CompletesVerifiesAndNeverOverwrites)
{
    const std::filesystem::path dir = download_test_dir("download");
    const std::string payload = "hello gguf payload";
    const auto model = fake_catalog_model(payload);
    CatalogDownloader downloader(
        dir,
        [&payload](const std::string&, const std::filesystem::path& part,
                   const std::atomic<bool>&,
                   const std::function<void(std::uint64_t)>& progress,
                   std::string&) {
            std::ofstream output(part, std::ios::binary);
            output << payload;
            progress(payload.size());
            return true;
        });
    EXPECT_EQ(downloader.start(model).http_status, 202);
    ASSERT_TRUE(wait_download_state(downloader, model,
                                    DownloadState::completed));
    EXPECT_TRUE(std::filesystem::exists(dir / "test.gguf"));
    EXPECT_FALSE(std::filesystem::exists(dir / "test.gguf.part"));
    const auto again = downloader.start(model);
    EXPECT_EQ(again.http_status, 200);
    EXPECT_EQ(again.status.state, DownloadState::already_installed);
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerCatalogDownloadTest, ShaMismatchFailsAndDeletesPart)
{
    const std::filesystem::path dir = download_test_dir("download-sha");
    const std::string payload = "hello gguf payload";
    const auto model = fake_catalog_model(payload);
    CatalogDownloader downloader(
        dir,
        [&payload](const std::string&, const std::filesystem::path& part,
                   const std::atomic<bool>&,
                   const std::function<void(std::uint64_t)>&, std::string&) {
            std::ofstream output(part, std::ios::binary);
            output << std::string(payload.size(), 'x');
            return true;
        });
    EXPECT_EQ(downloader.start(model).http_status, 202);
    ASSERT_TRUE(
        wait_download_state(downloader, model, DownloadState::failed));
    EXPECT_FALSE(std::filesystem::exists(dir / "test.gguf"));
    EXPECT_FALSE(std::filesystem::exists(dir / "test.gguf.part"));
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerCatalogDownloadTest, BusyConflictAndCancel)
{
    const std::filesystem::path dir = download_test_dir("download-cancel");
    const auto model = fake_catalog_model("hello gguf payload");
    CatalogDownloader downloader(
        dir,
        [](const std::string&, const std::filesystem::path& part,
           const std::atomic<bool>& cancel,
           const std::function<void(std::uint64_t)>& progress,
           std::string& error) {
            std::ofstream output(part, std::ios::binary);
            output << "partial";
            progress(7);
            while (!cancel.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            error = "download cancelled";
            return false;
        });
    EXPECT_EQ(downloader.start(model).http_status, 202);
    auto other = model;
    other.id = "other-model";
    other.file_name = "other.gguf";
    EXPECT_EQ(downloader.start(other).http_status, 409);
    EXPECT_EQ(downloader.start(model).http_status, 202);
    EXPECT_TRUE(downloader.cancel(model.id));
    ASSERT_TRUE(
        wait_download_state(downloader, model, DownloadState::cancelled));
    // The partial file is kept so the next start resumes from it.
    EXPECT_TRUE(std::filesystem::exists(dir / "test.gguf.part"));
    EXPECT_TRUE(downloader.status(model).resumable);
    EXPECT_FALSE(downloader.cancel(model.id));
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}


TEST(ServerCatalogDownloadTest, ResumeFromKeptPartPrefix)
{
    const std::filesystem::path dir = download_test_dir("download-resume");
    const std::string payload = "hello gguf payload, resumed";
    const auto model = fake_catalog_model(payload);
    // A previous interrupted download left a strict prefix behind.
    {
        std::ofstream output(dir / "test.gguf.part", std::ios::binary);
        output << payload.substr(0, 10);
    }
    std::uint64_t saw_existing = 0;
    CatalogDownloader downloader(
        dir,
        [&payload, &saw_existing](
            const std::string&, const std::filesystem::path& part,
            const std::atomic<bool>&,
            const std::function<void(std::uint64_t)>& progress,
            std::string&) {
            std::error_code error_code;
            saw_existing = std::filesystem::file_size(part, error_code);
            // Transport contract: append the remainder, report cumulative.
            std::ofstream output(part, std::ios::binary | std::ios::app);
            output << payload.substr(saw_existing);
            progress(payload.size());
            return true;
        });
    const auto started = downloader.start(model);
    EXPECT_EQ(started.http_status, 202);
    EXPECT_EQ(started.status.resumed_bytes, 10U);
    EXPECT_TRUE(started.status.resumable);
    ASSERT_TRUE(wait_download_state(downloader, model,
                                    DownloadState::completed));
    EXPECT_EQ(saw_existing, 10U);
    EXPECT_TRUE(std::filesystem::exists(dir / "test.gguf"));
    EXPECT_FALSE(downloader.status(model).resumable);
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerCatalogDownloadTest, TransientFailureRetriesAndResumes)
{
    const std::filesystem::path dir = download_test_dir("download-retry");
    const std::string payload = "hello gguf payload, retried";
    const auto model = fake_catalog_model(payload);
    int calls = 0;
    CatalogDownloader::Options options;
    options.max_attempts = 3;
    options.retry_delay_ms = 1;
    CatalogDownloader downloader(
        dir,
        [&payload, &calls](const std::string&,
                           const std::filesystem::path& part,
                           const std::atomic<bool>&,
                           const std::function<void(std::uint64_t)>& progress,
                           std::string& error) {
            ++calls;
            if (calls == 1) {
                std::ofstream output(part, std::ios::binary);
                output << payload.substr(0, 8);
                progress(8);
                error = "WinHttpReadData failed (WinHTTP error 12030)";
                return false;
            }
            std::error_code error_code;
            const std::uint64_t existing =
                std::filesystem::file_size(part, error_code);
            std::ofstream output(part, std::ios::binary | std::ios::app);
            output << payload.substr(existing);
            progress(payload.size());
            return true;
        },
        options);
    EXPECT_EQ(downloader.start(model).http_status, 202);
    ASSERT_TRUE(wait_download_state(downloader, model,
                                    DownloadState::completed));
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(downloader.status(model).attempt, 2);
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerCatalogDownloadTest, ClientErrorDoesNotRetry)
{
    const std::filesystem::path dir = download_test_dir("download-404");
    const auto model = fake_catalog_model("hello gguf payload");
    int calls = 0;
    CatalogDownloader::Options options;
    options.retry_delay_ms = 1;
    CatalogDownloader downloader(
        dir,
        [&calls](const std::string&, const std::filesystem::path&,
                 const std::atomic<bool>&,
                 const std::function<void(std::uint64_t)>&,
                 std::string& error) {
            ++calls;
            error = "download failed: HTTP 404 from example.invalid";
            return false;
        },
        options);
    EXPECT_EQ(downloader.start(model).http_status, 202);
    ASSERT_TRUE(
        wait_download_state(downloader, model, DownloadState::failed));
    EXPECT_EQ(calls, 1);
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerCatalogDownloadTest, SpaceAndEtaHelpers)
{
    constexpr std::uint64_t gib = 1024ULL * 1024 * 1024;
    EXPECT_TRUE(download_space_sufficient(10 * gib, 4 * gib, 0));
    EXPECT_FALSE(download_space_sufficient(2 * gib, 4 * gib, 0));
    // A kept 3 GiB prefix only needs the remaining 1 GiB (+ margin).
    EXPECT_TRUE(download_space_sufficient(2 * gib, 4 * gib, 3 * gib));
    EXPECT_FALSE(download_space_sufficient(gib / 2, 4 * gib, 3 * gib));
    EXPECT_DOUBLE_EQ(download_eta_seconds(50, 100, 25.0), 2.0);
    EXPECT_DOUBLE_EQ(download_eta_seconds(100, 100, 0.0), 0.0);
    EXPECT_DOUBLE_EQ(download_eta_seconds(50, 100, 0.0), -1.0);
}

TEST(ServerGuiApiTest, InstalledModelsReadsGgufArchitecture)
{
    const std::filesystem::path dir = download_test_dir("installed");
    const auto put_u32 = [](std::ofstream& output, std::uint32_t value) {
        for (int i = 0; i < 4; ++i) {
            output.put(static_cast<char>((value >> (i * 8)) & 0xff));
        }
    };
    const auto put_u64 = [](std::ofstream& output, std::uint64_t value) {
        for (int i = 0; i < 8; ++i) {
            output.put(static_cast<char>((value >> (i * 8)) & 0xff));
        }
    };
    const auto put_str = [&](std::ofstream& output, const std::string& text) {
        put_u64(output, text.size());
        output << text;
    };
    {
        std::ofstream output(dir / "synth.gguf", std::ios::binary);
        output << "GGUF";
        put_u32(output, 3);
        put_u64(output, 0);
        put_u64(output, 2);
        put_str(output, "tokenizer.ggml.tokens");
        put_u32(output, 9);
        put_u32(output, 8);
        put_u64(output, 2);
        put_str(output, "a");
        put_str(output, "bb");
        put_str(output, "general.architecture");
        put_u32(output, 8);
        put_str(output, "qwen2");
    }
    {
        std::ofstream output(dir / "bad.gguf", std::ios::binary);
        output << "NOPE....";
    }
    {
        std::ofstream output(dir / "ignore.txt");
        output << "not a model";
    }
    EXPECT_EQ(gguf_architecture(dir / "synth.gguf"), "qwen2");
    EXPECT_TRUE(gguf_architecture(dir / "bad.gguf").empty());
    const JsonValue list = installed_models_list(dir);
    ASSERT_NE(list.find("data"), nullptr);
    ASSERT_EQ(list.find("data")->array.size(), 2U);
    const JsonValue& bad = list.find("data")->array[0];
    EXPECT_EQ(bad.find("support")->as_string(), "unknown");
    EXPECT_TRUE(bad.find("architecture")->is_null());
    const JsonValue& synth = list.find("data")->array[1];
    EXPECT_EQ(synth.find("architecture")->as_string(), "qwen2");
    EXPECT_EQ(synth.find("support")->as_string(), "supported");
    EXPECT_TRUE(synth.find("runtime_supported")->as_bool(false));
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerGuiApiTest, UnloadedServerCatalogAndDownloadRoutes)
{
    const std::filesystem::path dir = download_test_dir("routes");
    ApiServer::Config config;
    config.models_dir = dir.string();
    config.preferences_file = (dir / "preferences.ini").string();
    EngineOptions options;
    options.threads = 1;
    options.backend = BackendPreference::cpu;
    // No model loaded: the GUI-first startup state.
    ApiServer server(std::unique_ptr<Engine>{}, "", config, options);
    const auto parse = [](const HttpResponse& response) {
        std::string error;
        JsonValue value = JsonValue::parse(response.body, error, 64);
        EXPECT_TRUE(error.empty()) << error << " body=" << response.body;
        return value;
    };
    const HttpResponse health = server.handle_request(request("GET", "/health"));
    ASSERT_EQ(health.status, 200);
    EXPECT_FALSE(parse(health).find("model_loaded")->as_bool(true));

    const HttpResponse chat = server.handle_request(request(
        "POST", "/v1/chat/completions",
        R"({"messages":[{"role":"user","content":"hi"}]})"));
    EXPECT_EQ(chat.status, 503);
    EXPECT_NE(chat.body.find("model_not_loaded"), std::string::npos);

    const HttpResponse catalog =
        server.handle_request(request("GET", "/v1/catalog"));
    ASSERT_EQ(catalog.status, 200);
    const JsonValue catalog_body = parse(catalog);
    ASSERT_EQ(catalog_body.find("data")->array.size(), 15U);
    bool saw_recommended = false;
    for (const JsonValue& entry : catalog_body.find("data")->array) {
        EXPECT_NE(entry.find("download"), nullptr);
        if (entry.find("recommended")->as_bool(false)) {
            saw_recommended = true;
            EXPECT_EQ(entry.find("id")->as_string(),
                      "qwen2.5-7b-instruct-q4km");
        }
    }
    EXPECT_TRUE(saw_recommended);

    const HttpResponse installed =
        server.handle_request(request("GET", "/v1/installed-models"));
    ASSERT_EQ(installed.status, 200);
    EXPECT_TRUE(parse(installed).find("data")->array.empty());

    const HttpResponse idle = server.handle_request(
        request("GET", "/v1/catalog/qwen2.5-7b-instruct-q4km/download"));
    ASSERT_EQ(idle.status, 200);
    EXPECT_EQ(parse(idle).find("state")->as_string(), "idle");

    EXPECT_EQ(server.handle_request(
                      request("POST", "/v1/catalog/nope/download"))
                  .status,
              404);
    EXPECT_EQ(server.handle_request(
                      request("DELETE",
                              "/v1/catalog/qwen2.5-7b-instruct-q4km/download"))
                  .status,
              409);
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerAppUpdateTest, ParsesReleaseChecksumsAndVersions)
{
    LatestRelease release;
    std::string error;
    ASSERT_TRUE(parse_latest_release(
        R"({"tag_name":"v1.3.0","assets":[)"
        R"({"name":"NEXUS-Setup.exe","size":12345},)"
        R"({"name":"checksums.txt","size":200}]})",
        release, error)) << error;
    EXPECT_EQ(release.version, "1.3.0");
    EXPECT_EQ(release.setup_size_bytes, 12345U);
    EXPECT_EQ(setup_download_url(release.version),
              "https://github.com/heru0729/NEXUS/releases/download/"
              "v1.3.0/NEXUS-Setup.exe");
    EXPECT_FALSE(parse_latest_release(
        R"({"tag_name":"v1.3.0","assets":[{"name":"NEXUS-Setup.exe"}]})",
        release, error));
    EXPECT_FALSE(parse_latest_release(
        R"({"tag_name":"../../evil","assets":[]})", release, error));

    std::string sha;
    const std::string digest(64, 'a');
    ASSERT_TRUE(parse_checksums_entry(
        "# NEXUS distribution: unified-cli\n" + digest +
            "  NEXUS-Setup.exe\n" + std::string(64, 'b') +
            "  NEXUS-windows-x64.zip\n",
        "NEXUS-Setup.exe", sha));
    EXPECT_EQ(sha, digest);
    EXPECT_FALSE(parse_checksums_entry("not-a-digest  NEXUS-Setup.exe\n",
                                       "NEXUS-Setup.exe", sha));

    EXPECT_LT(compare_versions("1.2.0", "1.3.0"), 0);
    EXPECT_EQ(compare_versions("1.2", "1.2.0"), 0);
    EXPECT_GT(compare_versions("2.0.0", "1.9.9"), 0);
    EXPECT_TRUE(valid_version("1.2.0"));
    EXPECT_FALSE(valid_version("1.2.0-rc1"));
    EXPECT_FALSE(valid_version("../1.2.0"));
}

namespace {

// Fake official-release transport: serves the release JSON, the
// checksums file, and the installer payload by URL, exactly like the
// fixed endpoints AppUpdater constructs.
HttpsFetchFunction fake_release_fetch(const std::string& version,
                                      const std::string& payload,
                                      const std::string& checksums_sha)
{
    return [version, payload, checksums_sha](
               const std::string& url, const std::filesystem::path& part,
               const std::atomic<bool>&,
               const std::function<void(std::uint64_t)>& progress,
               std::string& error) {
        std::string body;
        if (url == kLatestReleaseApiUrl) {
            body = "{\"tag_name\":\"v" + version +
                   "\",\"assets\":[{\"name\":\"NEXUS-Setup.exe\",\"size\":" +
                   std::to_string(payload.size()) +
                   "},{\"name\":\"checksums.txt\",\"size\":100}]}";
        } else if (url == checksums_download_url(version)) {
            body = checksums_sha + "  NEXUS-Setup.exe\n";
        } else if (url == setup_download_url(version)) {
            body = payload;
        } else {
            error = "unexpected URL in test: " + url;
            return false;
        }
        std::ofstream output(part, std::ios::binary);
        output << body;
        if (progress) {
            progress(body.size());
        }
        return true;
    };
}

bool wait_update_state(AppUpdater& updater, UpdateState expected)
{
    for (int attempt = 0; attempt < 300; ++attempt) {
        if (updater.status().state == expected) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

AppUpdater::Options fast_update_options()
{
    AppUpdater::Options options;
    options.retry_delay_ms = 1;
    options.exit_delay_ms = 0;
    return options;
}

} // namespace

TEST(ServerAppUpdateTest, DownloadsVerifiesAndLaunchesInstaller)
{
    const std::filesystem::path dir = download_test_dir("update-ok");
    const std::string payload = "fake installer payload";
    const std::string sha = sha256_hex(payload.data(), payload.size());
    std::filesystem::path launched;
    bool exit_requested = false;
    AppUpdater updater(
        dir, "1.2.0", fake_release_fetch("1.3.0", payload, sha),
        [&launched](const std::filesystem::path& path, std::string&) {
            launched = path;
            return true;
        },
        [&exit_requested] { exit_requested = true; },
        fast_update_options());
    EXPECT_EQ(updater.start().http_status, 202);
    ASSERT_TRUE(wait_update_state(updater, UpdateState::installing));
    EXPECT_EQ(launched.filename().string(), "NEXUS-Setup-1.3.0.exe");
    EXPECT_TRUE(std::filesystem::exists(launched));
    for (int attempt = 0; attempt < 100 && !exit_requested; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    EXPECT_TRUE(exit_requested);
    EXPECT_EQ(updater.status().latest_version, "1.3.0");
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerAppUpdateTest, HashMismatchNeverLaunches)
{
    const std::filesystem::path dir = download_test_dir("update-sha");
    const std::string payload = "fake installer payload";
    bool launched = false;
    AppUpdater updater(
        dir, "1.2.0",
        fake_release_fetch("1.3.0", payload, std::string(64, '0')),
        [&launched](const std::filesystem::path&, std::string&) {
            launched = true;
            return true;
        },
        [] {}, fast_update_options());
    EXPECT_EQ(updater.start().http_status, 202);
    ASSERT_TRUE(wait_update_state(updater, UpdateState::failed));
    EXPECT_FALSE(launched);
    EXPECT_FALSE(std::filesystem::exists(dir / "NEXUS-Setup-1.3.0.exe"));
    EXPECT_FALSE(
        std::filesystem::exists(dir / "NEXUS-Setup-1.3.0.exe.part"));
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerAppUpdateTest, UpToDateAndBusyConflict)
{
    const std::filesystem::path dir = download_test_dir("update-current");
    const std::string payload = "fake installer payload";
    const std::string sha = sha256_hex(payload.data(), payload.size());
    AppUpdater updater(
        dir, "1.3.0", fake_release_fetch("1.3.0", payload, sha),
        [](const std::filesystem::path&, std::string&) { return true; },
        [] {}, fast_update_options());
    EXPECT_EQ(updater.start().http_status, 202);
    ASSERT_TRUE(wait_update_state(updater, UpdateState::up_to_date));

    // A second start while one is in flight is a 409, not a parallel
    // download of the installer.
    std::atomic<bool> release_fetch{false};
    AppUpdater busy(
        dir, "1.2.0",
        [&release_fetch](const std::string&,
                         const std::filesystem::path& part,
                         const std::atomic<bool>& cancel,
                         const std::function<void(std::uint64_t)>&,
                         std::string& error) {
            while (!release_fetch.load() && !cancel.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            error = "released by test";
            (void)part;
            return false;
        },
        [](const std::filesystem::path&, std::string&) { return true; },
        [] {}, fast_update_options());
    EXPECT_EQ(busy.start().http_status, 202);
    EXPECT_EQ(busy.start().http_status, 409);
    release_fetch.store(true);
    ASSERT_TRUE(wait_update_state(busy, UpdateState::failed));
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerAppUpdateTest, CheckLatestReportsAvailabilityAndLogs)
{
    const std::filesystem::path dir = download_test_dir("update-check");
    const std::string payload = "fake installer payload";
    const std::string sha = sha256_hex(payload.data(), payload.size());
    AppUpdater updater(
        dir, "1.3.0", fake_release_fetch("1.4.0", payload, sha),
        [](const std::filesystem::path&, std::string&) { return true; },
        [] {}, fast_update_options());
    std::ostringstream captured;
    std::streambuf* original = std::cout.rdbuf(captured.rdbuf());
    const AppUpdater::CheckResult result = updater.check_latest();
    std::cout.rdbuf(original);
    ASSERT_TRUE(result.ok) << result.error;
    EXPECT_EQ(result.latest_version, "1.4.0");
    EXPECT_TRUE(result.update_available);
    // Every stage lands in the server log; the first real-machine
    // update failure left no trace, which must not happen again.
    EXPECT_NE(captured.str().find("[update] update check started"),
              std::string::npos);
    EXPECT_NE(captured.str().find("latest release is v1.4.0"),
              std::string::npos);
    // A check must not download the installer.
    EXPECT_FALSE(std::filesystem::exists(dir / "NEXUS-Setup-1.4.0.exe"));
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}

TEST(ServerAppUpdateTest, FailedUpdateLogsReason)
{
    const std::filesystem::path dir = download_test_dir("update-log");
    const std::string payload = "fake installer payload";
    AppUpdater updater(
        dir, "1.2.0",
        fake_release_fetch("1.3.0", payload, std::string(64, '0')),
        [](const std::filesystem::path&, std::string&) { return true; },
        [] {}, fast_update_options());
    std::ostringstream captured_out;
    std::ostringstream captured_err;
    std::streambuf* original_out = std::cout.rdbuf(captured_out.rdbuf());
    std::streambuf* original_err = std::cerr.rdbuf(captured_err.rdbuf());
    EXPECT_EQ(updater.start().http_status, 202);
    const bool failed = wait_update_state(updater, UpdateState::failed);
    std::cout.rdbuf(original_out);
    std::cerr.rdbuf(original_err);
    ASSERT_TRUE(failed);
    EXPECT_NE(captured_out.str().find("[update] update started"),
              std::string::npos);
    EXPECT_NE(captured_out.str().find("downloading installer v1.3.0"),
              std::string::npos);
    EXPECT_NE(captured_err.str().find("[update] update failed:"),
              std::string::npos);
    EXPECT_NE(captured_err.str().find("SHA-256 verification"),
              std::string::npos);
    std::error_code error_code;
    std::filesystem::remove_all(dir, error_code);
}
#endif
