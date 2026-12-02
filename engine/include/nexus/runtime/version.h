#pragma once

#include <string>
#include <string_view>

namespace nexus::runtime {

inline constexpr int kVersionMajor = 1;
inline constexpr int kVersionMinor = 0;
inline constexpr int kVersionPatch = 0;

inline constexpr std::string_view kVersionString = "1.0.0-rc.5";
inline constexpr std::string_view kEngineName = "NEXUS Runtime";

// Compiler and C++ standard used to build this library instance.
std::string_view build_compiler() noexcept;
std::string_view build_cxx_standard() noexcept;

// Human readable single line, e.g. "NEXUS Runtime 0.3.0 (GCC 15.2.0, C++20)".
std::string version_line();

} // namespace nexus::runtime
