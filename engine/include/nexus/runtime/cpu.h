#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace nexus::runtime {

enum class SimdLevel {
    scalar = 0,
    avx2,
};

std::string_view to_string(SimdLevel level) noexcept;

struct CpuFeatures {
    bool sse2 = false;
    bool sse42 = false;
    bool avx = false;
    bool avx2 = false;
    bool fma = false;
    bool avx512f = false;

    static CpuFeatures detect() noexcept;
    std::string to_string() const;
};

struct CpuInfo {
    std::string brand;
    std::size_t physical_cores = 0;
    std::size_t logical_cores = 1;
    CpuFeatures features;

    static CpuInfo query();
};

// Returns scalar when AVX2 is not usable, otherwise avx2.
SimdLevel detect_best_simd() noexcept;

bool simd_available(SimdLevel level) noexcept;

} // namespace nexus::runtime
