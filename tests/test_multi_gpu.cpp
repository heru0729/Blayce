#include "nexus/runtime/multi_gpu.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace nexus::runtime;

namespace {

VulkanDeviceInfo device(const std::string& name, std::uint64_t memory)
{
    VulkanDeviceInfo info;
    info.available = true;
    info.compute_queue = true;
    info.name = name;
    info.device_local_memory_bytes = memory;
    return info;
}

} // namespace

TEST(MultiGpuPlanTest, PipelineSplitsContiguousLayers)
{
    const std::vector<VulkanDeviceInfo> devices{
        device("gpu0", 250), device("gpu1", 250)};
    const std::vector<std::uint64_t> layers{100, 100, 100, 100};
    const auto plan = plan_pipeline_parallelism(devices, layers, 10, 0);
    ASSERT_TRUE(plan.feasible);
    EXPECT_EQ(plan.strategy, ParallelismStrategy::pipeline);
    ASSERT_EQ(plan.layer_device.size(), 4U);
    EXPECT_EQ(plan.layer_device[0], 0);
    EXPECT_EQ(plan.layer_device[1], 0);
    EXPECT_EQ(plan.layer_device[2], 1);
    EXPECT_EQ(plan.layer_device[3], 1);
    EXPECT_TRUE(plan.requires_inter_device_transfer);
    EXPECT_EQ(plan.devices[0].assigned_bytes, 220U);
    EXPECT_EQ(plan.devices[1].assigned_bytes, 220U);
}

TEST(MultiGpuPlanTest, PipelineRejectsInsufficientMemory)
{
    const std::vector<VulkanDeviceInfo> devices{device("gpu0", 100)};
    const std::vector<std::uint64_t> layers{100, 100};
    const auto plan = plan_pipeline_parallelism(devices, layers, 10, 0);
    EXPECT_FALSE(plan.feasible);
    EXPECT_FALSE(plan.reason.empty());
}

TEST(MultiGpuPlanTest, TensorPlanSplitsEachLayer)
{
    const std::vector<VulkanDeviceInfo> devices{
        device("gpu0", 250), device("gpu1", 250)};
    const std::vector<std::uint64_t> layers{100, 100, 100, 100};
    const auto plan = plan_tensor_parallelism(devices, layers, 10, 0);
    ASSERT_TRUE(plan.feasible);
    EXPECT_EQ(plan.strategy, ParallelismStrategy::tensor);
    EXPECT_EQ(plan.devices[0].assigned_bytes, 220U);
    EXPECT_EQ(plan.devices[1].assigned_bytes, 220U);
    EXPECT_TRUE(plan.requires_inter_device_transfer);
}

TEST(MultiGpuPlanTest, TensorPlanRejectsTooSmallShard)
{
    const std::vector<VulkanDeviceInfo> devices{device("gpu0", 10)};
    const std::vector<std::uint64_t> layers{100};
    const auto plan = plan_tensor_parallelism(devices, layers, 10, 0);
    EXPECT_FALSE(plan.feasible);
}

TEST(MultiGpuPlanTest, HybridFallsBackToCpuForRemainingLayers)
{
    const std::vector<VulkanDeviceInfo> devices{device("gpu0", 150)};
    const std::vector<std::uint64_t> layers{100, 100, 100, 100};
    const auto plan = plan_hybrid(devices, layers, 10, 0, 400);
    ASSERT_TRUE(plan.feasible);
    EXPECT_EQ(plan.strategy, ParallelismStrategy::hybrid);
    EXPECT_EQ(plan.layer_device[0], 0);
    EXPECT_EQ(plan.layer_device[1], -1);
    EXPECT_TRUE(plan.requires_inter_device_transfer);
    EXPECT_NE(plan.reason.find("CPU"), std::string::npos);
}

TEST(MultiGpuPlanTest, HybridCanPlanCpuOnly)
{
    const std::vector<VulkanDeviceInfo> devices{};
    const std::vector<std::uint64_t> layers{100, 100};
    const auto plan = plan_hybrid(devices, layers, 10, 0, 220);
    ASSERT_TRUE(plan.feasible);
    EXPECT_EQ(plan.layer_device[0], -1);
    EXPECT_EQ(plan.layer_device[1], -1);
    EXPECT_FALSE(plan.requires_inter_device_transfer);
    EXPECT_NE(plan.reason.find("CPU-only"), std::string::npos);
}

TEST(MultiGpuPlanTest, HandlesZeroByteModelWithoutDivisionByZero)
{
    const std::vector<VulkanDeviceInfo> devices{device("gpu0", 0)};
    const std::vector<std::uint64_t> layers{0, 0};
    const auto plan = plan_pipeline_parallelism(devices, layers, 0, 0);
    EXPECT_TRUE(plan.feasible);
    EXPECT_EQ(plan.reason, "zero-byte model");
}

TEST(MultiGpuPlanTest, HandlesRealisticGiBValuesWithoutOverflow)
{
    constexpr std::uint64_t mib = 1024ULL * 1024ULL;
    const std::vector<VulkanDeviceInfo> devices{
        device("gpu0", 6ULL * 1024 * mib), device("gpu1", 6ULL * 1024 * mib)};
    const std::vector<std::uint64_t> layers(32, 128ULL * mib);
    const auto plan =
        plan_pipeline_parallelism(devices, layers, 32ULL * mib, 512ULL * mib);
    ASSERT_TRUE(plan.feasible);
    EXPECT_EQ(plan.strategy, ParallelismStrategy::pipeline);
    EXPECT_EQ(plan.layer_device.size(), 32U);
    EXPECT_FALSE(plan.devices[0].assigned_bytes == 0);
    EXPECT_FALSE(plan.devices[1].assigned_bytes == 0);
    EXPECT_FALSE(plan.execution_available);
}

TEST(MultiGpuPlanTest, TensorPlanKeepsLayerCountAndHybridTotals)
{
    const std::vector<VulkanDeviceInfo> devices{
        device("gpu0", 250), device("gpu1", 250)};
    const std::vector<std::uint64_t> layers{100, 100};
    const auto tensor = plan_tensor_parallelism(devices, layers, 10, 0);
    ASSERT_TRUE(tensor.feasible);
    EXPECT_EQ(tensor.layer_device.size(), layers.size());
    const auto hybrid = plan_hybrid(devices, layers, 10, 0, 400);
    ASSERT_TRUE(hybrid.feasible);
    EXPECT_EQ(hybrid.total_weight_bytes, 200U);
    EXPECT_EQ(hybrid.total_kv_bytes, 20U);
    EXPECT_EQ(hybrid.devices[0].source_index, 0U);
}

TEST(MultiGpuPlanTest, DescribePlanIsDeterministic)
{
    const std::vector<VulkanDeviceInfo> devices{device("gpu0", 250)};
    const std::vector<std::uint64_t> layers{100};
    const auto plan = plan_pipeline_parallelism(devices, layers, 10, 0);
    const std::string text = describe_plan(plan);
    EXPECT_NE(text.find("feasible=yes"), std::string::npos);
    EXPECT_NE(text.find("gpu0"), std::string::npos);
}
