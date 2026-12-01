# Maintainability Report (Phase 18)

Date: 2026-12-02

## Changes improving structure

- New `engine/core/multi_gpu` module separates placement arithmetic from
  inference execution; its header states that execution is not implemented.
- New `server/` target separates JSON, HTTP parsing, and process entry point:
  - `server/src/json.*`
  - `server/src/http_server.*`
  - `server/src/main.cpp`
- API server links the public Runtime library and owns no inference code.
- GPU allocation accounting now stores actual allocation size instead of
  subtracting a different value; this removes a long-lived accounting defect.
- Public API additions are additive:
  - `ProcessMemoryInfo` fields.
  - `VulkanDeviceInfo` fields.
  - new `multi_gpu.h`.
- Tests added:
  - `test_multi_gpu.cpp` (10 planner tests),
  - `test_api_server.cpp` (JSON/HTTP/API/socket tests),
  - `test_fuzz_smoke.cpp`.
- Build remains warning-clean under `-Werror`.

## Current debt

| Item | Priority | Impact |
|---|---|---|
| Hub `main.cpp` is still ~2,200 lines with all UI/layout/orchestration | High | Hard to review and test |
| Hub transcript is an unbounded read-only EDIT with per-token messages | High | UI latency/memory on long chats |
| Three independent Vulkan device selectors | High | Budget/device mismatch on multi-GPU hosts |
| GPU KV flat preallocation | High | Excess VRAM for short contexts |
| No process-wide GPU reservation | High | Multiple Engines can overcommit |
| API server single-threaded | Medium | One generation blocks all clients |
| No streaming API | Medium | Chat UI/API compatibility gap |
| No tokenizer/model architecture expansion | Medium | GPT-2/Qwen/Gemma unsupported |
| Download manager `busy` race window | Medium | Rapid start/close can join unexpectedly |
| Settings rename not fully atomic | Low-Medium | Failure after removal can lose settings |
| No ASAN/Valgrind/fuzz coverage harness | High | Memory safety unproven |
| No CI execution evidence | Medium | Workflow exists but not run |
| Unicode CLI paths | Medium | Non-ASCII paths fail |
| UI fixed-pixel layout/DPI | Medium | Clipping at scaling/small widths |

## API/ABI compatibility

- Existing Engine/SDK functions and fields are preserved.
- New struct fields are additive; source builds continue.
- API server is a new executable; it does not change existing CLI behavior.
- Version remains `1.0.0-rc.4` in this development branch; no release tag was
  created for these changes.

## Documentation

New reports:
- `MULTI_GPU_REPORT.md`
- `MEMORY_OPTIMIZATION_REPORT.md`
- `UI_UX_REDESIGN_REPORT.md`
- `PERFORMANCE_REPORT.md`
- `COMPATIBILITY_REPORT.md`
- `SECURITY_AUDIT_REPORT.md`
- `MAINTAINABILITY_REPORT.md`
- `CI_CD_REPORT.md`
- `DISTRIBUTED_INFERENCE_REPORT.md`
- `RELEASE_READINESS_REPORT.md`
- `TECHNICAL_DEBT.md`
- `CHANGELOG.md`
- ADRs under `docs/adr/`.

## Next refactoring candidates

1. Extract Hub theme/layout/control creation into separate translation units.
2. Extract API request validation from the route handler.
3. Add a device-selection abstraction shared by Engine/GpuLlama/VulkanCompute.
4. Add an Engine unload API and model memory manager.
5. Add streaming and multi-client API server with bounded queues.
