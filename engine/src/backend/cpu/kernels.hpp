#pragma once

#include <cstddef>

namespace nexus::runtime::detail::cpu {

// Matrix multiplication kernels. `a` and `out` point at the base of the full
// matrices; only rows [row_begin, row_end) are written by this call.
void matmul_nn_rows_scalar(const float* a, const float* b, float* out,
                           std::size_t row_begin, std::size_t row_end,
                           std::size_t k, std::size_t n);
void matmul_nn_rows_avx2(const float* a, const float* b, float* out,
                         std::size_t row_begin, std::size_t row_end,
                         std::size_t k, std::size_t n);

void matmul_nt_rows_scalar(const float* a, const float* b, float* out,
                           std::size_t row_begin, std::size_t row_end,
                           std::size_t k, std::size_t n);
void matmul_nt_rows_avx2(const float* a, const float* b, float* out,
                         std::size_t row_begin, std::size_t row_end,
                         std::size_t k, std::size_t n);

// Normalization over rows of length cols.
void rms_norm_rows_scalar(const float* x, const float* weight, float* out,
                          std::size_t row_begin, std::size_t row_end,
                          std::size_t cols, float eps);
void rms_norm_rows_avx2(const float* x, const float* weight, float* out,
                        std::size_t row_begin, std::size_t row_end,
                        std::size_t cols, float eps);

void layer_norm_rows_scalar(const float* x, const float* weight, const float* bias,
                            float* out, std::size_t row_begin, std::size_t row_end,
                            std::size_t cols, float eps);
void layer_norm_rows_avx2(const float* x, const float* weight, const float* bias,
                          float* out, std::size_t row_begin, std::size_t row_end,
                          std::size_t cols, float eps);

// Elementwise range kernels over [begin, end).
void vec_add_scalar(const float* a, const float* b, float* out,
                    std::size_t begin, std::size_t end);
void vec_add_avx2(const float* a, const float* b, float* out,
                  std::size_t begin, std::size_t end);

void vec_mul_scalar(const float* a, const float* b, float* out,
                    std::size_t begin, std::size_t end);
void vec_mul_avx2(const float* a, const float* b, float* out,
                  std::size_t begin, std::size_t end);

void vec_scale_scalar(float* x, float factor, std::size_t begin, std::size_t end);
void vec_scale_avx2(float* x, float factor, std::size_t begin, std::size_t end);

void dot_scalar(const float* a, const float* b, std::size_t count,
                float* partial_out);
void dot_avx2(const float* a, const float* b, std::size_t count,
              float* partial_out);

// Activations and softmax are intentionally scalar in 0.1.0.
void silu_scalar(const float* x, float* out, std::size_t count);
void gelu_scalar(const float* x, float* out, std::size_t count);
void softmax_rows_scalar(const float* x, float* out, std::size_t row_begin,
                         std::size_t row_end, std::size_t cols);

} // namespace nexus::runtime::detail::cpu
