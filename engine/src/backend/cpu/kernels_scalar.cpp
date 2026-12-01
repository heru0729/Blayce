#include "kernels.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace nexus::runtime::detail::cpu {

void matmul_nn_rows_scalar(const float* a, const float* b, float* out,
                           std::size_t row_begin, std::size_t row_end,
                           std::size_t k, std::size_t n)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        float* out_row = out + row * n;
        std::fill(out_row, out_row + n, 0.0F);
        const float* a_row = a + row * k;
        for (std::size_t kk = 0; kk < k; ++kk) {
            const float value = a_row[kk];
            const float* b_row = b + kk * n;
            for (std::size_t j = 0; j < n; ++j) {
                out_row[j] += value * b_row[j];
            }
        }
    }
}

void matmul_nt_rows_scalar(const float* a, const float* b, float* out,
                           std::size_t row_begin, std::size_t row_end,
                           std::size_t k, std::size_t n)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        const float* a_row = a + row * k;
        float* out_row = out + row * n;
        for (std::size_t col = 0; col < n; ++col) {
            const float* b_row = b + col * k;
            float sum = 0.0F;
            for (std::size_t kk = 0; kk < k; ++kk) {
                sum += a_row[kk] * b_row[kk];
            }
            out_row[col] = sum;
        }
    }
}

void rms_norm_rows_scalar(const float* x, const float* weight, float* out,
                          std::size_t row_begin, std::size_t row_end,
                          std::size_t cols, float eps)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        const float* in = x + row * cols;
        float* dst = out + row * cols;
        double sum = 0.0;
        for (std::size_t i = 0; i < cols; ++i) {
            sum += static_cast<double>(in[i]) * static_cast<double>(in[i]);
        }
        const float scale =
            1.0F / std::sqrt(static_cast<float>(sum / static_cast<double>(cols)) + eps);
        for (std::size_t i = 0; i < cols; ++i) {
            dst[i] = in[i] * scale * weight[i];
        }
    }
}

void layer_norm_rows_scalar(const float* x, const float* weight, const float* bias,
                            float* out, std::size_t row_begin, std::size_t row_end,
                            std::size_t cols, float eps)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        const float* in = x + row * cols;
        float* dst = out + row * cols;
        double sum = 0.0;
        for (std::size_t i = 0; i < cols; ++i) {
            sum += static_cast<double>(in[i]);
        }
        const double mean = sum / static_cast<double>(cols);
        double variance = 0.0;
        for (std::size_t i = 0; i < cols; ++i) {
            const double delta = static_cast<double>(in[i]) - mean;
            variance += delta * delta;
        }
        const float inv_std =
            1.0F / std::sqrt(static_cast<float>(variance / static_cast<double>(cols)) + eps);
        for (std::size_t i = 0; i < cols; ++i) {
            const float normalized =
                (in[i] - static_cast<float>(mean)) * inv_std;
            dst[i] = normalized * weight[i] + bias[i];
        }
    }
}

void vec_add_scalar(const float* a, const float* b, float* out,
                    std::size_t begin, std::size_t end)
{
    for (std::size_t i = begin; i < end; ++i) {
        out[i] = a[i] + b[i];
    }
}

void vec_mul_scalar(const float* a, const float* b, float* out,
                    std::size_t begin, std::size_t end)
{
    for (std::size_t i = begin; i < end; ++i) {
        out[i] = a[i] * b[i];
    }
}

void vec_scale_scalar(float* x, float factor, std::size_t begin, std::size_t end)
{
    for (std::size_t i = begin; i < end; ++i) {
        x[i] *= factor;
    }
}

void dot_scalar(const float* a, const float* b, std::size_t count,
                float* partial_out)
{
    float sum = 0.0F;
    for (std::size_t i = 0; i < count; ++i) {
        sum += a[i] * b[i];
    }
    *partial_out = sum;
}

void silu_scalar(const float* x, float* out, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i) {
        const float value = x[i];
        out[i] = value / (1.0F + std::exp(-value));
    }
}

void gelu_scalar(const float* x, float* out, std::size_t count)
{
    constexpr float kAlpha = 0.7978845608028654F; // sqrt(2/pi)
    constexpr float kBeta = 0.044715F;
    for (std::size_t i = 0; i < count; ++i) {
        const float value = x[i];
        const float inner = kAlpha * (value + kBeta * value * value * value);
        out[i] = 0.5F * value * (1.0F + std::tanh(inner));
    }
}

void softmax_rows_scalar(const float* x, float* out, std::size_t row_begin,
                         std::size_t row_end, std::size_t cols)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        const float* in = x + row * cols;
        float* dst = out + row * cols;
        float max_value = -std::numeric_limits<float>::infinity();
        for (std::size_t i = 0; i < cols; ++i) {
            max_value = std::max(max_value, in[i]);
        }
        double sum = 0.0;
        for (std::size_t i = 0; i < cols; ++i) {
            const float value = std::exp(in[i] - max_value);
            dst[i] = value;
            sum += static_cast<double>(value);
        }
        const float inv_sum = 1.0F / static_cast<float>(sum);
        for (std::size_t i = 0; i < cols; ++i) {
            dst[i] *= inv_sum;
        }
    }
}

} // namespace nexus::runtime::detail::cpu
