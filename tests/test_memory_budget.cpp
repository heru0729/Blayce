#include "core/gpu_memory.hpp"

#include <gtest/gtest.h>

#include <string>
#include <utility>

namespace {

using nexus::runtime::detail::GpuMemoryManager;
using nexus::runtime::detail::GpuMemoryReservation;

class GpuMemoryManagerTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        GpuMemoryManager::instance().reset_for_tests();
    }

    void TearDown() override
    {
        GpuMemoryManager::instance().reset_for_tests();
    }
};

TEST_F(GpuMemoryManagerTest, ReservesAndReleasesProcessBudget)
{
    auto& manager = GpuMemoryManager::instance();
    std::string error;
    EXPECT_TRUE(manager.reserve(400, 1000, error));
    EXPECT_EQ(manager.reserved_bytes(), 400U);
    EXPECT_EQ(manager.available_bytes(1000), 600U);

    GpuMemoryReservation second;
    EXPECT_TRUE(second.reserve(600, 1000, error));
    EXPECT_EQ(manager.reserved_bytes(), 1000U);
    EXPECT_EQ(manager.available_bytes(1000), 0U);

    EXPECT_FALSE(manager.reserve(1, 1000, error));
    EXPECT_NE(error.find("process limit"), std::string::npos);

    second.release();
    EXPECT_EQ(manager.reserved_bytes(), 400U);
    manager.release(400);
    EXPECT_EQ(manager.reserved_bytes(), 0U);
}

TEST_F(GpuMemoryManagerTest, RejectsSingleRequestAboveLimit)
{
    auto& manager = GpuMemoryManager::instance();
    std::string error;
    EXPECT_FALSE(manager.reserve(1001, 1000, error));
    EXPECT_EQ(manager.reserved_bytes(), 0U);
    EXPECT_NE(error.find("exceeds"), std::string::npos);
}

TEST_F(GpuMemoryManagerTest, ReservationOwnsLifetime)
{
    auto& manager = GpuMemoryManager::instance();
    std::string error;
    {
        GpuMemoryReservation reservation;
        ASSERT_TRUE(reservation.reserve(256, 512, error));
        EXPECT_EQ(manager.reserved_bytes(), 256U);
        EXPECT_EQ(reservation.bytes(), 256U);
    }
    EXPECT_EQ(manager.reserved_bytes(), 0U);

    GpuMemoryReservation moved_from;
    ASSERT_TRUE(moved_from.reserve(128, 512, error));
    GpuMemoryReservation moved_to(std::move(moved_from));
    EXPECT_EQ(moved_from.bytes(), 0U);
    EXPECT_EQ(moved_to.bytes(), 128U);
    EXPECT_EQ(manager.reserved_bytes(), 128U);
    moved_to.release();
    EXPECT_EQ(manager.reserved_bytes(), 0U);
}

} // namespace
