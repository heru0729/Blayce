#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/shape.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace nexus::runtime;

TEST(ShapeTest, MatrixAndStrides)
{
    const Shape shape = Shape::matrix(2, 3);
    EXPECT_EQ(shape.rank(), 2U);
    EXPECT_EQ(shape.dim(0), 2);
    EXPECT_EQ(shape.dim(1), 3);
    EXPECT_EQ(shape.numel(), 6);
    EXPECT_EQ(shape.last_dim(), 3);
    EXPECT_EQ(shape.strides(), (std::vector<std::int64_t>{3, 1}));
    EXPECT_EQ(shape.to_string(), "[2, 3]");
}

TEST(ShapeTest, ScalarAndRankThree)
{
    const Shape scalar;
    EXPECT_EQ(scalar.rank(), 0U);
    EXPECT_EQ(scalar.numel(), 1);
    EXPECT_EQ(scalar.last_dim(), 1);

    const Shape shape{2, 3, 4};
    EXPECT_EQ(shape.numel(), 24);
    EXPECT_EQ(shape.dim(2), 4);
    EXPECT_EQ(shape.strides(), (std::vector<std::int64_t>{12, 4, 1}));
}

TEST(ShapeTest, ReversedGgufDims)
{
    const std::vector<std::uint64_t> dims{32, 4};
    const Shape shape = Shape::from_reversed_dims(dims);
    EXPECT_EQ(shape, Shape::matrix(4, 32));
}

TEST(ShapeTest, InvalidDimensionsRejected)
{
    EXPECT_THROW(Shape::matrix(0, 3), Error);
    EXPECT_THROW(Shape::matrix(3, -1), Error);

    const Shape shape = Shape::matrix(2, 2);
    EXPECT_THROW(shape.dim(2), Error);

    const std::vector<std::uint64_t> empty;
    EXPECT_THROW(Shape::from_reversed_dims(empty), Error);
}

TEST(ShapeTest, NumelOverflowRejected)
{
    constexpr std::int64_t max = std::numeric_limits<std::int64_t>::max();
    EXPECT_THROW(Shape::matrix(max, 2), Error);
}

TEST(DTypeTest, StorageLayouts)
{
    EXPECT_EQ(dtype_info(DType::f32).type_size, 4U);
    EXPECT_FALSE(dtype_info(DType::f32).quantized);
    EXPECT_EQ(dtype_info(DType::f16).type_size, 2U);
    EXPECT_EQ(dtype_info(DType::q4_0).block_size, 32U);
    EXPECT_EQ(dtype_info(DType::q4_0).type_size, 18U);
    EXPECT_EQ(dtype_info(DType::q4_1).type_size, 20U);
    EXPECT_EQ(dtype_info(DType::q5_0).type_size, 22U);
    EXPECT_EQ(dtype_info(DType::q5_1).type_size, 24U);
    EXPECT_EQ(dtype_info(DType::q8_0).type_size, 34U);
    EXPECT_EQ(dtype_info(DType::q8_1).type_size, 36U);
    EXPECT_TRUE(dtype_info(DType::q8_0).quantized);
    EXPECT_EQ(to_string(DType::bf16), "bf16");
}

TEST(DTypeTest, NameLookup)
{
    EXPECT_EQ(dtype_from_name("q8_0"), DType::q8_0);
    EXPECT_EQ(dtype_from_name("f32"), DType::f32);
    EXPECT_EQ(dtype_from_name("not-a-dtype"), std::nullopt);
}

TEST(DTypeTest, BytesForElements)
{
    EXPECT_EQ(bytes_for_elements(DType::f32, 10), 40U);
    EXPECT_EQ(bytes_for_elements(DType::f16, 10), 20U);
    EXPECT_EQ(bytes_for_elements(DType::q8_0, 32), 34U);
    EXPECT_EQ(bytes_for_elements(DType::q4_0, 64), 36U);
    EXPECT_EQ(bytes_for_elements(DType::q8_0, 0), 0U);
    EXPECT_THROW(bytes_for_elements(DType::q8_0, 33), Error);
}

TEST(FP16Test, KnownValues)
{
    EXPECT_FLOAT_EQ(half_to_float(0x0000), 0.0F);
    EXPECT_FLOAT_EQ(half_to_float(0x3C00), 1.0F);
    EXPECT_FLOAT_EQ(half_to_float(0xC000), -2.0F);
    EXPECT_FLOAT_EQ(half_to_float(0x3800), 0.5F);
    EXPECT_FLOAT_EQ(half_to_float(0x7BFF), 65504.0F);
    EXPECT_TRUE(std::isinf(half_to_float(0x7C00)));
    EXPECT_TRUE(std::isnan(half_to_float(0x7E00)));

    // Smallest positive subnormal is 2^-24.
    EXPECT_FLOAT_EQ(half_to_float(0x0001), std::ldexp(1.0F, -24));
}

TEST(FP16Test, RoundTripRepresentableValues)
{
    const float values[] = {0.0F,      -0.0F,     1.0F,       -1.0F,
                            0.5F,      2.5F,      -123.25F,   65504.0F,
                            1.0e-4F,   -3.0e-5F,  0.33325195F};
    for (const float value : values) {
        const std::uint16_t bits = float_to_half(value);
        const float round_trip = half_to_float(bits);
        EXPECT_NEAR(round_trip, value, std::max(1.0e-7F, std::abs(value) * 1.0e-4F))
            << "value=" << value;
    }
}

TEST(FP16Test, OverflowAndNaN)
{
    EXPECT_TRUE(std::isinf(half_to_float(float_to_half(1.0e30F))));
    EXPECT_TRUE(std::isnan(half_to_float(float_to_half(std::nanf("")))));
}

TEST(BF16Test, RoundTrip)
{
    const float values[] = {0.0F, 1.0F, -2.5F, 3.1415927F, 1.0e-30F, 1.0e30F};
    for (const float value : values) {
        const float round_trip = bfloat16_to_float(float_to_bfloat16(value));
        EXPECT_NEAR(round_trip, value, std::abs(value) * 0.008F);
    }
    EXPECT_FLOAT_EQ(bfloat16_to_float(0x3F80), 1.0F);
}

TEST(DequantizeTest, F16AndBF16Rows)
{
    const std::uint16_t halves[2] = {float_to_half(1.0F), float_to_half(-2.0F)};
    float output[2]{};
    dequantize_row(DType::f16, halves, output, 2);
    EXPECT_FLOAT_EQ(output[0], 1.0F);
    EXPECT_FLOAT_EQ(output[1], -2.0F);

    const std::uint16_t bfloats[2] = {float_to_bfloat16(0.5F),
                                      float_to_bfloat16(3.0F)};
    dequantize_row(DType::bf16, bfloats, output, 2);
    EXPECT_NEAR(output[0], 0.5F, 1.0e-6F);
    EXPECT_NEAR(output[1], 3.0F, 1.0e-5F);
}
