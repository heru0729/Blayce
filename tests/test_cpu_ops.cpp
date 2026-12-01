#include "nexus/runtime/cpu.h"
#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/ops.h"
#include "nexus/runtime/tensor.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <random>
#include <vector>

using namespace nexus::runtime;

namespace {

using Values = std::vector<float>;

Tensor make_tensor(const Shape& shape, const Values& values)
{
    EXPECT_EQ(static_cast<std::size_t>(shape.numel()), values.size());
    return Tensor::from_f32(shape, values);
}

Values random_values(std::size_t count, std::uint32_t seed)
{
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> distribution(-0.5F, 0.5F);
    Values values(count);
    for (auto& value : values) {
        value = distribution(rng);
    }
    return values;
}

void expect_close(double expected, double actual, double tolerance = 1.0e-4)
{
    EXPECT_NEAR(actual, expected, tolerance + std::abs(expected) * tolerance);
}

Values reference_matmul(const Values& a, const Values& b, std::size_t m,
                        std::size_t k, std::size_t n, bool transpose_b)
{
    Values out(m * n, 0.0F);
    for (std::size_t row = 0; row < m; ++row) {
        for (std::size_t col = 0; col < n; ++col) {
            double sum = 0.0;
            for (std::size_t kk = 0; kk < k; ++kk) {
                const double av = a[row * k + kk];
                const double bv = transpose_b ? b[col * k + kk] : b[kk * n + col];
                sum += av * bv;
            }
            out[row * n + col] = static_cast<float>(sum);
        }
    }
    return out;
}

class CpuOpsTest : public ::testing::Test {
protected:
    CpuOpsTest()
        : backend_(4)
        , scalar_{&backend_.thread_pool(), SimdLevel::scalar}
        , vectorized_{&backend_.thread_pool(), backend_.simd()}
    {
    }

    template <typename Fn>
    void for_each_context(Fn&& fn)
    {
        fn(scalar_, "scalar");
        fn(vectorized_, "vectorized");
    }

    CpuBackend backend_;
    ExecutionContext scalar_;
    ExecutionContext vectorized_;
};

} // namespace

TEST_F(CpuOpsTest, MatmulNNMatchesReference)
{
    constexpr std::size_t m = 17;
    constexpr std::size_t k = 33;
    constexpr std::size_t n = 9;
    const Values a = random_values(m * k, 1);
    const Values b = random_values(k * n, 2);
    const Values expected = reference_matmul(a, b, m, k, n, false);

    for_each_context([&](const ExecutionContext& ctx, const char* label) {
        Tensor a_tensor = make_tensor(Shape::matrix(m, k), a);
        Tensor b_tensor = make_tensor(Shape::matrix(k, n), b);
        Tensor out = Tensor::allocate(Shape::matrix(m, n), DType::f32, true);
        cpu::matmul(a_tensor, b_tensor, out, MatmulLayout::nn, ctx);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            ASSERT_NEAR(out.f32_data()[i], expected[i], 2.0e-4) << label << " i=" << i;
        }
    });
}

TEST_F(CpuOpsTest, MatmulNTMatchesReference)
{
    constexpr std::size_t m = 11;
    constexpr std::size_t k = 19;
    constexpr std::size_t n = 7;
    const Values a = random_values(m * k, 3);
    const Values b_nn = random_values(k * n, 4);
    Values b_nt(n * k);
    for (std::size_t col = 0; col < n; ++col) {
        for (std::size_t kk = 0; kk < k; ++kk) {
            b_nt[col * k + kk] = b_nn[kk * n + col];
        }
    }
    const Values expected = reference_matmul(a, b_nn, m, k, n, false);

    for_each_context([&](const ExecutionContext& ctx, const char* label) {
        Tensor a_tensor = make_tensor(Shape::matrix(m, k), a);
        Tensor b_tensor = make_tensor(Shape::matrix(n, k), b_nt);
        Tensor out = Tensor::allocate(Shape::matrix(m, n), DType::f32, true);
        cpu::matmul(a_tensor, b_tensor, out, MatmulLayout::nt, ctx);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            ASSERT_NEAR(out.f32_data()[i], expected[i], 2.0e-4) << label << " i=" << i;
        }
    });
}

TEST_F(CpuOpsTest, MatmulLargeParallelPath)
{
    constexpr std::size_t m = 129;
    constexpr std::size_t k = 257;
    constexpr std::size_t n = 65;
    const Values a = random_values(m * k, 5);
    const Values b = random_values(k * n, 6);
    const Values expected = reference_matmul(a, b, m, k, n, false);

    Tensor a_tensor = make_tensor(Shape::matrix(m, k), a);
    Tensor b_tensor = make_tensor(Shape::matrix(k, n), b);
    Tensor out = Tensor::allocate(Shape::matrix(m, n), DType::f32, true);
    cpu::matmul(a_tensor, b_tensor, out, MatmulLayout::nn, vectorized_);

    for (std::size_t i = 0; i < expected.size(); ++i) {
        ASSERT_NEAR(out.f32_data()[i], expected[i], 1.0e-3) << "i=" << i;
    }
}

TEST_F(CpuOpsTest, MatmulAcceptsReadOnlyInputs)
{
    std::vector<float> a_storage{1.0F, 2.0F, 3.0F, 4.0F};
    std::vector<float> b_storage{5.0F, 6.0F, 7.0F, 8.0F};
    Tensor a = Tensor::wrap(Shape::matrix(2, 2), DType::f32, a_storage.data(),
                            a_storage.size() * sizeof(float), {}, true);
    Tensor b = Tensor::wrap(Shape::matrix(2, 2), DType::f32, b_storage.data(),
                            b_storage.size() * sizeof(float), {}, true);
    Tensor out = Tensor::allocate(Shape::matrix(2, 2), DType::f32, true);

    cpu::matmul(a, b, out, MatmulLayout::nn, scalar_);
    EXPECT_FLOAT_EQ(out.f32_data()[0], 19.0F);
    EXPECT_FLOAT_EQ(out.f32_data()[1], 22.0F);
    EXPECT_FLOAT_EQ(out.f32_data()[2], 43.0F);
    EXPECT_FLOAT_EQ(out.f32_data()[3], 50.0F);
}

TEST_F(CpuOpsTest, MatmulValidation)
{
    Tensor a = Tensor::allocate(Shape::matrix(2, 3), DType::f32, true);
    Tensor b = Tensor::allocate(Shape::matrix(3, 2), DType::f32, true);
    Tensor bad_out = Tensor::allocate(Shape::matrix(2, 3), DType::f32, true);
    EXPECT_THROW(cpu::matmul(a, b, bad_out, MatmulLayout::nn, scalar_), Error);

    Tensor vector = Tensor::allocate(Shape::vector(3), DType::f32, true);
    EXPECT_THROW(cpu::matmul(vector, b, bad_out, MatmulLayout::nn, scalar_), Error);

    Tensor incompatible = Tensor::allocate(Shape::matrix(4, 3), DType::f32, true);
    Tensor out = Tensor::allocate(Shape::matrix(2, 2), DType::f32, true);
    EXPECT_THROW(cpu::matmul(a, incompatible, out, MatmulLayout::nn, scalar_), Error);

    std::vector<float> read_only_storage(4, 0.0F);
    Tensor read_only_out =
        Tensor::wrap(Shape::matrix(2, 2), DType::f32, read_only_storage.data(),
                     read_only_storage.size() * sizeof(float), {}, true);
    EXPECT_THROW(cpu::matmul(a, b, read_only_out, MatmulLayout::nn, scalar_), Error);

    Tensor half = Tensor::allocate(Shape::matrix(2, 2), DType::f16, true);
    Tensor out_half = Tensor::allocate(Shape::matrix(2, 2), DType::f32, true);
    EXPECT_THROW(cpu::matmul(half, half, out_half, MatmulLayout::nn, scalar_), Error);
}

TEST_F(CpuOpsTest, ElementwiseOps)
{
    const Values a{1.0F, -2.0F, 3.0F, 4.0F, 5.0F, -6.0F};
    const Values b{0.5F, 2.0F, -1.0F, 3.0F, 0.0F, 1.5F};

    for_each_context([&](const ExecutionContext& ctx, const char* label) {
        Tensor a_tensor = make_tensor(Shape::matrix(2, 3), a);
        Tensor b_tensor = make_tensor(Shape::matrix(2, 3), b);
        Tensor sum = Tensor::allocate(Shape::matrix(2, 3), DType::f32, true);
        Tensor product = Tensor::allocate(Shape::matrix(2, 3), DType::f32, true);
        cpu::add(a_tensor, b_tensor, sum, ctx);
        cpu::mul(a_tensor, b_tensor, product, ctx);
        for (std::size_t i = 0; i < a.size(); ++i) {
            EXPECT_FLOAT_EQ(sum.f32_data()[i], a[i] + b[i]) << label;
            EXPECT_FLOAT_EQ(product.f32_data()[i], a[i] * b[i]) << label;
        }
        cpu::scale_inplace(sum, 2.0F, ctx);
        for (std::size_t i = 0; i < a.size(); ++i) {
            EXPECT_FLOAT_EQ(sum.f32_data()[i], 2.0F * (a[i] + b[i])) << label;
        }
    });
}

TEST_F(CpuOpsTest, ElementwiseValidation)
{
    Tensor a = Tensor::allocate(Shape::matrix(2, 2), DType::f32, true);
    Tensor b = Tensor::allocate(Shape::vector(4), DType::f32, true);
    Tensor out = Tensor::allocate(Shape::matrix(2, 2), DType::f32, true);
    EXPECT_THROW(cpu::add(a, b, out, scalar_), Error);
    EXPECT_THROW(cpu::mul(a, b, out, scalar_), Error);

    std::vector<float> read_only_storage(4, 0.0F);
    Tensor read_only =
        Tensor::wrap(Shape::matrix(2, 2), DType::f32, read_only_storage.data(),
                     read_only_storage.size() * sizeof(float), {}, true);
    EXPECT_THROW(cpu::add(a, a, read_only, scalar_), Error);
    EXPECT_THROW(cpu::scale_inplace(read_only, 2.0F, scalar_), Error);
}

TEST_F(CpuOpsTest, RMSNormMatchesReference)
{
    constexpr std::size_t rows = 3;
    constexpr std::size_t cols = 7;
    constexpr float eps = 1.0e-5F;
    const Values x = random_values(rows * cols, 7);
    const Values weight = random_values(cols, 8);

    Values expected(rows * cols);
    for (std::size_t row = 0; row < rows; ++row) {
        double sum = 0.0;
        for (std::size_t i = 0; i < cols; ++i) {
            sum += static_cast<double>(x[row * cols + i]) * x[row * cols + i];
        }
        const float scale =
            1.0F / std::sqrt(static_cast<float>(sum / cols) + eps);
        for (std::size_t i = 0; i < cols; ++i) {
            expected[row * cols + i] = x[row * cols + i] * scale * weight[i];
        }
    }

    for_each_context([&](const ExecutionContext& ctx, const char*) {
        Tensor x_tensor = make_tensor(Shape::matrix(rows, cols), x);
        Tensor w_tensor = make_tensor(Shape::vector(cols), weight);
        Tensor out = Tensor::allocate(Shape::matrix(rows, cols), DType::f32, true);
        cpu::rms_norm(x_tensor, w_tensor, out, eps, ctx);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            expect_close(expected[i], out.f32_data()[i], 2.0e-4);
        }
    });
}

TEST_F(CpuOpsTest, LayerNormMatchesReference)
{
    constexpr std::size_t rows = 2;
    constexpr std::size_t cols = 6;
    constexpr float eps = 1.0e-5F;
    const Values x = random_values(rows * cols, 9);
    const Values weight = random_values(cols, 10);
    const Values bias = random_values(cols, 11);

    Values expected(rows * cols);
    for (std::size_t row = 0; row < rows; ++row) {
        double sum = 0.0;
        for (std::size_t i = 0; i < cols; ++i) {
            sum += x[row * cols + i];
        }
        const double mean = sum / cols;
        double variance = 0.0;
        for (std::size_t i = 0; i < cols; ++i) {
            const double delta = x[row * cols + i] - mean;
            variance += delta * delta;
        }
        const float inv_std =
            1.0F / std::sqrt(static_cast<float>(variance / cols) + eps);
        for (std::size_t i = 0; i < cols; ++i) {
            expected[row * cols + i] =
                (x[row * cols + i] - static_cast<float>(mean)) * inv_std *
                    weight[i] +
                bias[i];
        }
    }

    for_each_context([&](const ExecutionContext& ctx, const char*) {
        Tensor x_tensor = make_tensor(Shape::matrix(rows, cols), x);
        Tensor w_tensor = make_tensor(Shape::vector(cols), weight);
        Tensor b_tensor = make_tensor(Shape::vector(cols), bias);
        Tensor out = Tensor::allocate(Shape::matrix(rows, cols), DType::f32, true);
        cpu::layer_norm(x_tensor, w_tensor, b_tensor, out, eps, ctx);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            expect_close(expected[i], out.f32_data()[i], 2.0e-4);
        }
    });
}

TEST_F(CpuOpsTest, NormalizationValidation)
{
    Tensor x = Tensor::allocate(Shape::matrix(2, 4), DType::f32, true);
    Tensor wrong_weight = Tensor::allocate(Shape::vector(3), DType::f32, true);
    Tensor out = Tensor::allocate(Shape::matrix(2, 4), DType::f32, true);
    EXPECT_THROW(cpu::rms_norm(x, wrong_weight, out, 1.0e-5F, scalar_), Error);
    EXPECT_THROW(cpu::rms_norm(x, wrong_weight, out, -1.0F, scalar_), Error);
    EXPECT_THROW(cpu::layer_norm(x, wrong_weight, wrong_weight, out, 1.0e-5F, scalar_),
                 Error);
}

TEST_F(CpuOpsTest, SoftmaxRows)
{
    const Values x{1.0F, 2.0F, 3.0F, -1.0F, 0.0F, 1.0F, 100.0F, 100.0F, 100.0F,
                   100.0F, 100.0F, 100.0F};
    for_each_context([&](const ExecutionContext& ctx, const char* label) {
        Tensor input = make_tensor(Shape::matrix(3, 4), x);
        Tensor out = Tensor::allocate(Shape::matrix(3, 4), DType::f32, true);
        cpu::softmax(input, out, ctx);
        for (std::size_t row = 0; row < 3; ++row) {
            double sum = 0.0;
            for (std::size_t col = 0; col < 4; ++col) {
                EXPECT_GE(out.f32_data()[row * 4 + col], 0.0F) << label;
                sum += out.f32_data()[row * 4 + col];
            }
            EXPECT_NEAR(sum, 1.0, 1.0e-5) << label;
        }
        for (std::size_t col = 0; col < 4; ++col) {
            EXPECT_NEAR(out.f32_data()[8 + col], 0.25F, 1.0e-5) << label;
        }
    });
}

TEST_F(CpuOpsTest, Activations)
{
    const Values x{-2.0F, -0.5F, 0.0F, 0.5F, 2.0F, 10.0F};
    for_each_context([&](const ExecutionContext& ctx, const char*) {
        Tensor input = make_tensor(Shape::vector(static_cast<std::int64_t>(x.size())), x);
        Tensor silu_out = Tensor::allocate(input.shape(), DType::f32, true);
        Tensor gelu_out = Tensor::allocate(input.shape(), DType::f32, true);
        cpu::silu(input, silu_out, ctx);
        cpu::gelu(input, gelu_out, ctx);

        for (std::size_t i = 0; i < x.size(); ++i) {
            const double silu = x[i] / (1.0 + std::exp(-x[i]));
            const double gelu =
                0.5 * x[i] *
                (1.0 + std::tanh(0.7978845608028654 *
                                 (x[i] + 0.044715 * x[i] * x[i] * x[i])));
            expect_close(silu, silu_out.f32_data()[i], 1.0e-5);
            expect_close(gelu, gelu_out.f32_data()[i], 1.0e-5);
        }
    });
}

TEST_F(CpuOpsTest, DotProduct)
{
    const Values a{1.0F, 2.0F, 3.0F, 4.0F, 5.0F};
    const Values b{0.5F, -1.0F, 2.0F, 0.0F, 3.0F};
    const double expected = 0.5 - 2.0 + 6.0 + 0.0 + 15.0;
    for_each_context([&](const ExecutionContext& ctx, const char* label) {
        Tensor a_tensor = make_tensor(Shape::vector(5), a);
        Tensor b_tensor = make_tensor(Shape::vector(5), b);
        EXPECT_NEAR(cpu::dot(a_tensor, b_tensor, ctx), expected, 1.0e-6) << label;
    });
}
