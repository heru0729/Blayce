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
  - `test_multi_gpu.cpp` (planner tests),
  - `test_api_server.cpp` (JSON/HTTP/API/socket/queue/rate/LAN tests),
  - `test_path.cpp` (UTF-8 round-trip),
  - `test_memory_budget.cpp` (GPU reservation ledger),
  - `fuzz/` libFuzzer harnesses and `hub/tests/test_hub_ui.cpp`.
- Build remains warning-clean under `-Werror`.

## Current debt

| Item | Priority | Impact |
|---|---|---|
| Hub `main.cpp` is still large with UI/layout/orchestration | High | Hard to review and test |
| RichEdit transcript is unbounded; formatting re-parses the whole text after each generation | High | UI latency/memory on long chats |
| Three independent Vulkan device selectors | High | Budget/device mismatch on multi-GPU hosts |
| No cross-process GPU budget | Medium | Another process can still consume VRAM |
| API server generation serialized | Medium | One generation blocks other generations (health remains concurrent) |
| No tokenizer/model architecture expansion | Medium | GPT-2/Qwen/Gemma unsupported |
| Download manager `busy` race window | Medium | Rapid start/close can join unexpectedly |
| Settings rename not fully atomic | Low-Medium | Failure after removal can lose settings |
| Windows MSVC-ABI sanitizer not run | Medium | Win32/Winsock/Hub paths are covered by Clang64 ASAN/UBSAN, but not the MSVC/clang-cl ABI |
| No CI execution evidence | Medium | Workflow exists but not run |
| Per-monitor DPI transitions untested | Medium | Layout may need manual adjustment when moving monitors |

## API/ABI compatibility

- Existing Engine/SDK functions and fields are preserved.
- New struct fields are additive; source builds continue.
- API server is a new executable; it does not change existing CLI behavior.
- Version is `1.0.0-rc.9` in this development branch; no v1.0.0 release tag was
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
