#include "nexus/runtime/path.h"

#include "nexus/runtime/error.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace nexus::runtime {

std::filesystem::path path_from_utf8(std::string_view text)
{
    if (text.empty()) {
        return {};
    }
#if defined(_WIN32)
    const int length = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
        static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) {
        fail(ErrorCode::invalid_argument, "path is not valid UTF-8");
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                        static_cast<int>(text.size()), wide.data(), length);
    return std::filesystem::path(std::move(wide));
#else
    return std::filesystem::path(text);
#endif
}

std::string path_to_utf8(const std::filesystem::path& path)
{
#if defined(_WIN32)
    const std::wstring wide = path.wstring();
    if (wide.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0,
        nullptr, nullptr);
    if (length <= 0) {
        return path.string();
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(),
                        static_cast<int>(wide.size()), result.data(), length,
                        nullptr, nullptr);
    return result;
#else
    return path.string();
#endif
}

} // namespace nexus::runtime
