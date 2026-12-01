# Phase 14 Report — Inference Acceleration

Date: 2026-12-01
Version: 1.0.0-rc.4
Status: **COMPLETE for the documented AMD CPU/Vulkan scope.**

Hardware used for all measurements:

- CPU: AMD Ryzen 7 5700X, 8C/16T, AVX2/FMA.
- GPU: AMD Radeon RX 9060 XT, Vulkan API 1.4.359, driver 2.0.416,
  7.95 GiB VRAM, compute and timestamp support.
- Models: TinyLlama-1.1B-Chat Q4_K_M, Mistral-7B-Instruct-v0.3 Q4_K_M.

No NVIDIA, Intel, ARM64, CUDA, HIP, Level Zero, or multi-GPU hardware was
available. None of those are claimed.

## Summary

| Item | Status | Notes |
|---|---|---|
| 14-A Batched prefill | COMPLETE | CPU and Vulkan, chunked, sequential parity |
| 14-B Flash Attention | COMPLETE | Online-softmax Vulkan kernels, legacy fallback |
| 14-C Paged KV Cache | COMPLETE (CPU KV path) | Lazy page allocation/free/reuse, stats |
| 14-D GPU sampling | COMPLETE | Greedy/temperature/top-k/top-p, CPU fallback |
| 14-E Transfer optimization | COMPLETE | Full-GPU token path, sampling readback removal |

RC.3 was built only after these features passed the full test suites.

## 14-A — Batched prefill

### CPU

- `EngineOptions::prefill_batch_size` (default 32, `0` = sequential) controls
  chunk size.
- `LlamaModel::forward_prefill()` runs RMSNorm, Q/K/V projection, RoPE,
  attention, FFN, and the final head over a token chunk using
  `LlamaBatchWorkspace`.
- Workspace views are narrowed to the actual chunk row count, so short prompts
  do not compute a full 128-token batch.
- The final chunk produces logits; earlier chunks only update the KV cache.
- `EngineInfo::prefill_batch_size` reports the effective value (0 for hybrid
  Vulkan configurations that cannot use the batched GPU path).

### Vulkan

- `gemv.comp` and `gemv_quant.comp` dispatch a second workgroup dimension over
  tokens (`gl_WorkGroupID.y`).
- New `rmsnorm_batch.comp`, `rope_batch.comp`, and
  `attention_flash_batch.comp` kernels process a token chunk.
- `GpuLlama::forward_prefill_layers()` uploads embeddings once per chunk,
  writes K/V pages for all layers, and keeps the last hidden state on the GPU.
- `GpuLlama::forward_head_from_batch()` copies the final row on-device to the
  single-token buffer and runs the output head without a host round trip.

### Correctness

- TinyLlama Q4_K_M 32-token CPU generation: batched output equals sequential.
- stories15M Q4_0 and F32 test models: batched output equals sequential.
- TinyLlama and Mistral 338-token prompts: Vulkan batched output equals
  sequential output for all tested chunk sizes (32/128/256).
- `test_prefill.cpp`, `test_gpu.cpp` (`BatchedPrefillMatchesSequentialOnVulkan`).

### Measured (AMD RX 9060 XT, 8 threads)

| Workload | RC.2 | RC.3 | Change |
|---|---:|---:|---:|
| TinyLlama 64 tok, Vulkan | 115.17 tok/s | 128.49 tok/s | +11.6% |
| Mistral 7B 64 tok, Vulkan | 19.95 tok/s | 20.52 tok/s | +2.9% |
| TinyLlama 338-token prefill, Vulkan | 118.33 tok/s | 201.53 tok/s | +70.3% |
| Mistral 7B 338-token prefill, Vulkan | 20.14 tok/s | 25.69 tok/s | +27.6% |
| TinyLlama 64 tok, CPU | 20.91 tok/s | 21.04 tok/s | +0.6% |
| Mistral 7B 64 tok, CPU | 3.55 tok/s | 3.44 tok/s | -3.1% |
| TinyLlama 338-token prefill, CPU | 17.38 tok/s | 21.31 tok/s | +22.6% |
| Mistral 7B 338-token prefill, CPU | 3.25 tok/s | 3.36 tok/s | +3.1% |

64-token rows are medians of three RC.3 runs; RC.2 values are medians of three
runs on the baseline commit except the CPU long-prefill rows, which are single
runs. All values are measured, not estimated. CPU decode remains within
run-to-run noise of RC.2.

## 14-B — Flash Attention

- `attention_flash.comp` implements online-softmax attention in 128-position
  tiles. It never allocates a full-context score array in shared memory.
- `attention_flash_batch.comp` applies the same algorithm to a query batch.
- The legacy `attention.comp` kernel remains available. If Flash SPIR-V cannot
  be created, the Vulkan backend falls back to the legacy kernel and enforces
  its 4096-position shared-memory limit instead of failing outright.
- Correctness: TinyLlama and Mistral outputs match the previous attention path
  for 32-token greedy generation; a Mistral context of 8192 was executed with
  full GPU layers.
- TinyLlama 338-token Vulkan prefill improved from 118.33 to 201.53 tok/s in
  the final combined measurement (14-A + 14-B + 14-E).

## 14-C — Paged KV Cache

Implemented in `nexus::runtime::KVCache`:

- Fixed-size pages (default 16 positions) holding K/V for every layer.
- A logical-to-physical page table; physical pages are allocated on first
  write, returned to a free list by `reset()`, reused by the next sequence, and
  released to the `MemoryPool` by `release()` or destruction.
- Reused pages are zeroed, so stale key/value data is not exposed.
- `PageStats` exposes logical, mapped, allocated, free and peak page counts,
  allocation/reuse/release counters, and internal-fragmentation slots.
- Fixed-size pages have no external fragmentation. Only the unused tail of the
  last mapped page is reported as internal fragmentation.
- `Attention` iterates logical pages, hoisting page lookup out of the
  per-position inner loop.

CPU engine integration:

- `EngineOptions::kv_page_size` (default 16) and `--kv-page-size`.
- `EngineInfo` exposes page size, resident bytes, peak bytes, allocation and
  reuse counts, and fragmentation slots.
- `kv_cache_bytes` still reports the configured capacity, while
  `kv_cache_allocated_bytes` reports resident physical pages.

Measured resident KV (112 positions used):

| Model | Context | Capacity | Resident pages | Resident bytes |
|---|---:|---:|---:|---:|
| TinyLlama Q4_K_M | 512 | 22.00 MiB | 7 × 16 positions | 4.81 MiB |
| Mistral 7B Q4_K_M | 4096 | 1.00 GiB | 7 × 16 positions | 28.00 MiB |

Reuse was verified by generating twice with one engine: the second generation
made zero new page allocations and reused pages from the free list.

Abnormal termination / exceptions: out-of-range writes and lengths throw
without leaking pages; destroying the cache returns all live bytes to the
memory pool (`test_kv_cache.cpp`).

**Scope limitation:** paging is implemented in the CPU KV cache used by the CPU
backend and by CPU layers of hybrid execution. The Vulkan backend still uses a
flat, fully preallocated K/V buffer for GPU-resident layers. GPU KV paging is
not implemented and is not claimed.

## 14-D — GPU sampling

- `sampling.comp` runs one workgroup and supports:
  - greedy argmax (lowest token id on ties),
  - temperature scaling,
  - top-k (1–128, exact iterative extraction),
  - top-p over the extracted top-k set,
  - cumulative selection in ascending token-id order to match the CPU sampler.
- The random uniform is generated by the CPU `Sampler` RNG and passed to the
  GPU, so the CPU and GPU consume the same number of random draws per token.
- When GPU sampling is unsupported, generation falls back to CPU sampling using
  the same logits path. Unsupported cases:
  - vocabulary > 32768,
  - top-k outside 1–128 for non-greedy sampling,
  - an active repetition penalty (repetition is CPU-only),
  - sampling pipeline unavailable.
- `GpuSamplingTest.MatchesCpuSamplerOnIdenticalLogits` compares the GPU sampler
  with `filter_logits` + CPU cumulative selection on identical logits for
  greedy, temperature, top-k, and top-p cases; all tested cases matched.
- Greedy CPU-vs-Vulkan generation matches token-for-token
  (`GreedySamplingMatchesCpuTokenStream`).
- RC.3 had a top-p survivor bug for flat distributions; RC.4 fixes it and adds
  a stratified regression test.
- Stochastic CPU-vs-Vulkan token streams are not bit-identical because the CPU
  and Vulkan logits differ at the last bits (different quantized arithmetic).
  GPU sampling is deterministic for a fixed seed and engine configuration
  (`GpuSamplingIsDeterministicForSeed`); sampler-algorithm parity is verified on
  identical logits.

## 14-E — Transfer optimization

- Full-GPU decode uses `GpuLlama::forward_token_full()`: one embedding upload,
  all layers, output head, and no intermediate hidden-state download/upload.
- Batched GPU prefill keeps the last hidden state on the GPU and runs the head
  through `forward_head_from_batch()`.
- GPU sampling reads back only the 8-byte token/status result. CPU sampling
  downloads logits only when needed for the fallback.
- Transfer counters (`uploaded_bytes` / `downloaded_bytes`) are exposed through
  `EngineInfo` and printed by the CLI benchmark.

Measured TinyLlama 64-token generation:

| Sampling path | Host→GPU | GPU→host | Generation |
|---|---:|---:|---:|
| GPU sampling (greedy) | 544 KiB | 512 B | 128.6 tok/s |
| CPU sampling fallback (`--repeat-penalty 1.1`) | 544 KiB | 7.81 MiB | 114.5 tok/s |

Mistral 7B 64-token generation with GPU sampling: 1.58 MiB host→GPU and
512 B GPU→host.

Weights and KV storage are allocated once at load. Per-token execution does not
reallocate or relocate weights or KV pages. Asynchronous transfer was
considered: the remaining embedding upload is 8 KiB/token for TinyLlama and
16 KiB/token for Mistral and is far below the weight-read bandwidth; a second
queue would add synchronization without a measured benefit on this hardware.

## Tests

- Vulkan build: **171/171 gtest tests passed**.
- CPU-only build: **168 gtest tests run, 157 passed, 11 expected Vulkan
  skips**.
- Independent RC.3 evidence is in `docs/RC3_TEST_RESULTS.md`; RC.3 had a GPU
  top-p bug that is fixed in RC.4.

## Remaining limitations

- GPU KV cache is flat and preallocated; only CPU KV is paged.
- GPU sampling limits and repetition fallback as listed above.
- Stochastic cross-backend sequences are not bit-identical due to logits
  differences; greedy is exact.
- NVIDIA/Intel/ARM/Multi-GPU not tested.
- No ASAN/Valgrind, no long-duration thermal soak.
