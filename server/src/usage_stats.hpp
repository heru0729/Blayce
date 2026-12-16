#pragma once

#include "json.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>

namespace nexus::server {

// Persistent generation usage statistics, stored as usage-stats.json in
// the NEXUS data directory. Recorded after every completed generation
// (chat, completions, streaming, and session completions). A corrupt or
// missing file starts fresh; recording never fails a generation.
class UsageStats {
public:
    explicit UsageStats(std::filesystem::path file);

    void record(const std::string& model, std::uint64_t prompt_tokens,
                std::uint64_t completion_tokens,
                std::uint64_t reasoning_tokens, double active_seconds);

    // {since, total_prompt_tokens, total_completion_tokens,
    //  total_reasoning_tokens, total_requests,
    //  models: [{model, requests, prompt_tokens, completion_tokens,
    //            reasoning_tokens, active_seconds}]}
    JsonValue to_json() const;

private:
    struct ModelUsage {
        std::uint64_t requests = 0;
        std::uint64_t prompt_tokens = 0;
        std::uint64_t completion_tokens = 0;
        std::uint64_t reasoning_tokens = 0;
        double active_seconds = 0.0;
    };

    void load();
    void save_locked() const;

    std::filesystem::path file_;
    mutable std::mutex mutex_;
    std::string since_;
    std::map<std::string, ModelUsage> models_;
};

} // namespace nexus::server
