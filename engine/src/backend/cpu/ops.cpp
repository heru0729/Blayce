#include "nexus/runtime/ops.h"

#include "kernels.hpp"
#include "kernels_quant.hpp"
#include "nexus/runtime/error.h"
#include "nexus/runtime/registry.h"
#include "tensor/quant_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace nexus::runtime::cpu {
namespace {

void require_valid(const Tensor& tensor, const char* role)
{
    if (!tensor.valid()) {
        fail(ErrorCode::invalid_argument, std::string(role) + " tensor has no storage");
    }
}

void require_f32(const Tensor& tensor, const char* role)
{
    require_valid(tensor, role);
    if (tensor.dtype() != DType::f32) {
        fail(ErrorCode::unsupported_dtype,
             std::string(role) + " tensor must be f32, got " +
                 std::string(to_string(tensor.dtype())));
    }
}

void require_writable(const Tensor& tensor, const char* role)
{
    require_f32(tensor, role);
    if (tensor.is_read_only()) {
        fail(ErrorCode::invalid_state, std::string(role) + " tensor is read-only");
    }
}

void require_matrix(const Tensor& tensor, const char* role)
{
    require_f32(tensor, role);
    if (tensor.shape().rank() != 2) {
        fail(ErrorCode::shape_mismatch,
             std::string(role) + " must be rank 2, got " +
                 tensor.shape().to_string());
    }
}

void require_same_shape(const Tensor& a, const Tensor& b, const char* role)
{
    if (a.shape() != b.shape()) {
        fail(ErrorCode::shape_mismatch,
             std::string(role) + " shape mismatch: " + a.shape().to_string() +
                 " vs " + b.shape().to_string());
    }
}

bool use_avx2(const ExecutionContext& ctx)
{
    return ctx.simd == SimdLevel::avx2 && simd_available(SimdLevel::avx2);
}

template <typename Fn>
void parallel_rows(std::size_t rows, const ExecutionContext& ctx, Fn&& fn)
{
    if (ctx.thread_pool == nullptr || rows <= 1) {
        fn(std::size_t{0}, rows);
        return;
    }
    const std::size_t threads = ctx.thread_pool->size();
    // Two chunks per thread balances load without drowning small matrices
    // (k/v projections) in task-queue synchronization.
    const std::size_t grain = std::max<std::size_t>(1, rows / (threads * 2));
    ctx.thread_pool->parallel_for(0, rows, grain,
                                  [&fn](std::size_t begin, std::size_t end) {
                                      fn(begin, end);
                                  });
}

template <typename Fn>
void parallel_elements(std::size_t count, const ExecutionContext& ctx, Fn&& fn)
{
    constexpr std::size_t kGrain = 16384;
    if (ctx.thread_pool == nullptr || count <= kGrain) {
        fn(std::size_t{0}, count);
        return;
    }
    ctx.thread_pool->parallel_for(0, count, kGrain,
                                  [&fn](std::size_t begin, std::size_t end) {
                                      fn(begin, end);
                                  });
}

} // namespace

void matmul(const Tensor& a, const Tensor& b, Tensor& out, MatmulLayout layout,
            const ExecutionContext& ctx)
{
    require_matrix(a, "a");
    require_matrix(b, "b");
    require_writable(out, "out");
    if (out.shape().rank() != 2) {
        fail(ErrorCode::shape_mismatch,
             "out must be rank 2, got " + out.shape().to_string());
    }

    const std::size_t m = static_cast<std::size_t>(a.dim(0));
    const std::size_t k = static_cast<std::size_t>(a.dim(1));
    std::size_t n = 0;
    if (layout == MatmulLayout::nn) {
        if (b.dim(0) != static_cast<std::int64_t>(k)) {
            fail(ErrorCode::shape_mismatch,
                 "matmul nn inner dimensions differ: a=" + a.shape().to_string() +
                     " b=" + b.shape().to_string());
        }
        n = static_cast<std::size_t>(b.dim(1));
    } else {
        if (b.dim(1) != static_cast<std::int64_t>(k)) {
            fail(ErrorCode::shape_mismatch,
                 "matmul nt inner dimensions differ: a=" + a.shape().to_string() +
                     " b=" + b.shape().to_string());
        }
        n = static_cast<std::size_t>(b.dim(0));
    }
    if (out.dim(0) != static_cast<std::int64_t>(m) ||
        out.dim(1) != static_cast<std::int64_t>(n)) {
        fail(ErrorCode::shape_mismatch,
             "matmul output must be [" + std::to_string(m) + ", " +
                 std::to_string(n) + "], got " + out.shape().to_string());
    }

    const float* a_data = a.f32_data();
    const float* b_data = b.f32_data();
    float* out_data = out.f32_data();
    const bool avx2 = use_avx2(ctx);

    parallel_rows(m, ctx, [&](std::size_t begin, std::size_t end) {
        if (layout == MatmulLayout::nn) {
            if (avx2) {
                detail::cpu::matmul_nn_rows_avx2(a_data, b_data, out_data, begin, end, k, n);
            } else {
                detail::cpu::matmul_nn_rows_scalar(a_data, b_data, out_data, begin, end, k, n);
            }
        } else {
            if (avx2) {
                detail::cpu::matmul_nt_rows_avx2(a_data, b_data, out_data, begin, end, k, n);
            } else {
                detail::cpu::matmul_nt_rows_scalar(a_data, b_data, out_data, begin, end, k, n);
            }
        }
    });
}

void matmul_quantized(const Tensor& a, const Tensor& b, Tensor& out,
                      const ExecutionContext& ctx)
{
    require_matrix(a, "a");
    require_writable(out, "out");
    require_valid(b, "b");
    if (b.shape().rank() != 2) {
        fail(ErrorCode::shape_mismatch,
             "quantized weight must be rank 2, got " + b.shape().to_string());
    }
    if (!b.is_quantized()) {
        fail(ErrorCode::unsupported_quantization,
             "matmul_quantized requires a quantized weight tensor");
    }
    const auto* support = find_quantization(b.dtype());
    if (support == nullptr || !support->native_compute) {
        fail(ErrorCode::unsupported_quantization,
             "direct quantized compute is not supported for dtype " +
                 std::string(to_string(b.dtype())));
    }
    if (out.shape().rank() != 2) {
        fail(ErrorCode::shape_mismatch,
             "quantized matmul output must be rank 2");
    }

    const std::size_t m = static_cast<std::size_t>(a.dim(0));
    const std::size_t k = static_cast<std::size_t>(a.dim(1));
    const std::size_t n = static_cast<std::size_t>(b.dim(0));
    if (b.dim(1) != static_cast<std::int64_t>(k)) {
        fail(ErrorCode::shape_mismatch,
             "quantized matmul inner dimensions differ: a=" +
                 a.shape().to_string() + " b=" + b.shape().to_string());
    }
    if (out.dim(0) != static_cast<std::int64_t>(m) ||
        out.dim(1) != static_cast<std::int64_t>(n)) {
        fail(ErrorCode::shape_mismatch,
             "quantized matmul output must be [" + std::to_string(m) + ", " +
                 std::to_string(n) + "], got " + out.shape().to_string());
    }
    const auto& info = dtype_info(b.dtype());
    if (m == 0 || n == 0 || k == 0 ||
        k % info.block_size != 0) {
        fail(ErrorCode::shape_mismatch,
             "quantized matmul requires positive M/N and block-aligned K");
    }

    const std::size_t row_bytes = (k / info.block_size) * info.type_size;
    const auto* b_data = static_cast<const std::uint8_t*>(b.data());
    const float* a_data = a.f32_data();
    float* out_data = out.f32_data();
    const bool avx2 = use_avx2(ctx);

    // Prefill fast path: one quantized weight row is decoded once and reused
    // for every activation row. Parallelize over output columns so each task
    // keeps its weight row hot and writes strided outputs.
    // NEXUS_DISABLE_MULTIROW_QUANT is a diagnostic A/B switch only.
    static const bool disable_multirow_quant =
        std::getenv("NEXUS_DISABLE_MULTIROW_QUANT") != nullptr;

    // Decode fast path: Q4_K/Q5_K need sum(activations) for the min term.
    // Precompute it once per matmul instead of once per output column.
    if (avx2 && m == 1 && !disable_multirow_quant &&
        (b.dtype() == DType::q4_k || b.dtype() == DType::q5_k)) {
        const std::size_t subblocks = k / 32;
        std::vector<float> activation_sums(subblocks);
        for (std::size_t sub = 0; sub < subblocks; ++sub) {
            const float* xs = a_data + sub * 32;
            float sum = 0.0F;
            for (std::size_t i = 0; i < 32; ++i) {
                sum += xs[i];
            }
            activation_sums[sub] = sum;
        }
        const auto compute_columns = [&](std::size_t begin, std::size_t end) {
            for (std::size_t col = begin; col < end; ++col) {
                out_data[col] = detail::cpu::dot_quant_row_avx2(
                    b.dtype(), b_data + col * row_bytes, a_data, k,
                    activation_sums.data());
            }
        };
        if (ctx.thread_pool == nullptr || ctx.thread_pool->size() == 1) {
            compute_columns(0, n);
        } else {
            const std::size_t threads = ctx.thread_pool->size();
            const std::size_t grain =
                std::max<std::size_t>(1, n / (threads * 2));
            ctx.thread_pool->parallel_for(
                0, n, grain,
                [&compute_columns](std::size_t begin, std::size_t end) {
                    compute_columns(begin, end);
                });
        }
        return;
    }

    if (avx2 && m > 1 && !disable_multirow_quant) {
        const bool needs_sums =
            b.dtype() == DType::q4_k || b.dtype() == DType::q5_k;
        std::vector<float> activation_sums;
        const float* sums_ptr = nullptr;
        if (needs_sums) {
            const std::size_t subblocks = k / 32;
            activation_sums.resize(m * subblocks);
            for (std::size_t row = 0; row < m; ++row) {
                for (std::size_t sub = 0; sub < subblocks; ++sub) {
                    const float* xs = a_data + row * k + sub * 32;
                    float sum = 0.0F;
                    for (std::size_t i = 0; i < 32; ++i) {
                        sum += xs[i];
                    }
                    activation_sums[row * subblocks + sub] = sum;
                }
            }
            sums_ptr = activation_sums.data();
        }
        const auto compute_columns = [&](std::size_t begin, std::size_t end) {
            std::vector<float> values(m);
            for (std::size_t col = begin; col < end; ++col) {
                const void* weight_row = b_data + col * row_bytes;
                detail::cpu::dot_quant_row_multi_avx2(
                    b.dtype(), weight_row, a_data, k, m, values.data(),
                    sums_ptr);
                for (std::size_t row = 0; row < m; ++row) {
                    out_data[row * n + col] = values[row];
                }
            }
        };
        if (ctx.thread_pool == nullptr || ctx.thread_pool->size() == 1) {
            compute_columns(0, n);
        } else {
            const std::size_t threads = ctx.thread_pool->size();
            const std::size_t grain =
                std::max<std::size_t>(1, n / (threads * 2));
            ctx.thread_pool->parallel_for(
                0, n, grain,
                [&compute_columns](std::size_t begin, std::size_t end) {
                    compute_columns(begin, end);
                });
        }
        return;
    }

    const auto compute = [&](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const std::size_t row = index / n;
            const std::size_t col = index % n;
            const void* weight_row = b_data + col * row_bytes;
            const float* input_row = a_data + row * k;
            const float value =
                avx2 ? detail::cpu::dot_quant_row_avx2(b.dtype(), weight_row,
                                                       input_row, k)
                     : detail::cpu::dot_quant_row_scalar(b.dtype(), weight_row,
                                                         input_row, k);
            if (!std::isfinite(value)) {
                fail(ErrorCode::malformed_file,
                     "quantized matmul produced a non-finite value");
            }
            out_data[index] = value;
        }
    };

    const std::size_t total = m * n;
    if (ctx.thread_pool == nullptr || ctx.thread_pool->size() == 1) {
        compute(0, total);
    } else {
        const std::size_t threads = ctx.thread_pool->size();
        const std::size_t grain = std::max<std::size_t>(1, total / (threads * 2));
        ctx.thread_pool->parallel_for(0, total, grain,
                                      [&compute](std::size_t begin,
                                                 std::size_t end) {
                                          compute(begin, end);
                                      });
    }
}

void embedding_lookup(const Tensor& table, std::int32_t token, Tensor& out,
                      const ExecutionContext&)
{
    require_valid(table, "embedding table");
    require_writable(out, "embedding output");
    if (table.shape().rank() != 2) {
        fail(ErrorCode::shape_mismatch,
             "embedding table must be rank 2, got " +
                 table.shape().to_string());
    }
    const std::int64_t rows = table.dim(0);
    const std::int64_t cols = table.dim(1);
    if (token < 0 || token >= rows) {
        fail(ErrorCode::out_of_range,
             "embedding token id " + std::to_string(token) +
                 " is outside [0, " + std::to_string(rows) + ")");
    }
    const bool valid_shape =
        (out.shape().rank() == 1 && out.dim(0) == cols) ||
        (out.shape().rank() == 2 && out.dim(0) == 1 && out.dim(1) == cols);
    if (!valid_shape) {
        fail(ErrorCode::shape_mismatch,
             "embedding output must be [" + std::to_string(cols) + "] or [1, " +
                 std::to_string(cols) + "]");
    }

    float* destination = out.f32_data();
    if (table.dtype() == DType::f32) {
        const auto* source = static_cast<const float*>(table.data()) +
                             static_cast<std::size_t>(token) * cols;
        std::memcpy(destination, source,
                    static_cast<std::size_t>(cols) * sizeof(float));
        return;
    }
    const auto* support = find_quantization(table.dtype());
    if (support == nullptr || !support->native_compute) {
        fail(ErrorCode::unsupported_quantization,
             "embedding lookup does not support dtype " +
                 std::string(to_string(table.dtype())));
    }
    const auto& info = dtype_info(table.dtype());
    if (static_cast<std::uint64_t>(cols) % info.block_size != 0) {
        fail(ErrorCode::unsupported_quantization,
             "quantized embedding row is not block aligned");
    }
    const std::size_t row_bytes =
        (static_cast<std::size_t>(cols) / info.block_size) * info.type_size;
    const auto* source = static_cast<const std::uint8_t*>(table.data()) +
                         static_cast<std::size_t>(token) * row_bytes;
    dequantize_row(table.dtype(), source, destination,
                   static_cast<std::size_t>(cols));
}

void add(const Tensor& a, const Tensor& b, Tensor& out, const ExecutionContext& ctx)
{
    require_f32(a, "a");
    require_f32(b, "b");
    require_writable(out, "out");
    require_same_shape(a, b, "add");
    require_same_shape(a, out, "add output");

    const float* a_data = a.f32_data();
    const float* b_data = b.f32_data();
    float* out_data = out.f32_data();
    const bool avx2 = use_avx2(ctx);
    parallel_elements(a.numel(), ctx, [&](std::size_t begin, std::size_t end) {
        if (avx2) {
            detail::cpu::vec_add_avx2(a_data, b_data, out_data, begin, end);
        } else {
            detail::cpu::vec_add_scalar(a_data, b_data, out_data, begin, end);
        }
    });
}

void mul(const Tensor& a, const Tensor& b, Tensor& out, const ExecutionContext& ctx)
{
    require_f32(a, "a");
    require_f32(b, "b");
    require_writable(out, "out");
    require_same_shape(a, b, "mul");
    require_same_shape(a, out, "mul output");

    const float* a_data = a.f32_data();
    const float* b_data = b.f32_data();
    float* out_data = out.f32_data();
    const bool avx2 = use_avx2(ctx);
    parallel_elements(a.numel(), ctx, [&](std::size_t begin, std::size_t end) {
        if (avx2) {
            detail::cpu::vec_mul_avx2(a_data, b_data, out_data, begin, end);
        } else {
            detail::cpu::vec_mul_scalar(a_data, b_data, out_data, begin, end);
        }
    });
}

void scale_inplace(Tensor& x, float factor, const ExecutionContext& ctx)
{
    require_writable(x, "x");
    float* data = x.f32_data();
    const bool avx2 = use_avx2(ctx);
    parallel_elements(x.numel(), ctx, [&](std::size_t begin, std::size_t end) {
        if (avx2) {
            detail::cpu::vec_scale_avx2(data, factor, begin, end);
        } else {
            detail::cpu::vec_scale_scalar(data, factor, begin, end);
        }
    });
}

void rms_norm(const Tensor& x, const Tensor& weight, Tensor& out, float eps,
              const ExecutionContext& ctx)
{
    require_f32(x, "x");
    require_f32(weight, "weight");
    require_writable(out, "out");
    if (x.shape() != out.shape()) {
        fail(ErrorCode::shape_mismatch,
             "rms_norm output shape " + out.shape().to_string() +
                 " does not match input " + x.shape().to_string());
    }
    const std::int64_t cols = x.shape().last_dim();
    if (weight.shape().rank() != 1 || weight.dim(0) != cols) {
        fail(ErrorCode::shape_mismatch,
             "rms_norm weight must be [" + std::to_string(cols) +
                 "], got " + weight.shape().to_string());
    }
    if (!std::isfinite(eps) || eps < 0.0F) {
        fail(ErrorCode::invalid_argument, "rms_norm epsilon must be finite and >= 0");
    }

    const std::size_t rows = x.numel() / static_cast<std::size_t>(cols);
    const std::size_t columns = static_cast<std::size_t>(cols);
    const float* x_data = x.f32_data();
    const float* w_data = weight.f32_data();
    float* out_data = out.f32_data();
    const bool avx2 = use_avx2(ctx);

    parallel_rows(rows, ctx, [&](std::size_t begin, std::size_t end) {
        if (avx2) {
            detail::cpu::rms_norm_rows_avx2(x_data, w_data, out_data, begin, end,
                                            columns, eps);
        } else {
            detail::cpu::rms_norm_rows_scalar(x_data, w_data, out_data, begin, end,
                                              columns, eps);
        }
    });
}

void layer_norm(const Tensor& x, const Tensor& weight, const Tensor& bias,
                Tensor& out, float eps, const ExecutionContext& ctx)
{
    require_f32(x, "x");
    require_f32(weight, "weight");
    require_f32(bias, "bias");
    require_writable(out, "out");
    if (x.shape() != out.shape()) {
        fail(ErrorCode::shape_mismatch,
             "layer_norm output shape " + out.shape().to_string() +
                 " does not match input " + x.shape().to_string());
    }
    const std::int64_t cols = x.shape().last_dim();
    if (weight.shape().rank() != 1 || weight.dim(0) != cols ||
        bias.shape().rank() != 1 || bias.dim(0) != cols) {
        fail(ErrorCode::shape_mismatch,
             "layer_norm weight/bias must both be [" + std::to_string(cols) +
                 "], got " + weight.shape().to_string() + " and " +
                 bias.shape().to_string());
    }
    if (!std::isfinite(eps) || eps < 0.0F) {
        fail(ErrorCode::invalid_argument,
             "layer_norm epsilon must be finite and >= 0");
    }

    const std::size_t rows = x.numel() / static_cast<std::size_t>(cols);
    const std::size_t columns = static_cast<std::size_t>(cols);
    const float* x_data = x.f32_data();
    const float* w_data = weight.f32_data();
    const float* b_data = bias.f32_data();
    float* out_data = out.f32_data();
    const bool avx2 = use_avx2(ctx);

    parallel_rows(rows, ctx, [&](std::size_t begin, std::size_t end) {
        if (avx2) {
            detail::cpu::layer_norm_rows_avx2(x_data, w_data, b_data, out_data,
                                             begin, end, columns, eps);
        } else {
            detail::cpu::layer_norm_rows_scalar(x_data, w_data, b_data, out_data,
                                                begin, end, columns, eps);
        }
    });
}

void silu(const Tensor& x, Tensor& out, const ExecutionContext& ctx)
{
    require_f32(x, "x");
    require_writable(out, "out");
    require_same_shape(x, out, "silu");
    const std::size_t count = x.numel();
    const float* x_data = x.f32_data();
    float* out_data = out.f32_data();
    parallel_elements(count, ctx, [&](std::size_t begin, std::size_t end) {
        detail::cpu::silu_scalar(x_data + begin, out_data + begin, end - begin);
    });
}

void gelu(const Tensor& x, Tensor& out, const ExecutionContext& ctx)
{
    require_f32(x, "x");
    require_writable(out, "out");
    require_same_shape(x, out, "gelu");
    const std::size_t count = x.numel();
    const float* x_data = x.f32_data();
    float* out_data = out.f32_data();
    parallel_elements(count, ctx, [&](std::size_t begin, std::size_t end) {
        detail::cpu::gelu_scalar(x_data + begin, out_data + begin, end - begin);
    });
}

void softmax(const Tensor& x, Tensor& out, const ExecutionContext& ctx)
{
    require_f32(x, "x");
    require_writable(out, "out");
    require_same_shape(x, out, "softmax");
    const std::size_t cols = static_cast<std::size_t>(x.shape().last_dim());
    if (cols == 0) {
        fail(ErrorCode::shape_mismatch, "softmax over an empty dimension");
    }
    const std::size_t rows = x.numel() / cols;
    const float* x_data = x.f32_data();
    float* out_data = out.f32_data();

    parallel_rows(rows, ctx, [&](std::size_t begin, std::size_t end) {
        detail::cpu::softmax_rows_scalar(x_data, out_data, begin, end, cols);
    });
}

float dot(const Tensor& a, const Tensor& b, const ExecutionContext& ctx)
{
    require_f32(a, "a");
    require_f32(b, "b");
    require_same_shape(a, b, "dot");
    const std::size_t count = a.numel();
    if (count == 0) {
        return 0.0F;
    }
    float result = 0.0F;
    if (use_avx2(ctx)) {
        detail::cpu::dot_avx2(a.f32_data(), b.f32_data(), count, &result);
    } else {
        detail::cpu::dot_scalar(a.f32_data(), b.f32_data(), count, &result);
    }
    return result;
}

} // namespace nexus::runtime::cpu
