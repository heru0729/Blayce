#pragma once

#include "nexus/sdk/json.hpp"

#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::sdk {

// Cross-platform C++ client for the local NEXUS API. Windows uses WinHTTP;
// POSIX uses a self-contained socket transport. No external JSON library is
// used.
class NexusError : public std::runtime_error {
public:
    NexusError(int status, std::string message, std::string error_type = {},
               std::string body = {});
    int status() const noexcept { return status_; }
    const std::string& error_type() const noexcept { return error_type_; }
    const std::string& body() const noexcept { return body_; }

private:
    int status_ = 0;
    std::string error_type_;
    std::string body_;
};

struct ChatMessage {
    std::string role;
    std::string content;
    std::string name;
    std::string tool_call_id;
    // Raw JSON array for assistant tool_calls history, or empty.
    std::string tool_calls_json;
};

struct ToolCall {
    std::string id;
    std::string name;
    std::string arguments_json;
};

struct ChatOptions {
    std::string model;
    std::uint32_t max_tokens = 128;
    double temperature = 0.8;
    double top_p = 1.0;
    std::int32_t top_k = 0;
    std::uint64_t seed = 0;
    bool has_seed = false;
    std::vector<std::string> stop;
    // Raw JSON objects accepted by the corresponding NEXUS request fields.
    std::string response_format_json;
    std::string tools_json;
    std::string tool_choice;
    bool parallel_tool_calls = true;
    std::uint32_t max_tool_calls = 0;
};

struct ChatResult {
    std::string content;
    std::string finish_reason;
    std::string model;
    std::uint64_t prompt_tokens = 0;
    std::uint64_t completion_tokens = 0;
    std::vector<ToolCall> tool_calls;
    JsonValue raw;
};

struct Session {
    std::string id;
    std::string model;
    std::string system_prompt;
    std::string persistence = "memory";
    std::string last_action = "none";
    std::int64_t created = 0;
    std::size_t message_count = 0;
    std::uint32_t context_used = 0;
    std::uint32_t context_max = 0;
    std::size_t removed_messages = 0;
    JsonValue raw;
};

struct EmbeddingResult {
    std::vector<float> values;
    std::uint64_t prompt_tokens = 0;
    std::string method;
};

ChatMessage assistant_tool_message(const ChatResult& result);
ChatMessage tool_result_message(const ToolCall& call, std::string content);

class Client {
public:
    explicit Client(std::string base_url,
                    std::string api_key = {},
                    std::uint32_t timeout_ms = 120000);
    ~Client();

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    Client(Client&&) noexcept;
    Client& operator=(Client&&) noexcept;

    JsonValue health() const;
    JsonValue models() const;
    JsonValue model_status(const std::string& model_id) const;
    JsonValue load_model(const std::string& path) const;
    JsonValue unload_model() const;
    JsonValue cancel_model_load() const;

    ChatResult chat(const std::vector<ChatMessage>& messages,
                    const ChatOptions& options = {}) const;
    std::future<ChatResult> chat_async(
        std::vector<ChatMessage> messages,
        ChatOptions options = {}) const;
    // Returns false from on_delta to stop reading the stream.
    void chat_stream(const std::vector<ChatMessage>& messages,
                     const ChatOptions& options,
                     const std::function<bool(std::string_view)>& on_delta) const;

    EmbeddingResult embeddings(std::string_view input,
                               const std::string& model = {}) const;

    Session create_session(const std::string& system_prompt = {},
                           const std::string& model = {}) const;
    std::vector<Session> sessions() const;
    Session session(const std::string& session_id) const;
    Session add_message(const std::string& session_id,
                        const std::string& role,
                        const std::string& content) const;
    JsonValue session_chat(const std::string& session_id,
                           const std::string& prompt,
                           std::uint32_t max_tokens = 128) const;
    JsonValue delete_session(const std::string& session_id) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::sdk
