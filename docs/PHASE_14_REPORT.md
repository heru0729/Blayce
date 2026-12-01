# Phase 14 Report — Inference Acceleration

Date: 2026-12-01
Status: PARTIAL.

## Implemented and measured

- **Direct Vulkan quantized GEMV** for Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/Q6_K.
- Quantized weights are read from packed GGUF storage with no F32 expansion.
- One workgroup per output, 128 threads over 32-element quantization units,
  shared-memory reduction.
- F32 weights keep the transposed GEMV path; quantized and F32 matrices can
  coexist.
- Automatic VRAM estimation now uses actual storage bytes.

Measured improvement on TinyLlama Q4_K_M:

- F32 GPU path: 55.3 tok/s, 3.85 GiB weights.
- Quantized GPU path: 113.8 tok/s, 601 MiB weights.
- Q4_0: 175.8 tok/s; Q5_0: 151.9; Q5_K_M: 84.4; Q6_K: 60.8.

Mistral-7B Q4_K_M: 3.59 tok/s CPU vs 24.37 tok/s full GPU.

## Not implemented

- Batched prefill / quantized GEMM (M > 1). Prompt tokens are still processed
  one at a time.
- Flash Attention, Paged KV Cache, Continuous Batching.
- GPU sampling, asynchronous multi-queue execution, prefix cache.
- CUDA/HIP/Intel-specific kernels (no hardware/toolchains).
- Tensor-core / FP8 / INT8 activation paths.
- Multi-GPU scheduling (Phase 15).

## Result

Phase 14 is **partial**. The GPU quantized storage/GEMM path is a real,
measured optimization. The remaining scheduling and batched kernels are not
claimed and remain future work.
