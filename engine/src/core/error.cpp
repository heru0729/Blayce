#include "nexus/runtime/error.h"

#include <utility>

namespace nexus::runtime {

std::string_view to_string(ErrorCode code) noexcept
{
    switch (code) {
    case ErrorCode::invalid_argument: return "invalid_argument";
    case ErrorCode::out_of_range: return "out_of_range";
    case ErrorCode::io_error: return "io_error";
    case ErrorCode::malformed_file: return "malformed_file";
    case ErrorCode::unsupported_version: return "unsupported_version";
    case ErrorCode::unsupported_dtype: return "unsupported_dtype";
    case ErrorCode::unsupported_quantization: return "unsupported_quantization";
    case ErrorCode::unsupported_architecture: return "unsupported_architecture";
    case ErrorCode::unsupported_tokenizer: return "unsupported_tokenizer";
    case ErrorCode::shape_mismatch: return "shape_mismatch";
    case ErrorCode::out_of_memory: return "out_of_memory";
    case ErrorCode::backend_unavailable: return "backend_unavailable";
    case ErrorCode::invalid_state: return "invalid_state";
    case ErrorCode::cancelled: return "cancelled";
    case ErrorCode::internal: return "internal";
    }
    return "unknown";
}

Error::Error(ErrorCode code, std::string message)
    : std::runtime_error("[nexus:" + std::string(to_string(code)) + "] " + std::move(message))
    , code_(code)
{
}

void fail(ErrorCode code, std::string message)
{
    throw Error(code, std::move(message));
}

} // namespace nexus::runtime
