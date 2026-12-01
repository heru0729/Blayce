#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

namespace nexus::runtime {

enum class ErrorCode {
    invalid_argument,
    out_of_range,
    io_error,
    malformed_file,
    unsupported_version,
    unsupported_dtype,
    unsupported_quantization,
    unsupported_architecture,
    unsupported_tokenizer,
    shape_mismatch,
    out_of_memory,
    backend_unavailable,
    invalid_state,
    cancelled,
    internal,
};

std::string_view to_string(ErrorCode code) noexcept;

// Every recoverable library error is raised as nexus::runtime::Error. Callers
// can inspect the stable ErrorCode instead of parsing message text.
class Error : public std::runtime_error {
public:
    Error(ErrorCode code, std::string message);

    ErrorCode code() const noexcept { return code_; }

private:
    ErrorCode code_;
};

[[noreturn]] void fail(ErrorCode code, std::string message);

} // namespace nexus::runtime
