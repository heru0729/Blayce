#pragma once

#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>

namespace nexus::runtime {

enum class LogLevel {
    trace = 0,
    debug,
    info,
    warn,
    error,
    off,
};

std::string_view to_string(LogLevel level) noexcept;

// Process-wide logger. Console output goes to stderr; an optional file sink can
// be enabled by the Hub or CLI. Logging never contacts the network.
class Logger {
public:
    static Logger& instance();

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void set_level(LogLevel level) noexcept;
    LogLevel level() const noexcept;

    void set_console_enabled(bool enabled) noexcept;
    bool console_enabled() const noexcept;

    // Opens (or reopens) the log file in append mode. Throws Error(io_error)
    // when the file cannot be opened.
    void set_file(const std::filesystem::path& path);
    void close_file();

    void write(LogLevel level, std::string_view message);

private:
    Logger();

    mutable std::mutex mutex_;
    LogLevel level_ = LogLevel::info;
    bool console_enabled_ = true;
    std::filesystem::path file_path_;
    void* file_handle_ = nullptr; // FILE*, kept opaque in the public header
};

void log(LogLevel level, std::string_view message);
void log_trace(std::string_view message);
void log_debug(std::string_view message);
void log_info(std::string_view message);
void log_warn(std::string_view message);
void log_error(std::string_view message);

} // namespace nexus::runtime
