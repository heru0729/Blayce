#include "nexus/runtime/vulkan.h"
#include "nexus/runtime/vulkan_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace nexus::runtime;

TEST(VulkanTest, EnumeratesDeviceWithoutClaimingGpuInference)
{
    const std::vector<VulkanDeviceInfo> devices = enumerate_vulkan_devices();
    ASSERT_FALSE(devices.empty());
    if (!devices.front().available) {
        GTEST_SKIP() << "Vulkan unavailable: " << devices.front().error;
    }
    const VulkanDeviceInfo preferred = query_preferred_vulkan_device();
    ASSERT_TRUE(preferred.available);
    EXPECT_FALSE(preferred.name.empty());
    EXPECT_GT(preferred.device_local_memory_bytes, 0U);
    EXPECT_TRUE(preferred.compute_queue);
    EXPECT_GT(preferred.api_version, 0U);
    EXPECT_FALSE(preferred.driver.empty());
}

namespace {

std::vector<float> cpu_matmul(const std::vector<float>& a,
                              const std::vector<float>& b, std::uint32_t m,
                              std::uint32_t n, std::uint32_t k)
{
    std::vector<float> c(static_cast<std::size_t>(m) * n, 0.0F);
    for (std::uint32_t row = 0; row < m; ++row) {
        for (std::uint32_t col = 0; col < n; ++col) {
            double sum = 0.0;
            for (std::uint32_t inner = 0; inner < k; ++inner) {
                sum += static_cast<double>(a[row * k + inner]) *
                       static_cast<double>(b[inner * n + col]);
            }
            c[static_cast<std::size_t>(row) * n + col] =
                static_cast<float>(sum);
        }
    }
    return c;
}

std::vector<float> make_values(std::size_t count, std::uint32_t seed)
{
    std::vector<float> values(count);
    std::uint32_t state = seed;
    for (float& value : values) {
        state = state * 1664525U + 1013904223U;
        value = static_cast<float>(static_cast<int>(state >> 8U) % 2001 - 1000) /
                1000.0F;
    }
    return values;
}

} // namespace

TEST(VulkanComputeTest, ReportsDeviceAndMemoryHonestly)
{
    VulkanCompute compute;
    if (!compute.available()) {
        GTEST_SKIP() << "Vulkan compute unavailable: " << compute.info().error;
    }
    EXPECT_FALSE(compute.info().device.empty());
    EXPECT_GT(compute.info().device_local_bytes, 0U);
    EXPECT_EQ(compute.info().allocation_count, 0U);
    EXPECT_EQ(compute.info().allocated_bytes, 0U);
}

TEST(VulkanComputeTest, GpuMatmulMatchesCpuAndReusesBuffers)
{
    VulkanCompute compute;
    if (!compute.available()) {
        GTEST_SKIP() << "Vulkan compute unavailable: " << compute.info().error;
    }

    for (const auto& shape : {std::array<std::uint32_t, 3>{37, 53, 29},
                              std::array<std::uint32_t, 3>{64, 48, 96},
                              std::array<std::uint32_t, 3>{16, 16, 16}}) {
        const std::uint32_t m = shape[0];
        const std::uint32_t n = shape[1];
        const std::uint32_t k = shape[2];
        const auto a = make_values(static_cast<std::size_t>(m) * k, 7U + m);
        const auto b = make_values(static_cast<std::size_t>(k) * n, 11U + n);
        std::vector<float> gpu(static_cast<std::size_t>(m) * n, 0.0F);
        const auto reference = cpu_matmul(a, b, m, n, k);

        const VulkanMatmulResult result =
            compute.matmul_f32(a.data(), b.data(), gpu.data(), m, n, k);
        ASSERT_TRUE(result.ok) << result.error;
        EXPECT_GT(compute.info().allocation_count, 0U);
        EXPECT_GT(compute.info().allocated_bytes, 0U);

        float max_error = 0.0F;
        for (std::size_t i = 0; i < gpu.size(); ++i) {
            max_error = std::max(max_error, std::fabs(gpu[i] - reference[i]));
        }
        EXPECT_LT(max_error, 2.0e-4F) << "m=" << m << " n=" << n << " k=" << k;
    }
}

TEST(VulkanComputeTest, RejectsInvalidArguments)
{
    VulkanCompute compute;
    if (!compute.available()) {
        GTEST_SKIP() << "Vulkan compute unavailable: " << compute.info().error;
    }
    float value = 0.0F;
    const VulkanMatmulResult null_input =
        compute.matmul_f32(nullptr, &value, &value, 1, 1, 1);
    EXPECT_FALSE(null_input.ok);
    EXPECT_FALSE(null_input.error.empty());
    const VulkanMatmulResult zero_dim =
        compute.matmul_f32(&value, &value, &value, 0, 1, 1);
    EXPECT_FALSE(zero_dim.ok);
    EXPECT_FALSE(zero_dim.error.empty());
}
