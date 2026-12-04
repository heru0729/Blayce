#include "http_server.hpp"

#include "json.hpp"
#include "json_schema.hpp"
#include "tool_calling.hpp"

#include "nexus/runtime/chat_template.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/path.h"
#include "nexus/runtime/version.h"
#include "nexus/shared/context.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#error "NEXUS API server currently requires Windows Winsock"
#endif

namespace nexus::server {
namespace {

constexpr std::size_t kMaxHeaderBytes = 64 * 1024;
constexpr std::size_t kMaxRequestLine = 8 * 1024;

std::string lower_ascii(std::string value)
{
    for (char& c : value) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return value;
}

std::string trim(std::string_view value)
{
    std::size_t begin = 0;
    while (begin < value.size() &&
           (value[begin] == ' ' || value[begin] == '\t')) {
        ++begin;
    }
    std::size_t end = value.size();
    while (end > begin &&
           (value[end - 1] == ' ' || value[end - 1] == '\t')) {
        --end;
    }
    return std::string(value.substr(begin, end - begin));
}

bool parse_content_length(std::string_view text, std::size_t& result)
{
    if (text.empty()) {
        return false;
    }
    std::size_t value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
        const std::size_t digit = static_cast<std::size_t>(c - '0');
        if (value > (static_cast<std::size_t>(-1) - digit) / 10) {
            return false;
        }
        value = value * 10 + digit;
    }
    result = value;
    return true;
}

bool is_loopback_host(const std::string& host)
{
    return host == "127.0.0.1" || host == "localhost" ||
           host == "::1" || host == "[::1]";
}

HttpResponse json_error(int status, std::string message,
                        std::string type = {})
{
    JsonValue root = JsonValue::make_object();
    root.object["error"] = JsonValue::make_object();
    auto& error = root.object["error"];
    error.object["message"] = JsonValue::make_string(std::move(message));
    if (type.empty()) {
        type = status == 401 ? "authentication_error" : "invalid_request_error";
    }
    error.object["type"] = JsonValue::make_string(std::move(type));
    HttpResponse response;
    response.status = status;
    response.body = root.dump();
    return response;
}

struct StructuredOutput {
    enum class Mode { none, json_object, json_schema };
    Mode mode = Mode::none;
    std::string schema_json;
};

HttpResponse json_ok(JsonValue value)
{
    HttpResponse response;
    response.status = 200;
    response.body = value.dump();
    return response;
}

std::string finish_reason(nexus::runtime::FinishReason reason)
{
    switch (reason) {
    case nexus::runtime::FinishReason::eos:
    case nexus::runtime::FinishReason::stop_sequence:
        return "stop";
    case nexus::runtime::FinishReason::max_tokens:
        return "length";
    case nexus::runtime::FinishReason::cancelled:
        return "cancelled";
    }
    return "length";
}

std::string request_id(const char* prefix, std::uint64_t counter)
{
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto millis =
        std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
    return std::string(prefix) + std::to_string(millis) + "-" +
           std::to_string(counter);
}

const JsonValue* require_object_member(const JsonValue& root,
                                       std::string_view key,
                                       std::string& error)
{
    const JsonValue* value = root.find(key);
    if (value == nullptr) {
        error = "missing field: " + std::string(key);
    }
    return value;
}

} // namespace

bool parse_http_request(std::string_view raw, std::size_t max_body_bytes,
                        HttpRequest& request, std::string& error)
{
    request = HttpRequest{};
    error.clear();
    const std::size_t header_end = raw.find("\r\n\r\n");
    if (header_end == std::string_view::npos) {
        error = "missing HTTP header terminator";
        return false;
    }
    if (header_end > kMaxHeaderBytes) {
        error = "HTTP headers exceed limit";
        return false;
    }
    const std::string_view header_block = raw.substr(0, header_end);
    const std::size_t line_end = header_block.find("\r\n");
    const std::string_view request_line =
        header_block.substr(0, line_end == std::string_view::npos
                                   ? header_block.size()
                                   : line_end);
    if (request_line.size() > kMaxRequestLine) {
        error = "HTTP request line exceeds limit";
        return false;
    }
    std::istringstream line_stream{std::string(request_line)};
    std::string version;
    line_stream >> request.method >> request.path >> version;
    if (request.method.empty() || request.path.empty() ||
        version.rfind("HTTP/1.", 0) != 0) {
        error = "malformed HTTP request line";
        return false;
    }
    if (request.method != "GET" && request.method != "POST" &&
        request.method != "OPTIONS") {
        error = "unsupported HTTP method";
        return false;
    }
    if (request.path.empty() || request.path[0] != '/') {
        error = "invalid HTTP target";
        return false;
    }
    const std::size_t query = request.path.find('?');
    if (query != std::string::npos) {
        request.path.resize(query);
    }

    std::size_t position = line_end == std::string_view::npos
                               ? header_block.size()
                               : line_end + 2;
    while (position < header_block.size()) {
        const std::size_t end = header_block.find("\r\n", position);
        const std::string_view line = header_block.substr(
            position, end == std::string_view::npos
                          ? header_block.size() - position
                          : end - position);
        position = end == std::string_view::npos ? header_block.size()
                                                 : end + 2;
        if (line.empty()) {
            continue;
        }
        const std::size_t colon = line.find(':');
        if (colon == std::string_view::npos) {
            error = "malformed HTTP header";
            return false;
        }
        const std::string name = lower_ascii(trim(line.substr(0, colon)));
        const std::string value = trim(line.substr(colon + 1));
        if (name.empty()) {
            error = "empty HTTP header name";
            return false;
        }
        if (name == "transfer-encoding") {
            error = "Transfer-Encoding is not supported";
            return false;
        }
        request.headers[name] = value;
    }

    const std::size_t body_available = raw.size() - (header_end + 4);
    const auto length_it = request.headers.find("content-length");
    std::size_t content_length = 0;
    if (length_it != request.headers.end()) {
        if (!parse_content_length(length_it->second, content_length)) {
            error = "invalid Content-Length";
            return false;
        }
    }
    if (content_length > max_body_bytes) {
        error = "HTTP body exceeds limit";
        return false;
    }
    if (body_available < content_length) {
        error = "incomplete HTTP body";
        return false;
    }
    request.body = std::string(raw.substr(header_end + 4, content_length));
    return true;
}

std::string serialize_http_response(const HttpResponse& response)
{
    const char* reason = "OK";
    switch (response.status) {
    case 200: reason = "OK"; break;
    case 400: reason = "Bad Request"; break;
    case 401: reason = "Unauthorized"; break;
    case 404: reason = "Not Found"; break;
    case 405: reason = "Method Not Allowed"; break;
    case 413: reason = "Payload Too Large"; break;
    case 429: reason = "Too Many Requests"; break;
    case 500: reason = "Internal Server Error"; break;
    case 501: reason = "Not Implemented"; break;
    case 503: reason = "Service Unavailable"; break;
    default: reason = "Error"; break;
    }
    std::ostringstream out;
    out << "HTTP/1.1 " << response.status << ' ' << reason << "\r\n"
        << "Content-Type: " << response.content_type << "\r\n"
        << "Content-Length: " << response.body.size() << "\r\n"
        << "Connection: close\r\n"
        << "Cache-Control: no-store\r\n"
        << "\r\n"
        << response.body;
    return out.str();
}

bool send_all(SOCKET socket, std::string_view data)
{
    std::size_t sent = 0;
    while (sent < data.size()) {
        const int result =
            send(socket, data.data() + sent,
                 static_cast<int>(data.size() - sent), 0);
        if (result <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

// Send a terminal error before the request has been consumed.  A plain
// closesocket() can turn the response into a TCP reset when unread request
// bytes remain, so half-close and briefly drain before the worker returns.
void send_error_and_close(SOCKET socket, const HttpResponse& response)
{
    (void)send_all(socket, serialize_http_response(response));
    (void)shutdown(socket, SD_SEND);
    DWORD drain_timeout = 100;
    setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&drain_timeout),
               sizeof(drain_timeout));
    char drain[512];
    while (recv(socket, drain, sizeof(drain), 0) > 0) {
    }
}

struct ApiServer::Impl {
    Impl(nexus::runtime::Engine& engine_value, std::string model,
         Config config)
        : engine(engine_value)
        , model_path(std::move(model))
        , settings(std::move(config))
    {
    }

    ~Impl() { stop(); }

    bool start(std::string& error);
    void stop() noexcept;
    void accept_loop();
    void worker_loop();
    void serve_client(SOCKET client);
    bool allow_request();
    HttpResponse handle(const HttpRequest& request);
    bool parse_completion(const HttpRequest& request, bool chat, bool& stream,
                          std::string& prompt,
                          nexus::runtime::GenerationConfig& config,
                          StructuredOutput& structured, ToolRequest& tools,
                          HttpResponse& error);
    HttpResponse handle_sessions(const HttpRequest& request, bool& handled);

    struct SessionMessage {
        std::string role;
        std::string content;
    };

    struct Session {
        std::mutex mutex;
        std::string id;
        std::string model;
        std::string system_prompt;
        std::time_t created = 0;
        std::vector<SessionMessage> messages;
        std::uint32_t context_used = 0;
        std::uint32_t context_max = 0;
        std::string last_action = "none";
        std::size_t last_removed_messages = 0;
    };

    std::mutex sessions_mutex;
    std::map<std::string, std::shared_ptr<Session>> sessions;
    bool handle_streaming(const HttpRequest& request, const StreamSink& sink,
                          HttpResponse& early_response);
    bool authorized(const HttpRequest& request) const;
    std::string model_id() const;

    nexus::runtime::Engine& engine;
    std::string model_path;
    Config settings;
    SOCKET listener = INVALID_SOCKET;
    std::thread accept_thread;
    std::vector<std::thread> workers;
    std::mutex queue_mutex;
    std::condition_variable queue_cv;
    std::deque<SOCKET> client_queue;
    std::size_t active_workers = 0;
    bool shutting_down = false;
    std::mutex rate_mutex;
    double rate_tokens = 0.0;
    std::chrono::steady_clock::time_point rate_last_refill;
    std::atomic<bool> running{false};
    std::uint16_t bound_port = 0;
    std::chrono::steady_clock::time_point started_at;
    std::atomic<std::uint64_t> request_counter{0};
};

bool ApiServer::Impl::start(std::string& error)
{
    if (running.load()) {
        error = "server is already running";
        return false;
    }
    if (!is_loopback_host(settings.host) && settings.api_key.empty()) {
        error = "refusing LAN bind without an API key; use --api-key or "
                "--api-key-file (--allow-insecure-lan is deprecated)";
        return false;
    }
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        error = "WSAStartup failed";
        return false;
    }
    listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) {
        WSACleanup();
        error = "socket creation failed";
        return false;
    }
    BOOL reuse = TRUE;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(settings.port);
    if (settings.host == "localhost" || settings.host == "::1" ||
        settings.host == "[::1]") {
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    } else if (inet_pton(AF_INET, settings.host.c_str(),
                         &address.sin_addr) != 1) {
        closesocket(listener);
        listener = INVALID_SOCKET;
        WSACleanup();
        error = "invalid bind host (IPv4 address or localhost required)";
        return false;
    }
    if (bind(listener, reinterpret_cast<sockaddr*>(&address),
             sizeof(address)) == SOCKET_ERROR) {
        closesocket(listener);
        listener = INVALID_SOCKET;
        WSACleanup();
        error = "bind failed on " + settings.host + ":" +
                std::to_string(settings.port);
        return false;
    }
    sockaddr_in actual{};
    int actual_length = sizeof(actual);
    if (getsockname(listener, reinterpret_cast<sockaddr*>(&actual),
                    &actual_length) == 0) {
        bound_port = ntohs(actual.sin_port);
    } else {
        bound_port = settings.port;
    }
    if (listen(listener, SOMAXCONN) == SOCKET_ERROR) {
        closesocket(listener);
        listener = INVALID_SOCKET;
        WSACleanup();
        error = "listen failed";
        return false;
    }
    started_at = std::chrono::steady_clock::now();
    {
        std::lock_guard lock(queue_mutex);
        shutting_down = false;
        client_queue.clear();
        active_workers = 0;
    }
    if (settings.worker_threads == 0) {
        settings.worker_threads = 1;
    }
    rate_last_refill = std::chrono::steady_clock::now();
    rate_tokens = static_cast<double>(
        settings.max_requests_per_second == 0
            ? 0
            : std::max<std::size_t>(1, settings.max_requests_per_second));
    running.store(true);
    workers.reserve(settings.worker_threads);
    for (std::size_t i = 0; i < settings.worker_threads; ++i) {
        workers.emplace_back([this]() { worker_loop(); });
    }
    accept_thread = std::thread([this]() { accept_loop(); });
    return true;
}

void ApiServer::Impl::stop() noexcept
{
    if (!running.exchange(false)) {
        return;
    }
    if (listener != INVALID_SOCKET) {
        closesocket(listener);
        listener = INVALID_SOCKET;
    }
    std::deque<SOCKET> pending;
    {
        std::lock_guard lock(queue_mutex);
        shutting_down = true;
        pending.swap(client_queue);
    }
    queue_cv.notify_all();
    for (SOCKET client : pending) {
        closesocket(client);
    }
    if (accept_thread.joinable()) {
        accept_thread.join();
    }
    for (auto& worker : workers) {
        if (worker.joinable()) {
            worker.join();
        }
    }
    workers.clear();
    WSACleanup();
}

void ApiServer::Impl::accept_loop()
{
    while (running.load()) {
        sockaddr_in client_address{};
        int client_length = sizeof(client_address);
        SOCKET client =
            accept(listener, reinterpret_cast<sockaddr*>(&client_address),
                   &client_length);
        if (client == INVALID_SOCKET) {
            if (!running.load()) {
                break;
            }
            continue;
        }
        bool accepted = false;
        {
            std::lock_guard lock(queue_mutex);
            const std::size_t capacity =
                settings.worker_threads + settings.max_queue;
            if (!shutting_down &&
                active_workers + client_queue.size() < capacity) {
                client_queue.push_back(client);
                accepted = true;
            }
        }
        if (!accepted) {
            send_error_and_close(
                client, json_error(503, "server is at its client limit"));
            closesocket(client);
            continue;
        }
        queue_cv.notify_one();
    }
}

void ApiServer::Impl::worker_loop()
{
    for (;;) {
        SOCKET client = INVALID_SOCKET;
        {
            std::unique_lock lock(queue_mutex);
            queue_cv.wait(lock, [this]() {
                return shutting_down || !client_queue.empty();
            });
            if (shutting_down && client_queue.empty()) {
                return;
            }
            client = client_queue.front();
            client_queue.pop_front();
            ++active_workers;
        }
        serve_client(client);
        closesocket(client);
        {
            std::lock_guard lock(queue_mutex);
            --active_workers;
        }
    }
}

bool ApiServer::Impl::allow_request()
{
    const std::size_t limit = settings.max_requests_per_second;
    if (limit == 0) {
        return true;
    }
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard lock(rate_mutex);
    const double elapsed =
        std::chrono::duration<double>(now - rate_last_refill).count();
    rate_last_refill = now;
    const double burst = static_cast<double>(std::max<std::size_t>(1, limit));
    rate_tokens = std::min(burst,
                           rate_tokens + elapsed * static_cast<double>(limit));
    if (rate_tokens < 1.0) {
        return false;
    }
    rate_tokens -= 1.0;
    return true;
}

void ApiServer::Impl::serve_client(SOCKET client)
{
    if (!allow_request()) {
        send_error_and_close(
            client, json_error(429, "request rate limit exceeded"));
        return;
    }
    DWORD timeout = settings.request_timeout_ms;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    setsockopt(client, SOL_SOCKET, SO_SNDTIMEO,
               reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    std::string raw;
    char buffer[8192];
    while (raw.size() < settings.max_body_bytes + kMaxHeaderBytes) {
        const int received = recv(client, buffer, sizeof(buffer), 0);
        if (received <= 0) {
            break;
        }
        raw.append(buffer, static_cast<std::size_t>(received));
        const std::size_t header_end = raw.find("\r\n\r\n");
        if (header_end != std::string::npos) {
            const std::size_t body_available = raw.size() - (header_end + 4);
            const std::size_t content_length = [&]() {
                const std::string lower = lower_ascii(raw);
                const std::size_t key = lower.find("\r\ncontent-length:");
                if (key == std::string::npos) {
                    return std::size_t{0};
                }
                const std::size_t begin = key + 17;
                const std::size_t end = lower.find("\r\n", begin);
                std::size_t value = 0;
                if (!parse_content_length(
                        trim(lower.substr(begin, end - begin)), value)) {
                    return std::size_t{0};
                }
                return value;
            }();
            if (body_available >= content_length) {
                break;
            }
        }
        if (raw.size() > settings.max_body_bytes + kMaxHeaderBytes) {
            break;
        }
    }

    HttpRequest request;
    std::string error;
    HttpResponse response;
    bool streamed = false;
    if (!parse_http_request(raw, settings.max_body_bytes, request, error)) {
        response = json_error(
            error.find("exceeds") != std::string::npos ? 413 : 400, error);
    } else {
        streamed = handle_streaming(
            request,
            [client](std::string_view data) { return send_all(client, data); },
            response);
        if (!streamed) {
            response = handle(request);
        }
    }
    if (!streamed) {
        (void)send_all(client, serialize_http_response(response));
    }
}

bool ApiServer::Impl::authorized(const HttpRequest& request) const
{
    if (settings.api_key.empty()) {
        return true;
    }
    const auto header = request.headers.find("authorization");
    if (header == request.headers.end()) {
        return false;
    }
    const std::string expected = "Bearer " + settings.api_key;
    if (header->second.size() != expected.size()) {
        return false;
    }
    unsigned char difference = 0;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        difference |= static_cast<unsigned char>(
            header->second[i] ^ expected[i]);
    }
    return difference == 0;
}

std::string ApiServer::Impl::model_id() const
{
    const std::filesystem::path path =
        nexus::runtime::path_from_utf8(model_path);
    std::string id = nexus::runtime::path_to_utf8(path.filename());
    if (id.empty()) {
        id = "nexus-model";
    }
    return id;
}

bool ApiServer::Impl::parse_completion(
    const HttpRequest& request, bool chat, bool& stream, std::string& prompt,
    nexus::runtime::GenerationConfig& config, StructuredOutput& structured,
    ToolRequest& tools, HttpResponse& error)
{
    std::string parse_error;
    const JsonValue body = JsonValue::parse(request.body, parse_error);
    if (!parse_error.empty()) {
        error = json_error(400, "invalid JSON: " + parse_error);
        return false;
    }
    if (!body.is_object()) {
        error = json_error(400, "request body must be a JSON object");
        return false;
    }
    std::string tool_error;
    if (!parse_tool_request(body, tools, tool_error)) {
        error = json_error(400, tool_error);
        return false;
    }
    if (tools.enabled && !chat) {
        error = json_error(400, "tools are only supported for chat completions");
        return false;
    }
    const JsonValue* stream_value = body.find("stream");
    stream = stream_value != nullptr && stream_value->as_bool(false);
    if (tools.enabled && stream) {
        error = json_error(
            400, "tool calling requires stream=false in this build");
        return false;
    }
    if (const JsonValue* response_format = body.find("response_format");
        response_format != nullptr) {
        if (!response_format->is_object()) {
            error = json_error(400, "response_format must be an object");
            return false;
        }
        const JsonValue* type = response_format->find("type");
        if (type == nullptr || !type->is_string()) {
            error = json_error(400, "response_format.type must be a string");
            return false;
        }
        if (type->string == "json_object") {
            structured.mode = StructuredOutput::Mode::json_object;
        } else if (type->string == "json_schema") {
            const JsonValue* wrapper =
                response_format->find("json_schema");
            if (wrapper == nullptr || !wrapper->is_object()) {
                error = json_error(
                    400, "response_format.json_schema must be an object");
                return false;
            }
            const JsonValue* schema = wrapper->find("schema");
            if (schema == nullptr) {
                schema = wrapper;
            }
            std::string schema_error;
            if (!validate_schema_definition(*schema, schema_error)) {
                error = json_error(400,
                                   "invalid JSON schema: " + schema_error);
                return false;
            }
            structured.mode = StructuredOutput::Mode::json_schema;
            structured.schema_json = schema->dump();
        } else {
            error = json_error(
                400, "response_format.type must be json_object or json_schema");
            return false;
        }
    }
    if (tools.enabled && structured.mode != StructuredOutput::Mode::none) {
        error = json_error(
            400, "tools and response_format cannot be combined in this build");
        return false;
    }

    if (chat) {
        const JsonValue* messages =
            require_object_member(body, "messages", parse_error);
        if (messages == nullptr || !messages->is_array() ||
            messages->array.empty()) {
            error = json_error(400, "messages must be a non-empty array");
            return false;
        }
        if (messages->array.size() > 128) {
            error = json_error(400, "at most 128 messages are supported");
            return false;
        }
        std::string system_prompt;
        std::vector<nexus::runtime::ChatTurn> turns;
        bool has_user_or_tool = false;
        for (std::size_t message_index = 0;
             message_index < messages->array.size(); ++message_index) {
            const JsonValue& message = messages->array[message_index];
            if (!message.is_object()) {
                error = json_error(400, "each message must be an object");
                return false;
            }
            const JsonValue* role = message.find("role");
            const JsonValue* content = message.find("content");
            if (role == nullptr || !role->is_string()) {
                error = json_error(400, "message role must be a string");
                return false;
            }
            if (role->string == "system") {
                if (content == nullptr || !content->is_string()) {
                    error = json_error(400,
                                       "system message content must be a string");
                    return false;
                }
                if (!system_prompt.empty()) {
                    system_prompt += "\n\n";
                }
                system_prompt += content->string;
                continue;
            }
            if (role->string == "user") {
                if (content == nullptr || !content->is_string() ||
                    content->string.empty()) {
                    error = json_error(
                        400, "user message content must be a non-empty string");
                    return false;
                }
                turns.push_back({nexus::runtime::ChatRole::user,
                                 content->string});
                has_user_or_tool = true;
                continue;
            }
            if (role->string == "assistant") {
                if (content != nullptr && !content->is_null() &&
                    !content->is_string()) {
                    error = json_error(
                        400, "assistant content must be a string or null");
                    return false;
                }
                std::string text =
                    content != nullptr && content->is_string()
                        ? content->string
                        : std::string{};
                const JsonValue* tool_calls = message.find("tool_calls");
                if (tool_calls != nullptr) {
                    if (!tool_calls->is_array() || tool_calls->array.empty() ||
                        tool_calls->array.size() > 8) {
                        error = json_error(
                            400, "assistant tool_calls must contain 1-8 calls");
                        return false;
                    }
                    JsonValue envelope = JsonValue::make_object();
                    JsonValue calls = JsonValue::make_array();
                    for (const auto& call : tool_calls->array) {
                        if (!call.is_object()) {
                            error = json_error(
                                400, "tool_calls entries must be objects");
                            return false;
                        }
                        const JsonValue* name = call.find("name");
                        const JsonValue* function = call.find("function");
                        if (name == nullptr && function != nullptr &&
                            function->is_object()) {
                            name = function->find("name");
                        }
                        if (name == nullptr || !name->is_string() ||
                            name->string.empty() || name->string.size() > 64) {
                            error = json_error(
                                400, "tool call name must be a short string");
                            return false;
                        }
                        JsonValue item = JsonValue::make_object();
                        item.object["name"] =
                            JsonValue::make_string(name->string);
                        if (const JsonValue* id = call.find("id");
                            id != nullptr && id->is_string()) {
                            item.object["id"] = JsonValue::make_string(id->string);
                        }
                        const JsonValue* arguments = call.find("arguments");
                        if (arguments == nullptr && function != nullptr &&
                            function->is_object()) {
                            arguments = function->find("arguments");
                        }
                        if (arguments != nullptr) {
                            if (arguments->is_object()) {
                                item.object["arguments"] = *arguments;
                            } else if (arguments->is_string()) {
                                item.object["arguments"] =
                                    JsonValue::make_string(arguments->string);
                            } else {
                                error = json_error(
                                    400,
                                    "tool call arguments must be an object or "
                                    "string");
                                return false;
                            }
                        }
                        calls.array.push_back(std::move(item));
                    }
                    envelope.object["tool_calls"] = std::move(calls);
                    if (!text.empty()) {
                        text += "\n";
                    }
                    text += envelope.dump();
                }
                if (text.empty()) {
                    error = json_error(
                        400, "assistant message needs content or tool_calls");
                    return false;
                }
                turns.push_back({nexus::runtime::ChatRole::assistant,
                                 std::move(text)});
                continue;
            }
            if (role->string == "tool") {
                const JsonValue* call_id = message.find("tool_call_id");
                if (content == nullptr || !content->is_string() ||
                    call_id == nullptr || !call_id->is_string() ||
                    call_id->string.empty()) {
                    error = json_error(
                        400,
                        "tool messages require string content and tool_call_id");
                    return false;
                }
                std::string marker = "Tool result";
                if (const JsonValue* name = message.find("name");
                    name != nullptr && name->is_string() &&
                    !name->string.empty()) {
                    marker += " from " + name->string;
                }
                marker += " (call_id=" + call_id->string + "):\n" +
                          content->string;
                turns.push_back({nexus::runtime::ChatRole::user,
                                 std::move(marker)});
                has_user_or_tool = true;
                continue;
            }
            error = json_error(400, "unsupported message role: " + role->string);
            return false;
        }
        if (!has_user_or_tool) {
            error = json_error(
                400, "at least one user or tool message is required");
            return false;
        }
        if (tools.enabled) {
            if (!system_prompt.empty()) {
                system_prompt += "\n\n";
            }
            system_prompt += build_tool_instructions(tools);
        }
        if (structured.mode != StructuredOutput::Mode::none) {
            system_prompt +=
                "\nReturn only a single valid JSON object. Do not include "
                "Markdown fences or prose.";
            if (structured.mode == StructuredOutput::Mode::json_schema) {
                system_prompt += "\nThe object must satisfy this JSON schema:\n" +
                                 structured.schema_json;
            }
        }
        std::vector<nexus::runtime::ChatTurn> formatted;
        if (!system_prompt.empty()) {
            formatted.push_back({nexus::runtime::ChatRole::system,
                                 system_prompt});
        }
        formatted.insert(formatted.end(), turns.begin(), turns.end());
        prompt = nexus::runtime::format_chat_messages(
            engine.info().chat_template, formatted, true);
    } else {
        const JsonValue* prompt_value =
            require_object_member(body, "prompt", parse_error);
        if (prompt_value == nullptr || !prompt_value->is_string() ||
            prompt_value->string.empty()) {
            error = json_error(400, "prompt must be a non-empty string");
            return false;
        }
        prompt = prompt_value->string;
        if (structured.mode != StructuredOutput::Mode::none) {
            std::string instruction =
                "Return only a single valid JSON object. Do not include "
                "Markdown fences or prose.";
            if (structured.mode == StructuredOutput::Mode::json_schema) {
                instruction += "\nThe object must satisfy this JSON schema:\n" +
                               structured.schema_json;
            }
            prompt = instruction + "\n\n" + prompt;
        }
    }

    const JsonValue* max_tokens = body.find("max_tokens");
    if (max_tokens != nullptr) {
        if (!max_tokens->is_number()) {
            error = json_error(400, "max_tokens must be a number");
            return false;
        }
        config.max_new_tokens = static_cast<std::uint32_t>(
            std::clamp<std::int64_t>(max_tokens->as_int(128), 1, 4096));
    } else {
        config.max_new_tokens = 128;
    }
    const JsonValue* temperature = body.find("temperature");
    if (temperature != nullptr) {
        config.sampling.temperature =
            static_cast<float>(temperature->as_number(0.8));
    } else {
        config.sampling.temperature = 0.8F;
    }
    const JsonValue* top_p = body.find("top_p");
    if (top_p != nullptr) {
        config.sampling.top_p = static_cast<float>(top_p->as_number(1.0));
    } else {
        config.sampling.top_p = 1.0F;
    }
    const JsonValue* top_k = body.find("top_k");
    if (top_k != nullptr) {
        config.sampling.top_k = static_cast<std::int32_t>(top_k->as_int(0));
    } else {
        config.sampling.top_k = 0;
    }
    const JsonValue* seed = body.find("seed");
    if (seed != nullptr) {
        config.sampling.seed =
            static_cast<std::uint64_t>(seed->as_int(0));
    }
    const JsonValue* stop = body.find("stop");
    if (stop != nullptr) {
        if (stop->is_string()) {
            config.stop_sequences.push_back(stop->string);
        } else if (stop->is_array()) {
            for (const auto& entry : stop->array) {
                if (!entry.is_string()) {
                    error = json_error(400, "stop entries must be strings");
                    return false;
                }
                config.stop_sequences.push_back(entry.string);
            }
        } else {
            error = json_error(400, "stop must be a string or array");
            return false;
        }
    }
    return true;
}

HttpResponse ApiServer::Impl::handle_sessions(const HttpRequest& request,
                                             bool& handled)
{
    constexpr std::string_view prefix = "/v1/sessions";
    if (request.path != prefix &&
        request.path.rfind(std::string(prefix) + "/", 0) != 0) {
        handled = false;
        return {};
    }
    handled = true;

    const auto session_json = [&](const Session& session,
                                  bool include_messages) {
        JsonValue root = JsonValue::make_object();
        root.object["id"] = JsonValue::make_string(session.id);
        root.object["object"] = JsonValue::make_string("session");
        root.object["created"] =
            JsonValue::make_number(static_cast<double>(session.created));
        root.object["model"] = JsonValue::make_string(session.model);
        root.object["system_prompt"] =
            JsonValue::make_string(session.system_prompt);
        root.object["message_count"] =
            JsonValue::make_number(static_cast<double>(session.messages.size()));
        root.object["persistence"] =
            JsonValue::make_string("memory");
        root.object["context"] = JsonValue::make_object();
        root.object["context"].object["used"] =
            JsonValue::make_number(session.context_used);
        root.object["context"].object["max"] =
            JsonValue::make_number(session.context_max);
        root.object["compression"] = JsonValue::make_object();
        root.object["compression"].object["action"] =
            JsonValue::make_string(session.last_action);
        root.object["compression"].object["removed_messages"] =
            JsonValue::make_number(
                static_cast<double>(session.last_removed_messages));
        if (include_messages) {
            JsonValue messages = JsonValue::make_array();
            for (const auto& message : session.messages) {
                JsonValue item = JsonValue::make_object();
                item.object["role"] = JsonValue::make_string(message.role);
                item.object["content"] =
                    JsonValue::make_string(message.content);
                messages.array.push_back(std::move(item));
            }
            root.object["messages"] = std::move(messages);
        }
        return root;
    };

    const auto find_session = [&](const std::string& id)
        -> std::shared_ptr<Session> {
        std::lock_guard lock(sessions_mutex);
        const auto found = sessions.find(id);
        return found == sessions.end() ? nullptr : found->second;
    };

    if (request.path == prefix) {
        if (request.method == "POST") {
            std::string parse_error;
            JsonValue body = JsonValue::parse(request.body, parse_error, 64);
            if (!parse_error.empty()) {
                return json_error(400, "invalid JSON: " + parse_error);
            }
            if (!body.is_object()) {
                body = JsonValue::make_object();
            }
            std::string model = model_id();
            if (const JsonValue* value = body.find("model");
                value != nullptr) {
                if (!value->is_string() || value->string != model_id()) {
                    return json_error(404, "model not found");
                }
                model = value->string;
            }
            std::string system_prompt;
            if (const JsonValue* value = body.find("system_prompt");
                value != nullptr) {
                if (!value->is_string()) {
                    return json_error(400,
                                      "system_prompt must be a string");
                }
                system_prompt = value->string;
            }
            auto session = std::make_shared<Session>();
            const std::uint64_t counter = ++request_counter;
            session->id = "sess-" + std::to_string(counter) + "-" +
                          std::to_string(std::time(nullptr));
            session->model = model;
            session->system_prompt = system_prompt;
            session->created = std::time(nullptr);
            session->context_max = engine.info().context_length;
            {
                std::lock_guard lock(sessions_mutex);
                sessions[session->id] = session;
            }
            return json_ok(session_json(*session, true));
        }
        if (request.method == "GET") {
            std::vector<std::shared_ptr<Session>> snapshot;
            {
                std::lock_guard lock(sessions_mutex);
                snapshot.reserve(sessions.size());
                for (const auto& [id, session] : sessions) {
                    (void)id;
                    snapshot.push_back(session);
                }
            }
            JsonValue root = JsonValue::make_object();
            root.object["object"] = JsonValue::make_string("list");
            JsonValue data = JsonValue::make_array();
            for (const auto& session : snapshot) {
                std::lock_guard lock(session->mutex);
                data.array.push_back(session_json(*session, false));
            }
            root.object["data"] = std::move(data);
            return json_ok(std::move(root));
        }
        return json_error(405, "use GET or POST for /v1/sessions");
    }

    const std::string tail =
        request.path.substr(prefix.size() + 1);
    const std::size_t slash = tail.find('/');
    const std::string id =
        slash == std::string::npos ? tail : tail.substr(0, slash);
    const std::string action =
        slash == std::string::npos ? "" : tail.substr(slash + 1);
    auto session = find_session(id);
    if (session == nullptr) {
        return json_error(404, "session not found");
    }

    if (action.empty() && request.method == "GET") {
        std::lock_guard lock(session->mutex);
        return json_ok(session_json(*session, true));
    }
    if (action.empty() && request.method == "DELETE") {
        {
            std::lock_guard lock(sessions_mutex);
            sessions.erase(id);
        }
        JsonValue root = JsonValue::make_object();
        root.object["id"] = JsonValue::make_string(id);
        root.object["object"] = JsonValue::make_string("session.deleted");
        root.object["deleted"] = JsonValue::make_bool(true);
        return json_ok(std::move(root));
    }
    if (action == "messages" && request.method == "POST") {
        std::string parse_error;
        const JsonValue body =
            JsonValue::parse(request.body, parse_error, 64);
        if (!parse_error.empty()) {
            return json_error(400, "invalid JSON: " + parse_error);
        }
        if (!body.is_object()) {
            return json_error(400, "request body must be a JSON object");
        }
        const JsonValue* role = body.find("role");
        const JsonValue* content = body.find("content");
        if (role == nullptr || content == nullptr || !role->is_string() ||
            !content->is_string()) {
            return json_error(400, "role and content must be strings");
        }
        if (role->string != "user" && role->string != "assistant" &&
            role->string != "system") {
            return json_error(400, "unsupported message role");
        }
        std::lock_guard lock(session->mutex);
        if (role->string == "system") {
            session->system_prompt = content->string;
        } else {
            session->messages.push_back(
                {role->string, content->string});
        }
        return json_ok(session_json(*session, true));
    }
    if (action == "completions" && request.method == "POST") {
        std::string parse_error;
        const JsonValue body =
            JsonValue::parse(request.body, parse_error, 64);
        if (!parse_error.empty()) {
            return json_error(400, "invalid JSON: " + parse_error);
        }
        if (!body.is_object()) {
            return json_error(400, "request body must be a JSON object");
        }
        std::string prompt;
        if (const JsonValue* value = body.find("prompt");
            value != nullptr) {
            if (!value->is_string() || value->string.empty()) {
                return json_error(400, "prompt must be a non-empty string");
            }
            prompt = value->string;
        } else if (const JsonValue* messages = body.find("messages");
                   messages != nullptr && messages->is_array()) {
            for (const auto& message : messages->array) {
                const JsonValue* role = message.find("role");
                const JsonValue* content = message.find("content");
                if (role != nullptr && content != nullptr &&
                    role->is_string() && role->string == "user" &&
                    content->is_string()) {
                    prompt = content->string;
                }
            }
        }
        if (prompt.empty()) {
            return json_error(400, "prompt is required");
        }
        std::uint32_t max_tokens = 128;
        if (const JsonValue* value = body.find("max_tokens");
            value != nullptr) {
            if (!value->is_number()) {
                return json_error(400, "max_tokens must be a number");
            }
            max_tokens = static_cast<std::uint32_t>(
                std::clamp<std::int64_t>(value->as_int(128), 1, 4096));
        }

        std::lock_guard lock(session->mutex);
        std::vector<shared::ContextMessage> history;
        for (const auto& message : session->messages) {
            history.push_back({message.role, message.content});
        }
        const auto count_tokens = [&](std::string_view text) {
            try {
                return static_cast<std::uint32_t>(
                    engine.tokenizer()
                        .encode(text, nexus::runtime::EncodeOptions{
                                          false, false})
                        .size());
            } catch (const std::exception&) {
                return static_cast<std::uint32_t>(text.size() / 4 + 1);
            }
        };
        const std::uint32_t context = engine.info().context_length;
        const std::uint32_t prompt_tokens = count_tokens(prompt);
        const auto plan = shared::plan_context(
            session->system_prompt, {}, history, context, count_tokens,
            max_tokens + prompt_tokens + 16);
        std::vector<nexus::runtime::ChatTurn> turns;
        if (!session->system_prompt.empty()) {
            turns.push_back({nexus::runtime::ChatRole::system,
                             session->system_prompt});
        }
        if (!plan.summary.empty()) {
            turns.push_back({nexus::runtime::ChatRole::system,
                             plan.summary});
        }
        for (const auto& message : plan.messages) {
            turns.push_back({message.role == "assistant"
                                 ? nexus::runtime::ChatRole::assistant
                                 : nexus::runtime::ChatRole::user,
                             message.text});
        }
        turns.push_back({nexus::runtime::ChatRole::user, prompt});
        const std::string framed =
            nexus::runtime::format_chat_messages(
                engine.info().chat_template, turns, true);
        std::uint32_t framed_tokens = 0;
        try {
            framed_tokens = static_cast<std::uint32_t>(
                engine.tokenizer()
                    .encode(framed, nexus::runtime::EncodeOptions{
                                        engine.info().add_bos, true})
                    .size());
        } catch (const std::exception&) {
            framed_tokens = count_tokens(framed);
        }
        if (!plan.fits || framed_tokens + max_tokens > context) {
            return json_error(422,
                              "session context budget is insufficient; "
                              "shorten the prompt or start a new session",
                              "context_error");
        }
        nexus::runtime::GenerationConfig config;
        config.max_new_tokens = max_tokens;
        nexus::runtime::GenerationResult result;
        try {
            result = engine.generate(framed, config);
        } catch (const nexus::runtime::Error& exception) {
            return json_error(400, exception.what());
        } catch (const std::exception& exception) {
            return json_error(500, exception.what());
        }
        session->messages.push_back({"user", prompt});
        session->messages.push_back({"assistant", result.text});
        session->context_used =
            framed_tokens + result.stats.generated_tokens;
        session->context_max = context;
        session->last_action = std::string(shared::to_string(plan.action));
        session->last_removed_messages = plan.removed_messages;

        const std::uint64_t counter = ++request_counter;
        JsonValue root = JsonValue::make_object();
        root.object["id"] = JsonValue::make_string(
            request_id("chatcmpl-session-", counter));
        root.object["object"] =
            JsonValue::make_string("chat.completion.session");
        root.object["session_id"] = JsonValue::make_string(session->id);
        root.object["created"] = JsonValue::make_number(
            static_cast<double>(std::time(nullptr)));
        root.object["model"] = JsonValue::make_string(model_id());
        JsonValue choices = JsonValue::make_array();
        JsonValue choice = JsonValue::make_object();
        choice.object["index"] = JsonValue::make_number(0);
        JsonValue message = JsonValue::make_object();
        message.object["role"] = JsonValue::make_string("assistant");
        message.object["content"] = JsonValue::make_string(result.text);
        choice.object["message"] = std::move(message);
        choice.object["finish_reason"] =
            JsonValue::make_string(finish_reason(result.finish_reason));
        choices.array.push_back(std::move(choice));
        root.object["choices"] = std::move(choices);
        JsonValue usage = JsonValue::make_object();
        usage.object["prompt_tokens"] =
            JsonValue::make_number(result.stats.prompt_tokens);
        usage.object["completion_tokens"] =
            JsonValue::make_number(result.stats.generated_tokens);
        usage.object["total_tokens"] = JsonValue::make_number(
            result.stats.prompt_tokens + result.stats.generated_tokens);
        root.object["usage"] = std::move(usage);
        root.object["context"] = JsonValue::make_object();
        root.object["context"].object["used"] =
            JsonValue::make_number(session->context_used);
        root.object["context"].object["max"] =
            JsonValue::make_number(session->context_max);
        root.object["compression"] = JsonValue::make_object();
        root.object["compression"].object["action"] =
            JsonValue::make_string(session->last_action);
        root.object["compression"].object["removed_messages"] =
            JsonValue::make_number(
                static_cast<double>(session->last_removed_messages));
        return json_ok(std::move(root));
    }
    return json_error(404, "session action not found");
}

HttpResponse ApiServer::Impl::handle(const HttpRequest& request)
{
    if (request.path == "/health" && request.method == "GET") {
        JsonValue root = JsonValue::make_object();
        root.object["status"] = JsonValue::make_string("ok");
        root.object["version"] =
            JsonValue::make_string(std::string(nexus::runtime::kVersionString));
        root.object["model_loaded"] = JsonValue::make_bool(true);
        return json_ok(std::move(root));
    }
    if (!authorized(request)) {
        return json_error(401, "missing or invalid API key");
    }
    bool session_handled = false;
    HttpResponse session_response =
        handle_sessions(request, session_handled);
    if (session_handled) {
        return session_response;
    }
    if (request.method == "POST" && request.path == "/v1/embeddings") {
        if (settings.embeddings != "pooled") {
            return json_error(
                501,
                "embeddings are disabled; restart nexus-server with "
                "--embeddings pooled to enable experimental pooled token "
                "embeddings");
        }
        std::string parse_error;
        const JsonValue body = JsonValue::parse(request.body, parse_error, 64);
        if (!parse_error.empty()) {
            return json_error(400, "invalid JSON: " + parse_error);
        }
        if (!body.is_object()) {
            return json_error(400, "request body must be a JSON object");
        }
        const JsonValue* model_value = body.find("model");
        if (model_value != nullptr &&
            (!model_value->is_string() || model_value->string != model_id())) {
            return json_error(404, "model not found");
        }
        const JsonValue* input = body.find("input");
        if (input == nullptr) {
            return json_error(400, "input is required");
        }
        std::vector<std::string> inputs;
        if (input->is_string()) {
            inputs.push_back(input->string);
        } else if (input->is_array()) {
            if (input->array.empty() || input->array.size() > 64) {
                return json_error(400,
                                  "input array must contain 1-64 strings");
            }
            for (const auto& entry : input->array) {
                if (!entry.is_string()) {
                    return json_error(400,
                                      "input array entries must be strings");
                }
                inputs.push_back(entry.string);
            }
        } else {
            return json_error(400, "input must be a string or string array");
        }
        JsonValue data = JsonValue::make_array();
        std::uint64_t total_tokens = 0;
        try {
            for (std::size_t index = 0; index < inputs.size(); ++index) {
                const auto embedding =
                    engine.embed(inputs[index], {true});
                total_tokens += embedding.prompt_tokens;
                JsonValue item = JsonValue::make_object();
                item.object["object"] = JsonValue::make_string("embedding");
                item.object["index"] =
                    JsonValue::make_number(static_cast<double>(index));
                JsonValue vector = JsonValue::make_array();
                vector.array.reserve(embedding.values.size());
                for (const float value : embedding.values) {
                    vector.array.push_back(
                        JsonValue::make_number(static_cast<double>(value)));
                }
                item.object["embedding"] = std::move(vector);
                data.array.push_back(std::move(item));
            }
        } catch (const nexus::runtime::Error& exception) {
            return json_error(400, exception.what());
        } catch (const std::exception& exception) {
            return json_error(500, exception.what());
        }
        JsonValue root = JsonValue::make_object();
        root.object["object"] = JsonValue::make_string("list");
        root.object["data"] = std::move(data);
        root.object["model"] = JsonValue::make_string(model_id());
        JsonValue usage = JsonValue::make_object();
        usage.object["prompt_tokens"] =
            JsonValue::make_number(static_cast<double>(total_tokens));
        usage.object["total_tokens"] =
            JsonValue::make_number(static_cast<double>(total_tokens));
        root.object["usage"] = std::move(usage);
        JsonValue nexus = JsonValue::make_object();
        nexus.object["method"] = JsonValue::make_string(
            "mean_token_embedding");
        nexus.object["normalized"] = JsonValue::make_bool(true);
        nexus.object["note"] = JsonValue::make_string(
            "experimental pooled token embeddings; not a dedicated embedding "
            "model");
        root.object["nexus"] = std::move(nexus);
        return json_ok(std::move(root));
    }
    if (request.method == "GET" && request.path == "/v1/models") {
        JsonValue root = JsonValue::make_object();
        root.object["object"] = JsonValue::make_string("list");
        JsonValue data = JsonValue::make_array();
        JsonValue model = JsonValue::make_object();
        model.object["id"] = JsonValue::make_string(model_id());
        model.object["object"] = JsonValue::make_string("model");
        model.object["owned_by"] = JsonValue::make_string("nexus");
        data.array.push_back(std::move(model));
        root.object["data"] = std::move(data);
        return json_ok(std::move(root));
    }
    if (request.method == "GET" &&
        request.path.rfind("/v1/models/", 0) == 0) {
        const std::string tail = request.path.substr(11);
        if (tail.size() > 7 &&
            tail.compare(tail.size() - 7, 7, "/status") == 0) {
            const std::string requested = tail.substr(0, tail.size() - 7);
            if (requested != model_id()) {
                return json_error(404, "model not found");
            }
            const auto info = engine.info();
            JsonValue root = JsonValue::make_object();
            root.object["id"] = JsonValue::make_string(model_id());
            root.object["object"] = JsonValue::make_string("model.status");
            root.object["loaded"] = JsonValue::make_bool(true);
            root.object["architecture"] =
                JsonValue::make_string(info.architecture);
            root.object["backend"] =
                JsonValue::make_string(info.backend_name);
            root.object["context_length"] =
                JsonValue::make_number(info.context_length);
            root.object["gpu_layers"] =
                JsonValue::make_number(info.gpu_layers);
            root.object["load_time_ms"] =
                JsonValue::make_number(info.load_time_ms);
            root.object["model_file_bytes"] =
                JsonValue::make_number(
                    static_cast<double>(info.model_file_bytes));
            root.object["kv_cache_bytes"] =
                JsonValue::make_number(
                    static_cast<double>(info.kv_cache_bytes));
            return json_ok(std::move(root));
        }
        const std::string requested = tail;
        if (requested != model_id()) {
            return json_error(404, "model not found");
        }
        const auto info = engine.info();
        JsonValue root = JsonValue::make_object();
        root.object["id"] = JsonValue::make_string(model_id());
        root.object["object"] = JsonValue::make_string("model");
        root.object["owned_by"] = JsonValue::make_string("nexus");
        root.object["created"] = JsonValue::make_number(0);
        root.object["context_length"] =
            JsonValue::make_number(info.context_length);
        root.object["architecture"] =
            JsonValue::make_string(info.architecture);
        root.object["backend"] = JsonValue::make_string(info.backend_name);
        root.object["storage"] =
            JsonValue::make_string(info.storage_summary);
        root.object["gpu_layers"] = JsonValue::make_number(info.gpu_layers);
        root.object["prefill_batch_size"] =
            JsonValue::make_number(info.prefill_batch_size);
        root.object["kv_cache_bytes"] =
            JsonValue::make_number(static_cast<double>(info.kv_cache_bytes));
        return json_ok(std::move(root));
    }
    if (request.method == "POST" &&
        (request.path == "/v1/models/load" ||
         request.path == "/v1/models/unload")) {
        return json_error(
            501,
            "model lifecycle is controlled by nexus-server startup in this "
            "build; runtime replacement/unload requires a restart",
            "not_implemented");
    }
    if (request.method == "GET" && request.path == "/v1/node") {
        JsonValue root = JsonValue::make_object();
        root.object["node_id"] =
            JsonValue::make_string("local-" + model_id());
        root.object["runtime_version"] =
            JsonValue::make_string(std::string(nexus::runtime::kVersionString));
        const auto info = engine.info();
        root.object["backend"] = JsonValue::make_string(info.backend_name);
        root.object["model"] = JsonValue::make_string(model_id());
        root.object["context_length"] =
            JsonValue::make_number(info.context_length);
        root.object["gpu_layers"] = JsonValue::make_number(info.gpu_layers);
        root.object["prefill_batch_size"] =
            JsonValue::make_number(info.prefill_batch_size);
        root.object["kv_cache_bytes"] =
            JsonValue::make_number(static_cast<double>(info.kv_cache_bytes));
        root.object["gpu_kv_paged"] = JsonValue::make_bool(info.gpu_kv_paged);
        root.object["gpu_kv_page_size"] =
            JsonValue::make_number(info.gpu_kv_page_size);
        root.object["gpu_kv_pages_allocated"] =
            JsonValue::make_number(info.gpu_kv_pages_allocated);
        root.object["gpu_kv_pages_used"] =
            JsonValue::make_number(info.gpu_kv_pages_used);
        const auto memory = nexus::runtime::query_memory_info();
        root.object["ram_total_bytes"] =
            JsonValue::make_number(static_cast<double>(memory.total_physical_bytes));
        root.object["ram_available_bytes"] =
            JsonValue::make_number(static_cast<double>(memory.available_physical_bytes));
        root.object["api_worker_threads"] =
            JsonValue::make_number(static_cast<double>(settings.worker_threads));
        root.object["api_max_queue"] =
            JsonValue::make_number(static_cast<double>(settings.max_queue));
        root.object["api_rate_limit_per_second"] =
            JsonValue::make_number(
                static_cast<double>(settings.max_requests_per_second));
        root.object["api_request_timeout_ms"] =
            JsonValue::make_number(
                static_cast<double>(settings.request_timeout_ms));
        JsonValue gpus = JsonValue::make_array();
        for (const auto& device : nexus::runtime::enumerate_vulkan_devices()) {
            JsonValue gpu = JsonValue::make_object();
            gpu.object["name"] = JsonValue::make_string(device.name);
            gpu.object["type"] = JsonValue::make_string(device.device_type);
            gpu.object["vendor_id"] = JsonValue::make_number(device.vendor_id);
            gpu.object["device_id"] = JsonValue::make_number(device.device_id);
            gpu.object["vram_bytes"] =
                JsonValue::make_number(
                    static_cast<double>(device.device_local_memory_bytes));
            gpu.object["compute"] = JsonValue::make_bool(device.compute_queue);
            gpus.array.push_back(std::move(gpu));
        }
        root.object["gpus"] = std::move(gpus);
        return json_ok(std::move(root));
    }

    const bool completion = request.path == "/v1/completions";
    const bool chat = request.path == "/v1/chat/completions";
    if ((completion || chat) && request.method != "POST") {
        return json_error(405, "use POST for this endpoint");
    }
    if (!completion && !chat) {
        return json_error(404, "not found");
    }

    bool stream = false;
    std::string prompt;
    nexus::runtime::GenerationConfig config;
    StructuredOutput structured;
    ToolRequest tools;
    HttpResponse parse_error;
    if (!parse_completion(request, chat, stream, prompt, config, structured,
                          tools, parse_error)) {
        return parse_error;
    }
    if (stream) {
        return json_error(
            501, "streaming is only available over the HTTP socket; "
                 "use handle_stream_request or set stream=false");
    }

    const std::uint64_t counter = ++request_counter;
    nexus::runtime::GenerationResult result;
    try {
        result = engine.generate(prompt, config);
    } catch (const nexus::runtime::Error& exception) {
        return json_error(400, exception.what());
    } catch (const std::exception& exception) {
        return json_error(500, exception.what());
    }

    if (structured.mode != StructuredOutput::Mode::none) {
        std::string json_error_text;
        const JsonValue parsed =
            JsonValue::parse(result.text, json_error_text, 64);
        if (!json_error_text.empty()) {
            return json_error(
                422, "model output is not valid JSON: " + json_error_text,
                "structured_output_error");
        }
        if (structured.mode == StructuredOutput::Mode::json_object &&
            !parsed.is_object()) {
            return json_error(422,
                              "model output is not a JSON object",
                              "structured_output_error");
        }
        if (structured.mode == StructuredOutput::Mode::json_schema) {
            std::string schema_error;
            const JsonValue schema =
                JsonValue::parse(structured.schema_json, schema_error, 64);
            std::string value_error;
            if (!validate_schema_value(schema, parsed, "$", value_error)) {
                return json_error(
                    422, "model output does not satisfy the JSON schema: " +
                             value_error,
                    "structured_output_error");
            }
        }
    }

    ParsedToolResponse parsed_tools;
    if (tools.enabled) {
        parsed_tools = parse_tool_response(
            result.text, tools,
            "call-" + std::to_string(counter) + "-");
        if (!parsed_tools.error.empty()) {
            return json_error(422, parsed_tools.error, "tool_call_error");
        }
    }

    JsonValue root = JsonValue::make_object();
    root.object["id"] = JsonValue::make_string(
        request_id(chat ? "chatcmpl-" : "cmpl-", counter));
    root.object["object"] =
        JsonValue::make_string(chat ? "chat.completion" : "text_completion");
    root.object["created"] = JsonValue::make_number(static_cast<double>(
        std::time(nullptr)));
    root.object["model"] = JsonValue::make_string(model_id());
    JsonValue choices = JsonValue::make_array();
    JsonValue choice = JsonValue::make_object();
    choice.object["index"] = JsonValue::make_number(0);
    const bool has_tool_calls = parsed_tools.is_tool_call;
    if (chat) {
        JsonValue message = JsonValue::make_object();
        message.object["role"] = JsonValue::make_string("assistant");
        if (has_tool_calls) {
            message.object["content"] = JsonValue::make_null();
            JsonValue tool_calls = JsonValue::make_array();
            for (const auto& call : parsed_tools.calls) {
                tool_calls.array.push_back(tool_call_json(call));
            }
            message.object["tool_calls"] = std::move(tool_calls);
        } else {
            message.object["content"] = JsonValue::make_string(result.text);
        }
        choice.object["message"] = std::move(message);
    } else {
        choice.object["text"] = JsonValue::make_string(result.text);
    }
    choice.object["finish_reason"] = JsonValue::make_string(
        has_tool_calls ? "tool_calls" : finish_reason(result.finish_reason));
    choices.array.push_back(std::move(choice));
    root.object["choices"] = std::move(choices);
    JsonValue usage = JsonValue::make_object();
    usage.object["prompt_tokens"] =
        JsonValue::make_number(result.stats.prompt_tokens);
    usage.object["completion_tokens"] =
        JsonValue::make_number(result.stats.generated_tokens);
    usage.object["total_tokens"] = JsonValue::make_number(
        result.stats.prompt_tokens + result.stats.generated_tokens);
    root.object["usage"] = std::move(usage);
    JsonValue nexus = JsonValue::make_object();
    nexus.object["prefill_ms"] =
        JsonValue::make_number(result.stats.prefill_ms);
    nexus.object["ttft_ms"] = JsonValue::make_number(result.stats.ttft_ms);
    nexus.object["decode_ms"] = JsonValue::make_number(result.stats.decode_ms);
    nexus.object["prompt_tokens_per_second"] =
        JsonValue::make_number(result.stats.prompt_tokens_per_second);
    nexus.object["generation_tokens_per_second"] =
        JsonValue::make_number(result.stats.generation_tokens_per_second);
    if (tools.enabled) {
        JsonValue tool_info = JsonValue::make_object();
        tool_info.object["protocol"] =
            JsonValue::make_string("prompt_json_v1");
        tool_info.object["validated"] = JsonValue::make_bool(true);
        tool_info.object["auto_executed"] = JsonValue::make_bool(false);
        tool_info.object["call_count"] = JsonValue::make_number(
            static_cast<double>(parsed_tools.calls.size()));
        nexus.object["tool_calling"] = std::move(tool_info);
    }
    root.object["nexus"] = std::move(nexus);
    return json_ok(std::move(root));
}

bool ApiServer::Impl::handle_streaming(const HttpRequest& request,
                                       const StreamSink& sink,
                                       HttpResponse& early_response)
{
    const bool completion = request.path == "/v1/completions";
    const bool chat = request.path == "/v1/chat/completions";
    if ((!completion && !chat) || request.method != "POST") {
        return false;
    }
    if (!authorized(request)) {
        return false;
    }

    bool stream = false;
    std::string prompt;
    nexus::runtime::GenerationConfig config;
    StructuredOutput structured;
    ToolRequest tools;
    HttpResponse parse_error;
    if (!parse_completion(request, chat, stream, prompt, config, structured,
                          tools, parse_error)) {
        early_response = std::move(parse_error);
        return true;
    }
    if (!stream) {
        return false;
    }
    if (structured.mode != StructuredOutput::Mode::none) {
        early_response = json_error(
            400, "structured output requires stream=false; constrained "
                 "decoding is not implemented");
        return true;
    }

    const std::string headers =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/event-stream; charset=utf-8\r\n"
        "Cache-Control: no-store\r\n"
        "X-Accel-Buffering: no\r\n"
        "Connection: close\r\n"
        "\r\n";
    if (!sink(headers)) {
        return true;
    }
    (void)sink(": connected\n\n");

    const std::uint64_t counter = ++request_counter;
    const std::string id =
        request_id(chat ? "chatcmpl-" : "cmpl-", counter);
    const double created = static_cast<double>(std::time(nullptr));
    const auto send_event = [&](const JsonValue& value) {
        return sink("data: " + value.dump() + "\n\n");
    };
    const auto send_done = [&]() { (void)sink("data: [DONE]\n\n"); };
    const auto base_chunk = [&](const char* object) {
        JsonValue root = JsonValue::make_object();
        root.object["id"] = JsonValue::make_string(id);
        root.object["object"] = JsonValue::make_string(object);
        root.object["created"] = JsonValue::make_number(created);
        root.object["model"] = JsonValue::make_string(model_id());
        return root;
    };

    if (chat) {
        JsonValue root = base_chunk("chat.completion.chunk");
        JsonValue choice = JsonValue::make_object();
        choice.object["index"] = JsonValue::make_number(0);
        JsonValue delta = JsonValue::make_object();
        delta.object["role"] = JsonValue::make_string("assistant");
        delta.object["content"] = JsonValue::make_string("");
        choice.object["delta"] = std::move(delta);
        choice.object["finish_reason"] = JsonValue::make_null();
        JsonValue choices = JsonValue::make_array();
        choices.array.push_back(std::move(choice));
        root.object["choices"] = std::move(choices);
        if (!send_event(root)) {
            return true;
        }
    }

    std::atomic<bool> cancel{false};
    try {
        const auto result = engine.generate(
            prompt, config,
            [&](const nexus::runtime::GeneratedToken& token) {
                if (token.text.empty()) {
                    return true;
                }
                JsonValue root = base_chunk(
                    chat ? "chat.completion.chunk" : "text_completion");
                JsonValue choice = JsonValue::make_object();
                choice.object["index"] = JsonValue::make_number(0);
                if (chat) {
                    JsonValue delta = JsonValue::make_object();
                    delta.object["content"] =
                        JsonValue::make_string(token.text);
                    choice.object["delta"] = std::move(delta);
                } else {
                    choice.object["text"] =
                        JsonValue::make_string(token.text);
                }
                choice.object["finish_reason"] = JsonValue::make_null();
                JsonValue choices = JsonValue::make_array();
                choices.array.push_back(std::move(choice));
                root.object["choices"] = std::move(choices);
                if (!send_event(root)) {
                    cancel.store(true);
                    return false;
                }
                return true;
            },
            &cancel);
        if (cancel.load()) {
            return true;
        }

        JsonValue root = base_chunk(
            chat ? "chat.completion.chunk" : "text_completion");
        JsonValue choice = JsonValue::make_object();
        choice.object["index"] = JsonValue::make_number(0);
        if (chat) {
            choice.object["delta"] = JsonValue::make_object();
        } else {
            choice.object["text"] = JsonValue::make_string("");
        }
        choice.object["finish_reason"] = JsonValue::make_string(
            finish_reason(result.finish_reason));
        JsonValue choices = JsonValue::make_array();
        choices.array.push_back(std::move(choice));
        root.object["choices"] = std::move(choices);
        JsonValue usage = JsonValue::make_object();
        usage.object["prompt_tokens"] =
            JsonValue::make_number(result.stats.prompt_tokens);
        usage.object["completion_tokens"] =
            JsonValue::make_number(result.stats.generated_tokens);
        usage.object["total_tokens"] = JsonValue::make_number(
            result.stats.prompt_tokens + result.stats.generated_tokens);
        root.object["usage"] = std::move(usage);
        if (send_event(root)) {
            send_done();
        }
    } catch (const std::exception& exception) {
        JsonValue root = JsonValue::make_object();
        JsonValue error = JsonValue::make_object();
        error.object["message"] = JsonValue::make_string(exception.what());
        root.object["error"] = std::move(error);
        if (send_event(root)) {
            send_done();
        }
    }
    return true;
}

ApiServer::ApiServer(nexus::runtime::Engine& engine, std::string model_path,
                     Config config)
    : impl_(std::make_unique<Impl>(engine, std::move(model_path),
                                   std::move(config)))
{
}

ApiServer::~ApiServer() = default;

bool ApiServer::start(std::string& error)
{
    return impl_->start(error);
}

void ApiServer::stop() noexcept
{
    impl_->stop();
}

bool ApiServer::running() const noexcept
{
    return impl_->running.load();
}

std::uint16_t ApiServer::port() const noexcept
{
    return impl_->bound_port;
}

HttpResponse ApiServer::handle_request(const HttpRequest& request)
{
    return impl_->handle(request);
}

bool ApiServer::handle_stream_request(const HttpRequest& request,
                                      const StreamSink& sink,
                                      HttpResponse& early_response)
{
    return impl_->handle_streaming(request, sink, early_response);
}

} // namespace nexus::server
