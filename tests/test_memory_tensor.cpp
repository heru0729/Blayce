#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/memory_pool.h"
#include "nexus/runtime/shape.h"
#include "nexus/runtime/tensor.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <vector>

using namespace nexus::runtime;

TEST(MemoryPoolTest, AlignmentAndAccounting)
{
    MemoryPool pool(64);
    EXPECT_EQ(pool.alignment(), 64U);

    {
        const auto block = pool.allocate(100);
        ASSERT_NE(block, nullptr);
        EXPECT_EQ(reinterpret_cast<std::uintptr_t>(block.get()) % 64U, 0U);
        const auto stats = pool.stats();
        EXPECT_EQ(stats.live_allocations, 1U);
        EXPECT_EQ(stats.live_bytes, 100U);
        EXPECT_GE(stats.peak_live_bytes, 100U);
    }

    const auto stats = pool.stats();
    EXPECT_EQ(stats.live_allocations, 0U);
    EXPECT_EQ(stats.live_bytes, 0U);
    EXPECT_EQ(stats.allocation_count, 1U);
}

TEST(MemoryPoolTest, PeakTracksConcurrentAllocations)
{
    MemoryPool pool;
    auto first = pool.allocate(64);
    auto second = pool.allocate(128);
    EXPECT_GE(pool.stats().peak_live_bytes, 192U);
    first.reset();
    second.reset();
    EXPECT_EQ(pool.stats().live_bytes, 0U);
}

TEST(MemoryPoolTest, InvalidRequestsRejected)
{
    EXPECT_THROW(MemoryPool(3), Error);
    EXPECT_THROW(MemoryPool(4), Error);
    MemoryPool pool;
    EXPECT_THROW(pool.allocate(0), Error);
    EXPECT_THROW(pool.allocate(static_cast<std::size_t>(-1)), Error);
}

TEST(MemoryPoolTest, AllocationOutlivesPoolHandle)
{
    std::shared_ptr<void> block;
    {
        MemoryPool pool(64);
        block = pool.allocate(32);
    }
    ASSERT_NE(block, nullptr);
    std::memset(block.get(), 0xAB, 32);
}

TEST(MemoryPoolTest, MoveConstruction)
{
    MemoryPool original(64);
    MemoryPool moved(std::move(original));
    EXPECT_EQ(moved.alignment(), 64U);
    auto block = moved.allocate(16);
    EXPECT_NE(block, nullptr);
}

TEST(TensorTest, AllocateShapeAndZeroInit)
{
    MemoryPool pool(64);
    Tensor tensor = Tensor::allocate(Shape::matrix(2, 3), DType::f32, pool, true);
    ASSERT_TRUE(tensor.valid());
    EXPECT_EQ(tensor.numel(), 6U);
    EXPECT_EQ(tensor.storage_bytes(), 24U);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(tensor.data()) % 64U, 0U);
    for (std::size_t i = 0; i < tensor.numel(); ++i) {
        EXPECT_FLOAT_EQ(tensor.f32_data()[i], 0.0F);
    }

    tensor.fill(2.5F);
    for (std::size_t i = 0; i < tensor.numel(); ++i) {
        EXPECT_FLOAT_EQ(tensor.f32_data()[i], 2.5F);
    }
    tensor.zero();
    EXPECT_FLOAT_EQ(tensor.f32_data()[0], 0.0F);
}

TEST(TensorTest, FromF32ValidatesElementCount)
{
    const std::vector<float> values{1.0F, 2.0F, 3.0F, 4.0F};
    Tensor tensor = Tensor::from_f32(Shape::matrix(2, 2), values);
    EXPECT_FLOAT_EQ(tensor.f32_data()[3], 4.0F);
    EXPECT_THROW(Tensor::from_f32(Shape::matrix(2, 3), values), Error);
}

TEST(TensorTest, QuantizedLayoutValidation)
{
    MemoryPool pool;
    Tensor tensor = Tensor::allocate(Shape::matrix(2, 32), DType::q8_0, pool);
    EXPECT_EQ(tensor.storage_bytes(), 68U);
    EXPECT_TRUE(tensor.is_quantized());
    EXPECT_THROW(Tensor::allocate(Shape::matrix(2, 31), DType::q8_0, pool), Error);
}

TEST(TensorTest, WrapValidationAndReadOnly)
{
    std::vector<float> storage(4, 1.0F);
    Tensor view = Tensor::wrap(Shape::matrix(2, 2), DType::f32, storage.data(),
                               storage.size() * sizeof(float), {}, true);
    EXPECT_TRUE(view.is_read_only());
    const Tensor& const_view = view;
    EXPECT_FLOAT_EQ(const_view.f32_data()[0], 1.0F);
    EXPECT_THROW(view.data(), Error);
    EXPECT_THROW(view.fill(2.0F), Error);
    EXPECT_THROW(view.zero(), Error);

    EXPECT_THROW(Tensor::wrap(Shape::matrix(2, 2), DType::f32, storage.data(), 15),
                 Error);
    EXPECT_THROW(Tensor::wrap(Shape::matrix(2, 2), DType::f32, nullptr, 16), Error);
}

TEST(TensorTest, CloneIsIndependent)
{
    const std::vector<float> values{1.0F, 2.0F, 3.0F, 4.0F};
    Tensor original = Tensor::from_f32(Shape::matrix(2, 2), values);
    Tensor copy = original.clone();
    copy.f32_data()[0] = 99.0F;
    EXPECT_FLOAT_EQ(original.f32_data()[0], 1.0F);
    EXPECT_EQ(copy.shape(), original.shape());
}

TEST(TensorTest, DequantizeToF32)
{
    std::vector<std::uint8_t> block(34, 0);
    const std::uint16_t half = float_to_half(0.5F);
    std::memcpy(block.data(), &half, sizeof(half));
    for (std::size_t i = 0; i < 32; ++i) {
        block[2 + i] = static_cast<std::uint8_t>(static_cast<std::int8_t>(i));
    }

    Tensor quantized = Tensor::wrap(Shape::vector(32), DType::q8_0, block.data(),
                                    block.size(), {}, true);
    Tensor converted = quantized.to_f32();
    ASSERT_EQ(converted.dtype(), DType::f32);
    for (std::size_t i = 0; i < 32; ++i) {
        EXPECT_FLOAT_EQ(converted.f32_data()[i], 0.5F * static_cast<float>(i));
    }
}

TEST(TensorTest, LifetimeAccountingNoLeak)
{
    MemoryPool pool;
    {
        Tensor first = Tensor::allocate(Shape::vector(1000), DType::f32, pool);
        Tensor second = Tensor::allocate(Shape::matrix(32, 64), DType::q8_0, pool);
        EXPECT_EQ(pool.stats().live_allocations, 2U);
        EXPECT_GT(pool.stats().live_bytes, 0U);
    }
    EXPECT_EQ(pool.stats().live_allocations, 0U);
    EXPECT_EQ(pool.stats().live_bytes, 0U);
}
