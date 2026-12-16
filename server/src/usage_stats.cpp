#include "usage_stats.hpp"

#include "server_settings.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace nexus::server {
namespace {

std::uint64_t non_negative(const JsonValue* value)
{
    if (value == nullptr || !value->is_number()) {
        return 0;
    }
    const double number = value->number;
    if (!(number > 0.0)) {
        return 0;
    }
    return static_cast<std::uint64_t>(std::min(number, 9.0e18));
}

double non_negative_seconds(const JsonValue* value)
{
    if (value == nullptr || !value->is_number() || !(value->number > 0.0)) {
        return 0.0;
    }
    return std::min(value->number, 1.0e12);
}

} // namespace

UsageStats::UsageStats(std::filesystem::path file)
    : file_(std::move(file))
{
    load();
}

void UsageStats::load()
{
    since_ = iso8601_now_utc();
    std::ifstream input(file_, std::ios::binary);
    if (!input) {
        return;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    std::string error;
    const JsonValue root = JsonValue::parse(buffer.str(), error, 32);
    if (!error.empty() || !root.is_object()) {
        return;
    }
    if (const JsonValue* since = root.find("since");
        since != nullptr && since->is_string() && !since->string.empty()) {
        since_ = since->string;
    }
    const JsonValue* models = root.find("models");
    if (models == nullptr || !models->is_object()) {
        return;
    }
    for (const auto& [name, entry] : models->object) {
        if (name.empty() || name.size() > 512 || !entry.is_object()) {
            continue;
        }
        ModelUsage usage;
        usage.requests = non_negative(entry.find("requests"));
        usage.prompt_tokens = non_negative(entry.find("prompt_tokens"));
        usage.completion_tokens =
            non_negative(entry.find("completion_tokens"));
        usage.reasoning_tokens =
            non_negative(entry.find("reasoning_tokens"));
        usage.active_seconds =
            non_negative_seconds(entry.find("active_seconds"));
        models_[name] = usage;
    }
}

void UsageStats::save_locked() const
{
    try {
        if (file_.has_parent_path()) {
            std::filesystem::create_directories(file_.parent_path());
        }
        JsonValue root = JsonValue::make_object();
        root.object["schema"] = JsonValue::make_number(1);
        root.object["since"] = JsonValue::make_string(since_);
        JsonValue models = JsonValue::make_object();
        for (const auto& [name, usage] : models_) {
            JsonValue entry = JsonValue::make_object();
            entry.object["requests"] =
                JsonValue::make_number(static_cast<double>(usage.requests));
            entry.object["prompt_tokens"] = JsonValue::make_number(
                static_cast<double>(usage.prompt_tokens));
            entry.object["completion_tokens"] = JsonValue::make_number(
                static_cast<double>(usage.completion_tokens));
            entry.object["reasoning_tokens"] = JsonValue::make_number(
                static_cast<double>(usage.reasoning_tokens));
            entry.object["active_seconds"] =
                JsonValue::make_number(usage.active_seconds);
            models.object[name] = std::move(entry);
        }
        root.object["models"] = std::move(models);
        const std::filesystem::path temporary = file_.string() + ".tmp";
        {
            std::ofstream output(temporary,
                                 std::ios::binary | std::ios::trunc);
            if (!output) {
                return;
            }
            output << root.dump() << '\n';
            output.flush();
            if (!output) {
                return;
            }
        }
#if defined(_WIN32)
        if (MoveFileExW(temporary.wstring().c_str(),
                        file_.wstring().c_str(),
                        MOVEFILE_REPLACE_EXISTING |
                            MOVEFILE_WRITE_THROUGH) == 0) {
            std::error_code ec;
            std::filesystem::remove(temporary, ec);
        }
#else
        std::error_code ec;
        std::filesystem::rename(temporary, file_, ec);
        if (ec) {
            std::filesystem::remove(temporary, ec);
        }
#endif
    } catch (const std::exception&) {
        // Statistics are best-effort; never fail a generation over them.
    }
}

void UsageStats::record(const std::string& model,
                        std::uint64_t prompt_tokens,
                        std::uint64_t completion_tokens,
                        std::uint64_t reasoning_tokens,
                        double active_seconds)
{
    if (model.empty()) {
        return;
    }
    std::lock_guard lock(mutex_);
    ModelUsage& usage = models_[model];
    usage.requests += 1;
    usage.prompt_tokens += prompt_tokens;
    usage.completion_tokens += completion_tokens;
    usage.reasoning_tokens += reasoning_tokens;
    if (active_seconds > 0.0 && std::isfinite(active_seconds)) {
        usage.active_seconds += active_seconds;
    }
    save_locked();
}

JsonValue UsageStats::to_json() const
{
    std::lock_guard lock(mutex_);
    std::uint64_t total_requests = 0;
    std::uint64_t total_prompt = 0;
    std::uint64_t total_completion = 0;
    std::uint64_t total_reasoning = 0;
    JsonValue models = JsonValue::make_array();
    for (const auto& [name, usage] : models_) {
        total_requests += usage.requests;
        total_prompt += usage.prompt_tokens;
        total_completion += usage.completion_tokens;
        total_reasoning += usage.reasoning_tokens;
        JsonValue entry = JsonValue::make_object();
        entry.object["model"] = JsonValue::make_string(name);
        entry.object["requests"] =
            JsonValue::make_number(static_cast<double>(usage.requests));
        entry.object["prompt_tokens"] =
            JsonValue::make_number(static_cast<double>(usage.prompt_tokens));
        entry.object["completion_tokens"] = JsonValue::make_number(
            static_cast<double>(usage.completion_tokens));
        entry.object["reasoning_tokens"] = JsonValue::make_number(
            static_cast<double>(usage.reasoning_tokens));
        entry.object["active_seconds"] =
            JsonValue::make_number(usage.active_seconds);
        models.array.push_back(std::move(entry));
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("usage.stats");
    root.object["since"] = JsonValue::make_string(since_);
    root.object["total_requests"] =
        JsonValue::make_number(static_cast<double>(total_requests));
    root.object["total_prompt_tokens"] =
        JsonValue::make_number(static_cast<double>(total_prompt));
    root.object["total_completion_tokens"] =
        JsonValue::make_number(static_cast<double>(total_completion));
    root.object["total_reasoning_tokens"] =
        JsonValue::make_number(static_cast<double>(total_reasoning));
    root.object["models"] = std::move(models);
    return root;
}

} // namespace nexus::server
