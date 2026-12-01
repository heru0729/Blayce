#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace nexus::runtime {

// Converts UTF-8 command-line/API text to a native filesystem path. On Windows
// this preserves non-ASCII paths instead of interpreting bytes as ANSI.
// Throws Error(invalid_argument) when the input is not valid UTF-8.
std::filesystem::path path_from_utf8(std::string_view text);

// UTF-8 representation for display/API output rather than the host ANSI code
// page. Invalid wide input falls back to a lossy conversion.
std::string path_to_utf8(const std::filesystem::path& path);

} // namespace nexus::runtime
