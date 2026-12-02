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
| ~1025-token prompt | 1.00 GiB | **288.00 MiB** (after trim) | 9 / 9 |

The pre-trim growth reached 16 pages (512 MiB); `gpu_kv_trim_after_generation`
(default true) compacts to the used page count while preserving output.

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
- Full-GPU Mistral in flat KV mode keeps a 1.00 GiB KV cache even for short
  runs; paged KV is the default and reduces this to 128 MiB for short runs.
  This remains the largest avoidable VRAM allocation when paging is disabled.
- The API server uses a bounded worker pool and holds one Engine; no per-request
  model copies were observed. Generation is serialized by the Engine.
- Native Hub transcript/history buffers are unbounded but were small in these
  tests; long-chat retention remains a risk.

### Repeated generation soak

One Engine, paged KV, trim after generation, greedy 16 tokens per iteration:

| Model | Iterations | KV pages | Alloc/Reuse | GPU KV | GPU total | RSS first/last |
|---|---:|---:|---|---:|---:|---:|
| TinyLlama | 200 | 1/4 | 4 / 199 | 22.00 MiB | ~677 MiB | 763.5 / 753.7 MiB |
| Mistral 7B | 50 | 1/4 | 4 / 49 | 128.00 MiB | ~4.24 GiB | 4553 / 4503 MiB |

No monotonic growth was observed; RSS decreased slightly after mmap/allocator
warm-up. A repeated long-prompt run (Mistral, 1025 prompt tokens, 3 iterations)
kept 9/9 pages, 288 MiB GPU KV, 16 allocations and 18 reuses total, with stable
RSS and GPU allocation.

A 2-hour model-switch Vulkan soak (four 30-minute phases: TinyLlama → Mistral
→ TinyLlama → Mistral, reloading the Engine each phase, 32/16 new tokens, trim
after each generation, a cancelled request every 200 iterations) completed with
12270 TinyLlama + 3247 Mistral generations, 0 errors, 76 cancellations, KV at
1/4 pages, and stable RSS (TinyLlama 752.0/699.7 MiB, Mistral 4232.3/4249.2 MiB
across the two phases). These are not multi-hour leak proofs.

### RC.9 mixed CPU/Vulkan/low-VRAM stress

A separate 1-hour stress run used four 15-minute phases and reloaded the Engine
between phases:

| Phase | Backend / budget | Iterations | Errors | Cancel | RSS end | GPU reserved / alloc | KV pages |
|---|---|---:|---:|---:|---:|---:|---:|
| TinyLlama Vulkan, full GPU | 22/22 layers, no cap | 4480 | 0 | 22 | 756.2 MiB | 699.2 / 677.2 MiB | 1/4 |
| TinyLlama CPU | CPU, no GPU | 615 | 0 | 3 | 641.8 MiB | 0 / 0 | 0/0 |
| Mistral Vulkan, 2 GiB cap | Hybrid 13/32 layers | 204 | 0 | 1 | 4237.2 MiB | 1883.8 / 1727.8 MiB | 1/4 |
| TinyLlama Vulkan, 256 MiB cap | Hybrid 7/22 layers | 892 | 0 | 4 | 725.3 MiB | 220.5 / 213.5 MiB | 1/4 |

The run completed 6191 iterations with **0 errors** and 30 cancellations. The
2 GiB and 256 MiB caps forced hybrid placement rather than failing or
over-committing; the CPU phase exercised the CPU-only path. RSS stayed stable
within each phase after warm-up. GPU values above are Vulkan
reservation/allocation, not Shared GPU memory. The machine exposes no supported
CPU/GPU temperature or power sensor, so thermal/power state was not recorded.

## GPU and RAM budgets

### VRAM budget and process-wide reservation

`EngineOptions::memory_budget.vram_bytes` (CLI `--vram-budget-mib`) caps the
usable device-local budget before placement. A process-wide reservation ledger
(`GpuMemoryManager`) makes every Engine reserve its estimated weights,
full-context KV worst case, activation buffers, and staging before allocating
Vulkan memory. A second Engine sees only the unreserved remainder. Measured on
TinyLlama Q4_K_M, context 512, 700 MiB budget per Engine:

| Scenario | Result |
|---|---|
| First Engine | 22/22 layers, 677.18 MiB reserved |
| Second Engine while first is alive | CPU fallback, 0 GPU layers, process reservation unchanged |
| Third Engine after first is destroyed | 22/22 layers, 677.18 MiB reserved |

Measured budget cap on TinyLlama context 512:

| Budget | Result |
|---:|---|
| 100 MiB | 2/22 layers on GPU (hybrid), 53.21 MiB weights + 2 MiB KV, 87.30 MiB reserved |
| 10 MiB | automatic falls back to CPU; explicit Vulkan fails with "VRAM budget cannot hold one layer" |

If an automatic placement fails during Vulkan allocation, the Engine releases
its reservation and falls back to CPU. Explicit `BackendPreference::vulkan`
returns a typed error instead of silently degrading.

### RAM budget

`EngineOptions::memory_budget.ram_bytes` (CLI `--ram-budget-mib`) is enforced
against an estimate of model weights + CPU KV capacity for the non-GPU layers +
single/batch workspaces + KV metadata. It is exposed as
`EngineInfo::estimated_ram_bytes`. GPU-resident KV is excluded from the CPU
estimate.

| Case | Estimate / requirement | Budget result |
|---|---:|---|
| TinyLlama Q4_K_M, context 512, full GPU | 639.21 MiB | 64 MiB rejected; 1 GiB accepted |
| Mistral 7B Q4_K_M weights | 4,372,054,016 bytes | 4 GiB rejected before workspace allocation |

Budgets reject placements; they do not shrink the existing workspace. Shared
GPU memory is displayed from the Windows DXGI non-local budget
(`GpuMemoryBudgetInfo`) but is not enforced. `MemoryBudgetOptions::shared_gpu_bytes`
remains informational.

## Not implemented

- Driver-pressure telemetry and several-hour fragmented model switching.
- Model Memory Manager with explicit unload API (Engine destruction is unload).
- Budget-limited workspace/model allocation.
- Windows ASAN/UBSAN (Clang64) and Linux ASAN/UBSAN/Valgrind were run
  successfully; Windows LeakSanitizer/Valgrind are unavailable.
- Several-hour memory soak; 2-hour and 1-hour mixed soaks are recorded above,
  but no multi-hour fragmentation proof exists.

## Conclusions

The measured process-level memory is consistent with mmap weights + GPU weights +
paged GPU KV, not with duplicated model copies. Vulkan KV paging now avoids the
full-context flat allocation for short runs (Mistral: 128 MiB vs 1.00 GiB) with
about 1% TinyLlama decode overhead and no measurable Mistral decode regression.
