#include "nexus/runtime/gguf.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

using namespace nexus::runtime;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size)
{
    if (data == nullptr || size == 0 || size > 8 * 1024 * 1024) {
        return 0;
    }
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "nexus-fuzz-input.gguf";
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char*>(data),
                     static_cast<std::streamsize>(size));
        if (!output) {
            return 0;
        }
    }
    try {
        (void)GgufParser::inspect(path);
    } catch (const std::exception&) {
        // Rejection is expected; the parser must not crash.
    }
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    return 0;
}
