# RC.3 Test and Measurement Results

Date: 2026-12-01
Version: NEXUS 1.0.0-rc.3
Hardware: AMD Ryzen 7 5700X, 8C/16T, AVX2/FMA; AMD Radeon RX 9060 XT
(Vulkan 1.4.359, driver 2.0.416, 7.95 GiB VRAM).
Toolchain: GCC 15.2.0, CMake + Ninja, Windows.

All values below are measurements. No estimated performance numbers are used.

## Clean builds

| Build | Command | Result |
|---|---|---|
| Vulkan | `cmake -S . -B build-rc3-vulkan -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_ENABLE_VULKAN=ON` | success |
| CPU-only | `cmake -S . -B build-rc3-cpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_ENABLE_VULKAN=OFF` | success |

`nexus --version` reports `1.0.0-rc.3` in both builds.

## Tests

| Build | Result |
|---|---|
| Vulkan | **174/174 passed**, 0 failed, 0 skipped |
| CPU-only | **172/172 passed**, 0 failed, 0 skipped |

Environment used for real-model tests:

```text
NEXUS_TEST_MODEL=D:\NEXUS\.cache\models\stories260K.gguf
NEXUS_TEST_QUANT_DIR=D:\NEXUS\.cache\models\quant
NEXUS_TEST_TINYLLAMA_DIR=D:\NEXUS\.cache\models\tinyllama
```

Phase 14-specific tests:

- `PrefillBatchTest.MatchesSequentialOnF32Model`
- `PrefillBatchTest.MatchesSequentialWithSmallChunkSize`
- `PrefillBatchTest.MatchesSequentialOnQuantizedModel`
- `TinyLlamaGpuTest.BatchedPrefillMatchesSequentialOnVulkan`
- `TinyLlamaGpuTest.GreedySamplingMatchesCpuTokenStream`
- `TinyLlamaGpuTest.GpuSamplingIsDeterministicForSeed`
- `GpuSamplingTest.MatchesCpuSamplerOnIdenticalLogits`
- `GpuSamplingTest.RejectsUnsupportedVocabularyOrTopK`
- `KVCacheTest.AllocatesPagesOnDemandAcrossPageBoundaries`
- `KVCacheTest.ResetReusesPagesWithoutNewAllocations`
- `KVCacheTest.ReleaseReturnsPagesToPoolAndCacheRemainsUsable`
- `KVCacheTest.ExceptionsDoNotLeakPages`
- `AttentionTest.PagedCacheMatchesAcrossPageSizes`
- `EngineTest.PagedKvCacheMatchesAndReusesPages`

## Performance

RC.2 baseline: commit `9dde50c` built from a separate worktree with the same
compiler and flags. RC.3: `build-rc3-vulkan`.

64-token generation (prompt `Once upon a time`, threads 8):

| Workload | RC.2 | RC.3 | Change |
|---|---:|---:|---:|
| TinyLlama Q4_K_M, Vulkan | 115.17 tok/s | 128.49 tok/s | +11.6% |
| Mistral 7B Q4_K_M, Vulkan | 19.95 tok/s | 20.52 tok/s | +2.9% |
| TinyLlama Q4_K_M, CPU | 20.91 tok/s | 21.04 tok/s | +0.6% |
| Mistral 7B Q4_K_M, CPU | 3.55 tok/s | 3.44 tok/s | -3.1% |

64-token rows are medians of three runs (RC.3 values were 128.49/128.39/128.74,
20.57/20.52/20.49, 21.10/21.04/20.41, 3.49/3.43/3.44).

338-token prefill (`The quick brown fox jumps over the lazy dog. ` × 28,
`--prefill-batch 32`, one new token):

| Workload | RC.2 | RC.3 | Change |
|---|---:|---:|---:|
| TinyLlama, Vulkan | 118.33 tok/s (TTFT 2843 ms) | 201.53 tok/s (TTFT ~1652 ms) | +70.3% |
| Mistral 7B, Vulkan | 20.14 tok/s (TTFT 16700 ms) | 25.69 tok/s (TTFT ~13255 ms) | +27.6% |
| TinyLlama, CPU | 17.38 tok/s | 21.31 tok/s | +22.6% |
| Mistral 7B, CPU | 3.25 tok/s | 3.36 tok/s | +3.1% |

Vulkan prefill rows are medians of three runs; CPU prefill rows are single runs.

## Paged KV memory

Measured after 112 positions (48-token prompt + 64 generated tokens):

| Model | Context | Capacity | Page size | Resident | Peak |
|---|---:|---:|---:|---:|---:|
| TinyLlama Q4_K_M | 512 | 22.00 MiB | 16 | 4.81 MiB | 4.81 MiB |
| Mistral 7B Q4_K_M | 4096 | 1.00 GiB | 16 | 28.00 MiB | 28.00 MiB |

- Second generation with the same engine: zero new page allocations, reused
  pages from the free list.
- Internal fragmentation at 112 positions: 12 slots (one partially used page).
- `ExceptionsDoNotLeakPages` confirms out-of-range access does not leak pages
  and destruction returns all live bytes to the memory pool.

Scope: paging applies to the CPU KV cache (CPU backend and CPU layers of hybrid
execution). The Vulkan KV cache remains a flat preallocated buffer and is not
claimed as paged.

## GPU sampling and transfer measurements

TinyLlama, 64 generated tokens, Vulkan:

| Sampling path | Host→GPU | GPU→host | Generation |
|---|---:|---:|---:|
| GPU sampling (greedy) | 544 KiB | 512 B | 128.6 tok/s |
| CPU sampling fallback (`--repeat-penalty 1.1`) | 544 KiB | 7.81 MiB | 114.5 tok/s |

Mistral 7B, 48-token prompt + 64 generated tokens, GPU sampling:
1.58 MiB host→GPU, 512 B GPU→host.

Correctness:

- Greedy CPU and Vulkan generation match token-for-token (12 tokens,
  TinyLlama Q4_K_M).
- GPU sampler matches the CPU `filter_logits` + cumulative-selection algorithm
  on identical logits for greedy, temperature, top-k, and top-p cases.
- Stochastic CPU vs Vulkan token streams differ because the backend logits
  differ at the last bits; GPU sampling is deterministic for a fixed seed and
  engine configuration.
- Unsupported GPU sampling parameters fall back to CPU sampling.

## RC.2 preservation

RC.2 artifacts remain in `release/rc2/` and were not modified:

```text
3a1f49ac7c119c785f567d65dc9f680b047472bdaef46ff7bfeea220c8938df3  NEXUS-1.0.0-rc.2-Setup.exe
c5a4416303f1f0d103d52c492040aa5989bd15bbce34e8e83eb40fa8e3fa7ba8  NEXUS-1.0.0-rc.2-SDK.zip
```

Hashes were recomputed after the Phase 14 work and match the recorded values.

## Not verified

- NVIDIA / Intel GPUs, CUDA, HIP/ROCm, Level Zero, ARM64.
- Multi-GPU.
- GPU KV paging.
- ASAN/Valgrind, long-duration thermal soak.
