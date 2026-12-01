# Phase 11 Report — GPU Quantized Inference

Date: 2026-12-01
Base: NEXUS 0.5.0
Status: COMPLETE for Vulkan on the validated AMD GPU.

## 1. Result

Vulkan can now consume GGUF quantized weight storage directly. The previous
F32-expansion upload path remains available for F32 tensors, but quantized
matrices no longer require a full F32 copy in VRAM.

Implemented formats:

- Q4_0
- Q4_1
- Q5_0
- Q5_1
- Q8_0
- Q4_K
- Q5_K
- Q6_K

Each format was loaded from a real TinyLlama GGUF derivative and generated the
same 20-token greedy completion as the CPU/reference path.

## 2. Implementation

### Shader

`engine/shaders/gemv_quant.comp`:

- one workgroup per output row
- 128 threads, each covering 32-element quantization units
- strided unit loop for K not divisible by 128
- shared-memory tree reduction
- raw byte loads (`uint` storage buffer) so unaligned block layouts are safe
- FP16 scale decode through `unpackHalf2x16`
- direct block decode for legacy 32-element blocks and 256-element K blocks
- signed 8-bit Q6_K sub-block scales

Q4_K/Q5_K sub-block scale/min reconstruction mirrors
`get_scale_min_k4` in `quant_internal.hpp`. Q6_K uses the same 128-element
layout and 16-element signed scale groups as the CPU decoder.

### Runtime

- `GpuMatrix` tracks storage dtype, rows, columns and whether the buffer is
  packed quantized storage.
- Quantized tensors are uploaded as raw bytes; no host-side F32 expansion.
- F32 weights keep the existing transposed GEMV path.
- Quantized GEMV binds `[K]` activations, `[N, row_bytes]` packed weights and
  `[N]` output.
- `estimate_layer_bytes()` and `estimate_output_head_bytes()` use actual
  storage bytes, so automatic placement now sees quantized VRAM cost.
- GPU weight accounting reports the packed byte count.

### Precision

The GPU shader computes the same block dequantization formula as the CPU
reference. Differences come from FMA/reduction order, not from a different
format interpretation. Real-model greedy output matched for all eight formats.

## 3. Measured results

TinyLlama-1.1B, prompt `Once upon a time`, 20 generated tokens, greedy,
threads 8, context 2048, AMD Radeon RX 9060 XT:

| Format | GPU weights | Load ms | Generation tok/s | 20-token reference |
|---|---|---|---|---|
| Q4_0 | 586.5 MiB | ~700 | 175.8 | exact |
| Q5_0 | 702.0 MiB | ~570 | 151.9 | exact |
| Q4_K_M | 601.0 MiB | ~525 | 113.8 | exact |
| Q5_K_M | 702.1 MiB | ~573 | 84.4 | exact |
| Q6_K | 809.6 MiB | ~617 | 60.8 | exact |
| F32 (previous path) | 3.85 GiB | 6794 | 55.3 | exact |

The Q4_K_M GPU weight buffer is 630,214,656 bytes versus roughly 4.14 GB for
the F32 path. This is about a 6.5x VRAM reduction for the same model.

These are single measured runs, not peak or universal claims. Q4_0 is faster
than Q4_K on this shader because its decode is simpler and its row stride is
smaller. Q6_K is slower due to 6-bit unpacking and 16-bit scale handling.

## 4. Tests

- `TinyLlamaGpuTest.QuantizedFormatsUseDirectGpuStorage` loads Q4_0, Q5_0,
  Q4_K_M, Q5_K_M and Q6_K with the Vulkan backend, checks GPU weight bytes are
  near the quantized file size, and compares 20-token completed text with the
  reference.
- Existing F32 full-GPU and hybrid tests still pass.
- Full suite is run after the change; see `PROJECT_PROGRESS.md` for the latest
  count.

## 5. Limitations

- The shader is a GEMV for M=1 decoding. Batched prefill and quantized GEMM are
  not implemented in this phase.
- Only Vulkan is validated. CUDA/HIP/Intel kernels require toolchains and
  hardware not present in this environment.
- Q2_K/Q3_K/Q8_K, IQ/TQ are not implemented.
- Non-finite scale validation is performed by existing CPU-side tensor
  validation where applicable; the GPU shader itself does not report per-block
  errors.
- The shader is not a peak-throughput GEMM. Further tuning is Phase 14 work.
