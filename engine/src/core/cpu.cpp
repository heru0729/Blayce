#include "nexus/runtime/cpu.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
#define NEXUS_X86 1
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

namespace nexus::runtime {
namespace {

std::string cpu_brand_from_cpuid()
{
#if defined(NEXUS_X86)
    std::array<unsigned int, 4> regs{};
    if (__get_cpuid_max(0x80000000U, nullptr) < 0x80000004U) {
        return {};
    }

    std::array<char, 49> brand{};
    for (unsigned int leaf = 0; leaf < 3; ++leaf) {
        __cpuid(0x80000002U + leaf, regs[0], regs[1], regs[2], regs[3]);
        std::memcpy(brand.data() + leaf * 16, regs.data(), 16);
    }
    std::string result(brand.data());
    const auto first = result.find_first_not_of(" \t");
    const auto last = result.find_last_not_of(" \t");
    if (first == std::string::npos) {
        return {};
    }
    return result.substr(first, last - first + 1);
#else
    return {};
#endif
}

std::size_t physical_core_count()
{
#if defined(_WIN32)
    DWORD length = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);
    if (length == 0) {
        return 0;
    }

    std::vector<unsigned char> buffer(length);
    if (!GetLogicalProcessorInformationEx(
            RelationProcessorCore,
            reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()),
            &length)) {
        return 0;
    }

    std::size_t count = 0;
    std::size_t offset = 0;
    while (offset < buffer.size()) {
        const auto* entry =
            reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(
                buffer.data() + offset);
        if (entry->Relationship == RelationProcessorCore) {
            ++count;
        }
        if (entry->Size == 0) {
            break;
        }
        offset += entry->Size;
    }
    return count;
#else
    return 0;
#endif
}

} // namespace

std::string_view to_string(SimdLevel level) noexcept
{
    switch (level) {
    case SimdLevel::scalar: return "scalar";
    case SimdLevel::avx2: return "avx2";
    }
    return "unknown";
}

CpuFeatures CpuFeatures::detect() noexcept
{
    CpuFeatures features;
#if defined(NEXUS_X86) && (defined(__GNUC__) || defined(__clang__))
    __builtin_cpu_init();
    features.sse2 = __builtin_cpu_supports("sse2") != 0;
    features.sse42 = __builtin_cpu_supports("sse4.2") != 0;
    features.avx = __builtin_cpu_supports("avx") != 0;
    features.avx2 = __builtin_cpu_supports("avx2") != 0;
    features.fma = __builtin_cpu_supports("fma") != 0;
    features.avx512f = __builtin_cpu_supports("avx512f") != 0;
#elif defined(NEXUS_X86) && defined(_MSC_VER)
    int regs[4]{};
    __cpuid(regs, 1);
    features.sse2 = (regs[3] & (1 << 26)) != 0;
    features.sse42 = (regs[2] & (1 << 20)) != 0;
    features.avx = (regs[2] & (1 << 28)) != 0;
    features.fma = (regs[2] & (1 << 12)) != 0;
    __cpuidex(regs, 7, 0);
    features.avx2 = (regs[1] & (1 << 5)) != 0;
    features.avx512f = (regs[1] & (1 << 16)) != 0;
#endif
    return features;
}

std::string CpuFeatures::to_string() const
{
    std::string result;
    const auto append = [&result](bool enabled, const char* name) {
        if (!enabled) {
            return;
        }
        if (!result.empty()) {
            result.push_back(' ');
        }
        result.append(name);
    };
    append(sse2, "SSE2");
    append(sse42, "SSE4.2");
    append(avx, "AVX");
    append(avx2, "AVX2");
    append(fma, "FMA");
    append(avx512f, "AVX512F");
    return result.empty() ? "none" : result;
}

CpuInfo CpuInfo::query()
{
    CpuInfo info;
    info.brand = cpu_brand_from_cpuid();
    if (info.brand.empty()) {
        info.brand = "unknown CPU";
    }
    info.logical_cores = std::max<std::size_t>(1, std::thread::hardware_concurrency());
    info.physical_cores = physical_core_count();
    info.features = CpuFeatures::detect();
    return info;
}

SimdLevel detect_best_simd() noexcept
{
    const auto features = CpuFeatures::detect();
    return features.avx2 && features.fma ? SimdLevel::avx2 : SimdLevel::scalar;
}

bool simd_available(SimdLevel level) noexcept
{
    switch (level) {
    case SimdLevel::scalar: return true;
    case SimdLevel::avx2: {
        const auto features = CpuFeatures::detect();
        return features.avx2 && features.fma;
    }
    }
    return false;
}

} // namespace nexus::runtime
