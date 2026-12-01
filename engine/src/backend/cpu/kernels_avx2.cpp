#include "kernels.hpp"

#include <immintrin.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

// This translation unit is compiled with -mavx2 -mfma. It is only called after
// runtime feature detection confirms AVX2 and FMA support.

namespace nexus::runtime::detail::cpu {
namespace {

inline float hsum256(__m256 value) noexcept
{
    __m128 low = _mm256_castps256_ps128(value);
    __m128 high = _mm256_extractf128_ps(value, 1);
    low = _mm_add_ps(low, high);
    __m128 shuffled = _mm_movehl_ps(low, low);
    low = _mm_add_ps(low, shuffled);
    shuffled = _mm_shuffle_ps(low, low, 1);
    low = _mm_add_ss(low, shuffled);
    return _mm_cvtss_f32(low);
}

inline float dot_avx2_inner(const float* a, const float* b, std::size_t count) noexcept
{
    __m256 acc0 = _mm256_setzero_ps();
    __m256 acc1 = _mm256_setzero_ps();
    std::size_t i = 0;
    for (; i + 16 <= count; i += 16) {
        acc0 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i), acc0);
        acc1 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i + 8),
                               _mm256_loadu_ps(b + i + 8), acc1);
    }
    for (; i + 8 <= count; i += 8) {
        acc0 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i), acc0);
    }
    float sum = hsum256(_mm256_add_ps(acc0, acc1));
    for (; i < count; ++i) {
        sum += a[i] * b[i];
    }
    return sum;
}

inline float horizontal_sum(const float* values, std::size_t count) noexcept
{
    __m256 acc = _mm256_setzero_ps();
    std::size_t i = 0;
    for (; i + 8 <= count; i += 8) {
        const __m256 v = _mm256_loadu_ps(values + i);
        acc = _mm256_add_ps(acc, _mm256_mul_ps(v, v));
    }
    float sum = hsum256(acc);
    for (; i < count; ++i) {
        sum += values[i] * values[i];
    }
    return sum;
}

} // namespace

void matmul_nn_rows_avx2(const float* a, const float* b, float* out,
                         std::size_t row_begin, std::size_t row_end,
                         std::size_t k, std::size_t n)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        const float* a_row = a + row * k;
        float* out_row = out + row * n;
        std::size_t col = 0;
        for (; col + 8 <= n; col += 8) {
            _mm256_storeu_ps(out_row + col, _mm256_setzero_ps());
        }
        for (; col < n; ++col) {
            out_row[col] = 0.0F;
        }

        for (std::size_t kk = 0; kk < k; ++kk) {
            const __m256 av = _mm256_set1_ps(a_row[kk]);
            const float* b_row = b + kk * n;
            std::size_t j = 0;
            for (; j + 8 <= n; j += 8) {
                __m256 acc = _mm256_loadu_ps(out_row + j);
                acc = _mm256_fmadd_ps(av, _mm256_loadu_ps(b_row + j), acc);
                _mm256_storeu_ps(out_row + j, acc);
            }
            for (; j < n; ++j) {
                out_row[j] += a_row[kk] * b_row[j];
            }
        }
    }
}

void matmul_nt_rows_avx2(const float* a, const float* b, float* out,
                         std::size_t row_begin, std::size_t row_end,
                         std::size_t k, std::size_t n)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        const float* a_row = a + row * k;
        float* out_row = out + row * n;
        for (std::size_t col = 0; col < n; ++col) {
            out_row[col] = dot_avx2_inner(a_row, b + col * k, k);
        }
    }
}

void rms_norm_rows_avx2(const float* x, const float* weight, float* out,
                        std::size_t row_begin, std::size_t row_end,
                        std::size_t cols, float eps)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        const float* in = x + row * cols;
        float* dst = out + row * cols;
        const float mean_square =
            horizontal_sum(in, cols) / static_cast<float>(cols);
        const __m256 scale =
            _mm256_set1_ps(1.0F / std::sqrt(mean_square + eps));
        std::size_t i = 0;
        for (; i + 8 <= cols; i += 8) {
            const __m256 value = _mm256_loadu_ps(in + i);
            const __m256 w = _mm256_loadu_ps(weight + i);
            _mm256_storeu_ps(dst + i,
                             _mm256_mul_ps(_mm256_mul_ps(value, scale), w));
        }
        const float scale_scalar = 1.0F / std::sqrt(mean_square + eps);
        for (; i < cols; ++i) {
            dst[i] = in[i] * scale_scalar * weight[i];
        }
    }
}

void layer_norm_rows_avx2(const float* x, const float* weight, const float* bias,
                          float* out, std::size_t row_begin, std::size_t row_end,
                          std::size_t cols, float eps)
{
    for (std::size_t row = row_begin; row < row_end; ++row) {
        const float* in = x + row * cols;
        float* dst = out + row * cols;

        __m256 sum_vec = _mm256_setzero_ps();
        std::size_t i = 0;
        for (; i + 8 <= cols; i += 8) {
            sum_vec = _mm256_add_ps(sum_vec, _mm256_loadu_ps(in + i));
        }
        float sum = hsum256(sum_vec);
        for (; i < cols; ++i) {
            sum += in[i];
        }
        const float mean = sum / static_cast<float>(cols);

        const __m256 mean_vec = _mm256_set1_ps(mean);
        __m256 var_vec = _mm256_setzero_ps();
        i = 0;
        for (; i + 8 <= cols; i += 8) {
            const __m256 delta = _mm256_sub_ps(_mm256_loadu_ps(in + i), mean_vec);
            var_vec = _mm256_fmadd_ps(delta, delta, var_vec);
        }
        float variance = hsum256(var_vec);
        for (; i < cols; ++i) {
            const float delta = in[i] - mean;
            variance += delta * delta;
        }
        const float inv_std =
            1.0F / std::sqrt(variance / static_cast<float>(cols) + eps);
        const __m256 inv_std_vec = _mm256_set1_ps(inv_std);

        i = 0;
        for (; i + 8 <= cols; i += 8) {
            const __m256 value = _mm256_sub_ps(_mm256_loadu_ps(in + i), mean_vec);
            const __m256 normalized = _mm256_mul_ps(value, inv_std_vec);
            const __m256 w = _mm256_loadu_ps(weight + i);
            const __m256 b = _mm256_loadu_ps(bias + i);
            _mm256_storeu_ps(dst + i,
                             _mm256_fmadd_ps(normalized, w, b));
        }
        for (; i < cols; ++i) {
            dst[i] = (in[i] - mean) * inv_std * weight[i] + bias[i];
        }
    }
}

void vec_add_avx2(const float* a, const float* b, float* out,
                  std::size_t begin, std::size_t end)
{
    std::size_t i = begin;
    for (; i + 8 <= end; i += 8) {
        _mm256_storeu_ps(out + i,
                         _mm256_add_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i)));
    }
    for (; i < end; ++i) {
        out[i] = a[i] + b[i];
    }
}

void vec_mul_avx2(const float* a, const float* b, float* out,
                  std::size_t begin, std::size_t end)
{
    std::size_t i = begin;
    for (; i + 8 <= end; i += 8) {
        _mm256_storeu_ps(out + i,
                         _mm256_mul_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i)));
    }
    for (; i < end; ++i) {
        out[i] = a[i] * b[i];
    }
}

void vec_scale_avx2(float* x, float factor, std::size_t begin, std::size_t end)
{
    const __m256 factor_vec = _mm256_set1_ps(factor);
    std::size_t i = begin;
    for (; i + 8 <= end; i += 8) {
        _mm256_storeu_ps(x + i, _mm256_mul_ps(_mm256_loadu_ps(x + i), factor_vec));
    }
    for (; i < end; ++i) {
        x[i] *= factor;
    }
}

void dot_avx2(const float* a, const float* b, std::size_t count,
              float* partial_out)
{
    *partial_out = dot_avx2_inner(a, b, count);
}

} // namespace nexus::runtime::detail::cpu
