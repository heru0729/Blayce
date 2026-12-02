#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/ops.h"
#include "nexus/runtime/tensor.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <iostream>
#include <random>
#include <utility>
#include <vector>

using namespace nexus::runtime;

namespace {

void put_half(std::vector<std::uint8_t>& bytes, std::size_t offset, float value)
{
    const std::uint16_t bits = float_to_half(value);
    std::memcpy(bytes.data() + offset, &bits, sizeof(bits));
}

std::vector<std::uint8_t> make_quant_bytes(DType dtype, std::size_t n,
                                           std::size_t k, std::uint32_t seed)
{
    const auto& info = dtype_info(dtype);
    const std::size_t blocks = (n * k) / 32;
    std::vector<std::uint8_t> bytes(blocks * info.type_size, 0);
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> byte_dist(0, 255);
    std::uniform_real_distribution<float> scale_dist(0.02F, 0.08F);
    std::uniform_real_distribution<float> min_dist(-0.03F, 0.03F);

    for (std::size_t block = 0; block < blocks; ++block) {
        std::uint8_t* base = bytes.data() + block * info.type_size;
        put_half(bytes, block * info.type_size, scale_dist(rng));
        switch (dtype) {
        case DType::q4_0:
            for (std::size_t i = 0; i < 16; ++i) {
                base[2 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            break;
        case DType::q4_1:
            put_half(bytes, block * info.type_size + 2, min_dist(rng));
            for (std::size_t i = 0; i < 16; ++i) {
                base[4 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            break;
        case DType::q5_0: {
            const std::uint32_t qh = static_cast<std::uint32_t>(rng());
            std::memcpy(base + 2, &qh, sizeof(qh));
            for (std::size_t i = 0; i < 16; ++i) {
                base[6 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            break;
        }
        case DType::q5_1: {
            put_half(bytes, block * info.type_size + 2, min_dist(rng));
            const std::uint32_t qh = static_cast<std::uint32_t>(rng());
            std::memcpy(base + 4, &qh, sizeof(qh));
            for (std::size_t i = 0; i < 16; ++i) {
                base[8 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            break;
        }
        case DType::q8_0:
            for (std::size_t i = 0; i < 32; ++i) {
                base[2 + i] = static_cast<std::uint8_t>(
                    static_cast<std::int8_t>(static_cast<int>(rng() % 255) - 127));
            }
            break;
        case DType::q4_k:
            put_half(bytes, block * info.type_size + 2, min_dist(rng));
            for (std::size_t i = 0; i < 12; ++i) {
                base[4 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            for (std::size_t i = 0; i < 128; ++i) {
                base[16 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            break;
        case DType::q5_k:
            put_half(bytes, block * info.type_size + 2, min_dist(rng));
            for (std::size_t i = 0; i < 12; ++i) {
                base[4 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            for (std::size_t i = 0; i < 32; ++i) {
                base[16 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            for (std::size_t i = 0; i < 128; ++i) {
                base[48 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            break;
        case DType::q6_k:
            for (std::size_t i = 0; i < 128; ++i) {
                base[i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            for (std::size_t i = 0; i < 64; ++i) {
                base[128 + i] = static_cast<std::uint8_t>(byte_dist(rng));
            }
            for (std::size_t i = 0; i < 16; ++i) {
                base[192 + i] = static_cast<std::uint8_t>(
                    static_cast<std::int8_t>(static_cast<int>(rng() % 255) - 127));
            }
            put_half(bytes, block * info.type_size + 208, scale_dist(rng));
            break;
        default:
            break;
        }
    }
    return bytes;
}

struct QuantMatrix {
    std::vector<std::uint8_t> bytes;
    Tensor tensor;
};

QuantMatrix make_matrix(DType dtype, std::size_t n, std::size_t k,
                        std::uint32_t seed)
{
    QuantMatrix result;
    result.bytes = make_quant_bytes(dtype, n, k, seed);
    result.tensor = Tensor::wrap(Shape{static_cast<std::int64_t>(n),
                                       static_cast<std::int64_t>(k)},
                                 dtype, result.bytes.data(), result.bytes.size(),
                                 {}, true);
    return result;
}

std::vector<double> reference_matmul(const std::vector<float>& a,
                                     const Tensor& dequantized, std::size_t m,
                                     std::size_t k, std::size_t n)
{
    const Tensor& weights = dequantized;
    const float* w = weights.f32_data();
    std::vector<double> result(m * n, 0.0);
    for (std::size_t row = 0; row < m; ++row) {
        for (std::size_t col = 0; col < n; ++col) {
            double sum = 0.0;
            for (std::size_t inner = 0; inner < k; ++inner) {
                sum += static_cast<double>(a[row * k + inner]) *
                       static_cast<double>(w[col * k + inner]);
            }
            result[row * n + col] = sum;
        }
    }
    return result;
}

float max_error(const Tensor& actual, const std::vector<double>& expected)
{
    float error = 0.0F;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        error = std::max(
            error, static_cast<float>(
                       std::abs(static_cast<double>(actual.f32_data()[i]) -
                                expected[i])));
    }
    return error;
}

std::vector<float> random_activations(std::size_t count, std::uint32_t seed)
{
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> distribution(-0.5F, 0.5F);
    std::vector<float> values(count);
    for (auto& value : values) {
        value = distribution(rng);
    }
    return values;
}

class QuantMatmulTest : public ::testing::Test {
protected:
    QuantMatmulTest()
        : backend_(4)
        , scalar_{&backend_.thread_pool(), SimdLevel::scalar}
        , vectorized_{&backend_.thread_pool(), backend_.simd()}
    {
    }

    CpuBackend backend_;
    ExecutionContext scalar_;
    ExecutionContext vectorized_;
};

} // namespace

TEST_F(QuantMatmulTest, DirectQuantizedMatmulMatchesDequantizedF32)
{
    constexpr std::size_t n = 5;
    const DType dtypes[] = {DType::q8_0, DType::q4_0, DType::q4_1,
                            DType::q5_0, DType::q5_1,
                            DType::q4_k, DType::q5_k, DType::q6_k};
    std::uint32_t seed = 100;
    for (const DType dtype : dtypes) {
        const std::size_t k = dtype_info(dtype).block_size == 256 ? 256 : 64;
        for (const std::size_t m : {std::size_t{1}, std::size_t{3}}) {
            SCOPED_TRACE(std::string(to_string(dtype)) + " m=" +
                         std::to_string(m));
            auto quantized = make_matrix(dtype, n, k, seed++);
            Tensor dequantized = quantized.tensor.to_f32();
            const auto input = random_activations(m * k, seed++);
            Tensor a = Tensor::from_f32(Shape{static_cast<std::int64_t>(m),
                                             static_cast<std::int64_t>(k)},
                                        input);
            const auto expected = reference_matmul(input, dequantized, m, k, n);

            Tensor scalar_out =
                Tensor::allocate(Shape{static_cast<std::int64_t>(m),
                                       static_cast<std::int64_t>(n)},
                                 DType::f32, true);
            Tensor vector_out =
                Tensor::allocate(Shape{static_cast<std::int64_t>(m),
                                       static_cast<std::int64_t>(n)},
                                 DType::f32, true);
            Tensor f32_out =
                Tensor::allocate(Shape{static_cast<std::int64_t>(m),
                                       static_cast<std::int64_t>(n)},
                                 DType::f32, true);

            cpu::matmul_quantized(a, quantized.tensor, scalar_out, scalar_);
            cpu::matmul_quantized(a, quantized.tensor, vector_out, vectorized_);
            cpu::matmul(a, dequantized, f32_out, MatmulLayout::nt, vectorized_);

            const float scalar_error = max_error(scalar_out, expected);
            const float vector_error = max_error(vector_out, expected);
            const float f32_error = max_error(f32_out, expected);
            double scalar_mean_error = 0.0;
            double vector_mean_error = 0.0;
            for (std::size_t i = 0; i < expected.size(); ++i) {
                scalar_mean_error += std::abs(
                    static_cast<double>(scalar_out.f32_data()[i]) - expected[i]);
                vector_mean_error += std::abs(
                    static_cast<double>(vector_out.f32_data()[i]) - expected[i]);
            }
            scalar_mean_error /= static_cast<double>(expected.size());
            vector_mean_error /= static_cast<double>(expected.size());
            // MSVC/Clang may contract multiply-adds differently from GCC.
            // The Q6_K scalar path can reach ~2.3e-4 absolute error on a
            // 256-term random block; 3e-4 is still small for this comparison.
            EXPECT_LT(scalar_error, 3.0e-4F);
            EXPECT_LT(vector_error, 3.0e-4F);
            EXPECT_LT(f32_error, 3.0e-4F);

            float simd_difference = 0.0F;
            for (std::size_t i = 0; i < scalar_out.numel(); ++i) {
                simd_difference =
                    std::max(simd_difference,
                             std::abs(scalar_out.f32_data()[i] -
                                      vector_out.f32_data()[i]));
            }
            // K-quant rows accumulate 256 terms; float/FMA ordering can produce
            // a few 1e-4 absolute differences on large random blocks. Clang's
            // contraction order on Windows reaches ~3.7e-4 for Q6_K.
            EXPECT_LT(simd_difference, 5.0e-4F);
            std::cout << to_string(dtype) << " m=" << m
                      << " scalar_max_error=" << scalar_error
                      << " scalar_mean_error=" << scalar_mean_error
                      << " avx2_max_error=" << vector_error
                      << " avx2_mean_error=" << vector_mean_error
                      << " f32_max_error=" << f32_error
                      << " scalar_vs_avx2=" << simd_difference << '\n';
        }
    }
}

TEST_F(QuantMatmulTest, EmbeddingLookupDecodesOnlyTheSelectedRow)
{
    constexpr std::size_t rows = 4;
    constexpr std::size_t cols = 64;
    auto quantized = make_matrix(DType::q8_0, rows, cols, 77);
    Tensor dequantized = quantized.tensor.to_f32();
    Tensor output = Tensor::allocate(Shape{1, static_cast<std::int64_t>(cols)},
                                     DType::f32, true);
    cpu::embedding_lookup(quantized.tensor, 2, output, vectorized_);
    for (std::size_t i = 0; i < cols; ++i) {
        EXPECT_FLOAT_EQ(output.f32_data()[i],
                        dequantized.f32_data()[2 * cols + i]);
    }

    std::vector<float> f32_values(rows * cols);
    for (std::size_t i = 0; i < f32_values.size(); ++i) {
        f32_values[i] = static_cast<float>(i) * 0.25F;
    }
    Tensor f32_table = Tensor::from_f32(
        Shape{static_cast<std::int64_t>(rows), static_cast<std::int64_t>(cols)},
        f32_values);
    cpu::embedding_lookup(f32_table, 3, output, scalar_);
    for (std::size_t i = 0; i < cols; ++i) {
        EXPECT_FLOAT_EQ(output.f32_data()[i], f32_values[3 * cols + i]);
    }
    EXPECT_THROW(cpu::embedding_lookup(f32_table, 4, output, scalar_), Error);
}

TEST(QuantInvalidTest, NonFiniteScaleIsRejected)
{
    const DType dtypes[] = {DType::q8_0, DType::q4_0, DType::q4_1,
                            DType::q5_0, DType::q5_1,
                            DType::q4_k, DType::q5_k, DType::q6_k};
    Tensor input32 = Tensor::allocate(Shape{1, 32}, DType::f32, true);
    Tensor input256 = Tensor::allocate(Shape{1, 256}, DType::f32, true);
    Tensor output32 = Tensor::allocate(Shape{1, 1}, DType::f32, true);
    Tensor output256 = Tensor::allocate(Shape{1, 1}, DType::f32, true);
    const float nan_value = std::numeric_limits<float>::quiet_NaN();
    for (const DType dtype : dtypes) {
        const auto& info = dtype_info(dtype);
        const bool k_quant = info.block_size == 256;
        const std::size_t columns = info.block_size;
        Tensor input = k_quant ? input256 : input32;
        Tensor output = k_quant ? output256 : output32;
        std::vector<std::uint8_t> bytes(512, 0);
        const std::size_t d_offset = dtype == DType::q6_k ? 208U : 0U;
        put_half(bytes, d_offset, nan_value);
        Tensor weight = Tensor::wrap(
            Shape{1, static_cast<std::int64_t>(columns)}, dtype, bytes.data(),
            bytes.size(), {}, true);
        EXPECT_THROW(cpu::matmul_quantized(input, weight, output,
                                           ExecutionContext{}),
                     Error);

        if (dtype == DType::q4_1 || dtype == DType::q5_1 ||
            dtype == DType::q4_k || dtype == DType::q5_k) {
            std::vector<std::uint8_t> min_bytes(512, 0);
            put_half(min_bytes, 0, 0.5F);
            put_half(min_bytes, 2, nan_value);
            Tensor min_weight = Tensor::wrap(
                Shape{1, static_cast<std::int64_t>(columns)}, dtype,
                min_bytes.data(), min_bytes.size(), {}, true);
            EXPECT_THROW(cpu::matmul_quantized(input, min_weight, output,
                                               ExecutionContext{}),
                         Error);
        }
    }
}

TEST(QuantInvalidTest, UnsupportedStorageIsRejected)
{
    Tensor input = Tensor::allocate(Shape{1, 32}, DType::f32, true);
    Tensor output = Tensor::allocate(Shape{1, 1}, DType::f32, true);
    Tensor f16 = Tensor::allocate(Shape{1, 32}, DType::f16, true);
    Tensor q8_1 = Tensor::allocate(Shape{1, 32}, DType::q8_1, true);
    EXPECT_THROW(cpu::matmul_quantized(input, f16, output, ExecutionContext{}),
                 Error);
    EXPECT_THROW(cpu::matmul_quantized(input, q8_1, output, ExecutionContext{}),
                 Error);
    EXPECT_THROW(cpu::matmul_quantized(input, input, output, ExecutionContext{}),
                 Error);
}

TEST(QuantInvalidTest, ShapeAndOutputValidation)
{
    auto weight = make_matrix(DType::q4_0, 4, 64, 5);
    Tensor input = Tensor::allocate(Shape{1, 32}, DType::f32, true);
    Tensor output = Tensor::allocate(Shape{1, 4}, DType::f32, true);
    EXPECT_THROW(cpu::matmul_quantized(input, weight.tensor, output,
                                       ExecutionContext{}),
                 Error);

    Tensor good_input = Tensor::allocate(Shape{1, 64}, DType::f32, true);
    Tensor bad_output = Tensor::allocate(Shape{1, 3}, DType::f32, true);
    EXPECT_THROW(cpu::matmul_quantized(good_input, weight.tensor, bad_output,
                                       ExecutionContext{}),
                 Error);
}
