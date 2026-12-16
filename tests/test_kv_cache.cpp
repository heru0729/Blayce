#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/kv_cache.h"
#include "nexus/runtime/memory_pool.h"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace nexus::runtime;

TEST(KVCacheTest, StoresAndReadsKeyValueRows)
{
    KVCache cache(2, 2, 3, 4);
    EXPECT_EQ(cache.layer_count(), 2U);
    EXPECT_EQ(cache.kv_head_count(), 2U);
    EXPECT_EQ(cache.head_dim(), 3U);
    EXPECT_EQ(cache.kv_dim(), 6U);
    EXPECT_EQ(cache.capacity(), 4U);
    EXPECT_EQ(cache.length(), 0U);
    EXPECT_EQ(cache.page_size(), 4U);
    EXPECT_EQ(cache.memory_bytes(), 0U);
    EXPECT_EQ(cache.capacity_bytes(), 2ULL * 2 * 4 * 6 * sizeof(float));

    const std::array<float, 6> key{0, 1, 2, 3, 4, 5};
    const std::array<float, 6> value{10, 11, 12, 13, 14, 15};
    cache.write(0, 0, key.data(), value.data());
    cache.set_length(1);
    EXPECT_EQ(cache.memory_bytes(), cache.capacity_bytes());

    const float* cached_key = cache.key(0, 0);
    const float* cached_value = cache.value(0, 0);
    for (std::size_t i = 0; i < key.size(); ++i) {
        EXPECT_FLOAT_EQ(cached_key[i], key[i]);
        EXPECT_FLOAT_EQ(cached_value[i], value[i]);
    }
    EXPECT_FLOAT_EQ(cache.key(0, 0)[5], 5.0F);
    EXPECT_FLOAT_EQ(cache.value(0, 0)[0], 10.0F);

    // Another layer must not alias layer 0.
    EXPECT_NE(cache.key(0, 0), cache.key(1, 0));
    EXPECT_NE(cache.value(0, 0), cache.value(1, 0));
}

TEST(KVCacheTest, WritesAtArbitraryPositionsAndTracksLength)
{
    KVCache cache(1, 1, 2, 4);
    const std::array<float, 2> key{1, 2};
    const std::array<float, 2> value{3, 4};
    cache.write(0, 0, key.data(), value.data());
    cache.write(0, 1, key.data(), value.data());
    cache.write(0, 3, key.data(), value.data());
    cache.set_length(2);
    EXPECT_EQ(cache.length(), 2U);

    cache.set_length(4);
    EXPECT_EQ(cache.length(), 4U);
    cache.set_length(1);
    EXPECT_EQ(cache.length(), 1U);
    cache.reset();
    EXPECT_EQ(cache.length(), 0U);
}

TEST(KVCacheTest, RejectsInvalidAccess)
{
    KVCache cache(2, 1, 2, 3);
    const float row[2]{0, 0};
    EXPECT_THROW(cache.write(2, 0, row, row), Error);
    EXPECT_THROW(cache.write(0, 3, row, row), Error);
    EXPECT_THROW(cache.write(0, 0, nullptr, row), Error);
    EXPECT_THROW(cache.key(2, 0), Error);
    EXPECT_THROW(cache.value(0, 3), Error);
    EXPECT_THROW(cache.set_length(4), Error);
    EXPECT_THROW(KVCache(0, 1, 1, 1), Error);
    EXPECT_THROW(KVCache(1, 1, 1, 0), Error);
}

TEST(KVCacheTest, MemoryIsAccountedByPool)
{
    MemoryPool pool(64);
    {
        KVCache cache(1, 2, 4, 8, pool);
        const std::uint64_t full_bytes = 1ULL * 2 * 8 * 8 * sizeof(float);
        EXPECT_EQ(cache.memory_bytes(), 0U);
        EXPECT_EQ(cache.capacity_bytes(), full_bytes);
        EXPECT_EQ(pool.stats().live_bytes, 0U);

        const std::array<float, 8> row{};
        cache.write(0, 0, row.data(), row.data());
        EXPECT_EQ(cache.memory_bytes(), full_bytes);
        EXPECT_GE(pool.stats().live_bytes, cache.memory_bytes());
        EXPECT_EQ(cache.pool_live_bytes(), pool.stats().live_bytes);
    }
    EXPECT_EQ(pool.stats().live_allocations, 0U);
    EXPECT_EQ(pool.stats().live_bytes, 0U);
}

TEST(KVCacheTest, InitialStorageIsZero)
{
    KVCache cache(1, 1, 2, 2);
    for (std::uint32_t position = 0; position < 2; ++position) {
        EXPECT_FLOAT_EQ(cache.key(0, position)[0], 0.0F);
        EXPECT_FLOAT_EQ(cache.value(0, position)[1], 0.0F);
    }
}

TEST(KVCacheTest, AllocatesPagesOnDemandAcrossPageBoundaries)
{
    MemoryPool pool(64);
    KVCache cache(2, 1, 2, 10, pool, 4);
    EXPECT_EQ(cache.page_size(), 4U);
    EXPECT_EQ(cache.page_capacity(), 3U);

    auto stats = cache.page_stats();
    EXPECT_EQ(stats.logical_pages, 3U);
    EXPECT_EQ(stats.allocated_pages, 0U);
    EXPECT_EQ(stats.mapped_pages, 0U);
    EXPECT_EQ(stats.allocation_count, 0U);
    EXPECT_EQ(cache.memory_bytes(), 0U);

    const std::array<float, 2> row_a{1.0F, 2.0F};
    const std::array<float, 2> row_b{3.0F, 4.0F};
    cache.write(0, 0, row_a.data(), row_b.data());
    cache.write(1, 3, row_b.data(), row_a.data());
    stats = cache.page_stats();
    EXPECT_EQ(stats.allocated_pages, 1U);
    EXPECT_EQ(stats.mapped_pages, 1U);
    EXPECT_EQ(stats.allocation_count, 1U);
    EXPECT_EQ(cache.memory_bytes(), cache.capacity_bytes() / 3U);

    // Position 4 starts a new page.
    cache.write(0, 4, row_b.data(), row_a.data());
    stats = cache.page_stats();
    EXPECT_EQ(stats.allocated_pages, 2U);
    EXPECT_EQ(stats.mapped_pages, 2U);
    EXPECT_EQ(stats.allocation_count, 2U);
    EXPECT_EQ(stats.internal_fragmentation_slots, 3U);

    EXPECT_FLOAT_EQ(cache.key(0, 0)[0], 1.0F);
    EXPECT_FLOAT_EQ(cache.value(0, 0)[1], 4.0F);
    EXPECT_FLOAT_EQ(cache.key(1, 3)[0], 3.0F);
    EXPECT_FLOAT_EQ(cache.value(1, 3)[1], 2.0F);
    EXPECT_FLOAT_EQ(cache.key(0, 4)[0], 3.0F);
    EXPECT_NE(cache.key_page(0, 0), cache.key_page(0, 1));
    EXPECT_FLOAT_EQ(cache.key_page(0, 1)[0], 3.0F);
}

TEST(KVCacheTest, ResetReusesPagesWithoutNewAllocations)
{
    MemoryPool pool(64);
    KVCache cache(1, 1, 2, 8, pool, 4);
    std::array<float, 2> row{1.0F, 2.0F};
    for (std::uint32_t position = 0; position < 8; ++position) {
        row[0] = static_cast<float>(position);
        cache.write(0, position, row.data(), row.data());
    }
    const auto allocated = cache.page_stats();
    EXPECT_EQ(allocated.allocated_pages, 2U);
    EXPECT_EQ(allocated.allocation_count, 2U);
    const std::uint64_t bytes = cache.memory_bytes();

    cache.reset();
    auto stats = cache.page_stats();
    EXPECT_EQ(stats.mapped_pages, 0U);
    EXPECT_EQ(stats.free_pages, 2U);
    EXPECT_EQ(stats.allocated_pages, 2U);
    EXPECT_EQ(stats.release_count, 2U);
    EXPECT_EQ(cache.memory_bytes(), bytes);
    EXPECT_EQ(cache.internal_fragmentation_slots(), 0U);

    row[0] = 42.0F;
    cache.write(0, 0, row.data(), row.data());
    stats = cache.page_stats();
    EXPECT_EQ(stats.allocated_pages, 2U);
    EXPECT_EQ(stats.allocation_count, 2U);
    EXPECT_EQ(stats.reuse_count, 1U);
    EXPECT_FLOAT_EQ(cache.key(0, 0)[0], 42.0F);
    // The reused page was cleared; positions that were not rewritten read zero.
    EXPECT_FLOAT_EQ(cache.key(0, 1)[0], 0.0F);
}

TEST(KVCacheTest, ReleaseReturnsPagesToPoolAndCacheRemainsUsable)
{
    MemoryPool pool(64);
    KVCache cache(1, 1, 2, 8, pool, 4);
    const std::array<float, 2> row{1.0F, 2.0F};
    cache.write(0, 0, row.data(), row.data());
    EXPECT_GT(cache.memory_bytes(), 0U);
    EXPECT_GT(cache.pool_live_bytes(), 0U);

    cache.release();
    EXPECT_EQ(cache.memory_bytes(), 0U);
    EXPECT_EQ(cache.page_stats().allocated_pages, 0U);
    EXPECT_EQ(cache.pool_live_bytes(), 0U);

    cache.write(0, 5, row.data(), row.data());
    EXPECT_GT(cache.memory_bytes(), 0U);
    EXPECT_EQ(cache.page_stats().allocation_count, 2U);
    EXPECT_FLOAT_EQ(cache.key(0, 5)[0], 1.0F);
}

TEST(KVCacheTest, RejectsInvalidPageConfiguration)
{
    MemoryPool pool(64);
    const float row[2]{0, 0};
    EXPECT_THROW(KVCache(1, 1, 1, 4, pool, 0), Error);
    KVCache clamped(1, 1, 1, 4, pool, 64);
    EXPECT_EQ(clamped.page_size(), 4U);
    EXPECT_THROW(clamped.write(0, 4, row, row), Error);
    EXPECT_THROW(clamped.key_page(0, 1), Error);
}

TEST(KVCacheTest, ExceptionsDoNotLeakPages)
{
    MemoryPool pool(64);
    {
        KVCache cache(1, 1, 2, 8, pool, 4);
        const std::array<float, 2> row{1.0F, 2.0F};
        cache.write(0, 0, row.data(), row.data());
        EXPECT_GT(pool.stats().live_bytes, 0U);
        EXPECT_THROW(cache.write(0, 8, row.data(), row.data()), Error);
        EXPECT_THROW(cache.set_length(9), Error);
        EXPECT_NO_THROW(cache.write(0, 5, row.data(), row.data()));
        EXPECT_EQ(cache.page_stats().allocated_pages, 2U);
    }
    EXPECT_EQ(pool.stats().live_allocations, 0U);
    EXPECT_EQ(pool.stats().live_bytes, 0U);
}

TEST(KVCacheTest, F16StorageHalvesBytesAndRoundTripsWithinHalfPrecision)
{
    MemoryPool pool(64);
    KVCache f32_cache(2, 2, 4, 16, pool, 4, KvCacheDType::f32);
    KVCache f16_cache(2, 2, 4, 16, pool, 4, KvCacheDType::f16);
    EXPECT_EQ(f16_cache.dtype(), KvCacheDType::f16);
    EXPECT_EQ(f16_cache.element_bytes(), 2U);
    EXPECT_EQ(f16_cache.capacity_bytes() * 2, f32_cache.capacity_bytes());

    // Values spanning typical K/V magnitudes, including subnormals and
    // values that are not exactly representable in half precision.
    const std::array<float, 8> key{0.0F, 1.0F, -1.5F, 0.1F,
                                   3.14159F, -0.0001F, 100.0F, 65504.0F};
    const std::array<float, 8> value{-2.5F, 0.333333F, 1.0e-5F, -0.0F,
                                     42.0F, -7.75F, 0.5F, -123.456F};
    f16_cache.write(1, 5, key.data(), value.data());
    EXPECT_EQ(f16_cache.memory_bytes() * 2,
              2ULL * 2 * 4 * 8 * sizeof(float));

    std::array<float, 8> read_key{};
    std::array<float, 8> read_value{};
    f16_cache.read_key(1, 5, read_key.data());
    f16_cache.read_value(1, 5, read_value.data());
    for (std::size_t i = 0; i < key.size(); ++i) {
        // Stored value must be exactly the half rounding of the input.
        EXPECT_FLOAT_EQ(read_key[i], half_to_float(float_to_half(key[i])));
        EXPECT_FLOAT_EQ(read_value[i],
                        half_to_float(float_to_half(value[i])));
        // Relative error bound for normal-range values: 2^-11.
        if (std::abs(key[i]) > 0.001F) {
            EXPECT_LE(std::abs(read_key[i] - key[i]) / std::abs(key[i]),
                      0.0005F);
        }
    }
    // Unwritten positions read as zero through the converting API.
    f16_cache.read_key(0, 0, read_key.data());
    EXPECT_FLOAT_EQ(read_key[0], 0.0F);
}

TEST(KVCacheTest, F16RejectsDirectF32RowAccess)
{
    KVCache cache(1, 1, 2, 4, KvCacheDType::f16);
    const std::array<float, 2> row{1.0F, 2.0F};
    cache.write(0, 0, row.data(), row.data());
    EXPECT_THROW(cache.key(0, 0), Error);
    EXPECT_THROW(cache.value(0, 0), Error);
    EXPECT_THROW(cache.key_page(0, 0), Error);
    EXPECT_THROW(cache.value_page(0, 0), Error);
    // The f16 page accessors expose the raw half bits.
    const std::uint16_t* page = cache.key_page_f16(0, 0);
    EXPECT_EQ(page[0], float_to_half(1.0F));
    EXPECT_EQ(page[1], float_to_half(2.0F));

    KVCache f32_cache(1, 1, 2, 4);
    EXPECT_THROW(f32_cache.key_page_f16(0, 0), Error);
    EXPECT_THROW(f32_cache.value_page_f16(0, 0), Error);
}

TEST(KVCacheTest, F16PagesReuseAndClearLikeF32)
{
    MemoryPool pool(64);
    KVCache cache(1, 1, 2, 8, pool, 4, KvCacheDType::f16);
    const std::array<float, 2> row{3.0F, 4.0F};
    cache.write(0, 0, row.data(), row.data());
    const std::uint64_t bytes = cache.memory_bytes();
    cache.reset();
    cache.write(0, 1, row.data(), row.data());
    EXPECT_EQ(cache.memory_bytes(), bytes);
    EXPECT_EQ(cache.page_stats().reuse_count, 1U);
    std::array<float, 2> read{};
    cache.read_key(0, 0, read.data());
    EXPECT_FLOAT_EQ(read[0], 0.0F); // cleared on reuse
    cache.read_key(0, 1, read.data());
    EXPECT_FLOAT_EQ(read[0], 3.0F);
}
