#include "nexus/runtime/backends.h"
#include "nexus/runtime/cpu.h"
#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/log.h"
#include "nexus/runtime/registry.h"
#include "nexus/runtime/system.h"
#include "nexus/runtime/version.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace nexus::runtime;
namespace fs = std::filesystem;

namespace {

fs::path unique_temp_path(const std::string& suffix)
{
    static std::atomic<std::uint64_t> counter{0};
    const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
    return fs::temp_directory_path() /
           ("nexus_core_test_" + std::to_string(id) + "_" +
            std::to_string(counter.fetch_add(1)) + suffix);
}

class TempPath {
public:
    explicit TempPath(const std::string& suffix)
        : path_(unique_temp_path(suffix))
    {
    }

    ~TempPath()
    {
        std::error_code error;
        fs::remove(path_, error);
    }

    TempPath(const TempPath&) = delete;
    TempPath& operator=(const TempPath&) = delete;

    const fs::path& path() const { return path_; }

private:
    fs::path path_;
};

} // namespace

TEST(VersionTest, ReportsRealBuildInformation)
{
    const std::string line = version_line();
    EXPECT_NE(line.find("NEXUS Runtime"), std::string::npos);
    EXPECT_NE(line.find(std::string(kVersionString)), std::string::npos);
    EXPECT_FALSE(build_compiler().empty());
    const std::string standard(build_cxx_standard());
    EXPECT_TRUE(standard == "C++20" || standard == "C++23" || standard == "C++26")
        << standard;
}

TEST(CpuInfoTest, ReportsDetectedHardware)
{
    const CpuInfo info = CpuInfo::query();
    EXPECT_FALSE(info.brand.empty());
    EXPECT_GE(info.logical_cores, 1U);
    EXPECT_FALSE(info.features.to_string().empty());

    const SimdLevel best = detect_best_simd();
    EXPECT_TRUE(simd_available(best));
    if (!info.features.avx2 || !info.features.fma) {
        EXPECT_EQ(best, SimdLevel::scalar);
    }
}

TEST(SystemInfoTest, ReportsMemoryWithoutInventingValues)
{
    const MemoryInfo info = query_memory_info();
    EXPECT_GT(info.total_physical_bytes, 0U);
    EXPECT_LE(info.available_physical_bytes, info.total_physical_bytes);
}

TEST(SystemInfoTest, ReportsProcessMetrics)
{
    const ProcessMemoryInfo memory = query_process_memory();
    EXPECT_GT(memory.working_set_bytes, 0U);
    EXPECT_GE(memory.peak_working_set_bytes, memory.working_set_bytes);

    const ProcessCpuTime cpu = query_process_cpu_time();
    EXPECT_GE(cpu.user_seconds, 0.0);
    EXPECT_GE(cpu.kernel_seconds, 0.0);
}

TEST(SystemInfoTest, ReportsGpuMemoryBudgetHonestly)
{
    const GpuMemoryBudgetInfo budget = query_gpu_memory_budget();
    if (!budget.available) {
        EXPECT_TRUE(budget.adapter_name.empty());
        EXPECT_FALSE(budget.local_segment_available);
        EXPECT_FALSE(budget.non_local_segment_available);
        EXPECT_EQ(budget.local_budget_bytes, 0U);
        EXPECT_EQ(budget.local_usage_bytes, 0U);
        EXPECT_EQ(budget.non_local_budget_bytes, 0U);
        EXPECT_EQ(budget.non_local_usage_bytes, 0U);
        return;
    }
    EXPECT_TRUE(budget.local_segment_available ||
                budget.non_local_segment_available);
    EXPECT_FALSE(budget.adapter_name.empty());
    // A successful DXGI query can still return a zero budget for a segment
    // that is absent or not budgeted (notably non-local/shared memory on CI
    // and discrete-only machines). Only assert that unavailable segments are
    // reported as zero; do not fabricate a positive GPU budget.
    if (!budget.local_segment_available) {
        EXPECT_EQ(budget.local_budget_bytes, 0U);
        EXPECT_EQ(budget.local_usage_bytes, 0U);
    }
    if (!budget.non_local_segment_available) {
        EXPECT_EQ(budget.non_local_budget_bytes, 0U);
        EXPECT_EQ(budget.non_local_usage_bytes, 0U);
    }
}

TEST(LoggerTest, WritesToLocalFile)
{
    TempPath file(".log");
    Logger& logger = Logger::instance();
    logger.set_console_enabled(false);
    logger.set_level(LogLevel::debug);
    logger.set_file(file.path());
    log_info("logger integration message 12345");
    logger.close_file();
    logger.set_console_enabled(true);
    logger.set_level(LogLevel::info);

    std::ifstream stream(file.path(), std::ios::binary);
    ASSERT_TRUE(stream.good());
    const std::string contents((std::istreambuf_iterator<char>(stream)),
                               std::istreambuf_iterator<char>());
    EXPECT_NE(contents.find("logger integration message 12345"), std::string::npos);
    EXPECT_NE(contents.find("INFO"), std::string::npos);
    EXPECT_NE(contents.find("Z"), std::string::npos);
}

TEST(CpuBackendTest, HonestCapabilities)
{
    CpuBackend backend(2);
    EXPECT_EQ(backend.kind(), BackendKind::cpu);
    EXPECT_TRUE(backend.info().available);
    EXPECT_FALSE(backend.info().name.empty());
    EXPECT_FALSE(backend.info().details.empty());
    EXPECT_EQ(backend.thread_pool().size(), 2U);
    EXPECT_TRUE(backend.supports(DType::f32));
    EXPECT_FALSE(backend.supports(DType::q8_0));
    EXPECT_EQ(backend.context().thread_pool, &backend.thread_pool());
    EXPECT_EQ(backend.context().simd, backend.simd());
}

TEST(RegistryTest, QuantizationCapabilitiesAreExplicit)
{
    EXPECT_FALSE(quantization_registry().empty());
    EXPECT_EQ(dtype_from_ggml(2), std::optional<DType>(DType::q4_0));
    EXPECT_EQ(dtype_from_ggml(8), std::optional<DType>(DType::q8_0));
    EXPECT_EQ(dtype_from_ggml(30), std::optional<DType>(DType::bf16));
    EXPECT_FALSE(dtype_from_ggml(10).has_value()); // Q2_K
    EXPECT_EQ(dtype_from_ggml(12), std::optional<DType>(DType::q4_k));
    EXPECT_EQ(ggml_type_name(12), "Q4_K");
    EXPECT_EQ(ggml_type_name(9999), "unknown");

    const auto* q8 = find_quantization(DType::q8_0);
    ASSERT_NE(q8, nullptr);
    EXPECT_TRUE(q8->dequantize);
    EXPECT_TRUE(q8->native_compute);
    ASSERT_NE(find_quantization(DType::q4_0), nullptr);
    EXPECT_TRUE(find_quantization(DType::q4_0)->native_compute);
    ASSERT_NE(find_quantization(DType::q4_1), nullptr);
    EXPECT_TRUE(find_quantization(DType::q4_1)->native_compute);
    ASSERT_NE(find_quantization(DType::q5_0), nullptr);
    EXPECT_TRUE(find_quantization(DType::q5_0)->native_compute);
    ASSERT_NE(find_quantization(DType::q5_1), nullptr);
    EXPECT_TRUE(find_quantization(DType::q5_1)->native_compute);
    ASSERT_NE(find_quantization(DType::q8_1), nullptr);
    EXPECT_FALSE(find_quantization(DType::q8_1)->native_compute);
    EXPECT_FALSE(find_quantization(DType::f16)->native_compute);

    const auto* q4k = find_quantization(12U);
    ASSERT_NE(q4k, nullptr);
    EXPECT_TRUE(q4k->native_compute);
    ASSERT_NE(find_quantization(13U), nullptr);
    EXPECT_TRUE(find_quantization(13U)->native_compute);
    ASSERT_NE(find_quantization(14U), nullptr);
    EXPECT_TRUE(find_quantization(14U)->native_compute);
    EXPECT_EQ(find_quantization(10U), nullptr); // Q2_K
}

TEST(RegistryTest, ArchitectureInferenceIsNotOverclaimed)
{
    const auto* llama = find_architecture("llama");
    ASSERT_NE(llama, nullptr);
    EXPECT_TRUE(llama->inspectable);
    EXPECT_TRUE(llama->inference_implemented);
    EXPECT_TRUE(architecture_inference_implemented("llama"));
    EXPECT_FALSE(architecture_inference_implemented("not-an-architecture"));
}

TEST(BackendRegistryTest, ReportsUnavailableBackendsHonestly)
{
    const auto backends = nexus::runtime::enumerate_backends();
    ASSERT_GE(backends.size(), 5U);
    bool cpu = false;
    bool cuda = false;
    for (const auto& backend : backends) {
        if (backend.kind == nexus::runtime::InferenceBackendKind::cpu) {
            cpu = backend.compiled && backend.available;
        }
        if (backend.kind == nexus::runtime::InferenceBackendKind::cuda) {
            cuda = backend.available;
        }
        EXPECT_FALSE(backend.reason.empty());
    }
    EXPECT_TRUE(cpu);
    EXPECT_FALSE(cuda);
}
