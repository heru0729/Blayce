#include "nexus/runtime/version.h"

#if defined(_MSVC_LANG)
#define NEXUS_CXX_VERSION _MSVC_LANG
#else
#define NEXUS_CXX_VERSION __cplusplus
#endif

namespace nexus::runtime {

std::string_view build_compiler() noexcept
{
#if defined(__clang__)
    return "Clang " __clang_version__;
#elif defined(__GNUC__)
    return "GCC " __VERSION__;
#elif defined(_MSC_VER)
    return "MSVC";
#else
    return "unknown compiler";
#endif
}

std::string_view build_cxx_standard() noexcept
{
#if NEXUS_CXX_VERSION >= 202302L
    return "C++23";
#elif NEXUS_CXX_VERSION >= 202002L
    return "C++20";
#elif NEXUS_CXX_VERSION >= 201703L
    return "C++17";
#else
    return "pre-C++17";
#endif
}

std::string version_line()
{
    std::string result;
    result.append(kEngineName);
    result.push_back(' ');
    result.append(kVersionString);
    result.append(" (");
    result.append(build_compiler());
    result.append(", ");
    result.append(build_cxx_standard());
    result.push_back(')');
    return result;
}

} // namespace nexus::runtime
