#include "http_server.hpp"

#include "app_update.hpp"
#include "backup_manager.hpp"
#include "catalog_download.hpp"
#include "generation_queue.hpp"
#include "gui_api.hpp"
#include "json.hpp"
#include "json_schema.hpp"
#include "server_settings.hpp"
#include "tool_calling.hpp"
#include "usage_stats.hpp"

#include "nexus/runtime/chat_template.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/path.h"
#include "nexus/runtime/version.h"
#include "nexus/shared/context.h"
#include "nexus/shared/model_catalog.h"
#include "nexus/shared/preferences.h"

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
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <random>
#include <shared_mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#else
#error "NEXUS API server currently requires Windows Winsock"
#endif

namespace nexus::server {
namespace {

constexpr std::size_t kMaxHeaderBytes = 64 * 1024;
constexpr std::size_t kMaxRequestLine = 8 * 1024;

thread_local SOCKET current_client_socket = INVALID_SOCKET;

bool current_client_disconnected()
{
    if (current_client_socket == INVALID_SOCKET) {
        return false;
    }
    fd_set readable;
    FD_ZERO(&readable);
    FD_SET(current_client_socket, &readable);
    timeval zero{};
    const int ready =
        select(0, &readable, nullptr, nullptr, &zero);
    if (ready <= 0) {
        return false;
    }
    u_long available = 0;
    if (ioctlsocket(current_client_socket, FIONREAD, &available) != 0) {
        return true;
    }
    return available == 0;
}

struct CurrentClientScope {
    explicit CurrentClientScope(SOCKET client)
        : previous(current_client_socket)
    {
        current_client_socket = client;
    }
    ~CurrentClientScope() { current_client_socket = previous; }
    CurrentClientScope(const CurrentClientScope&) = delete;
    CurrentClientScope& operator=(const CurrentClientScope&) = delete;
    SOCKET previous;
};

bool valid_session_id(std::string_view id)
{
    if (id.empty() || id.size() > 128) {
        return false;
    }
    for (const unsigned char character : id) {
        if (!std::isalnum(character) && character != '-' &&
            character != '_') {
            return false;
        }
    }
    return true;
}

class EngineHandle {
public:
    explicit EngineHandle(nexus::runtime::Engine& engine)
        : engine_(std::shared_ptr<nexus::runtime::Engine>(
              &engine, [](nexus::runtime::Engine*) {}))
    {
    }

    explicit EngineHandle(std::shared_ptr<nexus::runtime::Engine> engine)
        : engine_(std::move(engine))
    {
    }

    std::shared_ptr<nexus::runtime::Engine> snapshot() const
    {
        std::shared_lock lock(mutex_);
        return engine_;
    }

    bool loaded() const { return snapshot() != nullptr; }

    void replace(std::shared_ptr<nexus::runtime::Engine> engine)
    {
        std::unique_lock lock(mutex_);
        engine_ = std::move(engine);
    }

    nexus::runtime::EngineInfo info() const
    {
        const auto engine = snapshot();
        if (!engine) {
            throw nexus::runtime::Error(
                nexus::runtime::ErrorCode::invalid_state,
                "no model is loaded");
        }
        return engine->info();
    }

    std::vector<std::int32_t> encode(
        std::string_view text,
        const nexus::runtime::EncodeOptions& options) const
    {
        const auto engine = snapshot();
        if (!engine) {
            throw nexus::runtime::Error(
                nexus::runtime::ErrorCode::invalid_state,
                "no model is loaded");
        }
        return engine->tokenizer().encode(text, options);
    }

    nexus::runtime::GenerationResult generate(
        std::string_view prompt,
        const nexus::runtime::GenerationConfig& config,
        const nexus::runtime::TokenCallback& callback = {},
        const std::atomic<bool>* cancel = nullptr) const
    {
        const auto engine = snapshot();
        if (!engine) {
            throw nexus::runtime::Error(
                nexus::runtime::ErrorCode::invalid_state,
                "no model is loaded");
        }
        return engine->generate(prompt, config, callback, cancel);
    }

    nexus::runtime::EmbeddingResult embed(
        std::string_view text,
        const nexus::runtime::EmbeddingOptions& options = {}) const
    {
        const auto engine = snapshot();
        if (!engine) {
            throw nexus::runtime::Error(
                nexus::runtime::ErrorCode::invalid_state,
                "no model is loaded");
        }
        return engine->embed(text, options);
    }

private:
    mutable std::shared_mutex mutex_;
    std::shared_ptr<nexus::runtime::Engine> engine_;
};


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

// Non-loopback IPv4 addresses of this machine, for the LAN settings UI.
// Link-local (169.254.0.0/16) addresses are skipped: they are almost
// never the address another device should use.
std::vector<std::string> enumerate_lan_addresses()
{
    std::vector<std::string> addresses;
#if defined(_WIN32)
    ULONG size = 16 * 1024;
    std::vector<unsigned char> buffer(size);
    auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    ULONG result = GetAdaptersAddresses(
        AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                     GAA_FLAG_SKIP_DNS_SERVER,
        nullptr, adapters, &size);
    if (result == ERROR_BUFFER_OVERFLOW) {
        buffer.assign(size, 0);
        adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        result = GetAdaptersAddresses(
            AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                         GAA_FLAG_SKIP_DNS_SERVER,
            nullptr, adapters, &size);
    }
    if (result == NO_ERROR) {
        for (auto* adapter = adapters; adapter != nullptr;
             adapter = adapter->Next) {
            if (adapter->OperStatus != IfOperStatusUp ||
                adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) {
                continue;
            }
            for (auto* unicast = adapter->FirstUnicastAddress;
                 unicast != nullptr; unicast = unicast->Next) {
                const auto* address = reinterpret_cast<const sockaddr_in*>(
                    unicast->Address.lpSockaddr);
                if (address == nullptr ||
                    address->sin_family != AF_INET) {
                    continue;
                }
                char text[INET_ADDRSTRLEN] = {};
                if (inet_ntop(AF_INET, &address->sin_addr, text,
                              sizeof(text)) == nullptr) {
                    continue;
                }
                const std::string value = text;
                if (is_loopback_address(value) ||
                    value.rfind("169.254.", 0) == 0 ||
                    value == "0.0.0.0") {
                    continue;
                }
                if (std::find(addresses.begin(), addresses.end(), value) ==
                    addresses.end()) {
                    addresses.push_back(value);
                }
            }
        }
    }
#endif
    std::sort(addresses.begin(), addresses.end());
    return addresses;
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

// Percent-decodes a URL path segment string. Returns false on malformed
// escapes or embedded NUL bytes.
bool percent_decode(std::string_view input, std::string& output)
{
    const auto hex_value = [](char character) -> int {
        if (character >= '0' && character <= '9') {
            return character - '0';
        }
        if (character >= 'a' && character <= 'f') {
            return character - 'a' + 10;
        }
        if (character >= 'A' && character <= 'F') {
            return character - 'A' + 10;
        }
        return -1;
    };
    output.clear();
    output.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '%') {
            if (i + 2 >= input.size()) {
                return false;
            }
            const int high = hex_value(input[i + 1]);
            const int low = hex_value(input[i + 2]);
            if (high < 0 || low < 0) {
                return false;
            }
            const char decoded = static_cast<char>(high * 16 + low);
            if (decoded == '\0') {
                return false;
            }
            output.push_back(decoded);
            i += 2;
        } else {
            output.push_back(input[i]);
        }
    }
    return true;
}

// Content type for GUI static files. Empty means "not servable".
std::string gui_content_type(const std::string& relative_path)
{
    const std::size_t dot = relative_path.rfind('.');
    if (dot == std::string::npos || dot + 1 >= relative_path.size()) {
        return {};
    }
    std::string extension = relative_path.substr(dot + 1);
    for (char& character : extension) {
        character = static_cast<char>(
            std::tolower(static_cast<unsigned char>(character)));
    }
    if (extension == "html") {
        return "text/html; charset=utf-8";
    }
    if (extension == "css") {
        return "text/css; charset=utf-8";
    }
    if (extension == "js" || extension == "mjs") {
        return "text/javascript; charset=utf-8";
    }
    if (extension == "json") {
        return "application/json; charset=utf-8";
    }
    if (extension == "svg") {
        return "image/svg+xml";
    }
    if (extension == "png") {
        return "image/png";
    }
    if (extension == "jpg" || extension == "jpeg") {
        return "image/jpeg";
    }
    if (extension == "gif") {
        return "image/gif";
    }
    if (extension == "ico") {
        return "image/x-icon";
    }
    if (extension == "webp") {
        return "image/webp";
    }
    if (extension == "woff") {
        return "font/woff";
    }
    if (extension == "woff2") {
        return "font/woff2";
    }
    if (extension == "txt") {
        return "text/plain; charset=utf-8";
    }
    return {};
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
        request.method != "DELETE" && request.method != "OPTIONS") {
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
    case 202: reason = "Accepted"; break;
    case 204: reason = "No Content"; break;
    case 400: reason = "Bad Request"; break;
    case 401: reason = "Unauthorized"; break;
    case 404: reason = "Not Found"; break;
    case 405: reason = "Method Not Allowed"; break;
    case 409: reason = "Conflict"; break;
    case 413: reason = "Payload Too Large"; break;
    case 422: reason = "Unprocessable Entity"; break;
    case 429: reason = "Too Many Requests"; break;
    case 500: reason = "Internal Server Error"; break;
    case 501: reason = "Not Implemented"; break;
    case 503: reason = "Service Unavailable"; break;
    default: reason = "Error"; break;
    }
    std::ostringstream out;
    out << "HTTP/1.1 " << response.status << ' ' << reason << "\r\n"
        << "Content-Type: " << response.content_type << "\r\n"
        << "Content-Length: " << response.body.size() << "\r\n";
    if (!response.retry_after.empty()) {
        out << "Retry-After: " << response.retry_after << "\r\n";
    }
    if (!response.cors_origin.empty()) {
        out << "Access-Control-Allow-Origin: " << response.cors_origin
            << "\r\n"
            << "Vary: Origin\r\n";
        if (response.cors_preflight) {
            out << "Access-Control-Allow-Methods: GET, POST, DELETE, OPTIONS\r\n"
                << "Access-Control-Allow-Headers: Authorization, Content-Type\r\n"
                << "Access-Control-Max-Age: 600\r\n";
        }
    }
    out << "Connection: close\r\n"
        << "Cache-Control: no-store\r\n"
        << "\r\n"
        << response.body;
    return out.str();
}

bool gui_static_response(const std::string& gui_dir, const std::string& path,
                         HttpResponse& response)
{
    if (gui_dir.empty() || path.empty() || path[0] != '/') {
        return false;
    }
    std::string relative;
    bool gui_route = false;
    if (path == "/" || path == "/gui" || path == "/gui/") {
        relative = "index.html";
        gui_route = true;
    } else if (path.rfind("/gui/", 0) == 0) {
        relative = path.substr(5);
        gui_route = true;
    } else {
        // Root-level asset referenced by index.html (e.g. /styles.css).
        // Only a single path segment with a servable extension qualifies;
        // API routes never reach this branch.
        relative = path.substr(1);
        if (relative.empty() ||
            relative.find('/') != std::string::npos ||
            gui_content_type(relative).empty()) {
            return false;
        }
    }

    std::string decoded;
    if (!percent_decode(relative, decoded)) {
        response = json_error(400, "malformed GUI path");
        return true;
    }
    // Reject traversal and Windows-specific separators/drives outright,
    // before any filesystem access.
    std::size_t segment_start = 0;
    while (segment_start <= decoded.size()) {
        const std::size_t slash = decoded.find('/', segment_start);
        const std::string segment = decoded.substr(
            segment_start,
            slash == std::string::npos ? std::string::npos
                                       : slash - segment_start);
        if (segment.empty() || segment == "." || segment == ".." ||
            segment.find('\\') != std::string::npos ||
            segment.find(':') != std::string::npos) {
            response = json_error(404, "GUI file not found");
            return true;
        }
        if (slash == std::string::npos) {
            break;
        }
        segment_start = slash + 1;
    }

    const std::string content_type = gui_content_type(decoded);
    if (content_type.empty()) {
        if (!gui_route) {
            return false;
        }
        response = json_error(404, "GUI file not found");
        return true;
    }

    std::error_code error_code;
    std::filesystem::path root;
    std::filesystem::path target;
    try {
        root = std::filesystem::canonical(
            nexus::runtime::path_from_utf8(gui_dir), error_code);
        if (error_code) {
            response = json_error(404, "GUI directory not found");
            return true;
        }
        target = std::filesystem::canonical(
            root / nexus::runtime::path_from_utf8(decoded), error_code);
        if (error_code) {
            response = json_error(404, "GUI file not found");
            return true;
        }
    } catch (const std::exception&) {
        response = json_error(400, "malformed GUI path");
        return true;
    }
    // The canonical target must stay inside the canonical GUI directory
    // (this also defeats symlink escapes).
    const std::filesystem::path inside =
        std::filesystem::relative(target, root, error_code);
    if (error_code || inside.empty() ||
        *inside.begin() == std::filesystem::path("..")) {
        response = json_error(404, "GUI file not found");
        return true;
    }
    if (!std::filesystem::is_regular_file(target, error_code)) {
        response = json_error(404, "GUI file not found");
        return true;
    }
    constexpr std::uintmax_t kMaxGuiFileBytes = 8 * 1024 * 1024;
    const std::uintmax_t size = std::filesystem::file_size(target, error_code);
    if (error_code || size > kMaxGuiFileBytes) {
        response = json_error(413, "GUI file too large");
        return true;
    }
    std::ifstream file(target, std::ios::binary);
    if (!file) {
        response = json_error(404, "GUI file not found");
        return true;
    }
    std::ostringstream contents;
    contents << file.rdbuf();
    if (file.bad()) {
        response = json_error(500, "failed to read GUI file");
        return true;
    }
    response.status = 200;
    response.content_type = content_type;
    response.body = contents.str();
    return true;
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
    enum class ModelState { loaded, loading, unloaded, error };

    Impl(nexus::runtime::Engine& engine_value, std::string model,
         Config config)
        : engine(engine_value)
        , current_model_path(std::move(model))
        , settings(std::move(config))
        , lifecycle_enabled(false)
        , model_state(engine.loaded() ? ModelState::loaded
                                      : ModelState::unloaded)
    {
        downloader = std::make_unique<CatalogDownloader>(models_directory());
        updater = std::make_unique<AppUpdater>(
            gui_data_directory() / "updates",
            std::string(nexus::runtime::kVersionString),
            default_https_fetch(), default_installer_launcher(),
            settings.on_update_installer_launched);
        if (!settings.session_dir.empty()) {
            load_sessions();
        }
        generation_queue.reset(
            std::max<std::size_t>(1, settings.max_generation_inflight),
            settings.generation_queue_capacity,
            settings.generation_queue_timeout_ms);
        init_v2();
    }

    Impl(std::unique_ptr<nexus::runtime::Engine> engine_value,
         std::string model, Config config,
         nexus::runtime::EngineOptions load_options_value)
        : engine(std::shared_ptr<nexus::runtime::Engine>(
              std::move(engine_value)))
        , current_model_path(std::move(model))
        , settings(std::move(config))
        , load_options(std::move(load_options_value))
        , lifecycle_enabled(true)
        , model_state(engine.loaded() ? ModelState::loaded
                                      : ModelState::unloaded)
    {
        downloader = std::make_unique<CatalogDownloader>(models_directory());
        updater = std::make_unique<AppUpdater>(
            gui_data_directory() / "updates",
            std::string(nexus::runtime::kVersionString),
            default_https_fetch(), default_installer_launcher(),
            settings.on_update_installer_launched);
        if (!settings.session_dir.empty()) {
            load_sessions();
        }
        generation_queue.reset(
            std::max<std::size_t>(1, settings.max_generation_inflight),
            settings.generation_queue_capacity,
            settings.generation_queue_timeout_ms);
        init_v2();
    }

    ~Impl()
    {
        stop();
        if (load_thread.joinable()) {
            load_cancel.store(true);
            load_thread.join();
        }
        if (session_lock != INVALID_HANDLE_VALUE) {
            CloseHandle(session_lock);
            session_lock = INVALID_HANDLE_VALUE;
        }
    }

    bool start(std::string& error);
    void stop() noexcept;
    void accept_loop();
    void worker_loop();
    void serve_client(SOCKET client, const std::string& remote_address);
    bool allow_request();
    HttpResponse handle(const HttpRequest& request);
    bool parse_completion(const HttpRequest& request, bool chat, bool& stream,
                          std::string& prompt,
                          nexus::runtime::GenerationConfig& config,
                          StructuredOutput& structured, ToolRequest& tools,
                          HttpResponse& error);
    HttpResponse handle_sessions(const HttpRequest& request, bool& handled);
    HttpResponse handle_model_status(const std::string& requested);
    HttpResponse handle_model_load(const HttpRequest& request);
    HttpResponse handle_model_unload();
    HttpResponse handle_model_cancel();
    void start_model_load(const std::string& path, std::string& error,
                          std::uint32_t context_override = 0);
    std::filesystem::path models_directory() const;
    std::filesystem::path preferences_path() const;
    // Records a successfully loaded model as preferences.ini last_model
    // through the shared writer. Best-effort: a save failure never fails
    // the load itself.
    void remember_last_model(const std::string& path);
    HttpResponse handle_catalog_download(const HttpRequest& request,
                                         const std::string& catalog_id,
                                         bool cancel_action);
    HttpResponse handle_update_apply();
    HttpResponse handle_update_check();
    // v2 settings/statistics/backup/MCP APIs (server_settings.hpp,
    // usage_stats.hpp, backup_manager.hpp).
    void init_v2();
    std::filesystem::path data_directory() const;
    std::filesystem::path conversations_directory() const;
    bool save_server_settings_locked(std::string& error);
    JsonValue lan_status_json(const HttpRequest& request);
    HttpResponse handle_lan(const HttpRequest& request);
    HttpResponse handle_backup_create();
    JsonValue backup_list_json();
    HttpResponse handle_backup_config(const HttpRequest& request);
    JsonValue mcp_status_json();
    HttpResponse handle_mcp_config(const HttpRequest& request);
    HttpResponse handle_model_settings(const HttpRequest& request);
    void record_usage(const nexus::runtime::GenerationResult& result);
    void backup_loop();
    void start_backup_thread();
    void stop_backup_thread();

    enum class GenerationAdmission { acquired, busy, shutdown, disconnected };
    GenerationAdmission acquire_generation();
    void release_generation();
    HttpResponse generation_busy_error(GenerationAdmission admission) const;
    struct GenerationLease {
        Impl* owner = nullptr;
        explicit GenerationLease(Impl* value) : owner(value) {}
        ~GenerationLease()
        {
            if (owner != nullptr) {
                owner->release_generation();
            }
        }
        GenerationLease(const GenerationLease&) = delete;
        GenerationLease& operator=(const GenerationLease&) = delete;
    };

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
    std::mutex persist_mutex;
    std::string session_store_error;
    bool session_store_ready = false;
    HANDLE session_lock = INVALID_HANDLE_VALUE;
    void load_sessions();
    bool persist_session(const Session& session, std::string& error);
    void delete_session_file(const std::string& id);
    std::string make_session_id();
    std::filesystem::path session_path(const std::string& id) const;
    bool handle_streaming(const HttpRequest& request, const StreamSink& sink,
                          HttpResponse& early_response);
    bool authorized(const HttpRequest& request) const;
    std::string model_id() const;

    EngineHandle engine;
    std::string current_model_path;
    std::string pending_model_path;
    Config settings;
    nexus::runtime::EngineOptions load_options;
    std::unique_ptr<CatalogDownloader> downloader;
    std::unique_ptr<AppUpdater> updater;
    bool lifecycle_enabled = false;
    mutable std::mutex model_mutex;
    ModelState model_state = ModelState::unloaded;
    std::string load_stage = "ready";
    std::string load_error;
    std::chrono::steady_clock::time_point load_started;
    std::thread load_thread;
    std::atomic<bool> load_cancel{false};
    SOCKET listener = INVALID_SOCKET;
    std::thread accept_thread;
    std::vector<std::thread> workers;
    struct ClientConnection {
        SOCKET socket = INVALID_SOCKET;
        std::string remote_address;
    };
    std::mutex queue_mutex;
    std::condition_variable queue_cv;
    std::deque<ClientConnection> client_queue;
    std::size_t active_workers = 0;
    bool shutting_down = false;
    std::mutex rate_mutex;
    double rate_tokens = 0.0;
    std::chrono::steady_clock::time_point rate_last_refill;
    GenerationQueue generation_queue;
    std::atomic<std::uint64_t> http_requests_total{0};
    std::atomic<std::uint64_t> http_errors_total{0};
    std::atomic<std::uint64_t> http_duration_us_total{0};
    std::atomic<bool> running{false};
    std::uint16_t bound_port = 0;
    // v2 state. server_settings mirrors the preferences.ini keys and is
    // guarded by settings_mutex (mutable: authorized() is const).
    mutable std::mutex settings_mutex;
    ServerSettings server_settings;
    std::unique_ptr<UsageStats> usage_stats;
    std::thread backup_thread;
    std::atomic<bool> backup_stop{false};
    bool backup_thread_started = false;
    std::mutex backup_mutex; // serializes manual + automatic backups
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
    // SO_REUSEADDR on Windows lets a second process bind the same
    // address:port while the first is still listening, so an upgrade
    // could leave two servers fighting over 8080 and requests landing
    // on either. Exclusive use makes the second bind fail cleanly.
    BOOL exclusive = TRUE;
    setsockopt(listener, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
               reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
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
    settings.max_generation_inflight =
        std::max<std::size_t>(1, settings.max_generation_inflight);
    settings.generation_retry_after_seconds =
        std::max<std::uint32_t>(1, settings.generation_retry_after_seconds);
    generation_queue.reset(settings.max_generation_inflight,
                           settings.generation_queue_capacity,
                           settings.generation_queue_timeout_ms);
    rate_last_refill = std::chrono::steady_clock::now();
    rate_tokens = static_cast<double>(
        settings.max_requests_per_second == 0
            ? 0
            : std::max<std::size_t>(1, settings.max_requests_per_second));
    {
        std::lock_guard lock(settings_mutex);
        server_settings = load_server_settings(preferences_path());
    }
    running.store(true);
    start_backup_thread();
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
    stop_backup_thread();
    std::deque<ClientConnection> pending;
    {
        std::lock_guard lock(queue_mutex);
        shutting_down = true;
        pending.swap(client_queue);
    }
    generation_queue.shutdown();
    queue_cv.notify_all();
    for (const ClientConnection& client : pending) {
        closesocket(client.socket);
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
        char peer[INET_ADDRSTRLEN] = {};
        const std::string remote_address =
            inet_ntop(AF_INET, &client_address.sin_addr, peer,
                      sizeof(peer)) != nullptr
                ? std::string(peer)
                : std::string{};
        bool accepted = false;
        {
            std::lock_guard lock(queue_mutex);
            const std::size_t capacity =
                settings.worker_threads + settings.max_queue;
            if (!shutting_down &&
                active_workers + client_queue.size() < capacity) {
                client_queue.push_back({client, remote_address});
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
        ClientConnection client;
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
        serve_client(client.socket, client.remote_address);
        closesocket(client.socket);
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

void ApiServer::Impl::serve_client(SOCKET client,
                                   const std::string& remote_address)
{
    if (!allow_request()) {
        send_error_and_close(
            client, json_error(429, "request rate limit exceeded"));
        return;
    }
    const auto request_started = std::chrono::steady_clock::now();
    CurrentClientScope client_scope(client);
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
    bool stream_started = false;
    const bool parsed =
        parse_http_request(raw, settings.max_body_bytes, request, error);
    request.remote_address = remote_address;
    if (!parsed) {
        response = json_error(
            error.find("exceeds") != std::string::npos ? 413 : 400, error);
    } else {
        const auto origin = request.headers.find("origin");
        if (request.method == "OPTIONS" && !settings.cors_origin.empty() &&
            origin != request.headers.end() &&
            origin->second == settings.cors_origin) {
            response.status = 204;
            response.body.clear();
            response.cors_origin = settings.cors_origin;
            response.cors_preflight = true;
        } else {
            streamed = handle_streaming(
                request,
                [client, &stream_started](std::string_view data) {
                    stream_started = true;
                    return send_all(client, data);
                },
                response);
            if (!streamed) {
                response = handle(request);
            }
        }
        if (!settings.cors_origin.empty() &&
            origin != request.headers.end() &&
            origin->second == settings.cors_origin) {
            response.cors_origin = settings.cors_origin;
        }
    }
    if (!streamed || !stream_started) {
        (void)send_all(client, serialize_http_response(response));
    }
    http_requests_total.fetch_add(1, std::memory_order_relaxed);
    http_duration_us_total.fetch_add(
        static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - request_started).count()),
        std::memory_order_relaxed);
    if (response.status >= 500) {
        http_errors_total.fetch_add(1, std::memory_order_relaxed);
    }
}

bool ApiServer::Impl::authorized(const HttpRequest& request) const
{
    // A configured --api-key is required from everyone (unchanged
    // behavior). Without one, LAN access still requires the generated
    // LAN key, but only from non-loopback clients, so the local GUI
    // keeps working without a key exactly as before.
    std::string required_key = settings.api_key;
    if (required_key.empty() &&
        !is_loopback_address(request.remote_address)) {
        std::lock_guard lock(settings_mutex);
        if (server_settings.lan_enabled) {
            required_key = server_settings.lan_api_key;
        }
    }
    if (required_key.empty()) {
        return true;
    }
    const auto header = request.headers.find("authorization");
    if (header == request.headers.end()) {
        return false;
    }
    const std::string expected = "Bearer " + required_key;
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
    std::string path;
    {
        std::lock_guard lock(model_mutex);
        path = !current_model_path.empty() ? current_model_path
                                           : pending_model_path;
    }
    const std::filesystem::path model_path =
        nexus::runtime::path_from_utf8(path);
    std::string id = nexus::runtime::path_to_utf8(model_path.filename());
    if (id.empty()) {
        id = "nexus-model";
    }
    return id;
}

std::filesystem::path ApiServer::Impl::session_path(
    const std::string& id) const
{
    return nexus::runtime::path_from_utf8(settings.session_dir) /
           (id + ".json");
}

std::string ApiServer::Impl::make_session_id()
{
    std::random_device random;
    const std::uint64_t value =
        (static_cast<std::uint64_t>(random()) << 32) ^ random();
    return "sess-" + std::to_string(std::time(nullptr)) + "-" +
           std::to_string(++request_counter) + "-" + std::to_string(value);
}

void ApiServer::Impl::load_sessions()
{
    if (settings.session_dir.empty()) {
        return;
    }
    std::error_code error_code;
    const std::filesystem::path directory =
        nexus::runtime::path_from_utf8(settings.session_dir);
    std::filesystem::create_directories(directory, error_code);
    if (error_code) {
        session_store_error =
            "cannot create session directory: " + error_code.message();
        std::cerr << "NEXUS session store: " << session_store_error << '\n';
        return;
    }
    const std::filesystem::path lock_path = directory / "sessions.lock";
    session_lock = CreateFileW(
        lock_path.wstring().c_str(), GENERIC_READ | GENERIC_WRITE, 0,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (session_lock == INVALID_HANDLE_VALUE) {
        session_store_error =
            "session store is already open by another process";
        std::cerr << "NEXUS session store: " << session_store_error << '\n';
        return;
    }
    session_store_ready = true;
    const auto read_file = [](const std::filesystem::path& path,
                              std::string& content) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            return false;
        }
        std::ostringstream buffer;
        buffer << file.rdbuf();
        content = buffer.str();
        return true;
    };
    for (const auto& entry :
         std::filesystem::directory_iterator(directory, error_code)) {
        if (error_code) {
            break;
        }
        if (!entry.is_regular_file(error_code) || error_code) {
            error_code.clear();
            continue;
        }
        const std::filesystem::path path = entry.path();
        if (path.extension() != ".json") {
            continue;
        }
        const std::string id =
            nexus::runtime::path_to_utf8(path.stem());
        if (!valid_session_id(id)) {
            session_store_error = "ignored invalid session filename: " + id;
            continue;
        }

        std::string payload;
        std::string parse_error;
        JsonValue root;
        bool loaded = false;
        if (read_file(path, payload)) {
            root = JsonValue::parse(payload, parse_error, 64);
            loaded = parse_error.empty() && root.is_object();
        }
        if (!loaded) {
            const std::filesystem::path backup = path.string() + ".bak";
            std::string backup_payload;
            std::string backup_error;
            if (read_file(backup, backup_payload)) {
                root = JsonValue::parse(backup_payload, backup_error, 64);
                if (backup_error.empty() && root.is_object()) {
                    const std::filesystem::path corrupt =
                        path.string() + ".corrupt-" +
                        std::to_string(std::time(nullptr));
                    std::error_code rename_error;
                    std::filesystem::rename(path, corrupt, rename_error);
                    std::filesystem::copy_file(
                        backup, path,
                        std::filesystem::copy_options::overwrite_existing,
                        rename_error);
                    session_store_error =
                        "recovered session " + id + " from backup";
                    loaded = true;
                }
            }
        }
        if (!loaded) {
            const std::filesystem::path corrupt =
                path.string() + ".corrupt-" +
                std::to_string(std::time(nullptr));
            std::error_code rename_error;
            std::filesystem::rename(path, corrupt, rename_error);
            session_store_error =
                "ignored corrupt session file: " + id + " (" + parse_error +
                ")";
            std::cerr << "NEXUS session store: " << session_store_error << '\n';
            continue;
        }

        const JsonValue* schema = root.find("schema");
        const std::int64_t schema_version =
            schema == nullptr ? 1 : schema->as_int(0);
        if (schema_version != 1) {
            session_store_error =
                "ignored unsupported session schema in " + id;
            continue;
        }
        const JsonValue* stored_id = root.find("id");
        if (stored_id != nullptr &&
            (!stored_id->is_string() || stored_id->string != id)) {
            session_store_error = "session id mismatch in " + id;
            continue;
        }
        {
            std::lock_guard lock(sessions_mutex);
            if (sessions.size() >= settings.session_max_count) {
                session_store_error =
                    "session count limit reached while loading " + id;
                continue;
            }
            if (sessions.find(id) != sessions.end()) {
                continue;
            }
            auto session = std::make_shared<Session>();
            session->id = id;
            const JsonValue* model = root.find("model");
            session->model =
                model != nullptr && model->is_string() ? model->string
                                                       : model_id();
            const JsonValue* system_prompt = root.find("system_prompt");
            if (system_prompt != nullptr && system_prompt->is_string()) {
                session->system_prompt = system_prompt->string;
            }
            const JsonValue* created = root.find("created");
            session->created = created != nullptr
                                   ? static_cast<std::time_t>(created->as_int(
                                         static_cast<std::int64_t>(
                                             std::time(nullptr))))
                                   : std::time(nullptr);
            const JsonValue* messages = root.find("messages");
            bool valid_messages = true;
            if (messages != nullptr) {
                if (!messages->is_array() ||
                    messages->array.size() > settings.session_max_messages) {
                    valid_messages = false;
                } else {
                    for (const auto& message : messages->array) {
                        if (!message.is_object()) {
                            valid_messages = false;
                            break;
                        }
                        const JsonValue* role = message.find("role");
                        const JsonValue* content = message.find("content");
                        if (role == nullptr || content == nullptr ||
                            !role->is_string() || !content->is_string() ||
                            (role->string != "system" &&
                             role->string != "user" &&
                             role->string != "assistant" &&
                             role->string != "tool")) {
                            valid_messages = false;
                            break;
                        }
                        session->messages.push_back(
                            {role->string, content->string});
                    }
                }
            }
            if (!valid_messages) {
                session_store_error =
                    "ignored session with invalid messages: " + id;
                continue;
            }
            const JsonValue* context_used = root.find("context_used");
            session->context_used = context_used != nullptr
                                        ? static_cast<std::uint32_t>(
                                              std::max<std::int64_t>(
                                                  0, context_used->as_int(0)))
                                        : 0;
            const JsonValue* context_max = root.find("context_max");
            session->context_max = context_max != nullptr
                                       ? static_cast<std::uint32_t>(
                                             std::max<std::int64_t>(
                                                 0, context_max->as_int(0)))
                                       : engine.info().context_length;
            const JsonValue* action = root.find("last_action");
            if (action != nullptr && action->is_string()) {
                session->last_action = action->string;
            }
            const JsonValue* removed = root.find("last_removed_messages");
            if (removed != nullptr) {
                session->last_removed_messages = static_cast<std::size_t>(
                    std::max<std::int64_t>(0, removed->as_int(0)));
            }
            sessions.emplace(id, std::move(session));
        }
    }
}

bool ApiServer::Impl::persist_session(const Session& session,
                                      std::string& error)
{
    if (settings.session_dir.empty()) {
        return true;
    }
    if (!session_store_ready) {
        error = session_store_error.empty()
                    ? "session store is unavailable"
                    : session_store_error;
        return false;
    }
    std::lock_guard persist_lock(persist_mutex);
    {
        std::lock_guard lock(sessions_mutex);
        const auto found = sessions.find(session.id);
        if (found == sessions.end() ||
            found->second.get() != &session) {
            error = "session was deleted before it could be saved";
            return false;
        }
    }
    JsonValue root = JsonValue::make_object();
    root.object["schema"] = JsonValue::make_number(1);
    root.object["id"] = JsonValue::make_string(session.id);
    root.object["model"] = JsonValue::make_string(session.model);
    root.object["system_prompt"] =
        JsonValue::make_string(session.system_prompt);
    root.object["created"] = JsonValue::make_number(
        static_cast<double>(session.created));
    JsonValue messages = JsonValue::make_array();
    for (const auto& message : session.messages) {
        JsonValue item = JsonValue::make_object();
        item.object["role"] = JsonValue::make_string(message.role);
        item.object["content"] = JsonValue::make_string(message.content);
        messages.array.push_back(std::move(item));
    }
    root.object["messages"] = std::move(messages);
    root.object["context_used"] =
        JsonValue::make_number(session.context_used);
    root.object["context_max"] = JsonValue::make_number(session.context_max);
    root.object["last_action"] =
        JsonValue::make_string(session.last_action);
    root.object["last_removed_messages"] = JsonValue::make_number(
        static_cast<double>(session.last_removed_messages));
    const std::string payload = root.dump() + "\n";
    if (payload.size() > settings.session_max_file_bytes) {
        error = "session exceeds the configured file size limit";
        return false;
    }

    std::error_code error_code;
    const std::filesystem::path directory =
        nexus::runtime::path_from_utf8(settings.session_dir);
    std::filesystem::create_directories(directory, error_code);
    if (error_code) {
        error = "cannot create session directory: " + error_code.message();
        return false;
    }
    const std::filesystem::path target = session_path(session.id);
    const std::filesystem::path temporary =
        target.string() + ".tmp";
    const std::filesystem::path backup = target.string() + ".bak";
    if (std::filesystem::exists(target, error_code)) {
        std::filesystem::copy_file(
            target, backup,
            std::filesystem::copy_options::overwrite_existing, error_code);
        if (error_code) {
            error = "cannot create session backup: " + error_code.message();
            return false;
        }
    }
    {
        std::ofstream file(temporary,
                           std::ios::binary | std::ios::trunc);
        if (!file) {
            error = "cannot open temporary session file";
            return false;
        }
        file.write(payload.data(),
                   static_cast<std::streamsize>(payload.size()));
        file.flush();
        if (!file) {
            error = "cannot write temporary session file";
            file.close();
            std::filesystem::remove(temporary, error_code);
            return false;
        }
    }
#if defined(_WIN32)
    if (MoveFileExW(temporary.wstring().c_str(), target.wstring().c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == 0) {
        error = "cannot atomically replace session file";
        std::filesystem::remove(temporary, error_code);
        return false;
    }
#else
    std::filesystem::rename(temporary, target, error_code);
    if (error_code) {
        error = "cannot replace session file: " + error_code.message();
        std::filesystem::remove(temporary, error_code);
        return false;
    }
#endif
    return true;
}

void ApiServer::Impl::delete_session_file(const std::string& id)
{
    if (settings.session_dir.empty()) {
        return;
    }
    std::lock_guard persist_lock(persist_mutex);
    std::error_code error_code;
    const std::filesystem::path target = session_path(id);
    std::filesystem::remove(target, error_code);
    std::filesystem::remove(target.string() + ".bak", error_code);
    std::filesystem::remove(target.string() + ".tmp", error_code);
}

namespace {

std::string model_id_for_path(const std::string& path)
{
    if (path.empty()) {
        return {};
    }
    const std::filesystem::path value =
        nexus::runtime::path_from_utf8(path);
    std::string id = nexus::runtime::path_to_utf8(value.filename());
    if (id.empty()) {
        id = "nexus-model";
    }
    return id;
}

} // namespace

HttpResponse ApiServer::Impl::handle_model_status(
    const std::string& requested)
{
    ModelState state;
    std::string current_path;
    std::string pending_path;
    std::string stage;
    std::string error_message;
    std::chrono::steady_clock::time_point started;
    {
        std::lock_guard lock(model_mutex);
        state = model_state;
        current_path = current_model_path;
        pending_path = pending_model_path;
        stage = load_stage;
        error_message = load_error;
        started = load_started;
    }
    const std::string current_id = model_id_for_path(current_path);
    const std::string pending_id = model_id_for_path(pending_path);
    if (!requested.empty() && requested != current_id &&
        requested != pending_id) {
        return json_error(404, "model not found");
    }
    const std::string id = !requested.empty()
                               ? requested
                               : (!current_id.empty() ? current_id
                                                      : pending_id);
    const bool loaded = engine.loaded() && id == current_id;
    JsonValue root = JsonValue::make_object();
    root.object["id"] = JsonValue::make_string(id);
    root.object["object"] = JsonValue::make_string("model.status");
    root.object["loaded"] = JsonValue::make_bool(loaded);
    root.object["loading"] = JsonValue::make_bool(
        state == ModelState::loading);
    root.object["lifecycle_supported"] =
        JsonValue::make_bool(lifecycle_enabled);
    const std::string state_name =
        state == ModelState::loaded
            ? "loaded"
            : state == ModelState::loading
                  ? "loading"
                  : state == ModelState::error ? "error" : "unloaded";
    root.object["state"] = JsonValue::make_string(state_name);
    root.object["progress"] = JsonValue::make_string(
        stage.empty() ? state_name : stage);
    if (!error_message.empty()) {
        root.object["error"] = JsonValue::make_string(error_message);
    }
    if (started != std::chrono::steady_clock::time_point{}) {
        const double elapsed_ms =
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started)
                .count();
        root.object["elapsed_ms"] = JsonValue::make_number(elapsed_ms);
    }
    if (loaded) {
        try {
            const auto info = engine.info();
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
        } catch (const std::exception&) {
            // A concurrent unload won the race. The state fields above remain
            // authoritative.
        }
    }
    return json_ok(std::move(root));
}

void ApiServer::Impl::start_model_load(const std::string& path,
                                       std::string& error,
                                       std::uint32_t context_override)
{
    if (!lifecycle_enabled) {
        error = "model lifecycle is not enabled for this server instance";
        return;
    }
    {
        std::lock_guard lock(model_mutex);
        if (model_state == ModelState::loading) {
            error = "a model load is already in progress";
            return;
        }
    }
    if (load_thread.joinable()) {
        load_thread.join();
    }
    {
        std::lock_guard lock(model_mutex);
        if (model_state == ModelState::loading) {
            error = "a model load is already in progress";
            return;
        }
        pending_model_path = path;
        model_state = ModelState::loading;
        load_stage = "queued";
        load_error.clear();
        load_started = std::chrono::steady_clock::now();
        load_cancel.store(false);
    }
    // Unload the current engine BEFORE loading the next model. Keeping
    // it alive during the load meant its GPU memory reservation (about
    // 6 GiB for a full-GPU 7B model with an 8192 context) was still
    // counted against the VRAM budget, so the incoming model was placed
    // as a slow hybrid with only a few GPU layers (observed: Mistral
    // full-GPU, then DeepSeek-R1-Distill-Qwen at 5/28 layers,
    // 3.8 tok/s) and stayed that way after the old engine was finally
    // released. The trade-off: no model serves requests while the new
    // one loads, and a failed load leaves no model loaded (the GUI
    // shows the error and the user can load again). An in-flight
    // generation keeps its snapshot alive until it finishes.
    if (engine.loaded()) {
        engine.replace(nullptr);
        std::lock_guard lock(model_mutex);
        current_model_path.clear();
    }
    nexus::runtime::EngineOptions options = load_options;
    // Per-model context: an explicit load request wins, then the stored
    // /v1/model-settings value for this file, then the startup default.
    if (context_override > 0) {
        options.context_length = context_override;
    } else {
        const std::string file_name = nexus::runtime::path_to_utf8(
            nexus::runtime::path_from_utf8(path).filename());
        const auto contexts = load_model_contexts(preferences_path());
        if (const auto found = contexts.find(file_name);
            found != contexts.end()) {
            options.context_length = found->second;
        }
    }
    options.cancel = &load_cancel;
    options.load_progress = [this](std::string_view stage) {
        std::lock_guard lock(model_mutex);
        if (model_state == ModelState::loading) {
            load_stage = std::string(stage);
        }
    };
    load_thread = std::thread(
        [this, path, options]() {
            try {
                auto loaded = nexus::runtime::Engine::load(
                    nexus::runtime::path_from_utf8(path), options);
                if (load_cancel.load()) {
                    std::lock_guard lock(model_mutex);
                    model_state = ModelState::unloaded;
                    load_stage = "cancelled";
                    load_error = "model load cancelled";
                    return;
                }
                auto shared = std::shared_ptr<nexus::runtime::Engine>(
                    std::move(loaded));
                {
                    std::lock_guard lock(model_mutex);
                    if (model_state != ModelState::loading) {
                        return;
                    }
                    engine.replace(std::move(shared));
                    current_model_path = path;
                    pending_model_path.clear();
                    model_state = ModelState::loaded;
                    load_stage = "ready";
                    load_error.clear();
                }
                remember_last_model(path);
            } catch (const nexus::runtime::Error& exception) {
                std::lock_guard lock(model_mutex);
                if (exception.code() == nexus::runtime::ErrorCode::cancelled) {
                    model_state = ModelState::unloaded;
                    load_stage = "cancelled";
                } else {
                    model_state = ModelState::error;
                    load_stage = "failed";
                }
                load_error = exception.what();
            } catch (const std::exception& exception) {
                std::lock_guard lock(model_mutex);
                model_state = ModelState::error;
                load_stage = "failed";
                load_error = exception.what();
            }
        });
}

HttpResponse ApiServer::Impl::handle_model_load(const HttpRequest& request)
{
    if (!lifecycle_enabled) {
        return json_error(
            501,
            "model lifecycle is controlled by nexus-server startup in this "
            "build; use the owning-server constructor to enable REST loads",
            "not_implemented");
    }
    std::string parse_error;
    const JsonValue body = JsonValue::parse(request.body, parse_error, 64);
    if (!parse_error.empty()) {
        return json_error(400, "invalid JSON: " + parse_error);
    }
    if (!body.is_object()) {
        return json_error(400, "request body must be a JSON object");
    }
    const JsonValue* path_value = body.find("path");
    if (path_value == nullptr) {
        path_value = body.find("model");
    }
    if (path_value == nullptr || !path_value->is_string() ||
        path_value->string.empty() || path_value->string.size() > 4096) {
        return json_error(400, "path must be a non-empty local model path");
    }
    const std::filesystem::path path =
        nexus::runtime::path_from_utf8(path_value->string);
    std::error_code error_code;
    if (!std::filesystem::is_regular_file(path, error_code)) {
        return json_error(400, "model file does not exist");
    }
    std::uint32_t context_override = 0;
    if (const JsonValue* context = body.find("context_length");
        context != nullptr && !context->is_null()) {
        if (!context->is_number()) {
            return json_error(400, "context_length must be a number");
        }
        const std::int64_t value = context->as_int(-1);
        if (value != 0 && (value < 512 || value > 262144)) {
            return json_error(400,
                              "context_length must be 0 or 512..262144");
        }
        context_override = static_cast<std::uint32_t>(value);
        if (context_override > 0) {
            std::string save_error;
            const std::string file_name =
                nexus::runtime::path_to_utf8(path.filename());
            if (!save_model_context(preferences_path(), file_name,
                                    context_override, save_error)) {
                std::cerr << "warning: could not save model context: "
                          << save_error << '\n';
            }
        }
    }
    std::string error;
    start_model_load(path_value->string, error, context_override);
    if (!error.empty()) {
        return json_error(409, error, "model_load_error");
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("model.load");
    root.object["id"] = JsonValue::make_string(
        model_id_for_path(path_value->string));
    root.object["state"] = JsonValue::make_string("loading");
    root.object["progress"] = JsonValue::make_string("queued");
    HttpResponse response = json_ok(std::move(root));
    response.status = 202;
    return response;
}

HttpResponse ApiServer::Impl::generation_busy_error(
    GenerationAdmission admission) const
{
    if (admission == GenerationAdmission::shutdown) {
        return json_error(503, "server is shutting down; retry later",
                          "server_shutting_down");
    }
    if (admission == GenerationAdmission::disconnected) {
        return json_error(499, "client disconnected while waiting",
                          "client_disconnected");
    }
    HttpResponse response = json_error(
        503, "generation capacity is busy; retry after a short delay",
        "server_busy");
    response.retry_after = std::to_string(
        std::max<std::uint32_t>(1, settings.generation_retry_after_seconds));
    return response;
}

ApiServer::Impl::GenerationAdmission
ApiServer::Impl::acquire_generation()
{
    const AdmissionResult result = generation_queue.acquire(
        []() { return !current_client_disconnected(); });
    switch (result) {
    case AdmissionResult::acquired:
        return GenerationAdmission::acquired;
    case AdmissionResult::shutdown:
        return GenerationAdmission::shutdown;
    case AdmissionResult::disconnected:
        return GenerationAdmission::disconnected;
    case AdmissionResult::busy:
    default:
        return GenerationAdmission::busy;
    }
}

void ApiServer::Impl::release_generation()
{
    generation_queue.release();
}

HttpResponse ApiServer::Impl::handle_model_unload()
{
    if (!lifecycle_enabled) {
        return json_error(
            501,
            "model lifecycle is controlled by nexus-server startup in this "
            "build; use the owning-server constructor to enable REST unload",
            "not_implemented");
    }
    {
        std::lock_guard lock(model_mutex);
        if (model_state == ModelState::loading) {
            return json_error(
                409, "cancel or wait for the in-progress model load first",
                "model_load_in_progress");
        }
        engine.replace(nullptr);
        current_model_path.clear();
        pending_model_path.clear();
        model_state = ModelState::unloaded;
        load_stage = "unloaded";
        load_error.clear();
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("model.unload");
    root.object["loaded"] = JsonValue::make_bool(false);
    root.object["state"] = JsonValue::make_string("unloaded");
    return json_ok(std::move(root));
}

HttpResponse ApiServer::Impl::handle_model_cancel()
{
    if (!lifecycle_enabled) {
        return json_error(
            501,
            "model lifecycle is controlled by nexus-server startup in this "
            "build; use the owning-server constructor to enable cancellation",
            "not_implemented");
    }
    {
        std::lock_guard lock(model_mutex);
        if (model_state != ModelState::loading) {
            return json_error(409, "no model load is in progress",
                              "model_load_not_active");
        }
        load_cancel.store(true);
        load_stage = "cancelling";
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("model.load.cancel");
    root.object["state"] = JsonValue::make_string("cancelling");
    root.object["note"] = JsonValue::make_string(
        "cooperative cancellation is checked at load phase boundaries");
    HttpResponse response = json_ok(std::move(root));
    response.status = 202;
    return response;
}

std::filesystem::path ApiServer::Impl::models_directory() const
{
    return settings.models_dir.empty()
               ? gui_data_directory() / "models"
               : nexus::runtime::path_from_utf8(settings.models_dir);
}

std::filesystem::path ApiServer::Impl::preferences_path() const
{
    return settings.preferences_file.empty()
               ? nexus::shared::preferences_file_path()
               : nexus::runtime::path_from_utf8(settings.preferences_file);
}

void ApiServer::Impl::remember_last_model(const std::string& path)
{
    try {
        const std::filesystem::path file = preferences_path();
        nexus::shared::Preferences preferences =
            nexus::shared::load_preferences_from(file);
        if (preferences.last_model == path) {
            return;
        }
        preferences.last_model = path;
        std::string error;
        if (!nexus::shared::save_preferences_to(file, preferences, error)) {
            std::cerr << "warning: could not remember last model: " << error
                      << '\n';
        }
    } catch (const std::exception& exception) {
        std::cerr << "warning: could not remember last model: "
                  << exception.what() << '\n';
    }
}

HttpResponse ApiServer::Impl::handle_catalog_download(
    const HttpRequest& request, const std::string& catalog_id,
    bool cancel_action)
{
    const nexus::shared::CatalogModel* model = nullptr;
    for (const nexus::shared::CatalogModel& entry :
         nexus::shared::builtin_catalog()) {
        if (entry.id == catalog_id) {
            model = &entry;
            break;
        }
    }
    if (model == nullptr) {
        return json_error(404, "catalog model not found: " + catalog_id);
    }
    if (cancel_action || request.method == "DELETE") {
        if (!downloader->cancel(catalog_id)) {
            return json_error(
                409,
                "no catalog download is in progress for " + catalog_id,
                "download_not_active");
        }
        JsonValue root = download_status_json(downloader->status(*model));
        root.object["cancelling"] = JsonValue::make_bool(true);
        HttpResponse response = json_ok(std::move(root));
        response.status = 202;
        return response;
    }
    if (request.method == "GET") {
        return json_ok(download_status_json(downloader->status(*model)));
    }
    // POST: start (or report already-installed / busy / unsupported).
    const CatalogDownloader::StartResult result = downloader->start(*model);
    if (!result.error.empty() && result.http_status >= 400) {
        return json_error(result.http_status, result.error,
                          result.http_status == 409
                              ? "download_in_progress"
                              : result.http_status == 501
                                    ? "not_implemented"
                                    : "download_error");
    }
    HttpResponse response =
        json_ok(download_status_json(result.status));
    response.status = result.http_status;
    return response;
}

// POST /v1/update/apply: download the official latest-release
// installer, verify its SHA-256 against the release checksums.txt,
// and launch it as a silent in-place update. No request input is
// honoured (the origin and file names are fixed in app_update), so
// there is nothing for a caller to redirect. Refused while a
// generation or catalog download is running, since the installer
// stops this server; the GUI asks the user to confirm the restart.
HttpResponse ApiServer::Impl::handle_update_apply()
{
    if (generation_queue.active() > 0) {
        return json_error(
            409,
            "a generation is in progress; wait for it to finish "
            "before updating",
            "update_busy");
    }
    for (const auto& [id, download] : downloader->snapshot()) {
        (void)id;
        if (download.state == DownloadState::downloading ||
            download.state == DownloadState::verifying) {
            return json_error(
                409,
                "a catalog download is in progress; wait for it to "
                "finish before updating",
                "update_busy");
        }
    }
    const AppUpdater::StartResult result = updater->start();
    if (!result.error.empty() && result.http_status >= 400) {
        return json_error(result.http_status, result.error,
                          result.http_status == 409
                              ? "update_in_progress"
                              : result.http_status == 501
                                    ? "not_implemented"
                                    : "update_error");
    }
    HttpResponse response = json_ok(update_status_json(result.status));
    response.status = result.http_status;
    return response;
}

// GET /v1/update/check: latest-release metadata only, no download.
// Used by the tray menu; blocks this worker on the GitHub request.
HttpResponse ApiServer::Impl::handle_update_check()
{
    const AppUpdater::CheckResult result = updater->check_latest();
    if (!result.ok) {
        const bool busy =
            result.error.find("already in progress") != std::string::npos;
        return json_error(busy ? 409 : 502, result.error,
                          busy ? "update_in_progress" : "update_error");
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("app.update.check");
    root.object["current_version"] = JsonValue::make_string(
        std::string(nexus::runtime::kVersionString));
    root.object["latest_version"] =
        JsonValue::make_string(result.latest_version);
    root.object["update_available"] =
        JsonValue::make_bool(result.update_available);
    root.object["supported"] = JsonValue::make_bool(updater->supported());
    return json_ok(std::move(root));
}


// ------------------------------------------------------------------
// v2 APIs: LAN access, usage statistics, backups, MCP management, and
// per-model settings. Settings persist in preferences.ini through
// server_settings; statistics in usage-stats.json; backups under
// <data dir>/backups. All routes sit behind the same authorization as
// the rest of /v1 (see authorized()).
// ------------------------------------------------------------------

void ApiServer::Impl::init_v2()
{
    server_settings = load_server_settings(preferences_path());
    usage_stats = std::make_unique<UsageStats>(data_directory() /
                                               "usage-stats.json");
}

std::filesystem::path ApiServer::Impl::data_directory() const
{
    return settings.data_dir.empty()
               ? preferences_path().parent_path()
               : nexus::runtime::path_from_utf8(settings.data_dir);
}

std::filesystem::path ApiServer::Impl::conversations_directory() const
{
    return settings.conversations_dir.empty()
               ? gui_data_directory() / "conversations"
               : nexus::runtime::path_from_utf8(settings.conversations_dir);
}

bool ApiServer::Impl::save_server_settings_locked(std::string& error)
{
    // Caller holds settings_mutex.
    return save_server_settings(preferences_path(), server_settings, error);
}

JsonValue ApiServer::Impl::lan_status_json(const HttpRequest& request)
{
    ServerSettings snapshot;
    {
        std::lock_guard lock(settings_mutex);
        snapshot = server_settings;
    }
    const bool bound_lan = !is_loopback_host(settings.host);
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("lan.settings");
    root.object["enabled"] = JsonValue::make_bool(snapshot.lan_enabled);
    // Whether the current listener actually accepts LAN connections.
    // Toggling `enabled` takes effect on the next server start.
    root.object["active"] = JsonValue::make_bool(bound_lan);
    root.object["restart_required"] =
        JsonValue::make_bool(snapshot.lan_enabled != bound_lan);
    root.object["bind_host"] = JsonValue::make_string(settings.host);
    root.object["port"] = JsonValue::make_number(
        static_cast<double>(bound_port != 0 ? bound_port : settings.port));
    JsonValue addresses = JsonValue::make_array();
    for (const std::string& address : enumerate_lan_addresses()) {
        addresses.array.push_back(JsonValue::make_string(address));
    }
    root.object["addresses"] = std::move(addresses);
    root.object["api_key_required"] = JsonValue::make_bool(
        snapshot.lan_enabled && !snapshot.lan_api_key.empty());
    // The key itself is only disclosed to loopback callers (the local
    // GUI); a LAN client that already authenticated does not need it,
    // and one that has not cannot reach this route.
    if (is_loopback_address(request.remote_address) &&
        !snapshot.lan_api_key.empty()) {
        root.object["api_key"] =
            JsonValue::make_string(snapshot.lan_api_key);
    }
    return root;
}

HttpResponse ApiServer::Impl::handle_lan(const HttpRequest& request)
{
    if (request.method == "GET") {
        return json_ok(lan_status_json(request));
    }
    std::string parse_error;
    const JsonValue body = JsonValue::parse(request.body, parse_error, 64);
    if (!parse_error.empty() || !body.is_object()) {
        return json_error(400, "request body must be a JSON object");
    }
    const JsonValue* enabled = body.find("enabled");
    if (enabled == nullptr || !enabled->is_bool()) {
        return json_error(400, "enabled must be a boolean");
    }
    const bool regenerate =
        body.find("regenerate_key") != nullptr &&
        body.find("regenerate_key")->as_bool(false);
    {
        std::lock_guard lock(settings_mutex);
        server_settings.lan_enabled = enabled->boolean;
        if (enabled->boolean &&
            (server_settings.lan_api_key.empty() || regenerate)) {
            server_settings.lan_api_key = generate_api_key();
        }
        std::string error;
        if (!save_server_settings_locked(error)) {
            return json_error(500, error);
        }
    }
    JsonValue root = lan_status_json(request);
    root.object["note"] = JsonValue::make_string(
        "LAN binding changes take effect after restarting NEXUS; "
        "non-loopback clients must send Authorization: Bearer <api_key>");
    return json_ok(std::move(root));
}

HttpResponse ApiServer::Impl::handle_backup_create()
{
    std::lock_guard backup_lock(backup_mutex);
    const BackupResult result =
        create_backup(data_directory(), conversations_directory(),
                      settings.session_dir.empty()
                          ? std::filesystem::path{}
                          : nexus::runtime::path_from_utf8(
                                settings.session_dir));
    if (!result.ok) {
        return json_error(500, result.error, "backup_error");
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("backup");
    root.object["name"] = JsonValue::make_string(result.info.name);
    root.object["created"] = JsonValue::make_string(result.info.created);
    root.object["size_bytes"] = JsonValue::make_number(
        static_cast<double>(result.info.size_bytes));
    root.object["file_count"] = JsonValue::make_number(
        static_cast<double>(result.info.file_count));
    root.object["pruned"] =
        JsonValue::make_number(static_cast<double>(result.pruned));
    root.object["directory"] = JsonValue::make_string(
        nexus::runtime::path_to_utf8(backups_directory(data_directory())));
    return json_ok(std::move(root));
}

JsonValue ApiServer::Impl::backup_list_json()
{
    double interval = 0.0;
    {
        std::lock_guard lock(settings_mutex);
        interval = server_settings.backup_interval_hours;
    }
    JsonValue backups = JsonValue::make_array();
    for (const BackupInfo& info : list_backups(data_directory())) {
        JsonValue item = JsonValue::make_object();
        item.object["name"] = JsonValue::make_string(info.name);
        item.object["created"] = JsonValue::make_string(info.created);
        item.object["size_bytes"] =
            JsonValue::make_number(static_cast<double>(info.size_bytes));
        item.object["file_count"] =
            JsonValue::make_number(static_cast<double>(info.file_count));
        backups.array.push_back(std::move(item));
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("backup.list");
    root.object["backups"] = std::move(backups);
    root.object["interval_hours"] = JsonValue::make_number(interval);
    root.object["max_generations"] =
        JsonValue::make_number(static_cast<double>(kBackupMaxGenerations));
    root.object["directory"] = JsonValue::make_string(
        nexus::runtime::path_to_utf8(backups_directory(data_directory())));
    return root;
}

HttpResponse ApiServer::Impl::handle_backup_config(
    const HttpRequest& request)
{
    std::string parse_error;
    const JsonValue body = JsonValue::parse(request.body, parse_error, 64);
    if (!parse_error.empty() || !body.is_object()) {
        return json_error(400, "request body must be a JSON object");
    }
    const JsonValue* interval = body.find("interval_hours");
    if (interval == nullptr || !interval->is_number() ||
        interval->number < 0.0 || interval->number > 24.0 * 365.0) {
        return json_error(
            400, "interval_hours must be a number between 0 and 8760 "
                 "(0 disables automatic backups)");
    }
    {
        std::lock_guard lock(settings_mutex);
        server_settings.backup_interval_hours = interval->number;
        std::string error;
        if (!save_server_settings_locked(error)) {
            return json_error(500, error);
        }
    }
    return json_ok(backup_list_json());
}

JsonValue ApiServer::Impl::mcp_status_json()
{
    ServerSettings snapshot;
    {
        std::lock_guard lock(settings_mutex);
        snapshot = server_settings;
    }
    // Mirrors mcp/nexus_mcp.py: read-only tools by default, nexus_chat
    // only when allow_chat is on. The stdio server reads the same
    // preferences.ini keys when an MCP client launches it.
    struct ToolInfo {
        const char* name;
        const char* description;
        bool chat;
    };
    constexpr ToolInfo kTools[] = {
        {"nexus_health", "Read NEXUS API health. Read-only.", false},
        {"nexus_models", "List the model loaded by the local NEXUS server.",
         false},
        {"nexus_model_status",
         "Read loaded/loading state for one NEXUS model.", false},
        {"nexus_stats", "Read generation usage statistics. Read-only.",
         false},
        {"nexus_chat",
         "Send one user prompt to the loaded local NEXUS model.", true},
    };
    JsonValue tools = JsonValue::make_array();
    for (const ToolInfo& tool : kTools) {
        JsonValue item = JsonValue::make_object();
        item.object["name"] = JsonValue::make_string(tool.name);
        item.object["description"] =
            JsonValue::make_string(tool.description);
        item.object["allowed"] = JsonValue::make_bool(
            snapshot.mcp_enabled && (!tool.chat || snapshot.mcp_allow_chat));
        tools.array.push_back(std::move(item));
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("mcp.status");
    root.object["enabled"] = JsonValue::make_bool(snapshot.mcp_enabled);
    root.object["allow_chat"] =
        JsonValue::make_bool(snapshot.mcp_allow_chat);
    root.object["transport"] = JsonValue::make_string("stdio");
    root.object["tools"] = std::move(tools);
    root.object["config_path"] = JsonValue::make_string(
        nexus::runtime::path_to_utf8(preferences_path()));
    root.object["note"] = JsonValue::make_string(
        "Changes apply the next time an MCP client launches "
        "mcp/nexus_mcp.py; NEXUS_MCP_ALLOW_TOOLS still overrides the "
        "tool allowlist when set.");
    return root;
}

HttpResponse ApiServer::Impl::handle_mcp_config(const HttpRequest& request)
{
    std::string parse_error;
    const JsonValue body = JsonValue::parse(request.body, parse_error, 64);
    if (!parse_error.empty() || !body.is_object()) {
        return json_error(400, "request body must be a JSON object");
    }
    const JsonValue* enabled = body.find("enabled");
    const JsonValue* allow_chat = body.find("allow_chat");
    if (enabled == nullptr && allow_chat == nullptr) {
        return json_error(400, "enabled and/or allow_chat is required");
    }
    if ((enabled != nullptr && !enabled->is_bool()) ||
        (allow_chat != nullptr && !allow_chat->is_bool())) {
        return json_error(400, "enabled and allow_chat must be booleans");
    }
    {
        std::lock_guard lock(settings_mutex);
        if (enabled != nullptr) {
            server_settings.mcp_enabled = enabled->boolean;
        }
        if (allow_chat != nullptr) {
            server_settings.mcp_allow_chat = allow_chat->boolean;
        }
        std::string error;
        if (!save_server_settings_locked(error)) {
            return json_error(500, error);
        }
    }
    return json_ok(mcp_status_json());
}

HttpResponse ApiServer::Impl::handle_model_settings(
    const HttpRequest& request)
{
    if (request.method == "GET") {
        JsonValue models = JsonValue::make_array();
        for (const auto& [model, context] :
             load_model_contexts(preferences_path())) {
            JsonValue item = JsonValue::make_object();
            item.object["model"] = JsonValue::make_string(model);
            item.object["context_length"] =
                JsonValue::make_number(context);
            models.array.push_back(std::move(item));
        }
        JsonValue root = JsonValue::make_object();
        root.object["object"] = JsonValue::make_string("model.settings");
        root.object["models"] = std::move(models);
        return json_ok(std::move(root));
    }
    std::string parse_error;
    const JsonValue body = JsonValue::parse(request.body, parse_error, 64);
    if (!parse_error.empty() || !body.is_object()) {
        return json_error(400, "request body must be a JSON object");
    }
    const JsonValue* model = body.find("model");
    if (model == nullptr || !model->is_string() || model->string.empty() ||
        model->string.size() > 512 ||
        model->string.find('/') != std::string::npos ||
        model->string.find('\\') != std::string::npos) {
        return json_error(400, "model must be a model file name");
    }
    const JsonValue* context = body.find("context_length");
    std::uint32_t context_length = 0;
    if (context != nullptr && !context->is_null()) {
        if (!context->is_number()) {
            return json_error(400, "context_length must be a number");
        }
        const std::int64_t value = context->as_int(-1);
        if (value != 0 && (value < 512 || value > 262144)) {
            return json_error(
                400, "context_length must be 0 (clear) or 512..262144");
        }
        context_length = static_cast<std::uint32_t>(value);
    }
    std::string error;
    if (!save_model_context(preferences_path(), model->string,
                            context_length, error)) {
        return json_error(500, error);
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("model.settings");
    root.object["model"] = JsonValue::make_string(model->string);
    root.object["context_length"] = JsonValue::make_number(context_length);
    root.object["note"] = JsonValue::make_string(
        "Applied the next time this model is loaded.");
    return json_ok(std::move(root));
}

void ApiServer::Impl::record_usage(
    const nexus::runtime::GenerationResult& result)
{
    if (!usage_stats) {
        return;
    }
    double active_seconds = result.stats.total_ms / 1000.0;
    if (!(active_seconds > 0.0)) {
        active_seconds =
            (result.stats.prefill_ms + result.stats.decode_ms) / 1000.0;
    }
    usage_stats->record(model_id(), result.stats.prompt_tokens,
                        result.stats.generated_tokens,
                        result.stats.reasoning_tokens, active_seconds);
}

void ApiServer::Impl::start_backup_thread()
{
    if (backup_thread_started) {
        return;
    }
    backup_stop.store(false);
    backup_thread = std::thread([this]() { backup_loop(); });
    backup_thread_started = true;
}

void ApiServer::Impl::stop_backup_thread()
{
    if (!backup_thread_started) {
        return;
    }
    backup_stop.store(true);
    if (backup_thread.joinable()) {
        backup_thread.join();
    }
    backup_thread_started = false;
}

void ApiServer::Impl::backup_loop()
{
    // First check after a minute so startup is never slowed by a
    // backup; then check every minute against the configured interval.
    auto last_backup = std::chrono::system_clock::time_point{};
    {
        const std::vector<BackupInfo> existing =
            list_backups(data_directory());
        if (!existing.empty()) {
            std::error_code ec;
            const auto written = std::filesystem::last_write_time(
                backups_directory(data_directory()) /
                    nexus::runtime::path_from_utf8(existing.front().name),
                ec);
            if (!ec) {
                last_backup =
                    std::chrono::time_point_cast<
                        std::chrono::system_clock::duration>(
                        written -
                        std::filesystem::file_time_type::clock::now() +
                        std::chrono::system_clock::now());
            }
        }
    }
    for (int waited = 0; !backup_stop.load(); ++waited) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        if (waited < 59) {
            continue;
        }
        waited = 0;
        double interval_hours = 0.0;
        {
            std::lock_guard lock(settings_mutex);
            interval_hours = server_settings.backup_interval_hours;
        }
        if (interval_hours <= 0.0) {
            continue;
        }
        const auto now = std::chrono::system_clock::now();
        const double elapsed_hours =
            std::chrono::duration<double>(now - last_backup).count() /
            3600.0;
        if (last_backup != std::chrono::system_clock::time_point{} &&
            elapsed_hours < interval_hours) {
            continue;
        }
        std::lock_guard backup_lock(backup_mutex);
        const BackupResult result = create_backup(
            data_directory(), conversations_directory(),
            settings.session_dir.empty()
                ? std::filesystem::path{}
                : nexus::runtime::path_from_utf8(settings.session_dir));
        if (result.ok) {
            last_backup = now;
            std::cout << "Automatic backup created: " << result.info.name
                      << '\n';
        } else {
            std::cerr << "warning: automatic backup failed: "
                      << result.error << '\n';
            // Retry at the next interval instead of every minute.
            last_backup = now;
        }
    }
}


namespace {

// Extracts plain text from an OpenAI message `content` value: a string,
// null/missing (empty text), or an array of content parts. Text parts
// ("text" / "input_text" / "output_text") are concatenated; image and
// other part types are a clear 400 instead of being silently dropped,
// since this Runtime is text-only.
bool message_text(const JsonValue* content, std::string& text,
                  std::string& error)
{
    text.clear();
    if (content == nullptr || content->is_null()) {
        return true;
    }
    if (content->is_string()) {
        text = content->string;
        return true;
    }
    if (!content->is_array()) {
        error = "message content must be a string or an array of "
                "content parts";
        return false;
    }
    for (const JsonValue& part : content->array) {
        if (!part.is_object()) {
            error = "content parts must be objects";
            return false;
        }
        const JsonValue* type = part.find("type");
        if (type == nullptr || !type->is_string()) {
            error = "content parts require a type";
            return false;
        }
        if (type->string == "text" || type->string == "input_text" ||
            type->string == "output_text") {
            const JsonValue* value = part.find("text");
            if (value == nullptr || !value->is_string()) {
                error = "text content parts require a text string";
                return false;
            }
            text += value->string;
        } else if (type->string == "refusal") {
            const JsonValue* value = part.find("refusal");
            if (value != nullptr && value->is_string()) {
                text += value->string;
            }
        } else {
            error = "unsupported content part type: " + type->string +
                    " (this model is text-only)";
            return false;
        }
    }
    return true;
}

} // namespace

// Parses reasoning_effort / max_reasoning_tokens into the generation
// config. Unknown values are a 400 so clients notice typos instead of
// silently getting the default budget.
bool parse_reasoning_fields(const JsonValue& body,
                            nexus::runtime::GenerationConfig& config,
                            HttpResponse& error)
{
    if (const JsonValue* value = body.find("reasoning_effort");
        value != nullptr && !value->is_null()) {
        if (!value->is_string()) {
            error = json_error(400, "reasoning_effort must be a string");
            return false;
        }
        const std::string effort = lower_ascii(value->string);
        if (effort == "auto" || effort == "automatic") {
            config.reasoning_effort =
                nexus::runtime::ReasoningEffort::automatic;
        } else if (effort == "none") {
            config.reasoning_effort = nexus::runtime::ReasoningEffort::none;
        } else if (effort == "low" || effort == "minimal") {
            config.reasoning_effort = nexus::runtime::ReasoningEffort::low;
        } else if (effort == "medium") {
            config.reasoning_effort = nexus::runtime::ReasoningEffort::medium;
        } else if (effort == "high") {
            config.reasoning_effort = nexus::runtime::ReasoningEffort::high;
        } else {
            error = json_error(
                400,
                "reasoning_effort must be one of "
                "auto/none/low/medium/high");
            return false;
        }
    }
    if (const JsonValue* value = body.find("max_reasoning_tokens");
        value != nullptr && !value->is_null()) {
        if (!value->is_number()) {
            error = json_error(400, "max_reasoning_tokens must be a number");
            return false;
        }
        const std::int64_t cap = value->as_int(-1);
        if (cap < -1 || cap > 32768) {
            error = json_error(
                400, "max_reasoning_tokens must be -1 or 0..32768");
            return false;
        }
        config.max_reasoning_tokens = cap;
    }
    return true;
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
    // Streaming with tools is supported: the generation is buffered and
    // emitted as OpenAI tool_calls deltas once it completes (see
    // handle_streaming), because a tool call can only be validated as a
    // whole. `n` other than 1 is rejected instead of silently ignored.
    if (const JsonValue* n = body.find("n");
        n != nullptr && !n->is_null()) {
        if (!n->is_number() || n->as_int(1) != 1) {
            error = json_error(400, "only n=1 is supported");
            return false;
        }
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
            if (role->string == "system" || role->string == "developer") {
                // `developer` is the newer OpenAI name for the system
                // role; local chat templates only have system.
                std::string text;
                std::string content_error;
                if (!message_text(content, text, content_error)) {
                    error = json_error(400, content_error);
                    return false;
                }
                if (!system_prompt.empty() && !text.empty()) {
                    system_prompt += "\n\n";
                }
                system_prompt += text;
                continue;
            }
            if (role->string == "user") {
                std::string text;
                std::string content_error;
                if (!message_text(content, text, content_error)) {
                    error = json_error(400, content_error);
                    return false;
                }
                if (text.empty()) {
                    error = json_error(
                        400, "user message content must be non-empty");
                    return false;
                }
                turns.push_back({nexus::runtime::ChatRole::user,
                                 std::move(text)});
                has_user_or_tool = true;
                continue;
            }
            if (role->string == "assistant") {
                std::string text;
                std::string content_error;
                if (!message_text(content, text, content_error)) {
                    error = json_error(400, content_error);
                    return false;
                }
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
                if (tool_calls == nullptr) {
                    // Legacy assistant function_call history entry.
                    if (const JsonValue* function_call =
                            message.find("function_call");
                        function_call != nullptr &&
                        function_call->is_object()) {
                        const JsonValue* name =
                            function_call->find("name");
                        if (name != nullptr && name->is_string() &&
                            !name->string.empty()) {
                            JsonValue item = JsonValue::make_object();
                            item.object["name"] =
                                JsonValue::make_string(name->string);
                            if (const JsonValue* arguments =
                                    function_call->find("arguments");
                                arguments != nullptr) {
                                item.object["arguments"] = *arguments;
                            }
                            JsonValue envelope = JsonValue::make_object();
                            JsonValue calls = JsonValue::make_array();
                            calls.array.push_back(std::move(item));
                            envelope.object["tool_calls"] =
                                std::move(calls);
                            if (!text.empty()) {
                                text += "\n";
                            }
                            text += envelope.dump();
                        }
                    }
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
            if (role->string == "tool" || role->string == "function") {
                const JsonValue* call_id = message.find("tool_call_id");
                std::string text;
                std::string content_error;
                if (!message_text(content, text, content_error)) {
                    error = json_error(400, content_error);
                    return false;
                }
                // Legacy `function` messages carry `name` instead of
                // `tool_call_id`; accept either identifier.
                const JsonValue* name_value = message.find("name");
                const bool has_id = call_id != nullptr &&
                                    call_id->is_string() &&
                                    !call_id->string.empty();
                const bool has_name = name_value != nullptr &&
                                      name_value->is_string() &&
                                      !name_value->string.empty();
                if (!has_id && !has_name) {
                    error = json_error(
                        400,
                        "tool messages require tool_call_id (or name for "
                        "legacy function messages)");
                    return false;
                }
                std::string marker = "Tool result";
                if (has_name) {
                    marker += " from " + name_value->string;
                }
                if (has_id) {
                    marker += " (call_id=" + call_id->string + ")";
                }
                marker += ":\n" + text;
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
        if (tools.enabled) {
            for (auto turn = formatted.rbegin(); turn != formatted.rend();
                 ++turn) {
                if (turn->role == nexus::runtime::ChatRole::user) {
                    turn->content += "\n\n" +
                                     build_tool_reminder(tools);
                    break;
                }
            }
        }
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

    // max_completion_tokens is the current OpenAI name; max_tokens is
    // the legacy alias. Prefer the current name when both are sent.
    const JsonValue* max_tokens = body.find("max_completion_tokens");
    if (max_tokens == nullptr || max_tokens->is_null()) {
        max_tokens = body.find("max_tokens");
    }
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
    // Defaults match the engine/GUI defaults (top_p 0.95, top_k 40).
    // The previous server defaults (top_p 1.0, top_k 0 = unfiltered)
    // made API clients that omit sampling fields sample from the full
    // distribution, which noticeably degrades 7B-class output.
    const JsonValue* top_p = body.find("top_p");
    if (top_p != nullptr) {
        config.sampling.top_p = static_cast<float>(top_p->as_number(0.95));
    } else {
        config.sampling.top_p = 0.95F;
    }
    const JsonValue* top_k = body.find("top_k");
    if (top_k != nullptr) {
        config.sampling.top_k = static_cast<std::int32_t>(top_k->as_int(40));
    } else {
        config.sampling.top_k = 40;
    }
    // Mild repetition penalty by default: small models otherwise loop
    // or restate the system prompt. Clients can opt out with 1.0.
    const JsonValue* repetition_penalty = body.find("repetition_penalty");
    if (repetition_penalty != nullptr) {
        config.sampling.repetition_penalty =
            static_cast<float>(repetition_penalty->as_number(1.1));
    } else {
        config.sampling.repetition_penalty = 1.1F;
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
    if (!parse_reasoning_fields(body, config, error)) {
        return false;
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
    if (!settings.session_dir.empty() && !session_store_ready) {
        return json_error(
            503,
            session_store_error.empty()
                ? "session store is unavailable"
                : session_store_error,
            "session_store_unavailable");
    }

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
        root.object["persistence"] = JsonValue::make_string(
            settings.session_dir.empty() ? "memory" : "file");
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

    const auto persistence_failure = [](std::string message) {
        const bool limit =
            message.rfind("session exceeds", 0) == 0;
        return json_error(limit ? 507 : 500, std::move(message),
                          limit ? "session_limit_error"
                                : "session_persistence_error");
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
            session->id = make_session_id();
            session->model = model;
            session->system_prompt = system_prompt;
            session->created = std::time(nullptr);
            session->context_max = engine.info().context_length;
            {
                std::lock_guard lock(sessions_mutex);
                if (sessions.size() >= settings.session_max_count) {
                    return json_error(
                        507, "session count limit reached; delete an existing "
                             "session or raise --session-max-count",
                        "session_limit_error");
                }
                sessions[session->id] = session;
            }
            std::lock_guard session_guard(session->mutex);
            std::string persist_error;
            if (!persist_session(*session, persist_error)) {
                {
                    std::lock_guard lock(sessions_mutex);
                    sessions.erase(session->id);
                }
                delete_session_file(session->id);
                return persistence_failure(std::move(persist_error));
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
        delete_session_file(id);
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
            if (session->messages.size() >= settings.session_max_messages) {
                return json_error(
                    507, "session message limit reached; start a new session "
                         "or raise --session-max-messages",
                    "session_limit_error");
            }
            session->messages.push_back(
                {role->string, content->string});
        }
        std::string persist_error;
        if (!persist_session(*session, persist_error)) {
            return persistence_failure(std::move(persist_error));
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
        if (session->model != model_id()) {
            return json_error(
                409,
                "session belongs to a different model; start a new session "
                "after switching models",
                "session_model_mismatch");
        }
        std::vector<shared::ContextMessage> history;
        for (const auto& message : session->messages) {
            history.push_back({message.role, message.content});
        }
        const auto count_tokens = [&](std::string_view text) {
            try {
                return static_cast<std::uint32_t>(
                    engine.encode(text, nexus::runtime::EncodeOptions{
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
                engine.encode(framed, nexus::runtime::EncodeOptions{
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
        if (session->messages.size() + 2 >
            settings.session_max_messages) {
            return json_error(
                507, "session message limit reached; start a new session or "
                     "raise --session-max-messages",
                "session_limit_error");
        }
        nexus::runtime::GenerationConfig config;
        config.max_new_tokens = max_tokens;
        HttpResponse reasoning_error;
        if (!parse_reasoning_fields(body, config, reasoning_error)) {
            return reasoning_error;
        }
        nexus::runtime::GenerationResult result;
        const auto admission = acquire_generation();
        if (admission != GenerationAdmission::acquired) {
            return generation_busy_error(admission);
        }
        GenerationLease generation_lease{this};
        if (!engine.loaded()) {
            return json_error(
                503, "no model is loaded; load a model before using this endpoint",
                "model_not_loaded");
        }
        try {
            result = engine.generate(framed, config);
        } catch (const nexus::runtime::Error& exception) {
            return json_error(400, exception.what());
        } catch (const std::exception& exception) {
            return json_error(500, exception.what());
        }
        record_usage(result);
        session->messages.push_back({"user", prompt});
        session->messages.push_back({"assistant", result.text});
        session->context_used =
            framed_tokens + result.stats.generated_tokens;
        session->context_max = context;
        session->last_action = std::string(shared::to_string(plan.action));
        session->last_removed_messages = plan.removed_messages;
        std::string persist_error;
        if (!persist_session(*session, persist_error)) {
            return persistence_failure(std::move(persist_error));
        }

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
        if (!result.reasoning_text.empty()) {
            message.object["reasoning_content"] =
                JsonValue::make_string(result.reasoning_text);
        }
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
        if (result.stats.reasoning_tokens > 0) {
            JsonValue details = JsonValue::make_object();
            details.object["reasoning_tokens"] =
                JsonValue::make_number(result.stats.reasoning_tokens);
            usage.object["completion_tokens_details"] = std::move(details);
        }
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
        root.object["model_loaded"] = JsonValue::make_bool(engine.loaded());
        return json_ok(std::move(root));
    }
    // Static Web GUI (GET / and /gui/*). Served without API-key auth so the
    // page itself can load; the GUI sends the key on API calls. All API
    // routes below keep their existing authentication.
    if (request.method == "GET" && !settings.gui_dir.empty()) {
        HttpResponse gui_response;
        if (gui_static_response(settings.gui_dir, request.path,
                                gui_response)) {
            return gui_response;
        }
    }
    if (!authorized(request)) {
        return json_error(401, "missing or invalid API key");
    }
    if (request.path == "/metrics" && request.method == "GET") {
        std::ostringstream metrics;
        metrics << "# HELP nexus_http_requests_total HTTP requests accepted\n"
                << "# TYPE nexus_http_requests_total counter\n"
                << "nexus_http_requests_total "
                << http_requests_total.load() << "\n"
                << "# HELP nexus_http_errors_total HTTP responses with status "
                   ">= 500\n"
                << "# TYPE nexus_http_errors_total counter\n"
                << "nexus_http_errors_total "
                << http_errors_total.load() << "\n"
                << "# HELP nexus_http_request_duration_milliseconds_total "
                   "Cumulative request handling time\n"
                << "# TYPE nexus_http_request_duration_milliseconds_total "
                   "counter\n"
                << "nexus_http_request_duration_milliseconds_total "
                << std::fixed << std::setprecision(3)
                << (http_duration_us_total.load() / 1000.0) << "\n"
                << std::defaultfloat;
        {
            const std::size_t generation_active = generation_queue.active();
            const std::size_t generation_waiters = generation_queue.waiters();
            const std::size_t generation_rejected =
                generation_queue.rejected();
            const std::size_t generation_timeouts =
                generation_queue.timeouts();
            const std::size_t generation_disconnected =
                generation_queue.disconnected();
            const std::size_t generation_completed =
                generation_queue.completed();
            metrics << "# HELP nexus_generation_active Active generation slots\n"
                    << "# TYPE nexus_generation_active gauge\n"
                    << "nexus_generation_active " << generation_active << "\n"
                    << "# HELP nexus_generation_waiters Waiting generation requests\n"
                    << "# TYPE nexus_generation_waiters gauge\n"
                    << "nexus_generation_waiters " << generation_waiters << "\n"
                    << "# HELP nexus_generation_rejected_total Requests rejected by admission\n"
                    << "# TYPE nexus_generation_rejected_total counter\n"
                    << "nexus_generation_rejected_total " << generation_rejected << "\n"
                    << "# HELP nexus_generation_timeouts_total Admission wait timeouts\n"
                    << "# TYPE nexus_generation_timeouts_total counter\n"
                    << "nexus_generation_timeouts_total " << generation_timeouts << "\n"
                    << "# HELP nexus_generation_disconnected_total Waiters whose client disconnected\n"
                    << "# TYPE nexus_generation_disconnected_total counter\n"
                    << "nexus_generation_disconnected_total "
                    << generation_disconnected << "\n"
                    << "# HELP nexus_generation_completed_total Completed generations\n"
                    << "# TYPE nexus_generation_completed_total counter\n"
                    << "nexus_generation_completed_total " << generation_completed << "\n"
                    << "# HELP nexus_generation_max_inflight Configured generation slots\n"
                    << "# TYPE nexus_generation_max_inflight gauge\n"
                    << "nexus_generation_max_inflight "
                    << generation_queue.max_inflight() << "\n"
                    << "# HELP nexus_generation_queue_capacity Configured waiter capacity\n"
                    << "# TYPE nexus_generation_queue_capacity gauge\n"
                    << "nexus_generation_queue_capacity "
                    << generation_queue.queue_capacity() << "\n";
        }
        const bool loaded = engine.loaded();
        metrics << "# HELP nexus_model_loaded Whether a model is loaded\n"
                << "# TYPE nexus_model_loaded gauge\n"
                << "nexus_model_loaded " << (loaded ? 1 : 0) << "\n";
        {
            std::lock_guard lock(model_mutex);
            metrics << "# HELP nexus_model_state Model lifecycle state "
                       "(0=unloaded,1=loaded,2=loading,3=error)\n"
                    << "# TYPE nexus_model_state gauge\n"
                    << "nexus_model_state "
                    << (model_state == ModelState::loaded ? 1 :
                        model_state == ModelState::loading ? 2 :
                        model_state == ModelState::error ? 3 : 0) << "\n";
        }
        {
            std::lock_guard lock(sessions_mutex);
            metrics << "# HELP nexus_sessions Number of in-memory sessions\n"
                    << "# TYPE nexus_sessions gauge\n"
                    << "nexus_sessions " << sessions.size() << "\n";
        }
        const auto memory = nexus::runtime::query_memory_info();
        metrics << "# HELP nexus_ram_total_bytes System RAM total\n"
                << "# TYPE nexus_ram_total_bytes gauge\n"
                << "nexus_ram_total_bytes " << memory.total_physical_bytes << "\n"
                << "# HELP nexus_ram_available_bytes System RAM available\n"
                << "# TYPE nexus_ram_available_bytes gauge\n"
                << "nexus_ram_available_bytes "
                << memory.available_physical_bytes << "\n";
        if (const auto gpu = nexus::runtime::query_preferred_vulkan_device();
            !gpu.name.empty()) {
            metrics << "# HELP nexus_gpu_vram_bytes Device-local VRAM\n"
                    << "# TYPE nexus_gpu_vram_bytes gauge\n"
                    << "nexus_gpu_vram_bytes " << gpu.device_local_memory_bytes
                    << "\n";
        }
        HttpResponse response;
        response.content_type = "text/plain; version=0.0.4; charset=utf-8";
        response.body = metrics.str();
        return response;
    }
    // GUI feature APIs. These do not need a loaded model, so they sit
    // before the generation gate.
    if (request.method == "GET" &&
        request.path == "/v1/saved-conversations") {
        const std::filesystem::path directory =
            settings.conversations_dir.empty()
                ? gui_data_directory() / "conversations"
                : nexus::runtime::path_from_utf8(settings.conversations_dir);
        return json_ok(saved_conversations_list(directory));
    }
    if (request.method == "DELETE" &&
        request.path == "/v1/saved-conversations") {
        const std::filesystem::path directory =
            settings.conversations_dir.empty()
                ? gui_data_directory() / "conversations"
                : nexus::runtime::path_from_utf8(settings.conversations_dir);
        return json_ok(saved_conversations_delete_all(directory));
    }
    if (request.method == "GET" &&
        request.path.rfind("/v1/saved-conversations/", 0) == 0) {
        const std::string file_name =
            request.path.substr(std::string("/v1/saved-conversations/").size());
        std::string decoded;
        if (!percent_decode(file_name, decoded)) {
            return json_error(400, "malformed saved conversation path");
        }
        const std::filesystem::path directory =
            settings.conversations_dir.empty()
                ? gui_data_directory() / "conversations"
                : nexus::runtime::path_from_utf8(settings.conversations_dir);
        JsonValue result;
        int status = 200;
        std::string error;
        if (!saved_conversation_read(directory, decoded, result, status,
                                      error)) {
            return json_error(status, error);
        }
        return json_ok(std::move(result));
    }
    if (request.method == "GET" && request.path == "/v1/catalog") {
        JsonValue root = catalog_list(models_directory());
        // Merge each entry's download state so a GUI reload during a
        // download still shows progress. Order matches builtin_catalog().
        JsonValue& data = root.object["data"];
        std::size_t index = 0;
        for (const nexus::shared::CatalogModel& model :
             nexus::shared::builtin_catalog()) {
            if (index < data.array.size()) {
                data.array[index].object["download"] =
                    download_status_json(downloader->status(model));
            }
            ++index;
        }
        return json_ok(std::move(root));
    }
    if (request.method == "GET" &&
        request.path == "/v1/installed-models") {
        return json_ok(installed_models_list(models_directory()));
    }
    if (request.path.rfind("/v1/catalog/", 0) == 0) {
        // /v1/catalog/{id}/download and .../download/cancel
        const std::string tail =
            request.path.substr(std::string("/v1/catalog/").size());
        const std::string cancel_suffix = "/download/cancel";
        const std::string suffix = "/download";
        bool cancel_action = false;
        std::string encoded_id;
        if (tail.size() > cancel_suffix.size() &&
            tail.compare(tail.size() - cancel_suffix.size(),
                         cancel_suffix.size(), cancel_suffix) == 0) {
            cancel_action = true;
            encoded_id = tail.substr(0, tail.size() - cancel_suffix.size());
        } else if (tail.size() > suffix.size() &&
                   tail.compare(tail.size() - suffix.size(), suffix.size(),
                                suffix) == 0) {
            encoded_id = tail.substr(0, tail.size() - suffix.size());
        }
        if (!encoded_id.empty() &&
            encoded_id.find('/') == std::string::npos) {
            std::string catalog_id;
            if (!percent_decode(encoded_id, catalog_id)) {
                return json_error(400, "malformed catalog path");
            }
            if (request.method == "GET" || request.method == "POST" ||
                request.method == "DELETE") {
                return handle_catalog_download(request, catalog_id,
                                               cancel_action);
            }
            return json_error(405, "method not allowed");
        }
        return json_error(404, "catalog route not found");
    }
    if (request.method == "GET" && request.path == "/v1/preferences") {
        return json_ok(preferences_get(
            settings.preferences_file.empty()
                ? std::filesystem::path{}
                : nexus::runtime::path_from_utf8(settings.preferences_file)));
    }
    if (request.method == "POST" && request.path == "/v1/preferences") {
        std::string parse_error;
        const JsonValue body = JsonValue::parse(request.body, parse_error, 64);
        if (!parse_error.empty()) {
            return json_error(400, "invalid JSON: " + parse_error);
        }
        JsonValue result;
        int status = 200;
        std::string error;
        if (!preferences_update(
                settings.preferences_file.empty()
                    ? std::filesystem::path{}
                    : nexus::runtime::path_from_utf8(
                          settings.preferences_file),
                body, result, status, error)) {
            return json_error(status, error);
        }
        return json_ok(std::move(result));
    }
    if (request.method == "POST" && request.path == "/v1/models/load") {
        return handle_model_load(request);
    }
    if (request.method == "POST" && request.path == "/v1/models/unload") {
        return handle_model_unload();
    }
    if (request.method == "POST" &&
        request.path == "/v1/models/load/cancel") {
        return handle_model_cancel();
    }
    // In-app update (behind the same API-key auth as every route
    // above). GET reports progress; POST starts the update.
    if (request.method == "GET" && request.path == "/v1/update/status") {
        JsonValue root = update_status_json(updater->status());
        root.object["supported"] =
            JsonValue::make_bool(updater->supported());
        return json_ok(std::move(root));
    }
    if (request.method == "POST" && request.path == "/v1/update/apply") {
        return handle_update_apply();
    }
    if (request.method == "GET" && request.path == "/v1/update/check") {
        return handle_update_check();
    }
    // v2 settings/statistics/backup/MCP APIs. None need a loaded model.
    if (request.path == "/v1/lan" &&
        (request.method == "GET" || request.method == "POST")) {
        return handle_lan(request);
    }
    if (request.method == "GET" && request.path == "/v1/stats") {
        return json_ok(usage_stats ? usage_stats->to_json()
                                   : JsonValue::make_object());
    }
    if (request.method == "POST" &&
        request.path == "/v1/backup/create") {
        return handle_backup_create();
    }
    if (request.method == "GET" && request.path == "/v1/backup/list") {
        return json_ok(backup_list_json());
    }
    if (request.method == "POST" &&
        request.path == "/v1/backup/config") {
        return handle_backup_config(request);
    }
    if (request.method == "GET" && request.path == "/v1/mcp/status") {
        return json_ok(mcp_status_json());
    }
    if (request.method == "POST" && request.path == "/v1/mcp/config") {
        return handle_mcp_config(request);
    }
    if (request.path == "/v1/model-settings" &&
        (request.method == "GET" || request.method == "POST")) {
        return handle_model_settings(request);
    }
    const bool generation_route =
        request.path == "/v1/completions" ||
        request.path == "/v1/chat/completions" ||
        request.path == "/v1/embeddings" ||
        request.path == "/v1/sessions" ||
        request.path.rfind("/v1/sessions/", 0) == 0;
    if (!engine.loaded() && generation_route) {
        return json_error(
            503,
            "no model is loaded; load a model before using this endpoint",
            "model_not_loaded");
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
        std::string current;
        std::string pending;
        ModelState state;
        {
            std::lock_guard lock(model_mutex);
            current = current_model_path;
            pending = pending_model_path;
            state = model_state;
        }
        if (engine.loaded() && !current.empty()) {
            JsonValue model = JsonValue::make_object();
            model.object["id"] = JsonValue::make_string(
                model_id_for_path(current));
            model.object["object"] = JsonValue::make_string("model");
            model.object["owned_by"] = JsonValue::make_string("nexus");
            model.object["status"] = JsonValue::make_string("loaded");
            data.array.push_back(std::move(model));
        } else if (!pending.empty() &&
                   (state == ModelState::loading ||
                    state == ModelState::error)) {
            JsonValue model = JsonValue::make_object();
            model.object["id"] = JsonValue::make_string(
                model_id_for_path(pending));
            model.object["object"] = JsonValue::make_string("model");
            model.object["owned_by"] = JsonValue::make_string("nexus");
            model.object["status"] = JsonValue::make_string(
                state == ModelState::loading ? "loading" : "error");
            data.array.push_back(std::move(model));
        }
        root.object["data"] = std::move(data);
        return json_ok(std::move(root));
    }
    if (request.method == "GET" &&
        request.path.rfind("/v1/models/", 0) == 0) {
        const std::string tail = request.path.substr(11);
        if (tail.size() > 7 &&
            tail.compare(tail.size() - 7, 7, "/status") == 0) {
            return handle_model_status(tail.substr(0, tail.size() - 7));
        }
        const std::string requested = tail;
        if (requested.empty() || requested != model_id()) {
            return json_error(404, "model not found");
        }
        if (!engine.loaded()) {
            return handle_model_status(requested);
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
    if (request.method == "GET" && request.path == "/v1/node") {
        JsonValue root = JsonValue::make_object();
        root.object["node_id"] =
            JsonValue::make_string("local-" + model_id());
        root.object["runtime_version"] =
            JsonValue::make_string(std::string(nexus::runtime::kVersionString));
        root.object["model_loaded"] = JsonValue::make_bool(engine.loaded());
        root.object["lifecycle_supported"] =
            JsonValue::make_bool(lifecycle_enabled);
        {
            std::lock_guard lock(model_mutex);
            root.object["model_state"] = JsonValue::make_string(
                model_state == ModelState::loaded
                    ? "loaded"
                    : model_state == ModelState::loading
                          ? "loading"
                          : model_state == ModelState::error ? "error"
                                                             : "unloaded");
            root.object["load_progress"] =
                JsonValue::make_string(load_stage);
            if (!load_error.empty()) {
                root.object["load_error"] =
                    JsonValue::make_string(load_error);
            }
        }
        if (engine.loaded()) {
            const auto info = engine.info();
            root.object["backend"] =
                JsonValue::make_string(info.backend_name);
            root.object["model"] = JsonValue::make_string(model_id());
            root.object["context_length"] =
                JsonValue::make_number(info.context_length);
            root.object["gpu_layers"] =
                JsonValue::make_number(info.gpu_layers);
            root.object["prefill_batch_size"] =
                JsonValue::make_number(info.prefill_batch_size);
            root.object["kv_cache_bytes"] = JsonValue::make_number(
                static_cast<double>(info.kv_cache_bytes));
            root.object["gpu_kv_paged"] =
                JsonValue::make_bool(info.gpu_kv_paged);
            root.object["gpu_kv_page_size"] =
                JsonValue::make_number(info.gpu_kv_page_size);
            root.object["gpu_kv_pages_allocated"] =
                JsonValue::make_number(info.gpu_kv_pages_allocated);
            root.object["gpu_kv_pages_used"] =
                JsonValue::make_number(info.gpu_kv_pages_used);
        }
        const auto memory = nexus::runtime::query_memory_info();
        root.object["ram_total_bytes"] =
            JsonValue::make_number(static_cast<double>(memory.total_physical_bytes));
        root.object["ram_available_bytes"] =
            JsonValue::make_number(static_cast<double>(memory.available_physical_bytes));
        root.object["api_worker_threads"] =
            JsonValue::make_number(static_cast<double>(settings.worker_threads));
        root.object["api_max_queue"] =
            JsonValue::make_number(static_cast<double>(settings.max_queue));
        {
            root.object["generation_active"] =
                JsonValue::make_number(
                    static_cast<double>(generation_queue.active()));
            root.object["generation_waiters"] =
                JsonValue::make_number(
                    static_cast<double>(generation_queue.waiters()));
            root.object["generation_queue_capacity"] =
                JsonValue::make_number(
                    static_cast<double>(generation_queue.queue_capacity()));
            root.object["generation_max_inflight"] =
                JsonValue::make_number(
                    static_cast<double>(generation_queue.max_inflight()));
            root.object["generation_rejected"] =
                JsonValue::make_number(
                    static_cast<double>(generation_queue.rejected()));
            root.object["generation_timeouts"] =
                JsonValue::make_number(
                    static_cast<double>(generation_queue.timeouts()));
            root.object["generation_disconnected"] =
                JsonValue::make_number(
                    static_cast<double>(generation_queue.disconnected()));
            root.object["generation_completed"] =
                JsonValue::make_number(
                    static_cast<double>(generation_queue.completed()));
        }
        root.object["api_rate_limit_per_second"] =
            JsonValue::make_number(
                static_cast<double>(settings.max_requests_per_second));
        root.object["api_request_timeout_ms"] =
            JsonValue::make_number(
                static_cast<double>(settings.request_timeout_ms));
        root.object["session_persistence"] = JsonValue::make_string(
            settings.session_dir.empty() ? "memory" : "file");
        root.object["session_max_count"] =
            JsonValue::make_number(
                static_cast<double>(settings.session_max_count));
        root.object["session_max_messages"] =
            JsonValue::make_number(
                static_cast<double>(settings.session_max_messages));
        if (!session_store_error.empty()) {
            root.object["session_store_error"] =
                JsonValue::make_string(session_store_error);
        }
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
    const auto admission = acquire_generation();
    if (admission != GenerationAdmission::acquired) {
        return generation_busy_error(admission);
    }
    GenerationLease generation_lease{this};
    if (!engine.loaded()) {
        return json_error(
            503, "no model is loaded; load a model before using this endpoint",
            "model_not_loaded");
    }
    try {
        result = engine.generate(prompt, config);
    } catch (const nexus::runtime::Error& exception) {
        if (exception.code() == nexus::runtime::ErrorCode::out_of_range) {
            return json_error(
                422,
                std::string(exception.what()) +
                    "; reduce the prompt, tool definitions, or max_tokens, "
                    "or raise the model context",
                "context_error");
        }
        return json_error(400, exception.what());
    } catch (const std::exception& exception) {
        return json_error(500, exception.what());
    }

    record_usage(result);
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
            message.object["content"] =
                parsed_tools.content.empty()
                    ? JsonValue::make_null()
                    : JsonValue::make_string(parsed_tools.content);
            JsonValue tool_calls = JsonValue::make_array();
            for (const auto& call : parsed_tools.calls) {
                tool_calls.array.push_back(tool_call_json(call));
            }
            message.object["tool_calls"] = std::move(tool_calls);
        } else {
            message.object["content"] = JsonValue::make_string(result.text);
            if (!result.reasoning_text.empty()) {
                message.object["reasoning_content"] =
                    JsonValue::make_string(result.reasoning_text);
            }
        }
        choice.object["message"] = std::move(message);
    } else {
        choice.object["text"] = JsonValue::make_string(result.text);
        if (!result.reasoning_text.empty()) {
            choice.object["reasoning_content"] =
                JsonValue::make_string(result.reasoning_text);
        }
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
    if (result.stats.reasoning_tokens > 0) {
        JsonValue details = JsonValue::make_object();
        details.object["reasoning_tokens"] =
            JsonValue::make_number(result.stats.reasoning_tokens);
        usage.object["completion_tokens_details"] = std::move(details);
    }
    root.object["usage"] = std::move(usage);
    JsonValue nexus = JsonValue::make_object();
    nexus.object["reasoning_tokens"] =
        JsonValue::make_number(result.stats.reasoning_tokens);
    nexus.object["reasoning_truncated"] =
        JsonValue::make_bool(result.stats.reasoning_truncated);
    nexus.object["prefill_ms"] =
        JsonValue::make_number(result.stats.prefill_ms);
    nexus.object["ttft_ms"] = JsonValue::make_number(result.stats.ttft_ms);
    nexus.object["decode_ms"] = JsonValue::make_number(result.stats.decode_ms);
    nexus.object["prompt_tokens_per_second"] =
        JsonValue::make_number(result.stats.prompt_tokens_per_second);
    nexus.object["generation_tokens_per_second"] =
        JsonValue::make_number(result.stats.generation_tokens_per_second);
    nexus.object["prompt_tokens"] =
        JsonValue::make_number(result.stats.prompt_tokens);
    nexus.object["generated_tokens"] =
        JsonValue::make_number(result.stats.generated_tokens);
    nexus.object["cached_prompt_tokens"] =
        JsonValue::make_number(result.stats.cached_prompt_tokens);
    nexus.object["prefill_tokens"] =
        JsonValue::make_number(result.stats.prefill_tokens);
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
    if (!engine.loaded()) {
        early_response = json_error(
            503,
            "no model is loaded; load a model before using this endpoint",
            "model_not_loaded");
        return true;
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
    const auto admission = acquire_generation();
    if (admission != GenerationAdmission::acquired) {
        early_response = generation_busy_error(admission);
        return true;
    }
    GenerationLease generation_lease{this};
    if (!engine.loaded()) {
        early_response = json_error(
            503, "no model is loaded; load a model before using this endpoint",
            "model_not_loaded");
        return true;
    }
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
                if (tools.enabled) {
                    // Buffered: a tool call is only valid as a whole, so
                    // nothing is streamed until generation completes and
                    // the envelope validates (see below).
                    return true;
                }
                if (token.text.empty() && token.reasoning_text.empty()) {
                    return true;
                }
                JsonValue root = base_chunk(
                    chat ? "chat.completion.chunk" : "text_completion");
                JsonValue choice = JsonValue::make_object();
                choice.object["index"] = JsonValue::make_number(0);
                if (chat) {
                    JsonValue delta = JsonValue::make_object();
                    if (!token.reasoning_text.empty()) {
                        delta.object["reasoning_content"] =
                            JsonValue::make_string(token.reasoning_text);
                    }
                    delta.object["content"] =
                        JsonValue::make_string(token.text);
                    choice.object["delta"] = std::move(delta);
                } else {
                    choice.object["text"] =
                        JsonValue::make_string(token.text);
                    if (!token.reasoning_text.empty()) {
                        choice.object["reasoning_content"] =
                            JsonValue::make_string(token.reasoning_text);
                    }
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
        record_usage(result);

        std::string stream_finish_reason =
            finish_reason(result.finish_reason);
        if (tools.enabled) {
            const ParsedToolResponse parsed_tools = parse_tool_response(
                result.text, tools,
                "call-" + std::to_string(counter) + "-");
            if (!parsed_tools.error.empty()) {
                JsonValue root = JsonValue::make_object();
                JsonValue error = JsonValue::make_object();
                error.object["message"] =
                    JsonValue::make_string(parsed_tools.error);
                error.object["type"] =
                    JsonValue::make_string("tool_call_error");
                root.object["error"] = std::move(error);
                if (send_event(root)) {
                    send_done();
                }
                return true;
            }
            if (parsed_tools.is_tool_call) {
                stream_finish_reason = "tool_calls";
                JsonValue root = base_chunk("chat.completion.chunk");
                JsonValue choice = JsonValue::make_object();
                choice.object["index"] = JsonValue::make_number(0);
                JsonValue delta = JsonValue::make_object();
                if (!parsed_tools.content.empty()) {
                    delta.object["content"] =
                        JsonValue::make_string(parsed_tools.content);
                }
                JsonValue tool_calls = JsonValue::make_array();
                for (std::size_t index = 0;
                     index < parsed_tools.calls.size(); ++index) {
                    JsonValue call =
                        tool_call_json(parsed_tools.calls[index]);
                    call.object["index"] = JsonValue::make_number(
                        static_cast<double>(index));
                    tool_calls.array.push_back(std::move(call));
                }
                delta.object["tool_calls"] = std::move(tool_calls);
                choice.object["delta"] = std::move(delta);
                choice.object["finish_reason"] = JsonValue::make_null();
                JsonValue choices = JsonValue::make_array();
                choices.array.push_back(std::move(choice));
                root.object["choices"] = std::move(choices);
                if (!send_event(root)) {
                    return true;
                }
            } else if (!parsed_tools.content.empty()) {
                // Tools were offered but the model answered in prose;
                // deliver it as one content delta.
                JsonValue root = base_chunk("chat.completion.chunk");
                JsonValue choice = JsonValue::make_object();
                choice.object["index"] = JsonValue::make_number(0);
                JsonValue delta = JsonValue::make_object();
                delta.object["content"] =
                    JsonValue::make_string(parsed_tools.content);
                choice.object["delta"] = std::move(delta);
                choice.object["finish_reason"] = JsonValue::make_null();
                JsonValue choices = JsonValue::make_array();
                choices.array.push_back(std::move(choice));
                root.object["choices"] = std::move(choices);
                if (!send_event(root)) {
                    return true;
                }
            }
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
        choice.object["finish_reason"] =
            JsonValue::make_string(stream_finish_reason);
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
        if (result.stats.reasoning_tokens > 0) {
            JsonValue details = JsonValue::make_object();
            details.object["reasoning_tokens"] =
                JsonValue::make_number(result.stats.reasoning_tokens);
            usage.object["completion_tokens_details"] = std::move(details);
        }
        root.object["usage"] = std::move(usage);
        JsonValue nexus = JsonValue::make_object();
        nexus.object["reasoning_tokens"] =
            JsonValue::make_number(result.stats.reasoning_tokens);
        nexus.object["reasoning_truncated"] =
            JsonValue::make_bool(result.stats.reasoning_truncated);
        nexus.object["prefill_ms"] =
            JsonValue::make_number(result.stats.prefill_ms);
        nexus.object["ttft_ms"] =
            JsonValue::make_number(result.stats.ttft_ms);
        nexus.object["decode_ms"] =
            JsonValue::make_number(result.stats.decode_ms);
        nexus.object["prompt_tokens_per_second"] =
            JsonValue::make_number(result.stats.prompt_tokens_per_second);
        nexus.object["generation_tokens_per_second"] = JsonValue::make_number(
            result.stats.generation_tokens_per_second);
        nexus.object["cached_prompt_tokens"] =
            JsonValue::make_number(result.stats.cached_prompt_tokens);
        nexus.object["prefill_tokens"] =
            JsonValue::make_number(result.stats.prefill_tokens);
        root.object["nexus"] = std::move(nexus);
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

ApiServer::ApiServer(std::unique_ptr<nexus::runtime::Engine> engine,
                     std::string model_path, Config config,
                     nexus::runtime::EngineOptions load_options)
    : impl_(std::make_unique<Impl>(std::move(engine), std::move(model_path),
                                   std::move(config),
                                   std::move(load_options)))
{
}

ApiServer::~ApiServer() = default;

bool ApiServer::start(std::string& error)
{
    return impl_->start(error);
}

bool ApiServer::load_model_async(const std::string& path, std::string& error)
{
    error.clear();
    impl_->start_model_load(path, error);
    return error.empty();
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
