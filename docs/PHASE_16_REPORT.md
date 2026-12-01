# Phase 16 Report — Optimization and Stability

Date: 2026-12-01
Status: PARTIAL.

> Post-RC.4 development adds paged Vulkan KV, KV trimming, VRAM/RAM budgets, a
> process-wide GPU reservation ledger, and GPU buffer accounting. See
> `docs/MEMORY_OPTIMIZATION_REPORT.md`; long-duration soak and cross-process GPU
> accounting remain open.

## Verified stability

- Mistral-7B Q4_K_M generated 256 tokens at context 4096 on full Vulkan GPU.
- TinyLlama Q4_K_M generated 256 tokens through Hub.
- Context 8192 and 16384 loaded and generated on CPU for Mistral 7B.
- Hub Chat stop/cancel, benchmark, downloads, settings, conversation save and
  model switching were exercised.
- Existing 159-test suite passes on the Vulkan build; CPU-only build passes with
  8 GPU tests skipped.

## Memory results

| Case | Weights | KV | Peak working set |
|---|---|---|---|
| Mistral 7B CPU, context 4096 | 4.07 GiB | 1.00 GiB | 5.02 GiB |
| Mistral 7B GPU, context 4096 | 4.00 GiB | 1.00 GiB | 5.24 GiB |
| TinyLlama Q4_K_M GPU | 601 MiB | 88 MiB | n/a |

GPU quantization reduced TinyLlama weight VRAM from 3.85 GiB to 601 MiB.

## Optimizations adopted

- Direct quantized Vulkan storage/GEMV.
- Actual-storage VRAM estimates for placement.
- Hub unloads the Chat model before benchmarks to avoid double VRAM use.
- Hub reuses the existing settings/model-store abstractions; no duplicate model
  parser.

## Not done

- VRAM fragmentation instrumentation.
- Paged KV cache / memory pool tuning.
- NUMA tuning, huge pages, CPU affinity.
- ASAN/Valgrind leak runs (MinGW environment).
- Long-duration thermal soak.
- Batched prefill and Flash Attention (Phase 14 scope).

## Result

Phase 16 is **partial**: key memory regression from F32 GPU weights is fixed and
measured, but comprehensive leak/soak/tuning work remains.
