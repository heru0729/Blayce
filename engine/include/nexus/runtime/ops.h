#pragma once

#include "nexus/runtime/cpu.h"
#include "nexus/runtime/tensor.h"
#include "nexus/runtime/thread_pool.h"

namespace nexus::runtime {

struct ExecutionContext {
    ThreadPool* thread_pool = nullptr;
    SimdLevel simd = SimdLevel::scalar;
};

enum class MatmulLayout {
    // b is [K, N]
    nn,
    // b is [N, K] (weight layout: out = a * b^T)
    nt,
};

// All ops are synchronous, CPU-only in 0.3.0, and operate on contiguous F32
// tensors. Outputs must already be allocated with the correct shape/dtype.
// Every op validates shapes and dtypes and throws Error(shape_mismatch /
// unsupported_dtype) rather than returning silent garbage.
namespace cpu {

void matmul(const Tensor& a, const Tensor& b, Tensor& out, MatmulLayout layout,
            const ExecutionContext& ctx);

// Direct quantized-weight matmul. b must be a rank-2 quantized tensor in
// weight layout [N, K]; a is F32 [M, K], out is F32 [M, N]. Weight rows stay in
// quantized block storage; decoding happens one 32-element block at a time.
// Supported: Q8_0, Q4_0, Q4_1, Q5_0, Q5_1 (the registry marks native_compute).
void matmul_quantized(const Tensor& a, const Tensor& b, Tensor& out,
                      const ExecutionContext& ctx);

// Copies one embedding row into out. table is [vocab, cols] F32 or directly
// supported quantized storage; out is F32 with [cols] or [1, cols] shape.
void embedding_lookup(const Tensor& table, std::int32_t token, Tensor& out,
                      const ExecutionContext& ctx);

void add(const Tensor& a, const Tensor& b, Tensor& out, const ExecutionContext& ctx);
void mul(const Tensor& a, const Tensor& b, Tensor& out, const ExecutionContext& ctx);
void scale_inplace(Tensor& x, float factor, const ExecutionContext& ctx);

// Normalizes over the innermost dimension. weight/bias have [cols] shape.
void rms_norm(const Tensor& x, const Tensor& weight, Tensor& out, float eps,
              const ExecutionContext& ctx);
void layer_norm(const Tensor& x, const Tensor& weight, const Tensor& bias,
                Tensor& out, float eps, const ExecutionContext& ctx);

void silu(const Tensor& x, Tensor& out, const ExecutionContext& ctx);
void gelu(const Tensor& x, Tensor& out, const ExecutionContext& ctx);
void softmax(const Tensor& x, Tensor& out, const ExecutionContext& ctx);

// Sum of elementwise products over the whole tensor. Used by tests and
// diagnostics; shapes must match.
float dot(const Tensor& a, const Tensor& b, const ExecutionContext& ctx);

} // namespace cpu
} // namespace nexus::runtime
