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
- CPU KV remains paged with lazy allocation/reuse. GPU KV remains a flat,
  fully preallocated buffer.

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
| Mistral 7B Q4_K_M | loaded | 1889.1 MiB | 2904.7 MiB | 1889.1 MiB | 4146.5 MiB | 108.7 MiB |
| Mistral 7B Q4_K_M | after 16 tok | 4342.8 MiB | 5359.6 MiB | 4342.8 MiB | 5151.6 MiB | 108.7 MiB |

Mistral host working set rises after the first generation because the mmap-backed
weights are touched; GPU dedicated rises to about 5.15 GiB (4.00 GiB weights +
1.00 GiB flat KV + buffers/staging). This is not evidence of a leak; a long soak
is still required.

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

## Not implemented

- Vulkan KV paging (GPU KV is still flat/preallocated).
- Process-wide GPU budget reservation (two Engines can still overcommit VRAM).
- Model Memory Manager with explicit unload API (Engine destruction is unload).
- Budget-limited workspace/model allocation.
- ASAN/Valgrind leak verification (not available in this environment).
- Long-duration memory soak and fragmented multi-model switching.

## Conclusions

The measured process-level memory is consistent with mmap weights + GPU weights +
flat GPU KV, not with duplicated model copies. The largest concrete optimization
target is Vulkan KV paging, which is not implemented and is not claimed.
