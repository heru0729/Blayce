#include "nexus/sdk/client.hpp"

#include <gtest/gtest.h>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>

namespace {

#if defined(_WIN32)
using Socket = SOCKET;
constexpr Socket kInvalidSocket = INVALID_SOCKET;
constexpr int kShutdownBoth = SD_BOTH;
void close_socket(Socket socket) { closesocket(socket); }
bool set_nonblocking(Socket socket)
{
    u_long mode = 1;
    return ioctlsocket(socket, FIONBIO, &mode) == 0;
}
void socket_runtime_init()
{
    WSADATA data{};
    WSAStartup(MAKEWORD(2, 2), &data);
}
void socket_runtime_cleanup() { WSACleanup(); }
#else
using Socket = int;
constexpr Socket kInvalidSocket = -1;
constexpr int kShutdownBoth = SHUT_RDWR;
void close_socket(Socket socket) { close(socket); }
bool set_nonblocking(Socket socket)
{
    const int flags = fcntl(socket, F_GETFL, 0);
    return flags >= 0 && fcntl(socket, F_SETFL, flags | O_NONBLOCK) == 0;
}
void socket_runtime_init() {}
void socket_runtime_cleanup() {}
#endif

using nexus::sdk::ChatMessage;
using nexus::sdk::ChatOptions;
using nexus::sdk::ChatResult;
using nexus::sdk::Client;
using nexus::sdk::NexusError;

class StubServer {
public:
    StubServer()
    {
        socket_runtime_init();
        listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        bind(listener_, reinterpret_cast<sockaddr*>(&address),
             sizeof(address));
        listen(listener_, 8);
        set_nonblocking(listener_);
#if defined(_WIN32)
        int length = sizeof(address);
#else
        socklen_t length = sizeof(address);
#endif
        getsockname(listener_, reinterpret_cast<sockaddr*>(&address),
                    &length);
        port_ = ntohs(address.sin_port);
        running_.store(true);
        thread_ = std::thread([this]() { run(); });
    }

    ~StubServer()
    {
        running_.store(false);
        close_socket(listener_);
        if (thread_.joinable()) {
            thread_.join();
        }
        socket_runtime_cleanup();
    }

    std::uint16_t port() const { return port_; }

private:
    void run()
    {
        while (running_.load()) {
            Socket client = accept(listener_, nullptr, nullptr);
            if (client == kInvalidSocket) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }
            handle(client);
            shutdown(client, kShutdownBoth);
            close_socket(client);
        }
    }

    static void send_all(Socket client, const std::string& data)
    {
        std::size_t offset = 0;
        while (offset < data.size()) {
#ifdef MSG_NOSIGNAL
            const int flags = MSG_NOSIGNAL;
#else
            const int flags = 0;
#endif
            const int sent = static_cast<int>(
                send(client, data.data() + offset,
                     data.size() - offset, flags));
            if (sent <= 0) {
                return;
            }
            offset += static_cast<std::size_t>(sent);
        }
    }

    static void respond(Socket client, int status, const std::string& body,
                        const char* content_type = "application/json")
    {
        const char* reason = status == 200 ? "OK"
                             : status == 202 ? "Accepted"
                             : status == 404 ? "Not Found"
                             : status == 422 ? "Unprocessable Entity"
                                             : "Error";
        const std::string header =
            "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n" +
            "Content-Type: " + content_type + "\r\n" +
            "Content-Length: " + std::to_string(body.size()) + "\r\n" +
            "Connection: close\r\n\r\n";
        send_all(client, header + body);
    }

    static void handle(Socket client)
    {
        std::string raw;
        char buffer[4096];
        std::size_t header_end = std::string::npos;
        while (header_end == std::string::npos) {
            const int received = recv(client, buffer, sizeof(buffer), 0);
            if (received <= 0) {
                return;
            }
            raw.append(buffer, static_cast<std::size_t>(received));
            header_end = raw.find("\r\n\r\n");
        }
        const std::string header = raw.substr(0, header_end);
        std::size_t content_length = 0;
        const std::string lower = [&header]() {
            std::string value = header;
            for (char& character : value) {
                character = static_cast<char>(
                    std::tolower(static_cast<unsigned char>(character)));
            }
            return value;
        }();
        const std::size_t key = lower.find("content-length:");
        if (key != std::string::npos) {
            content_length = static_cast<std::size_t>(
                std::stoul(lower.substr(key + 15)));
        }
        while (raw.size() < header_end + 4 + content_length) {
            const int received = recv(client, buffer, sizeof(buffer), 0);
            if (received <= 0) {
                return;
            }
            raw.append(buffer, static_cast<std::size_t>(received));
        }
        const std::string body =
            raw.substr(header_end + 4, content_length);
        const std::size_t first_space = header.find(' ');
        const std::size_t second_space = header.find(' ', first_space + 1);
        const std::string method = header.substr(0, first_space);
        const std::string path =
            header.substr(first_space + 1, second_space - first_space - 1);

        if (method == "GET" && path == "/health") {
            respond(client, 200, R"({"status":"ok","model_loaded":true})");
            return;
        }
        if (method == "GET" && path == "/v1/models") {
            respond(client, 200, R"({"object":"list","data":[{"id":"test.gguf"}]})");
            return;
        }
        if (method == "GET" &&
            path == "/v1/models/test.gguf/status") {
            respond(client, 200,
                    R"({"id":"test.gguf","loaded":true,"state":"loaded"})");
            return;
        }
        if (method == "GET" && path == "/v1/models/missing/status") {
            respond(client, 404, R"({"error":{"message":"not found"}})");
            return;
        }
        if (method == "POST" && path == "/v1/chat/completions") {
            if (body.find("\"stream\":true") != std::string::npos) {
                const std::string sse_header =
                    "HTTP/1.1 200 OK\r\n"
                    "Content-Type: text/event-stream\r\n"
                    "Connection: close\r\n\r\n";
                send_all(client, sse_header);
                send_all(client,
                         "data: {\"choices\":[{\"delta\":{\"content\":\"hel\"}}]}\n\n");
                send_all(client,
                         "data: {\"choices\":[{\"delta\":{\"content\":\"lo\"}}]}\n\n");
                send_all(client, "data: [DONE]\n\n");
                return;
            }
            if (body.find("\"tools\"") != std::string::npos) {
                respond(client, 200, R"({
                    "model":"test.gguf",
                    "choices":[{"message":{
                        "role":"assistant","content":null,
                        "tool_calls":[{"id":"call-1","type":"function",
                            "function":{"name":"clock",
                                "arguments":"{\"zone\":\"UTC\"}"}}]
                    },"finish_reason":"tool_calls"}],
                    "usage":{"prompt_tokens":3,"completion_tokens":4}
                })");
                return;
            }
            respond(client, 200, R"({
                "model":"test.gguf",
                "choices":[{"message":{"role":"assistant","content":"hello"},
                    "finish_reason":"stop"}],
                "usage":{"prompt_tokens":2,"completion_tokens":1}
            })");
            return;
        }
        if (method == "POST" && path == "/v1/embeddings") {
            respond(client, 200, R"({
                "object":"list","data":[{"embedding":[0.1,0.2]}],
                "usage":{"prompt_tokens":2},
                "nexus":{"method":"mean_token_embedding"}
            })");
            return;
        }
        if (method == "POST" && path == "/v1/sessions") {
            respond(client, 200, R"({"id":"sess-1","message_count":0})");
            return;
        }
        if (method == "POST" && path == "/v1/sessions/sess-1/messages") {
            respond(client, 200, R"({"id":"sess-1","message_count":1})");
            return;
        }
        if (method == "POST" &&
            path == "/v1/sessions/sess-1/completions") {
            respond(client, 200, R"({"session_id":"sess-1"})");
            return;
        }
        if (method == "DELETE" && path == "/v1/sessions/sess-1") {
            respond(client, 200, R"({"id":"sess-1","deleted":true})");
            return;
        }
        if (method == "POST" && path == "/v1/models/load") {
            respond(client, 202,
                    R"({"object":"model.load","id":"test.gguf",
                        "state":"loading","progress":"queued"})");
            return;
        }
        if (method == "POST" && path == "/v1/models/unload") {
            respond(client, 200,
                    R"({"object":"model.unload","loaded":false,
                        "state":"unloaded"})");
            return;
        }
        respond(client, 404, R"({"error":{"message":"not found"}})");
    }

    Socket listener_ = kInvalidSocket;
    std::uint16_t port_ = 0;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

TEST(CppSdkTest, HealthChatStreamAsyncAndEmbeddings)
{
    StubServer server;
    Client client("http://127.0.0.1:" + std::to_string(server.port()),
                  "secret", 5000);
    EXPECT_EQ(client.health().find("status")->string, "ok");
    EXPECT_EQ(client.models().find("data")->array.size(), 1U);
    EXPECT_TRUE(client.model_status("test.gguf").find("loaded")->as_bool());

    const ChatResult result = client.chat(
        {{"user", "hi", "", "", ""}}, ChatOptions{});
    EXPECT_EQ(result.content, "hello");
    EXPECT_EQ(result.prompt_tokens, 2U);

    std::string streamed;
    client.chat_stream({{"user", "hi", "", "", ""}}, ChatOptions{},
                       [&](std::string_view delta) {
                           streamed.append(delta);
                           return true;
                       });
    EXPECT_EQ(streamed, "hello");

    auto future = client.chat_async({{"user", "hi", "", "", ""}});
    EXPECT_EQ(future.get().content, "hello");

    const auto embedding = client.embeddings("hello");
    ASSERT_EQ(embedding.values.size(), 2U);
    EXPECT_FLOAT_EQ(embedding.values[0], 0.1F);
    EXPECT_EQ(embedding.method, "mean_token_embedding");
}

TEST(CppSdkTest, SessionsAndToolCalls)
{
    StubServer server;
    Client client("http://127.0.0.1:" + std::to_string(server.port()),
                  "secret", 5000);
    const auto session = client.create_session("be brief");
    EXPECT_EQ(session.id, "sess-1");
    EXPECT_EQ(client.add_message("sess-1", "user", "hi").message_count, 1U);
    EXPECT_EQ(client.session_chat("sess-1", "hi").find("session_id")->string,
              "sess-1");
    EXPECT_TRUE(client.delete_session("sess-1").find("deleted")->as_bool());

    ChatOptions options;
    options.tools_json = R"([{"type":"function","function":{
        "name":"clock","parameters":{"type":"object","properties":{}}}}])";
    const ChatResult result = client.chat(
        {{"user", "time?", "", "", ""}}, options);
    ASSERT_EQ(result.tool_calls.size(), 1U);
    EXPECT_EQ(result.tool_calls[0].name, "clock");
    EXPECT_EQ(result.tool_calls[0].arguments_json, R"({"zone":"UTC"})");
    const ChatMessage assistant = nexus::sdk::assistant_tool_message(result);
    EXPECT_EQ(assistant.role, "assistant");
    EXPECT_NE(assistant.tool_calls_json.find("clock"), std::string::npos);
    const ChatMessage tool = nexus::sdk::tool_result_message(
        result.tool_calls[0], R"({"time":"12:00"})");
    EXPECT_EQ(tool.role, "tool");
    EXPECT_EQ(tool.tool_call_id, "call-1");
}

TEST(CppSdkTest, TypedErrorsAndModelLifecycle)
{
    StubServer server;
    Client client("http://127.0.0.1:" + std::to_string(server.port()),
                  "secret", 5000);
    try {
        (void)client.model_status("missing");
        FAIL() << "missing model did not throw";
    } catch (const NexusError& error) {
        EXPECT_EQ(error.status(), 404);
    }
    EXPECT_EQ(client.load_model("test.gguf").find("state")->string,
              "loading");
    EXPECT_FALSE(client.unload_model().find("loaded")->as_bool());
}

} // namespace
