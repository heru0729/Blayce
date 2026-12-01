# Changelog

## 1.1.0-dev — development branch (after RC.4)

### Added
- `multi_gpu.h/.cpp`: pipeline, tensor, and hybrid placement planning with
  explicit `execution_available=false`.
- `nexus gpu plan` simulation command.
- Extended Vulkan device metadata (vendor/device ID, type, driver version,
  limits, heap/queue counts) and multi-device listing in `gpu info`.
- `nexus runtime memory` and private/commit/page-fault counters.
- `nexus-server` local HTTP API:
  - `/health`, `/v1/models`, `/v1/node`,
  - `/v1/completions`, `/v1/chat/completions`,
  - loopback default, optional API key, LAN opt-in guard, request limits.
- Hub dark theme, sidebar navigation, owner-draw active state, dark title bar,
  themed list views/progress, minimum window size.
- CI workflow for Windows/Linux, GGUF fuzz smoke test, API server tests,
  multi-GPU planner tests.
- Reports: MULTI_GPU, MEMORY_OPTIMIZATION, UI_UX_REDESIGN, PERFORMANCE,
  COMPATIBILITY, SECURITY_AUDIT, MAINTAINABILITY, CI_CD,
  DISTRIBUTED_INFERENCE, RELEASE_READINESS, TECHNICAL_DEBT; ADRs.

### Added
- Paged Vulkan KV cache with page table, geometric growth, reuse, paged
  Flash Attention and batched Flash Attention shaders, and flat fallback.
  `EngineOptions::gpu_kv_paging` / `gpu_kv_page_size`; `--gpu-kv-paging` /
  `--gpu-kv-page-size`.
- GPU KV page trimming (`gpu_kv_trim_after_generation`, `--gpu-kv-trim`)
  compacts storage after generation by reallocating only the used pages and
  freeing the old buffers, with reuse/soak tests.
- SSE streaming for `/v1/completions` and `/v1/chat/completions`
  (`stream=true`), with final `[DONE]`, usage frame, and client-disconnect
  cancellation. Direct in-process `handle_request()` remains non-streaming.
- Bounded API client pool (`--workers`, `--max-queue`) with HTTP 503
  backpressure; generation remains serialized by the Engine.
- UTF-8/wide-argv path handling for CLI and API Server, including Japanese and
  space-containing model paths, plus a public `path_from_utf8` SDK helper.
- VRAM budget cap (`MemoryBudgetOptions::vram_bytes`, `--vram-budget-mib`),
  process-wide GPU reservation ledger shared by all Engines, and automatic
  CPU fallback when a reservation or Vulkan allocation fails.
- RAM budget enforcement (`MemoryBudgetOptions::ram_bytes`, `--ram-budget-mib`)
  against estimated weights, CPU KV capacity, and workspaces. `EngineInfo`
  exposes `estimated_ram_bytes`, `gpu_reserved_bytes`, and
  `process_gpu_reserved_bytes`.

### Fixed
- GPU buffer accounting uses actual `VkMemoryRequirements::size` for both add
  and subtract (GpuLlama and VulkanCompute).
- `EngineInfo.gpu_allocated_bytes` refreshed after generation.
- Multi-GPU planner overflow/zero-byte edge cases and missing hybrid/tensor
  totals.
- Hub version label derived from `runtime::kVersionString` (RC.4 fix retained).

### Not yet implemented
- Driver-pressure telemetry and long-duration fragmented multi-model soak.
- Model Memory Manager with explicit unload API (Engine destruction is unload).
- Budget-limited workspace/model allocation; budgets reject placements but do
  not shrink the allocated workspace.
- Multi-GPU execution.
- P2P distributed inference.
- GPT-2/Qwen/Gemma tokenizers/graphs.
- Markdown/code-block chat UI and message edit; copy-last-reply and regenerate
  are implemented.
- ASAN/UBSAN/Valgrind local execution and CI execution evidence.

### Development artifacts
- `NEXUS-1.1.0-dev-Setup.exe` (includes `nexus-server.exe`):
  SHA-256 `6bbcb7de6433c0496e46df337606e832a644588ef87fc275973382a4fd7290cc`
- `NEXUS-1.1.0-dev-SDK.zip`:
  SHA-256 `190d4aaef20df26256f616118617224536c1d9c34d1ce5e9b376ca719339c7f3`
- Hashes in `release/dev/SHA256SUMS-dev.txt`.

## 1.0.0-rc.4
- Fixed GPU top-p sampling collapse for flat distributions.
- Fixed Hub RC2 version labels.
- Corrected actual gtest counts/skips.
- Added RC.3 verification reports.
