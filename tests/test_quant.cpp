#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <vector>

using namespace nexus::runtime;
namespace {

void put_half(std::vector<std::uint8_t>& bytes, std::size_t offset, float value)
{
    const std::uint16_t half = float_to_half(value);
    std::memcpy(bytes.data() + offset, &half, sizeof(half));
}

} // namespace

TEST(QuantTest, Q8_0Decode)
{
    std::vector<std::uint8_t> block(34, 0);
    put_half(block, 0, 0.5F);
    for (int i = 0; i < 32; ++i) {
        block[2 + static_cast<std::size_t>(i)] =
            static_cast<std::uint8_t>(static_cast<std::int8_t>(i - 16));
    }

    float output[32]{};
    dequantize_row(DType::q8_0, block.data(), output, 32);
    for (int i = 0; i < 32; ++i) {
        EXPECT_FLOAT_EQ(output[i], 0.5F * static_cast<float>(i - 16));
    }
}

TEST(QuantTest, Q4_0Decode)
{
    std::vector<std::uint8_t> block(18, 0);
    put_half(block, 0, 2.0F);
    for (std::size_t i = 0; i < 16; ++i) {
        const std::uint8_t low = static_cast<std::uint8_t>(i & 0xF);
        const std::uint8_t high = static_cast<std::uint8_t>(15 - i);
        block[2 + i] = static_cast<std::uint8_t>(low | (high << 4));
    }

    float output[32]{};
    dequantize_row(DType::q4_0, block.data(), output, 32);
    for (std::size_t i = 0; i < 16; ++i) {
        const int low = static_cast<int>(i & 0xF) - 8;
        const int high = static_cast<int>(15 - i) - 8;
        EXPECT_FLOAT_EQ(output[i], 2.0F * static_cast<float>(low));
        EXPECT_FLOAT_EQ(output[i + 16], 2.0F * static_cast<float>(high));
    }
}

TEST(QuantTest, Q4_1Decode)
{
    std::vector<std::uint8_t> block(20, 0);
    put_half(block, 0, 0.5F);
    put_half(block, 2, 1.0F);
    for (std::size_t i = 0; i < 16; ++i) {
        block[4 + i] = static_cast<std::uint8_t>(0x0F | (0x00 << 4));
    }

    float output[32]{};
    dequantize_row(DType::q4_1, block.data(), output, 32);
    EXPECT_FLOAT_EQ(output[0], 8.5F);
    EXPECT_FLOAT_EQ(output[16], 1.0F);
    EXPECT_FLOAT_EQ(output[15], 8.5F);
}

TEST(QuantTest, Q5_0Decode)
{
    std::vector<std::uint8_t> block(22, 0);
    put_half(block, 0, 1.0F);
    // qh bytes 2..5, qs bytes 6..21.
    const std::uint32_t qh = 0xFFFFFFFFU;
    std::memcpy(block.data() + 2, &qh, sizeof(qh));
    for (std::size_t i = 0; i < 16; ++i) {
        block[6 + i] = static_cast<std::uint8_t>(0x00);
    }

    float output[32]{};
    dequantize_row(DType::q5_0, block.data(), output, 32);
    for (float value : output) {
        EXPECT_FLOAT_EQ(value, 0.0F);
    }

    // Clear the high-bit plane: values become 0 | 0 -> -16.
    std::memset(block.data() + 2, 0, 4);
    dequantize_row(DType::q5_0, block.data(), output, 32);
    for (float value : output) {
        EXPECT_FLOAT_EQ(value, -16.0F);
    }
}

TEST(QuantTest, Q5_1Decode)
{
    std::vector<std::uint8_t> block(24, 0);
    put_half(block, 0, 1.0F);
    put_half(block, 2, 0.0F);
    const std::uint32_t qh = 0xFFFFFFFFU;
    std::memcpy(block.data() + 4, &qh, sizeof(qh));
    for (std::size_t i = 0; i < 16; ++i) {
        block[8 + i] = 0;
    }

    float output[32]{};
    dequantize_row(DType::q5_1, block.data(), output, 32);
    for (float value : output) {
        EXPECT_FLOAT_EQ(value, 16.0F);
    }
}

TEST(QuantTest, Q8_1Decode)
{
    std::vector<std::uint8_t> block(36, 0);
    put_half(block, 0, 0.25F);
    for (std::size_t i = 0; i < 32; ++i) {
        block[4 + i] = static_cast<std::uint8_t>(static_cast<std::int8_t>(i % 8));
    }
    float output[32]{};
    dequantize_row(DType::q8_1, block.data(), output, 32);
    for (std::size_t i = 0; i < 32; ++i) {
        EXPECT_FLOAT_EQ(output[i], 0.25F * static_cast<float>(i % 8));
    }
}

TEST(QuantTest, MultipleBlocks)
{
    std::vector<std::uint8_t> blocks(34 * 2, 0);
    put_half(blocks, 0, 1.0F);
    put_half(blocks, 34, 2.0F);
    for (std::size_t i = 0; i < 32; ++i) {
        blocks[2 + i] = 1;
        blocks[36 + i] = 2;
    }
    float output[64]{};
    dequantize_row(DType::q8_0, blocks.data(), output, 64);
    for (std::size_t i = 0; i < 32; ++i) {
        EXPECT_FLOAT_EQ(output[i], 1.0F);
        EXPECT_FLOAT_EQ(output[32 + i], 4.0F);
    }
}

TEST(QuantTest, Q4_KDecode)
{
    std::vector<std::uint8_t> block(144, 0);
    put_half(block, 0, 1.0F);   // d
    put_half(block, 2, 0.0F);   // dmin
    const std::uint8_t scales[12] = {1, 1, 1, 1, 0, 0,
                                     0, 0, 1, 1, 1, 1};
    std::memcpy(block.data() + 4, scales, sizeof(scales));
    for (std::size_t i = 0; i < 128; ++i) {
        block[16 + i] = 0x21; // low 1, high 2
    }

    float output[256]{};
    dequantize_row(DType::q4_k, block.data(), output, 256);
    for (std::size_t group = 0; group < 4; ++group) {
        for (std::size_t i = 0; i < 32; ++i) {
            EXPECT_FLOAT_EQ(output[group * 64 + i], 1.0F);
            EXPECT_FLOAT_EQ(output[group * 64 + 32 + i], 2.0F);
        }
    }
}

TEST(QuantTest, Q5_KDecode)
{
    std::vector<std::uint8_t> block(176, 0);
    put_half(block, 0, 1.0F);
    put_half(block, 2, 0.0F);
    const std::uint8_t scales[12] = {1, 1, 1, 1, 0, 0,
                                     0, 0, 1, 1, 1, 1};
    std::memcpy(block.data() + 4, scales, sizeof(scales));
    std::memset(block.data() + 16, 0xFF, 32); // all 5th bits set
    for (std::size_t i = 0; i < 128; ++i) {
        block[48 + i] = 0x21;
    }

    float output[256]{};
    dequantize_row(DType::q5_k, block.data(), output, 256);
    for (std::size_t group = 0; group < 4; ++group) {
        for (std::size_t i = 0; i < 32; ++i) {
            EXPECT_FLOAT_EQ(output[group * 64 + i], 17.0F);
            EXPECT_FLOAT_EQ(output[group * 64 + 32 + i], 18.0F);
        }
    }
}

TEST(QuantTest, Q6_KDecode)
{
    std::vector<std::uint8_t> block(210, 0);
    // ql/qh zero -> q = 0 | 0 - 32 = -32; all scales 1; d=1.
    std::memset(block.data() + 192, 1, 16); // int8 scales
    put_half(block, 208, 1.0F);             // d

    float output[256]{};
    dequantize_row(DType::q6_k, block.data(), output, 256);
    for (const float value : output) {
        EXPECT_FLOAT_EQ(value, -32.0F);
    }
}

TEST(QuantTest, MisalignedCountRejected)
{
    std::vector<std::uint8_t> block(34, 0);
    float output[31]{};
    EXPECT_THROW(dequantize_row(DType::q8_0, block.data(), output, 31), Error);
}

TEST(QuantTest, NullPointerRejected)
{
    float output[32]{};
    EXPECT_THROW(dequantize_row(DType::q8_0, nullptr, output, 32), Error);
}
