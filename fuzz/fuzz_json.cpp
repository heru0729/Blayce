#include "json.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace nexus::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size)
{
    if (data == nullptr || size == 0 || size > 1024 * 1024) {
        return 0;
    }
    std::string error;
    const std::string_view input(reinterpret_cast<const char*>(data), size);
    (void)JsonValue::parse(input, error);
    return 0;
}
