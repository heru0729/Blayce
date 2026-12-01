#include "nexus/runtime/log.h"

#include "nexus/runtime/error.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <format>
#include <sstream>
#include <thread>

namespace nexus::runtime {
namespace {

std::string timestamp_utc()
{
    const auto now = std::chrono::system_clock::now();
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                            now.time_since_epoch()) % 1000;
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);

    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &seconds);
#else
    gmtime_r(&seconds, &tm);
#endif

    char buffer[32]{};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &tm);
    return std::format("{}.{:03}Z", buffer, static_cast<int>(millis.count()));
}

std::string thread_id_string()
{
    std::ostringstream stream;
    stream << std::hash<std::thread::id>{}(std::this_thread::get_id());
    return stream.str();
}

bool write_all(std::FILE* file, const std::string& text)
{
    return std::fwrite(text.data(), 1, text.size(), file) == text.size();
}

} // namespace

std::string_view to_string(LogLevel level) noexcept
{
    switch (level) {
    case LogLevel::trace: return "TRACE";
    case LogLevel::debug: return "DEBUG";
    case LogLevel::info: return "INFO";
    case LogLevel::warn: return "WARN";
    case LogLevel::error: return "ERROR";
    case LogLevel::off: return "OFF";
    }
    return "UNKNOWN";
}

Logger& Logger::instance()
{
    static Logger logger;
    return logger;
}

Logger::Logger() = default;

void Logger::set_level(LogLevel level) noexcept
{
    std::lock_guard lock(mutex_);
    level_ = level;
}

LogLevel Logger::level() const noexcept
{
    std::lock_guard lock(mutex_);
    return level_;
}

void Logger::set_console_enabled(bool enabled) noexcept
{
    std::lock_guard lock(mutex_);
    console_enabled_ = enabled;
}

bool Logger::console_enabled() const noexcept
{
    std::lock_guard lock(mutex_);
    return console_enabled_;
}

void Logger::set_file(const std::filesystem::path& path)
{
    std::FILE* file = nullptr;
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            fail(ErrorCode::io_error,
                 "cannot create log directory '" + parent.string() + "': " + ec.message());
        }
    }

#ifdef _WIN32
    file = _wfopen(path.c_str(), L"ab");
#else
    file = std::fopen(path.c_str(), "ab");
#endif
    if (file == nullptr) {
        fail(ErrorCode::io_error, "cannot open log file '" + path.string() + "'");
    }

    std::lock_guard lock(mutex_);
    if (file_handle_ != nullptr) {
        std::fclose(static_cast<std::FILE*>(file_handle_));
    }
    file_handle_ = file;
    file_path_ = path;
}

void Logger::close_file()
{
    std::lock_guard lock(mutex_);
    if (file_handle_ != nullptr) {
        std::fclose(static_cast<std::FILE*>(file_handle_));
        file_handle_ = nullptr;
    }
    file_path_.clear();
}

void Logger::write(LogLevel level, std::string_view message)
{
    std::lock_guard lock(mutex_);
    if (level_ == LogLevel::off || level < level_) {
        return;
    }

    const std::string line = std::format("{} {:<5} [{}] {}\n", timestamp_utc(),
                                         to_string(level), thread_id_string(), message);

    if (console_enabled_) {
        // stdout is reserved for command output (streamed generation, JSON,
        // model listings). Diagnostics always go to stderr.
        std::FILE* stream = stderr;
        (void)write_all(stream, line);
        std::fflush(stream);
    }

    if (file_handle_ != nullptr) {
        auto* file = static_cast<std::FILE*>(file_handle_);
        (void)write_all(file, line);
        std::fflush(file);
    }
}

void log(LogLevel level, std::string_view message)
{
    Logger::instance().write(level, message);
}

void log_trace(std::string_view message) { log(LogLevel::trace, message); }
void log_debug(std::string_view message) { log(LogLevel::debug, message); }
void log_info(std::string_view message) { log(LogLevel::info, message); }
void log_warn(std::string_view message) { log(LogLevel::warn, message); }
void log_error(std::string_view message) { log(LogLevel::error, message); }

} // namespace nexus::runtime
