#include "nexus/sdk/client.hpp"

#if !defined(_WIN32)
#error "The NEXUS C++ SDK currently targets Windows WinHTTP"
#endif

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <sstream>
#include <utility>

namespace nexus::sdk {
namespace {

std::wstring widen(std::string_view text)
{
    if (text.empty()) {
        return {};
    }
    const int size = MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring value(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(),
                        static_cast<int>(text.size()), value.data(), size);
    return value;
}

std::string trim_ascii(std::string value)
{
    while (!value.empty() &&
           std::isspace(static_cast<unsigned char>(value.front()))) {
        value.erase(value.begin());
    }
    while (!value.empty() &&
           std::isspace(static_cast<unsigned char>(value.back()))) {
        value.pop_back();
    }
    return value;
}

std::string without_newlines(std::string value)
{
    value.erase(std::remove_if(value.begin(), value.end(),
                               [](unsigned char character) {
                                   return character == '\r' ||
                                          character == '\n';
                               }),
                value.end());
    return value;
}

struct UrlParts {
    bool secure = false;
    std::wstring host;
    INTERNET_PORT port = 80;
    std::wstring path_prefix;
};

UrlParts parse_url(const std::string& url)
{
    UrlParts parts;
    std::string remainder = url;
    if (remainder.rfind("https://", 0) == 0) {
        parts.secure = true;
        parts.port = 443;
        remainder = remainder.substr(8);
    } else if (remainder.rfind("http://", 0) == 0) {
        remainder = remainder.substr(7);
    } else {
        throw NexusError(0, "base URL must start with http:// or https://");
    }
    const std::size_t slash = remainder.find('/');
    std::string authority = remainder.substr(0, slash);
    if (slash != std::string::npos) {
        parts.path_prefix = widen(remainder.substr(slash));
    }
    if (parts.path_prefix.empty()) {
        parts.path_prefix = L"";
    }
    const std::size_t colon = authority.rfind(':');
    if (colon != std::string::npos) {
        const std::string port = authority.substr(colon + 1);
        try {
            parts.port = static_cast<INTERNET_PORT>(std::stoul(port));
        } catch (const std::exception&) {
            throw NexusError(0, "invalid base URL port");
        }
        authority = authority.substr(0, colon);
    }
    if (authority.empty()) {
        throw NexusError(0, "base URL host is empty");
    }
    parts.host = widen(authority);
    return parts;
}

class WinHttpHandle {
public:
    WinHttpHandle() = default;
    explicit WinHttpHandle(HINTERNET value) : value_(value) {}
    ~WinHttpHandle() { reset(); }
    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;
    WinHttpHandle(WinHttpHandle&& other) noexcept : value_(other.value_)
    {
        other.value_ = nullptr;
    }
    WinHttpHandle& operator=(WinHttpHandle&& other) noexcept
    {
        if (this != &other) {
            reset();
            value_ = other.value_;
            other.value_ = nullptr;
        }
        return *this;
    }
    void reset(HINTERNET value = nullptr)
    {
        if (value_ != nullptr) {
            WinHttpCloseHandle(value_);
        }
        value_ = value;
    }
    HINTERNET get() const { return value_; }
    explicit operator bool() const { return value_ != nullptr; }

private:
    HINTERNET value_ = nullptr;
};

int query_status_code(HINTERNET request)
{
    DWORD status = 0;
    DWORD size = sizeof(status);
    if (!WinHttpQueryHeaders(
            request,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
            WINHTTP_NO_HEADER_INDEX)) {
        throw NexusError(0, "cannot query HTTP status");
    }
    return static_cast<int>(status);
}

std::string read_all(HINTERNET request)
{
    std::string result;
    char buffer[8192];
    for (;;) {
        DWORD read = 0;
        if (!WinHttpReadData(request, buffer, sizeof(buffer), &read)) {
            throw NexusError(0, "cannot read HTTP response");
        }
        if (read == 0) {
            break;
        }
        result.append(buffer, read);
    }
    return result;
}

NexusError error_from_body(int status, std::string body)
{
    std::string parse_error;
    const JsonValue parsed = JsonValue::parse(body, parse_error, 32);
    std::string message = body;
    std::string type;
    if (parse_error.empty() && parsed.is_object()) {
        const JsonValue* error = parsed.find("error");
        if (error != nullptr && error->is_object()) {
            if (const JsonValue* value = error->find("message");
                value != nullptr && value->is_string()) {
                message = value->string;
            }
            if (const JsonValue* value = error->find("type");
                value != nullptr && value->is_string()) {
                type = value->string;
            }
        }
    }
    return NexusError(status, message, type, std::move(body));
}

JsonValue make_message(const ChatMessage& message)
{
    JsonValue value = JsonValue::make_object();
    value.object["role"] = JsonValue::make_string(message.role);
    value.object["content"] = message.content.empty()
                                  ? JsonValue::make_null()
                                  : JsonValue::make_string(message.content);
    if (!message.tool_call_id.empty()) {
        value.object["tool_call_id"] =
            JsonValue::make_string(message.tool_call_id);
    }
    if (!message.name.empty()) {
        value.object["name"] = JsonValue::make_string(message.name);
    }
    if (!message.tool_calls_json.empty()) {
        std::string error;
        const JsonValue calls =
            JsonValue::parse(message.tool_calls_json, error, 32);
        if (!error.empty() || !calls.is_array()) {
            throw NexusError(0, "tool_calls_json must be a JSON array");
        }
        value.object["tool_calls"] = calls;
    }
    return value;
}

JsonValue parse_json_argument(const std::string& text,
                              const char* name)
{
    std::string error;
    JsonValue value = JsonValue::parse(text, error, 32);
    if (!error.empty()) {
        throw NexusError(0, std::string(name) + " is not valid JSON: " + error);
    }
    return value;
}

ChatResult parse_chat_result(const JsonValue& raw)
{
    ChatResult result;
    result.raw = raw;
    if (const JsonValue* model = raw.find("model");
        model != nullptr && model->is_string()) {
        result.model = model->string;
    }
    const JsonValue* choices = raw.find("choices");
    if (choices == nullptr || !choices->is_array() || choices->array.empty()) {
        throw NexusError(0, "response has no choices");
    }
    const JsonValue& choice = choices->array.front();
    if (const JsonValue* reason = choice.find("finish_reason");
        reason != nullptr && reason->is_string()) {
        result.finish_reason = reason->string;
    }
    const JsonValue* message = choice.find("message");
    if (message != nullptr && message->is_object()) {
        if (const JsonValue* content = message->find("content");
            content != nullptr && content->is_string()) {
            result.content = content->string;
        }
        const JsonValue* calls = message->find("tool_calls");
        if (calls != nullptr && calls->is_array()) {
            for (const auto& entry : calls->array) {
                ToolCall call;
                if (const JsonValue* id = entry.find("id");
                    id != nullptr && id->is_string()) {
                    call.id = id->string;
                }
                const JsonValue* function = entry.find("function");
                if (function != nullptr && function->is_object()) {
                    if (const JsonValue* name = function->find("name");
                        name != nullptr && name->is_string()) {
                        call.name = name->string;
                    }
                    if (const JsonValue* arguments =
                            function->find("arguments");
                        arguments != nullptr) {
                        call.arguments_json =
                            arguments->is_string()
                                ? arguments->string
                                : arguments->dump();
                    }
                }
                result.tool_calls.push_back(std::move(call));
            }
        }
    }
    const JsonValue* usage = raw.find("usage");
    if (usage != nullptr && usage->is_object()) {
        if (const JsonValue* value = usage->find("prompt_tokens")) {
            result.prompt_tokens = static_cast<std::uint64_t>(
                std::max<std::int64_t>(0, value->as_int(0)));
        }
        if (const JsonValue* value = usage->find("completion_tokens")) {
            result.completion_tokens = static_cast<std::uint64_t>(
                std::max<std::int64_t>(0, value->as_int(0)));
        }
    }
    return result;
}

Session parse_session(const JsonValue& raw)
{
    Session session;
    session.raw = raw;
    if (const JsonValue* value = raw.find("id"); value && value->is_string()) {
        session.id = value->string;
    }
    if (const JsonValue* value = raw.find("model");
        value && value->is_string()) {
        session.model = value->string;
    }
    if (const JsonValue* value = raw.find("system_prompt");
        value && value->is_string()) {
        session.system_prompt = value->string;
    }
    if (const JsonValue* value = raw.find("persistence");
        value && value->is_string()) {
        session.persistence = value->string;
    }
    if (const JsonValue* value = raw.find("created")) {
        session.created = value->as_int(0);
    }
    if (const JsonValue* value = raw.find("message_count")) {
        session.message_count = static_cast<std::size_t>(
            std::max<std::int64_t>(0, value->as_int(0)));
    }
    if (const JsonValue* context = raw.find("context");
        context != nullptr && context->is_object()) {
        if (const JsonValue* value = context->find("used")) {
            session.context_used = static_cast<std::uint32_t>(
                std::max<std::int64_t>(0, value->as_int(0)));
        }
        if (const JsonValue* value = context->find("max")) {
            session.context_max = static_cast<std::uint32_t>(
                std::max<std::int64_t>(0, value->as_int(0)));
        }
    }
    if (const JsonValue* compression = raw.find("compression");
        compression != nullptr && compression->is_object()) {
        if (const JsonValue* value = compression->find("action");
            value && value->is_string()) {
            session.last_action = value->string;
        }
        if (const JsonValue* value = compression->find("removed_messages")) {
            session.removed_messages = static_cast<std::size_t>(
                std::max<std::int64_t>(0, value->as_int(0)));
        }
    }
    return session;
}

} // namespace

NexusError::NexusError(int status, std::string message,
                       std::string error_type, std::string body)
    : std::runtime_error(std::move(message))
    , status_(status)
    , error_type_(std::move(error_type))
    , body_(std::move(body))
{
}

ChatMessage assistant_tool_message(const ChatResult& result)
{
    ChatMessage message;
    message.role = "assistant";
    message.content = result.content;
    if (const JsonValue* choices = result.raw.find("choices");
        choices != nullptr && choices->is_array() && !choices->array.empty()) {
        if (const JsonValue* raw_message =
                choices->array.front().find("message");
            raw_message != nullptr) {
            if (const JsonValue* calls = raw_message->find("tool_calls");
                calls != nullptr) {
                message.tool_calls_json = calls->dump();
            }
        }
    }
    return message;
}

ChatMessage tool_result_message(const ToolCall& call, std::string content)
{
    ChatMessage message;
    message.role = "tool";
    message.tool_call_id = call.id;
    message.name = call.name;
    message.content = std::move(content);
    return message;
}

struct Client::Impl {
    UrlParts url;
    std::string api_key;
    std::uint32_t timeout_ms = 120000;
    WinHttpHandle session;

    std::string body_for(const std::vector<ChatMessage>& messages,
                         const ChatOptions& options) const
    {
        JsonValue root = JsonValue::make_object();
        JsonValue array = JsonValue::make_array();
        for (const auto& message : messages) {
            array.array.push_back(make_message(message));
        }
        root.object["messages"] = std::move(array);
        if (!options.model.empty()) {
            root.object["model"] = JsonValue::make_string(options.model);
        }
        root.object["max_tokens"] =
            JsonValue::make_number(options.max_tokens);
        root.object["temperature"] =
            JsonValue::make_number(options.temperature);
        root.object["top_p"] = JsonValue::make_number(options.top_p);
        if (options.top_k > 0) {
            root.object["top_k"] =
                JsonValue::make_number(options.top_k);
        }
        if (options.has_seed) {
            root.object["seed"] =
                JsonValue::make_number(static_cast<double>(options.seed));
        }
        if (!options.stop.empty()) {
            JsonValue stop = JsonValue::make_array();
            for (const auto& entry : options.stop) {
                stop.array.push_back(JsonValue::make_string(entry));
            }
            root.object["stop"] = std::move(stop);
        }
        if (!options.response_format_json.empty()) {
            root.object["response_format"] = parse_json_argument(
                options.response_format_json, "response_format_json");
        }
        if (!options.tools_json.empty()) {
            root.object["tools"] = parse_json_argument(
                options.tools_json, "tools_json");
        }
        if (!options.tool_choice.empty()) {
            if (options.tool_choice.front() == '{') {
                root.object["tool_choice"] = parse_json_argument(
                    options.tool_choice, "tool_choice");
            } else {
                root.object["tool_choice"] =
                    JsonValue::make_string(options.tool_choice);
            }
        }
        root.object["parallel_tool_calls"] =
            JsonValue::make_bool(options.parallel_tool_calls);
        if (options.max_tool_calls > 0) {
            root.object["max_tool_calls"] =
                JsonValue::make_number(options.max_tool_calls);
        }
        return root.dump();
    }

    std::string request(const std::string& method, const std::string& path,
                        const std::string& body = {}) const
    {
        WinHttpHandle connection(WinHttpConnect(
            session.get(), url.host.c_str(), url.port, 0));
        if (!connection) {
            throw NexusError(0, "WinHTTP connect failed");
        }
        const std::wstring wide_method = widen(method);
        const std::wstring wide_path = url.path_prefix + widen(path);
        WinHttpHandle request_handle(WinHttpOpenRequest(
            connection.get(), wide_method.c_str(), wide_path.c_str(),
            nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
            url.secure ? WINHTTP_FLAG_SECURE : 0));
        if (!request_handle) {
            throw NexusError(0, "WinHTTP open request failed");
        }
        std::wstring headers =
            L"Content-Type: application/json\r\nAccept: application/json\r\n";
        if (!api_key.empty()) {
            headers += L"Authorization: Bearer " +
                       widen(without_newlines(api_key)) + L"\r\n";
        }
        if (!WinHttpAddRequestHeaders(request_handle.get(), headers.c_str(),
                                      static_cast<DWORD>(-1),
                                      WINHTTP_ADDREQ_FLAG_ADD)) {
            throw NexusError(0, "WinHTTP add headers failed");
        }
        const void* data =
            body.empty() ? WINHTTP_NO_REQUEST_DATA : body.data();
        const DWORD size = static_cast<DWORD>(body.size());
        if (!WinHttpSendRequest(request_handle.get(),
                                WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                const_cast<void*>(data), size, size, 0)) {
            throw NexusError(0, "WinHTTP send failed");
        }
        if (!WinHttpReceiveResponse(request_handle.get(), nullptr)) {
            throw NexusError(0, "WinHTTP receive failed");
        }
        const int status = query_status_code(request_handle.get());
        std::string payload = read_all(request_handle.get());
        if (status < 200 || status >= 300) {
            throw error_from_body(status, std::move(payload));
        }
        return payload;
    }

    JsonValue json_request(const std::string& method, const std::string& path,
                           const std::string& body = {}) const
    {
        const std::string payload = request(method, path, body);
        std::string error;
        JsonValue value = JsonValue::parse(payload, error, 64);
        if (!error.empty()) {
            throw NexusError(0, "invalid JSON response: " + error);
        }
        return value;
    }

    void stream_request(
        const std::vector<ChatMessage>& messages,
        const ChatOptions& options,
        const std::function<bool(std::string_view)>& on_delta) const
    {
        WinHttpHandle connection(WinHttpConnect(
            session.get(), url.host.c_str(), url.port, 0));
        if (!connection) {
            throw NexusError(0, "WinHTTP connect failed");
        }
        const std::wstring wide_path =
            url.path_prefix + L"/v1/chat/completions";
        WinHttpHandle request_handle(WinHttpOpenRequest(
            connection.get(), L"POST", wide_path.c_str(), nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
            url.secure ? WINHTTP_FLAG_SECURE : 0));
        if (!request_handle) {
            throw NexusError(0, "WinHTTP open request failed");
        }
        std::wstring headers =
            L"Content-Type: application/json\r\nAccept: text/event-stream\r\n";
        if (!api_key.empty()) {
            headers += L"Authorization: Bearer " +
                       widen(without_newlines(api_key)) + L"\r\n";
        }
        WinHttpAddRequestHeaders(request_handle.get(), headers.c_str(),
                                 static_cast<DWORD>(-1),
                                 WINHTTP_ADDREQ_FLAG_ADD);
        std::string body = body_for(messages, options);
        body.pop_back(); // replace the final } with stream=true
        body += ",\"stream\":true}";
        if (!WinHttpSendRequest(request_handle.get(),
                                WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                body.data(),
                                static_cast<DWORD>(body.size()),
                                static_cast<DWORD>(body.size()), 0) ||
            !WinHttpReceiveResponse(request_handle.get(), nullptr)) {
            throw NexusError(0, "WinHTTP streaming request failed");
        }
        const int status = query_status_code(request_handle.get());
        if (status < 200 || status >= 300) {
            throw error_from_body(status, read_all(request_handle.get()));
        }
        std::string buffer;
        std::string pending;
        char chunk[4096];
        for (;;) {
            DWORD read = 0;
            if (!WinHttpReadData(request_handle.get(), chunk, sizeof(chunk),
                                 &read)) {
                throw NexusError(0, "WinHTTP stream read failed");
            }
            if (read == 0) {
                break;
            }
            buffer.append(chunk, read);
            std::size_t boundary = 0;
            while ((boundary = buffer.find("\n\n")) != std::string::npos) {
                const std::string block = buffer.substr(0, boundary);
                buffer.erase(0, boundary + 2);
                std::string data;
                std::istringstream lines(block);
                std::string line;
                while (std::getline(lines, line)) {
                    if (!line.empty() && line.back() == '\r') {
                        line.pop_back();
                    }
                    if (line.rfind("data:", 0) == 0) {
                        data += trim_ascii(line.substr(5));
                    }
                }
                if (data.empty()) {
                    continue;
                }
                if (data == "[DONE]") {
                    return;
                }
                std::string error;
                const JsonValue event = JsonValue::parse(data, error, 32);
                if (!error.empty()) {
                    continue;
                }
                const JsonValue* choices = event.find("choices");
                if (choices == nullptr || !choices->is_array() ||
                    choices->array.empty()) {
                    continue;
                }
                const JsonValue* delta =
                    choices->array.front().find("delta");
                if (delta == nullptr || !delta->is_object()) {
                    continue;
                }
                const JsonValue* content = delta->find("content");
                if (content != nullptr && content->is_string() &&
                    !content->string.empty()) {
                    if (!on_delta(content->string)) {
                        return;
                    }
                }
            }
        }
    }
};

Client::Client(std::string base_url, std::string api_key,
               std::uint32_t timeout_ms)
    : impl_(std::make_unique<Impl>())
{
    impl_->url = parse_url(base_url);
    impl_->api_key = std::move(api_key);
    impl_->timeout_ms = timeout_ms;
    impl_->session.reset(WinHttpOpen(
        L"NEXUS C++ SDK/0.1", WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!impl_->session) {
        throw NexusError(0, "WinHTTP session creation failed");
    }
    WinHttpSetTimeouts(impl_->session.get(), timeout_ms, timeout_ms,
                       timeout_ms, timeout_ms);
}

Client::~Client() = default;
Client::Client(Client&&) noexcept = default;
Client& Client::operator=(Client&&) noexcept = default;

JsonValue Client::health() const
{
    return impl_->json_request("GET", "/health");
}

JsonValue Client::models() const
{
    return impl_->json_request("GET", "/v1/models");
}

JsonValue Client::model_status(const std::string& model_id) const
{
    return impl_->json_request("GET", "/v1/models/" + model_id + "/status");
}

JsonValue Client::load_model(const std::string& path) const
{
    JsonValue body = JsonValue::make_object();
    body.object["path"] = JsonValue::make_string(path);
    return impl_->json_request("POST", "/v1/models/load", body.dump());
}

JsonValue Client::unload_model() const
{
    return impl_->json_request("POST", "/v1/models/unload", "{}");
}

JsonValue Client::cancel_model_load() const
{
    return impl_->json_request("POST", "/v1/models/load/cancel", "{}");
}

ChatResult Client::chat(const std::vector<ChatMessage>& messages,
                        const ChatOptions& options) const
{
    const JsonValue raw = impl_->json_request(
        "POST", "/v1/chat/completions",
        impl_->body_for(messages, options));
    return parse_chat_result(raw);
}

std::future<ChatResult> Client::chat_async(
    std::vector<ChatMessage> messages, ChatOptions options) const
{
    return std::async(std::launch::async,
                      [this, messages = std::move(messages),
                       options = std::move(options)]() {
                          return chat(messages, options);
                      });
}

void Client::chat_stream(
    const std::vector<ChatMessage>& messages, const ChatOptions& options,
    const std::function<bool(std::string_view)>& on_delta) const
{
    impl_->stream_request(messages, options, on_delta);
}

EmbeddingResult Client::embeddings(std::string_view input,
                                   const std::string& model) const
{
    JsonValue body = JsonValue::make_object();
    body.object["input"] = JsonValue::make_string(std::string(input));
    if (!model.empty()) {
        body.object["model"] = JsonValue::make_string(model);
    }
    const JsonValue raw =
        impl_->json_request("POST", "/v1/embeddings", body.dump());
    EmbeddingResult result;
    const JsonValue* data = raw.find("data");
    if (data == nullptr || !data->is_array() || data->array.empty()) {
        throw NexusError(0, "embeddings response has no data");
    }
    const JsonValue* vector = data->array.front().find("embedding");
    if (vector == nullptr || !vector->is_array()) {
        throw NexusError(0, "embeddings response has no vector");
    }
    for (const auto& value : vector->array) {
        result.values.push_back(static_cast<float>(value.as_number(0.0)));
    }
    if (const JsonValue* usage = raw.find("usage");
        usage != nullptr && usage->is_object()) {
        if (const JsonValue* tokens = usage->find("prompt_tokens")) {
            result.prompt_tokens = static_cast<std::uint64_t>(
                std::max<std::int64_t>(0, tokens->as_int(0)));
        }
    }
    if (const JsonValue* nexus = raw.find("nexus");
        nexus != nullptr && nexus->is_object()) {
        if (const JsonValue* method = nexus->find("method");
            method != nullptr && method->is_string()) {
            result.method = method->string;
        }
    }
    return result;
}

Session Client::create_session(const std::string& system_prompt,
                               const std::string& model) const
{
    JsonValue body = JsonValue::make_object();
    if (!system_prompt.empty()) {
        body.object["system_prompt"] =
            JsonValue::make_string(system_prompt);
    }
    if (!model.empty()) {
        body.object["model"] = JsonValue::make_string(model);
    }
    return parse_session(
        impl_->json_request("POST", "/v1/sessions", body.dump()));
}

std::vector<Session> Client::sessions() const
{
    const JsonValue raw = impl_->json_request("GET", "/v1/sessions");
    std::vector<Session> result;
    const JsonValue* data = raw.find("data");
    if (data != nullptr && data->is_array()) {
        for (const auto& entry : data->array) {
            result.push_back(parse_session(entry));
        }
    }
    return result;
}

Session Client::session(const std::string& session_id) const
{
    return parse_session(
        impl_->json_request("GET", "/v1/sessions/" + session_id));
}

Session Client::add_message(const std::string& session_id,
                            const std::string& role,
                            const std::string& content) const
{
    JsonValue body = JsonValue::make_object();
    body.object["role"] = JsonValue::make_string(role);
    body.object["content"] = JsonValue::make_string(content);
    return parse_session(impl_->json_request(
        "POST", "/v1/sessions/" + session_id + "/messages", body.dump()));
}

JsonValue Client::session_chat(const std::string& session_id,
                               const std::string& prompt,
                               std::uint32_t max_tokens) const
{
    JsonValue body = JsonValue::make_object();
    body.object["prompt"] = JsonValue::make_string(prompt);
    body.object["max_tokens"] =
        JsonValue::make_number(max_tokens);
    return impl_->json_request(
        "POST", "/v1/sessions/" + session_id + "/completions", body.dump());
}

JsonValue Client::delete_session(const std::string& session_id) const
{
    return impl_->json_request("DELETE", "/v1/sessions/" + session_id);
}

} // namespace nexus::sdk
