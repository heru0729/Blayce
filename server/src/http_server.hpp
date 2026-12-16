#pragma once

#include "nexus/runtime/engine.h"
#include "nexus/runtime/system.h"
#include "nexus/runtime/vulkan.h"

#include <cstdint>
#include <functional>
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
    // Peer IPv4 address for socket requests; empty for in-process
    // handle_request() calls, which are treated as loopback.
    std::string remote_address;
};

struct HttpResponse {
    int status = 200;
    std::string content_type = "application/json; charset=utf-8";
    std::string body;
    // Optional Retry-After header value (seconds). Empty omits the header.
    std::string retry_after;
    // Exact allowed origin; empty omits CORS headers.
    std::string cors_origin;
    bool cors_preflight = false;
};

// Strict parser for one HTTP/1.1 request. `max_body_bytes` and header limits
// are enforced before the body is accepted. Returns false with `error` on
// malformed or oversized input.
bool parse_http_request(std::string_view raw, std::size_t max_body_bytes,
                        HttpRequest& request, std::string& error);

// Serializes a response with Content-Length and Connection: close.
std::string serialize_http_response(const HttpResponse& response);

// Serves the static Web GUI from `gui_dir` for GET / and /gui/* (plus
// root-level asset files such as /styles.css referenced by index.html).
// Returns false when `path` is not a GUI route. Static files are served
// without API-key authentication; API routes keep their existing auth.
// Path traversal outside `gui_dir` is rejected.
bool gui_static_response(const std::string& gui_dir, const std::string& path,
                         HttpResponse& response);

class ApiServer {
public:
    struct Config {
        std::string host = "127.0.0.1";
        std::uint16_t port = 8080;
        std::string api_key;
        // Deprecated: LAN binds always require an API key. Kept for source
        // compatibility with earlier SDK builds.
        bool allow_insecure_lan = false;
        std::size_t max_body_bytes = 1024 * 1024;
        std::uint32_t request_timeout_ms = 120000;
        // Bounded client pool. Requests waiting for a worker are rejected with
        // HTTP 503 once max_queue is reached.
        std::size_t worker_threads = 4;
        std::size_t max_queue = 16;
        // Generation admission is separate from the HTTP worker pool. The
        // Engine serializes generation, so one active generation plus a small
        // bounded wait queue is the safe default. Excess requests receive 503
        // server_busy with Retry-After instead of waiting for a client timeout.
        std::size_t max_generation_inflight = 1;
        std::size_t generation_queue_capacity = 1;
        std::uint32_t generation_queue_timeout_ms = 2000;
        std::uint32_t generation_retry_after_seconds = 1;
        // Optional exact browser origin for the local API Explorer. Empty
        // disables CORS. Example: http://127.0.0.1:4174
        std::string cors_origin;
        // Global token-bucket limit for accepted HTTP requests. 0 disables it.
        std::size_t max_requests_per_second = 100;
        // "off" (default) or "pooled". Pooled embeddings are an explicit
        // opt-in over model token embeddings, not a dedicated embedding model.
        std::string embeddings = "off";
        // Empty keeps sessions in memory (backward-compatible default). A
        // user-selected directory enables JSON-file persistence with atomic
        // replacement and one backup per session.
        std::string session_dir;
        std::size_t session_max_count = 128;
        std::size_t session_max_messages = 512;
        std::size_t session_max_file_bytes = 8 * 1024 * 1024;
        // Directory holding the static Web GUI (index.html etc.).
        // Empty disables GUI serving entirely.
        std::string gui_dir;
        // Saved conversation directory for GET /v1/saved-conversations
        // (read-only). Empty uses <data dir>/conversations, matching the
        // CLI's %LOCALAPPDATA%\NEXUS\conversations.
        std::string conversations_dir;
        // preferences.ini path for /v1/preferences. Empty uses the shared
        // default (%LOCALAPPDATA%\NEXUS\preferences.ini). The last
        // successfully loaded model is remembered there as last_model.
        std::string preferences_file;
        // Models directory for GET /v1/installed-models and catalog
        // downloads. Empty uses <data dir>/models
        // (%LOCALAPPDATA%\NEXUS\models).
        std::string models_dir;
        // Invoked after POST /v1/update/apply has downloaded, verified
        // and launched the silent update installer, so the process can
        // exit and stop blocking file replacement. The installer stops
        // the resident tray/server itself and relaunches tray + GUI;
        // empty keeps the server running (the installer still stops
        // it before replacing files).
        std::function<void()> on_update_installer_launched;
        // Data directory for usage-stats.json and backups/. Empty uses
        // the preferences.ini directory (%LOCALAPPDATA%\NEXUS), which
        // also holds conversations/ and models/.
        std::string data_dir;
    };

    // The Engine must outlive the server. Only one generation runs at a time;
    // Engine serializes generate() internally. This constructor does not
    // enable REST model load/unload because it does not own the Engine.
    ApiServer(nexus::runtime::Engine& engine, std::string model_path,
              Config config);

    // Owning constructor: enables REST model load/unload. The server owns the
    // initial Engine and uses `load_options` for later loads.
    ApiServer(std::unique_ptr<nexus::runtime::Engine> engine,
              std::string model_path, Config config,
              nexus::runtime::EngineOptions load_options);

    ~ApiServer();

    ApiServer(const ApiServer&) = delete;
    ApiServer& operator=(const ApiServer&) = delete;

    bool start(std::string& error);
    // Starts an asynchronous model load (same path as POST
    // /v1/models/load). Used at startup so the HTTP listener and GUI come
    // up immediately and a slow or failing remembered-model load cannot
    // keep the whole server offline. Returns false with `error` when the
    // load cannot be started; load progress/failure is then visible via
    // the model status endpoints.
    bool load_model_async(const std::string& path, std::string& error);
    void stop() noexcept;
    bool running() const noexcept;
    // Actual bound port (useful when Config::port == 0).
    std::uint16_t port() const noexcept;

    // Exposed for unit/integration tests; performs no socket I/O.
    HttpResponse handle_request(const HttpRequest& request);

    // Server-sent-events sink: returns false when the client is gone.
    using StreamSink = std::function<bool(std::string_view)>;
    // Handles a `stream=true` completion request by writing SSE frames to the
    // sink. Returns false when the request is not a completion or does not ask
    // for streaming, in which case handle_request() should be used.
    bool handle_stream_request(const HttpRequest& request, const StreamSink& sink,
                               HttpResponse& early_response);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::server
