#include "nexus/runtime/error.h"
#include "nexus/runtime/kv_cache.h"
#include "nexus/runtime/memory_pool.h"

#include <gtest/gtest.h>

#include <array>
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
    EXPECT_EQ(cache.memory_bytes(), 2ULL * 2 * 4 * 6 * sizeof(float));

    const std::array<float, 6> key{0, 1, 2, 3, 4, 5};
    const std::array<float, 6> value{10, 11, 12, 13, 14, 15};
    cache.write(0, 0, key.data(), value.data());
    cache.set_length(1);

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
        EXPECT_EQ(cache.memory_bytes(), 1ULL * 2 * 8 * 8 * sizeof(float));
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
