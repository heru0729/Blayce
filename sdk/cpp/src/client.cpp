#include "nexus/sdk/client.hpp"

#if defined(_WIN32)
#include <windows.h>
#include <winhttp.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <sstream>
#include <utility>

namespace nexus::sdk {
namespace {

#if defined(_WIN32)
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
#endif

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
    std::string host;
    std::uint16_t port = 80;
    std::string path_prefix;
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
        parts.path_prefix = remainder.substr(slash);
    }
    const std::size_t colon = authority.rfind(':');
    if (colon != std::string::npos) {
        const std::string port = authority.substr(colon + 1);
        try {
            parts.port = static_cast<std::uint16_t>(std::stoul(port));
        } catch (const std::exception&) {
            throw NexusError(0, "invalid base URL port");
        }
        authority = authority.substr(0, colon);
    }
    if (authority.empty()) {
        throw NexusError(0, "base URL host is empty");
    }
    parts.host = authority;
    return parts;
}

#if defined(_WIN32)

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

#else

int connect_tcp(const UrlParts& url, std::uint32_t timeout_ms)
{
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    const std::string port = std::to_string(url.port);
    const int resolved = getaddrinfo(
        url.host.c_str(), port.c_str(), &hints, &addresses);
    if (resolved != 0) {
        throw NexusError(
            0, "cannot resolve host: " + std::string(gai_strerror(resolved)));
    }
    int fd = -1;
    int last_error = 0;
    for (addrinfo* address = addresses; address != nullptr;
         address = address->ai_next) {
        fd = socket(address->ai_family, address->ai_socktype,
                    address->ai_protocol);
        if (fd < 0) {
            last_error = errno;
            continue;
        }
        const int flags = fcntl(fd, F_GETFL, 0);
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        int result = connect(fd, address->ai_addr, address->ai_addrlen);
        if (result != 0 && errno == EINPROGRESS) {
            pollfd pending{fd, POLLOUT, 0};
            result = poll(&pending, 1, static_cast<int>(timeout_ms));
            if (result <= 0) {
                last_error = result == 0 ? ETIMEDOUT : errno;
                close(fd);
                fd = -1;
                continue;
            }
            int socket_error = 0;
            socklen_t length = sizeof(socket_error);
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &socket_error, &length);
            if (socket_error != 0) {
                last_error = socket_error;
                close(fd);
                fd = -1;
                continue;
            }
            result = 0;
        }
        if (result != 0) {
            last_error = errno;
            close(fd);
            fd = -1;
            continue;
        }
        fcntl(fd, F_SETFL, flags);
        break;
    }
    freeaddrinfo(addresses);
    if (fd < 0) {
        throw NexusError(
            0, "connection failed: " +
                   std::string(strerror(last_error == 0 ? ECONNREFUSED
                                                        : last_error)));
    }
    timeval timeout{};
    timeout.tv_sec = static_cast<time_t>(timeout_ms / 1000);
    timeout.tv_usec = static_cast<suseconds_t>((timeout_ms % 1000) * 1000);
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
#ifdef SO_NOSIGPIPE
    const int no_sigpipe = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe,
               sizeof(no_sigpipe));
#endif
    return fd;
}

void send_all_fd(int fd, std::string_view data)
{
    while (!data.empty()) {
        const ssize_t sent =
#ifdef MSG_NOSIGNAL
            send(fd, data.data(), data.size(), MSG_NOSIGNAL);
#else
            send(fd, data.data(), data.size(), 0);
#endif
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw NexusError(
                0, "socket send failed: " + std::string(strerror(errno)));
        }
        if (sent == 0) {
            throw NexusError(0, "socket send returned zero");
        }
        data.remove_prefix(static_cast<std::size_t>(sent));
    }
}

std::string read_some(int fd, char* buffer, std::size_t size)
{
    for (;;) {
        const ssize_t received = recv(fd, buffer, size, 0);
        if (received > 0) {
            return std::string(buffer, static_cast<std::size_t>(received));
        }
        if (received == 0) {
            return {};
        }
        if (errno == EINTR) {
            continue;
        }
        throw NexusError(0,
                         "socket receive failed: " +
                             std::string(strerror(errno)));
    }
}

std::size_t find_header_end(const std::string& raw)
{
    return raw.find("\r\n\r\n");
}

int parse_status_line(const std::string& headers)
{
    const std::size_t line_end = headers.find("\r\n");
    const std::string status_line = headers.substr(0, line_end);
    if (status_line.rfind("HTTP/", 0) != 0) {
        throw NexusError(0, "invalid HTTP status line");
    }
    const std::size_t first = status_line.find(' ');
    const std::size_t second =
        status_line.find(' ', first == std::string::npos ? first : first + 1);
    if (first == std::string::npos || second == std::string::npos) {
        throw NexusError(0, "invalid HTTP status line");
    }
    try {
        return std::stoi(
            status_line.substr(first + 1, second - first - 1));
    } catch (const std::exception&) {
        throw NexusError(0, "invalid HTTP status code");
    }
}

struct ResponseHeaders {
    bool chunked = false;
    bool has_length = false;
    std::size_t length = 0;
};

ResponseHeaders parse_response_headers(const std::string& headers)
{
    ResponseHeaders parsed;
    std::size_t position = headers.find("\r\n");
    while (position != std::string::npos) {
        const std::size_t begin = position + 2;
        const std::size_t end = headers.find("\r\n", begin);
        if (end == std::string::npos) {
            break;
        }
        std::string line = headers.substr(begin, end - begin);
        for (char& character : line) {
            character = static_cast<char>(
                std::tolower(static_cast<unsigned char>(character)));
        }
        if (line.rfind("transfer-encoding:", 0) == 0 &&
            line.find("chunked") != std::string::npos) {
            parsed.chunked = true;
        } else if (line.rfind("content-length:", 0) == 0) {
            try {
                parsed.length = static_cast<std::size_t>(
                    std::stoull(trim_ascii(line.substr(15))));
                parsed.has_length = true;
            } catch (const std::exception&) {
                throw NexusError(0, "invalid Content-Length response header");
            }
        }
        position = end;
    }
    return parsed;
}

class ChunkedReader {
public:
    std::string feed(std::string_view bytes)
    {
        input_.append(bytes);
        std::string output;
        for (;;) {
            if (!reading_data_) {
                const std::size_t line_end = input_.find("\r\n");
                if (line_end == std::string::npos) {
                    break;
                }
                std::string size_line = input_.substr(0, line_end);
                input_.erase(0, line_end + 2);
                const std::size_t extension = size_line.find(';');
                if (extension != std::string::npos) {
                    size_line.resize(extension);
                }
                std::size_t size = 0;
                try {
                    size = static_cast<std::size_t>(
                        std::stoull(trim_ascii(size_line), nullptr, 16));
                } catch (const std::exception&) {
                    throw NexusError(0, "invalid chunked response size");
                }
                if (size == 0) {
                    done_ = true;
                    input_.clear();
                    break;
                }
                remaining_ = size;
                reading_data_ = true;
            } else {
                if (input_.size() < remaining_ + 2) {
                    break;
                }
                output.append(input_, 0, remaining_);
                input_.erase(0, remaining_);
                if (input_.compare(0, 2, "\r\n") != 0) {
                    throw NexusError(0, "invalid chunk terminator");
                }
                input_.erase(0, 2);
                remaining_ = 0;
                reading_data_ = false;
            }
        }
        return output;
    }

    bool done() const { return done_; }

private:
    std::string input_;
    std::size_t remaining_ = 0;
    bool reading_data_ = false;
    bool done_ = false;
};

#endif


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
#if defined(_WIN32)
    WinHttpHandle session;
#endif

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

    struct ExchangeResult {
        int status = 0;
        std::string body;
    };

    ExchangeResult exchange_http(
        const std::string& method, const std::string& path,
        const std::string& body, const std::string& accept, bool stream,
        const std::function<bool(std::string_view)>& on_chunk) const
    {
#if defined(_WIN32)
        WinHttpHandle connection(WinHttpConnect(
            session.get(), widen(url.host).c_str(), url.port, 0));
        if (!connection) {
            throw NexusError(0, "WinHTTP connect failed");
        }
        const std::wstring wide_method = widen(method);
        const std::wstring wide_path = widen(url.path_prefix + path);
        WinHttpHandle request_handle(WinHttpOpenRequest(
            connection.get(), wide_method.c_str(), wide_path.c_str(),
            nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
            url.secure ? WINHTTP_FLAG_SECURE : 0));
        if (!request_handle) {
            throw NexusError(0, "WinHTTP open request failed");
        }
        std::wstring headers = L"Content-Type: application/json\r\nAccept: " +
                               widen(accept) + L"\r\n";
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
        if (stream && status >= 200 && status < 300) {
            char chunk[4096];
            for (;;) {
                DWORD read = 0;
                if (!WinHttpReadData(request_handle.get(), chunk,
                                     sizeof(chunk), &read)) {
                    throw NexusError(0, "WinHTTP stream read failed");
                }
                if (read == 0) {
                    break;
                }
                if (!on_chunk(std::string_view(chunk, read))) {
                    break;
                }
            }
            return {status, {}};
        }
        return {status, read_all(request_handle.get())};
#else
        if (url.secure) {
            throw NexusError(
                0, "https is not supported by the POSIX C++ SDK transport; "
                   "terminate TLS in a local reverse proxy and use http://");
        }
        const int fd = connect_tcp(url, timeout_ms);
        struct DescriptorGuard {
            int fd;
            ~DescriptorGuard()
            {
                if (fd >= 0) {
                    close(fd);
                }
            }
        } guard{fd};

        std::ostringstream head;
        head << method << ' ' << url.path_prefix << path << " HTTP/1.1\r\n"
             << "Host: " << url.host;
        if (!((url.secure && url.port == 443) ||
              (!url.secure && url.port == 80))) {
            head << ':' << url.port;
        }
        head << "\r\nConnection: close\r\n"
             << "Accept: " << accept << "\r\n"
             << "Content-Type: application/json\r\n";
        if (!api_key.empty()) {
            head << "Authorization: Bearer "
                 << without_newlines(api_key) << "\r\n";
        }
        if (!body.empty() || method == "POST") {
            head << "Content-Length: " << body.size() << "\r\n";
        }
        head << "\r\n";
        const std::string header_text = head.str();
        send_all_fd(fd, header_text);
        if (!body.empty()) {
            send_all_fd(fd, body);
        }

        std::string raw;
        char buffer[8192];
        std::size_t header_end = std::string::npos;
        while (header_end == std::string::npos) {
            const std::string chunk = read_some(fd, buffer, sizeof(buffer));
            if (chunk.empty()) {
                throw NexusError(
                    0, "connection closed before an HTTP response");
            }
            raw += chunk;
            header_end = find_header_end(raw);
            if (header_end == std::string::npos &&
                raw.size() > 1024 * 1024) {
                throw NexusError(0, "HTTP response headers are too large");
            }
        }
        const std::string header_block = raw.substr(0, header_end);
        const int status = parse_status_line(header_block);
        const ResponseHeaders metadata =
            parse_response_headers(header_block);
        std::string pending = raw.substr(header_end + 4);

        if (stream && status >= 200 && status < 300) {
            if (metadata.chunked) {
                ChunkedReader reader;
                std::string decoded = reader.feed(pending);
                if (!decoded.empty() &&
                    !on_chunk(std::string_view(decoded))) {
                    return {status, {}};
                }
                while (!reader.done()) {
                    const std::string more =
                        read_some(fd, buffer, sizeof(buffer));
                    if (more.empty()) {
                        break;
                    }
                    decoded = reader.feed(more);
                    if (!decoded.empty() &&
                        !on_chunk(std::string_view(decoded))) {
                        return {status, {}};
                    }
                }
                return {status, {}};
            }
            std::size_t received = pending.size();
            if (!pending.empty() &&
                !on_chunk(std::string_view(pending))) {
                return {status, {}};
            }
            while (!metadata.has_length || received < metadata.length) {
                const std::string more =
                    read_some(fd, buffer, sizeof(buffer));
                if (more.empty()) {
                    break;
                }
                received += more.size();
                if (!on_chunk(std::string_view(more))) {
                    return {status, {}};
                }
            }
            return {status, {}};
        }

        std::string payload;
        if (metadata.chunked) {
            ChunkedReader reader;
            payload = reader.feed(pending);
            while (!reader.done()) {
                const std::string more =
                    read_some(fd, buffer, sizeof(buffer));
                if (more.empty()) {
                    break;
                }
                payload += reader.feed(more);
            }
        } else if (metadata.has_length) {
            payload = std::move(pending);
            while (payload.size() < metadata.length) {
                const std::string more =
                    read_some(fd, buffer, sizeof(buffer));
                if (more.empty()) {
                    break;
                }
                payload += more;
            }
            if (payload.size() > metadata.length) {
                payload.resize(metadata.length);
            }
        } else {
            payload = std::move(pending);
            for (;;) {
                const std::string more =
                    read_some(fd, buffer, sizeof(buffer));
                if (more.empty()) {
                    break;
                }
                payload += more;
            }
        }
        return {status, std::move(payload)};
#endif
    }

    std::string request(const std::string& method, const std::string& path,
                        const std::string& body = {}) const
    {
        ExchangeResult response = exchange_http(
            method, path, body, "application/json", false, {});
        if (response.status < 200 || response.status >= 300) {
            throw error_from_body(response.status, std::move(response.body));
        }
        return response.body;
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
        std::string body = body_for(messages, options);
        body.pop_back(); // replace the final } with stream=true
        body += ",\"stream\":true}";

        std::string buffer;
        const auto feed = [&](std::string_view bytes) -> bool {
            buffer.append(bytes);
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
                    return false;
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
                        return false;
                    }
                }
            }
            return true;
        };

        ExchangeResult response = exchange_http(
            "POST", "/v1/chat/completions", body, "text/event-stream", true,
            feed);
        if (response.status < 200 || response.status >= 300) {
            throw error_from_body(response.status,
                                  std::move(response.body));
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
#if defined(_WIN32)
    impl_->session.reset(WinHttpOpen(
        L"NEXUS C++ SDK/0.1", WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!impl_->session) {
        throw NexusError(0, "WinHTTP session creation failed");
    }
    WinHttpSetTimeouts(impl_->session.get(), timeout_ms, timeout_ms,
                       timeout_ms, timeout_ms);
#endif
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
