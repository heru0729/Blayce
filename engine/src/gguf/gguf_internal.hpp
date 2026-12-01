#pragma once

#include "nexus/runtime/gguf.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace nexus::runtime::detail {

// Parses and validates a GGUF image held in memory. The returned info contains
// no pointers into `data`; tensor payloads are addressed by offset.
GgufFileInfo parse_gguf(const std::uint8_t* data, std::size_t size,
                        const std::filesystem::path& path);

} // namespace nexus::runtime::detail
