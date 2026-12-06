#include "transformer/attention.hpp"

#include "nexus/runtime/error.h"
#include "nexus/runtime/kv_cache.h"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace nexus::runtime;
using nexus::runtime::detail::apply_rope;
using nexus::runtime::detail::attention_last_token;
using nexus::runtime::detail::RopeLayout;

TEST(RopeTest, NeoXRotatesHalfSplitPairs)
{
    float data[4]{1.0F, 0.0F, 2.0F, 0.0F};
    apply_rope(data, 1, 4, 4, 1, 10000.0F, RopeLayout::neox);
    EXPECT_NEAR(data[0], std::cos(1.0F) - 2.0F * std::sin(1.0F), 1.0e-6);
    EXPECT_NEAR(data[2], 2.0F * std::cos(1.0F) + std::sin(1.0F), 1.0e-6);
    EXPECT_NEAR(data[1], 0.0F, 1.0e-7);
    EXPECT_NEAR(data[3], 0.0F, 1.0e-7);
}

TEST(RopeTest, RotatesAdjacentPairsWithReferenceFormula)
{
    constexpr float kFreqBase = 10000.0F;
    float data[4]{1.0F, 0.0F, 2.0F, 0.0F};
    apply_rope(data, 1, 4, 4, 1, kFreqBase);

    EXPECT_NEAR(data[0], std::cos(1.0F), 1.0e-6);
    EXPECT_NEAR(data[1], std::sin(1.0F), 1.0e-6);
    EXPECT_NEAR(data[2], 2.0F * std::cos(0.01F), 1.0e-6);
    EXPECT_NEAR(data[3], 2.0F * std::sin(0.01F), 1.0e-6);
}

TEST(RopeTest, PositionZeroIsIdentity)
{
    float data[6]{0.5F, -1.0F, 2.0F, 3.0F, -4.0F, 5.0F};
    const std::array<float, 6> original{0.5F, -1.0F, 2.0F, 3.0F, -4.0F, 5.0F};
    apply_rope(data, 1, 6, 6, 0, 10000.0F);
    for (std::size_t i = 0; i < original.size(); ++i) {
        EXPECT_NEAR(data[i], original[i], 1.0e-7);
    }
}

TEST(RopeTest, LeavesChannelsBeyondRopeDimensionUnchanged)
{
    float data[4]{1.0F, 2.0F, 3.0F, 4.0F};
    apply_rope(data, 1, 4, 2, 7, 10000.0F);
    EXPECT_EQ(data[2], 3.0F);
    EXPECT_EQ(data[3], 4.0F);
}

TEST(RopeTest, AppliesPerHeadIndependently)
{
    float data[8]{1.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F, 0.0F};
    apply_rope(data, 2, 4, 4, 1, 10000.0F);
    EXPECT_NEAR(data[0], std::cos(1.0F), 1.0e-6);
    EXPECT_NEAR(data[1], std::sin(1.0F), 1.0e-6);
    EXPECT_NEAR(data[4], 2.0F * std::cos(1.0F), 1.0e-6);
    EXPECT_NEAR(data[5], 2.0F * std::sin(1.0F), 1.0e-6);
}

TEST(RopeTest, RejectsInvalidArguments)
{
    float data[4]{};
    EXPECT_THROW(apply_rope(nullptr, 1, 4, 4, 1, 10000.0F), Error);
    EXPECT_THROW(apply_rope(data, 1, 4, 3, 1, 10000.0F), Error);
    EXPECT_THROW(apply_rope(data, 1, 4, 6, 1, 10000.0F), Error);
    EXPECT_THROW(apply_rope(data, 1, 4, 4, 1, 0.0F), Error);
    EXPECT_THROW(apply_rope(data, 1, 4, 4, 1, std::nanf("")), Error);
}

TEST(AttentionTest, CausalSoftmaxAndValueWeighting)
{
    KVCache cache(1, 2, 2, 4);
    const std::array<float, 4> key0{1.0F, 0.0F, 0.0F, 1.0F};
    const std::array<float, 4> value0{1.0F, 0.0F, 0.0F, 1.0F};
    cache.write(0, 0, key0.data(), value0.data());

    const std::array<float, 4> key1{0.0F, 1.0F, 1.0F, 0.0F};
    const std::array<float, 4> value1{2.0F, 0.0F, 0.0F, 2.0F};
    cache.write(0, 1, key1.data(), value1.data());

    const std::array<float, 4> query{1.0F, 0.0F, 0.0F, 1.0F};
    float scores[2]{};
    float out[4]{};
    attention_last_token(query.data(), 1, 0, cache, 2, 2, 2, 1.0F, scores, out);

    const float e = std::exp(1.0F);
    const float w0 = e / (1.0F + e);
    const float w1 = 1.0F / (1.0F + e);
    EXPECT_NEAR(out[0], w0 * 1.0F + w1 * 2.0F, 1.0e-5);
    EXPECT_NEAR(out[1], 0.0F, 1.0e-6);
    EXPECT_NEAR(out[2], 0.0F, 1.0e-6);
    EXPECT_NEAR(out[3], w0 * 1.0F + w1 * 2.0F, 1.0e-5);
}

TEST(AttentionTest, PositionLimitsCausalWindow)
{
    KVCache cache(1, 1, 2, 4);
    const std::array<float, 2> key{1.0F, 0.0F};
    const std::array<float, 2> value{1.0F, 2.0F};
    cache.write(0, 0, key.data(), value.data());
    cache.write(0, 1, key.data(), value.data());
    cache.write(0, 2, key.data(), value.data());
    // Position 2 contains values that would change the output if not masked.
    std::array<float, 2> future_value{100.0F, 100.0F};
    cache.write(0, 2, key.data(), future_value.data());

    const std::array<float, 2> query{1.0F, 0.0F};
    float scores[2]{};
    float out[2]{};
    attention_last_token(query.data(), 0, 0, cache, 1, 1, 2, 1.0F, scores, out);
    EXPECT_NEAR(out[0], 1.0F, 1.0e-6);
    EXPECT_NEAR(out[1], 2.0F, 1.0e-6);
}

TEST(AttentionTest, GqaRepeatsKvHeads)
{
    KVCache cache(1, 2, 2, 4);
    const std::array<float, 4> key0{1.0F, 0.0F, 0.0F, 1.0F};
    const std::array<float, 4> value0{1.0F, 2.0F, 3.0F, 4.0F};
    cache.write(0, 0, key0.data(), value0.data());

    const std::array<float, 8> query{1.0F, 0.0F, 1.0F, 0.0F,
                                     0.0F, 1.0F, 0.0F, 1.0F};
    float scores[1]{};
    float out[8]{};
    attention_last_token(query.data(), 0, 0, cache, 4, 2, 2, 1.0F, scores, out);

    EXPECT_NEAR(out[0], 1.0F, 1.0e-6);
    EXPECT_NEAR(out[1], 2.0F, 1.0e-6);
    EXPECT_NEAR(out[2], 1.0F, 1.0e-6);
    EXPECT_NEAR(out[3], 2.0F, 1.0e-6);
    EXPECT_NEAR(out[4], 3.0F, 1.0e-6);
    EXPECT_NEAR(out[5], 4.0F, 1.0e-6);
    EXPECT_NEAR(out[6], 3.0F, 1.0e-6);
    EXPECT_NEAR(out[7], 4.0F, 1.0e-6);
}

TEST(AttentionTest, PagedCacheMatchesAcrossPageSizes)
{
    constexpr std::uint32_t kCapacity = 8;
    std::array<float, 4> query{0.5F, -0.25F, 0.75F, 0.125F};
    std::array<float, 2> key{};
    std::array<float, 2> value{};
    std::array<float, kCapacity> scores{};
    std::array<float, 4> reference{};

    const std::array<std::uint32_t, 5> page_sizes{1, 2, 3, 4, 8};
    for (std::size_t page_index = 0; page_index < page_sizes.size();
         ++page_index) {
        KVCache cache(2, 1, 2, kCapacity, page_sizes[page_index]);
        for (std::uint32_t position = 0; position < kCapacity; ++position) {
            for (std::uint32_t layer = 0; layer < 2; ++layer) {
                for (std::uint32_t i = 0; i < 2; ++i) {
                    key[i] = static_cast<float>(position) +
                             static_cast<float>(i) * 0.5F +
                             static_cast<float>(layer) * 0.25F;
                    value[i] = 1.0F + static_cast<float>(position) * 0.125F -
                               static_cast<float>(i) * 0.5F +
                               static_cast<float>(layer) * 0.75F;
                }
                cache.write(layer, position, key.data(), value.data());
            }
        }
        cache.set_length(kCapacity);

        std::array<float, 4> out{};
        attention_last_token(query.data(), kCapacity - 1, 0, cache, 2, 1, 2, 0.5F,
                             scores.data(), out.data());
        if (page_index == 0) {
            reference = out;
        } else {
            for (std::size_t i = 0; i < out.size(); ++i) {
                EXPECT_NEAR(out[i], reference[i], 1.0e-6)
                    << "page size " << page_sizes[page_index];
            }
        }
    }
}

TEST(AttentionTest, RejectsInvalidArguments)
{
    KVCache cache(1, 1, 2, 2);
    const std::array<float, 2> row{1.0F, 0.0F};
    cache.write(0, 0, row.data(), row.data());
    float scores[2]{};
    float out[2]{};
    const std::array<float, 3> invalid_query{1.0F, 2.0F, 3.0F};

    EXPECT_THROW(attention_last_token(nullptr, 0, 0, cache, 1, 1, 2, 1.0F, scores,
                                      out),
                 Error);
    EXPECT_THROW(attention_last_token(invalid_query.data(), 0, 0, cache, 3, 2, 2,
                                      1.0F, scores, out),
                 Error);
    EXPECT_THROW(attention_last_token(row.data(), 2, 0, cache, 1, 1, 2, 1.0F, scores,
                                      out),
                 Error);
    EXPECT_THROW(attention_last_token(row.data(), 0, 1, cache, 1, 1, 2, 1.0F, scores,
                                      out),
                 Error);
}
