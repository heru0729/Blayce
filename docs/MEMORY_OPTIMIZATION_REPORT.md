# Memory Optimization Report (Phase 16)

Date: 2026-12-02
Environment: Windows 11 x64, AMD Ryzen 7 5700X, 32 GB DDR4, AMD RX 9060 XT
(7.95 GiB device-local), Vulkan 1.4.359.

All values are measured. `Working Set` includes file-backed mmap pages and is
not the same as private RAM. GPU dedicated and shared memory come from Windows
`GPU Process Memory` performance counters.

## Implemented

- `ProcessMemoryInfo` now exposes:
  - working set, peak working set,
  - private bytes, commit bytes, page-fault count.
- `nexus runtime memory` prints system RAM, process working set/peak, private
  bytes, commit, and page faults.
- CLI benchmark prints private/commit and page faults.
- GPU buffer accounting now records the actual `VkMemoryRequirements::size` and
  subtracts that value on destroy, instead of subtracting the requested buffer
  size. This fixes drift in `GpuLlamaInfo::allocated_bytes` and
  `VulkanComputeInfo::allocated_bytes`.
- `EngineInfo.gpu_allocated_bytes` is refreshed after generation.
- CPU KV remains paged with lazy allocation/reuse.
- Vulkan KV now has an optional paged path:
  - 128-position default pages, 4 initial physical pages,
  - geometric growth up to the context page limit,
  - logical-to-physical page table shared by all layers,
  - paged Flash Attention and paged batched Flash Attention shaders,
  - flat KV fallback via `--gpu-kv-paging 0`,
  - page state exposed in `EngineInfo` and `nexus benchmark` output.
- GPU memory buffer accounting now uses actual `VkMemoryRequirements::size` and
  is refreshed after generation.

## GPU KV paging measurements (Mistral 7B Q4_K_M, context 4096)

| Case | Flat GPU KV | Paged GPU KV | Pages allocated/used |
|---|---:|---:|---|
| 5-token prompt + 4 gen | 1.00 GiB | **128.00 MiB** | 4 / 1 |
| ~1025-token prompt | 1.00 GiB | **512.00 MiB** | 16 / 9 |

Paged outputs matched flat outputs for TinyLlama and Mistral greedy tests,
including page sizes 64/128/256 and a second-generation reuse check. Page
counters are exposed through `EngineInfo` and the benchmark GPU line; a second
generation reuses the free list and keeps the same allocated page count.

Measured performance (TinyLlama / Mistral, 64 generated tokens, context 4096):

- Flat: 140.37 / 24.67 tok/s.
- Paged: 138.83 / 24.60 tok/s.
- 338-token prefill: flat 200.01 / 26.70 tok/s, paged 200.91 / 26.59 tok/s.

Paged KV costs about 1% on TinyLlama decode and is within noise on Mistral; it
saves 128 MiB vs 1 GiB on short Mistral runs. No multi-page OOM test was forced
beyond context bounds; page allocation is capped by the context page count.

## Measurements

### Hub (TinyLlama Q4_K_M, context 512, full Vulkan)

| State | Working set | Private | Peak WS | GPU dedicated | GPU shared |
|---|---:|---:|---:|---:|---:|
| Hub idle, no model | 22.7 MiB | 6.0 MiB | 39.6 MiB | 0 | 0 |
| TinyLlama loaded | 733.4 MiB | 761.4 MiB | 733.5 MiB | 650.0 MiB | 54.9 MiB |
| After 16-token generation | 724.2 MiB | 751.9 MiB | 733.7 MiB | 650.0 MiB | 54.9 MiB |

No growth after generation was observed in this short run; peak stayed within
~0.2 MiB.

### API server (one model loaded per process)

| Model | State | Working set | Private | Peak WS | GPU dedicated | GPU shared |
|---|---|---:|---:|---:|---:|---:|
| TinyLlama Q4_K_M | loaded | 767.8 MiB | 803.6 MiB | 767.8 MiB | 650.0 MiB | 55.0 MiB |
| TinyLlama Q4_K_M | after 16 tok | 758.9 MiB | 794.3 MiB | 767.9 MiB | 650.0 MiB | 55.0 MiB |
| Mistral 7B Q4_K_M | loaded (paged KV) | 4355.0 MiB | 4486.4 MiB | 4355.0 MiB | 4254.0 MiB | 108.7 MiB |
| Mistral 7B Q4_K_M | after 16 tok (paged KV) | 4355.3 MiB | 4486.6 MiB | 4355.3 MiB | 4253.5 MiB | 108.7 MiB |

Mistral host working set rises during weight upload/touch because the
mmap-backed weights are touched. With paged KV, GPU dedicated is about 4.25 GiB
(4.00 GiB weights + 128 MiB initial KV + buffers/staging); the flat-KV reference
was 5.15 GiB. This is not evidence of a leak; a long soak is still required.

### CLI benchmark peaks (RC.4 reference session)

- TinyLlama Vulkan 1024 tokens: 762.44 MiB peak working set, 88.00 MiB flat GPU
  KV.
- Mistral Vulkan 256 tokens: 4.24 GiB peak working set, 1.00 GiB flat GPU KV.
- TinyLlama CPU 1024 tokens: 670.15 MiB peak working set, 44.69 MiB resident
  paged KV.
- Mistral CPU 256 tokens: 4.09 GiB peak working set, 68.00 MiB resident paged KV.

## Cause analysis

- Hub idle overhead is small (~23 MiB WS) because native Win32 controls are used.
- Loaded model memory is dominated by the mmap-backed GGUF and the GPU copy of
  quantized weights; Hub does not duplicate the model in a second engine.
- Full-GPU Mistral keeps a flat 1.00 GiB KV cache even for short runs. This is
  the largest avoidable VRAM allocation on this configuration.
- The API server is single-threaded and holds one Engine; no per-request model
  copies were observed.
- Native Hub transcript/history buffers are unbounded but were small in these
  tests; long-chat retention remains a risk.

## VRAM budget cap

`EngineOptions::memory_budget.vram_bytes` (CLI `--vram-budget-mib`) caps the
usable device-local budget before placement. Measured on TinyLlama context 512:

| Budget | Result |
|---:|---|
| 100 MiB | 3/22 layers on GPU (hybrid), 76.85 MiB weights + 3 MiB KV |
| 10 MiB | automatic falls back to CPU; explicit Vulkan fails with "VRAM cannot hold one layer" |

`ram_bytes` is recorded in `EngineInfo` but is **not enforced**. Shared GPU
memory is not portable to query and is not budgeted yet.

## Not implemented

- Process-wide GPU budget reservation (two Engines can still overcommit VRAM).
- Model Memory Manager with explicit unload API (Engine destruction is unload).
- Budget-limited workspace/model allocation.
- Vulkan KV page release to the driver; pages are retained for reuse within an
  Engine and released only at destruction.
- ASAN/Valgrind leak verification (not available in this environment).
- Long-duration memory soak and fragmented multi-model switching.

## Conclusions

The measured process-level memory is consistent with mmap weights + GPU weights +
paged GPU KV, not with duplicated model copies. Vulkan KV paging now avoids the
full-context flat allocation for short runs (Mistral: 128 MiB vs 1.00 GiB) with
about 1% TinyLlama decode overhead and no measurable Mistral decode regression.
