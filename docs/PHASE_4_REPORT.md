# Phase 4 Completion Report — Vulkan Compute and GPU Transformer

Date: 2026-12-01
Version: NEXUS 0.5.0
Scope: Vulkan device discovery, compute infrastructure, full-GPU Llama
inference, hybrid CPU/GPU layer offload, automatic backend selection, real-model
validation, and measured benchmarks.

## 1. Result

Phase 4 is complete for the supported Llama GPU path:

- Vulkan 1.0 loader is dynamic (`vulkan-1.dll` + volk). No Vulkan import
  library or Vulkan SDK is required to build or run the shipped runtime.
- Physical device enumeration reports name, API version, device-local VRAM and
  compute-queue availability.
- A compute context creates a logical device, command buffer, fence,
  descriptor sets, pipelines, device-local buffers and host-visible staging.
- Five compute kernels run on the GPU: GEMV, RMSNorm, RoPE, causal attention
  (GQA) and SiLU-gated multiply. Residual add is a sixth kernel.
- Full-GPU Llama inference runs all decoder layers, attention, KV cache, final
  RMSNorm and the output projection on the GPU.
- Hybrid inference runs the first N layers on the GPU and the remaining layers
  plus final head on the CPU.
- Automatic selection uses the measured Vulkan device-local heap, reserves
  512 MiB or 10% (whichever is larger), and chooses full GPU, hybrid, or CPU.
- Quantized GGUF weights (including Q4_K/Q5_K/Q6_K) are dequantized to F32
  while uploading. VRAM use is therefore about 4 bytes per parameter, not the
  quantized file size.
- GPU KV cache is device-local. Logits are copied to the CPU for sampling.
- **155/155 tests pass** on the Vulkan build. A Vulkan-disabled build passes the
  same CPU tests and skips the 8 GPU tests.

## 2. Implementation

### Loader and device

- `engine/src/vulkan/vulkan_backend.cpp`: lightweight enumeration used by the
  CLI and runtime capabilities.
- `engine/src/vulkan/vulkan_compute.cpp`: portable Vulkan compute context and a
  reference matmul self-test.
- `engine/src/transformer/gpu_llama.cpp`: GPU Llama execution and weight
  upload.
- `engine/src/vulkan/shaders_spv.h`: embedded SPIR-V generated from
  `engine/shaders/*.comp`.
- `third_party/vulkan-headers`: Khronos headers (development only).
- `third_party/volk`: dynamic loader (MIT).

No validation layers are enabled in release builds. Non-finite Vulkan errors are
reported through `VulkanMatmulResult` / `std::string` errors rather than being
silently ignored.

### Shaders

| Shader | Purpose | Workgroup |
|---|---|---|
| `gemv.comp` | C[n] = sum_k A[k] * B[k][n], 8-way K split | 128 |
| `rmsnorm.comp` | RMSNorm with shared-memory reduction | 256 |
| `rope.comp` | Adjacent-pair Llama RoPE | 64 |
| `attention.comp` | Single-query causal GQA attention with shared-memory softmax | 128 |
| `add.comp` | Residual add | 256 |
| `silu_mul.comp` | `silu(gate) * up` fused | 256 |

Weights are transposed during upload so the GEMV shader reads contiguous
columns. F32 model files upload directly; quantized tensors use
`Tensor::to_f32()` one tensor at a time. Full-tensor F32 expansion is not kept
on the host.

### Execution flow (full GPU)

1. CPU tokenizer and embedding lookup produce a hidden vector.
2. The vector is copied to GPU staging and into a device-local buffer.
3. For each layer:
   - RMSNorm -> Q/K/V GEMV -> RoPE -> KV append -> attention -> output GEMV
   - residual add -> RMSNorm -> gate/up GEMV -> SiLU-mul -> down GEMV
   - residual add
4. Final RMSNorm and output GEMV produce logits.
5. Logits are copied to the CPU for sampling.
6. All dispatches for one token are recorded in one command buffer and submitted
   once; the CPU waits on a fence before reading the result.

### Hybrid flow

- Layers `[0, gpu_layers)` execute on the GPU with GPU KV cache.
- Hidden state is copied back to the CPU.
- Layers `[gpu_layers, layer_count)` execute with the existing CPU kernels and
  CPU KV cache.
- The CPU performs the final RMSNorm/output projection unless the output head
  was also placed on the GPU.

The CPU KV cache is still allocated for all layers in hybrid mode. This is
wasteful but keeps the existing CPU cache layout and validation unchanged.

## 3. Automatic backend selection

VRAM estimates use F32 bytes per parameter and include per-layer weights,
KV cache, and the output head when full-GPU is possible.

- If all layers + head + KV fit in the usable heap: full GPU.
- Otherwise, as many whole layers as fit (at least one layer left for the CPU
  head): hybrid.
- Otherwise: CPU.
- `BackendPreference::vulkan` fails with an explicit error if Vulkan or VRAM is
  insufficient. `automatic` falls back to CPU with a logged warning.
- `EngineOptions::gpu_layers` can force a split; it is reduced if the requested
  count does not fit.

On the validation machine (RX 9060 XT, 7.95 GiB reported device-local), the
4.14 GB F32 TinyLlama fits fully; the model used 3.85 GiB of GPU weights and
88 MiB of GPU KV cache.

## 4. Validation

Reference: llama.cpp server, greedy decoding, temperature 0, same GGUF files.
Prompt: `Once upon a time`, 20 generated tokens.

| Model | NEXUS full GPU | llama.cpp reference | Match |
|---|---|---|---|
| TinyLlama F32 | `, there was a young girl named Lily. Lily was a kind and gentle girl who loved` | same | exact |
| TinyLlama Q4_K_M | `, there was a young girl named Lily. Lily was a kind and gentle girl who loved` | same | exact |

A 4-layer hybrid run produced the same 20-token text. Automated GPU tests use
12-token completions and cover full GPU, 4-layer hybrid, Q4_K_M expansion, and
automatic selection.

Numeric validation:

- `gpu selftest` compares GPU matmul against a CPU F32 reference at
  37x53x29, 64x48x96 and 128x128x128. Maximum absolute error was below
  `7e-6` in the measured run.
- The 512x512x512 reference shader measured 313 GFLOP/s on the RX 9060 XT.
  This is a naive per-output shader, not an optimized tiled GEMM.

## 5. Performance

TinyLlama-1.1B Q4_K_M, context 2048, prompt 38 tokens, 64 generated tokens,
greedy, threads 8, one measured run per configuration:

| Backend | Load ms | TTFT ms | Prompt tok/s | Generation tok/s | GPU weights | Peak working set |
|---|---|---|---|---|---|---|
| CPU AVX2 | 25 | 1800 | 21.1 | 20.6 | 0 | 713 MiB |
| Vulkan full GPU | 6794 | 691 | 55.0 | 55.3 | 3.85 GiB | 1.52 GiB |
| Vulkan hybrid 8/22 | 2457 | 1624 | 23.4 | 23.5 | 1.31 GiB | 807 MiB |
| Vulkan hybrid 16/22 | 4776 | 1152 | 33.0 | 32.2 | 2.63 GiB | 807 MiB |

Full GPU is 2.7x the CPU generation rate on this machine. The GPU load time is
dominated by dequantizing and transposing weights to F32. Hybrid improves with
more layers; 8 layers is only marginally faster than the CPU because the
remaining CPU layers dominate.

These are measured values from one run each, not estimates. Desktop load and
driver state affect timing.

## 6. Tests and builds

Vulkan-enabled build:

```powershell
$env:NEXUS_TEST_MODEL = "D:\models\stories260K.gguf"
$env:NEXUS_TEST_QUANT_DIR = "D:\models\quant"
$env:NEXUS_TEST_TINYLLAMA_DIR = "D:\models\tinyllama"
ctest --test-dir build --output-on-failure
```

Result: **155/155 passed**, about 44 s on the validation machine.

CPU-only build:

```powershell
cmake -S . -B build-cpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_ENABLE_VULKAN=OFF
cmake --build build-cpu
ctest --test-dir build-cpu
```

Result: 100% passed; the 8 Vulkan/GPU tests are reported as skipped. CPU
generation still works without a GPU.

## 7. Known limitations

- GPU weights are stored as F32. A 7B F32 model needs about 28 GB of VRAM and
  will fall back to hybrid/CPU instead of fitting fully.
- No GPU-side quantized storage or quantized GEMV kernels yet.
- Attention shared memory limits GPU context length to 4096 positions.
- Attention requires `head_dim <= 128`.
- Projection batching is per token; there is no batched prefill kernel. Prompt
  processing is faster than CPU but far below a batched implementation.
- Sampling and tokenization stay on the CPU.
- No GPU timestamp-based per-op profiling yet; only whole-token wall timing.
- Hybrid leaves the full CPU KV cache allocated.
- The naive GEMV is bandwidth-oriented and not a peak-throughput GEMM.
- No 7B+ real-model validation in this phase.

## 8. Next

Phase 5–10 completed after this report: Hub GUI, model manager/downloads,
chat, hardware/benchmark center, settings persistence, installer and final
validation are documented in `docs/PHASE_5_10_REPORT.md`.
