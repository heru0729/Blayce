#pragma once

#include "nexus/runtime/engine.h"
#include "nexus/runtime/system.h"
#include "nexus/runtime/vulkan.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace nexus::server {

struct HttpRequest {
    std::string method;
    std::string path;
    std::map<std::string, std::string> headers; // lower-case names
    std::string body;
};

struct HttpResponse {
    int status = 200;
    std::string content_type = "application/json";
    std::string body;
};

// Strict parser for one HTTP/1.1 request. `max_body_bytes` and header limits
// are enforced before the body is accepted. Returns false with `error` on
// malformed or oversized input.
bool parse_http_request(std::string_view raw, std::size_t max_body_bytes,
                        HttpRequest& request, std::string& error);

// Serializes a response with Content-Length and Connection: close.
std::string serialize_http_response(const HttpResponse& response);

class ApiServer {
public:
    struct Config {
        std::string host = "127.0.0.1";
        std::uint16_t port = 8080;
        std::string api_key;
        bool allow_insecure_lan = false;
        std::size_t max_body_bytes = 1024 * 1024;
        std::uint32_t request_timeout_ms = 120000;
    };

    // The Engine must outlive the server. Only one generation runs at a time;
    // Engine serializes generate() internally.
    ApiServer(nexus::runtime::Engine& engine, std::string model_path,
              Config config);
    ~ApiServer();

    ApiServer(const ApiServer&) = delete;
    ApiServer& operator=(const ApiServer&) = delete;

    bool start(std::string& error);
    void stop() noexcept;
    bool running() const noexcept;
    // Actual bound port (useful when Config::port == 0).
    std::uint16_t port() const noexcept;

    // Exposed for unit/integration tests; performs no socket I/O.
    HttpResponse handle_request(const HttpRequest& request);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::server
