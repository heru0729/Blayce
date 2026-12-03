# Technical Debt Register

Date: 2026-12-03
Priority: P0 release-blocking, P1 important, P2 planned, P3 low.

| ID | Priority | Item | Impact | Plan |
|---|---|---|---|---|
| TD-01 | P2 | Windows MSVC-ABI sanitizer not run | Windows Clang64 ASAN/UBSAN passes; MSVC/clang-cl ABI is blocked by missing CRT/SDK/runtime | Add an MSVC-ABI sanitizer job when that toolchain is available |
| TD-02 | P3 | No several-hour/fragmented KV soak | 2-hour four-phase model-switch soak passed (0 errors); several-hour/fragmentation stress missing | Add longer/fragmentation stress |
| TD-03 | P0 | No multi-GPU execution | Phase 15 only planning | Requires 2+ GPUs and device selection refactor |
| TD-04 | P0 | No distributed P2P | Phase 20 foundation only | Pairing, TLS, discovery, scheduler |
| TD-05 | P1 | Hub `main.cpp` monolith | Review/test difficulty | Extract theme/layout/controllers |
| TD-06 | P1 | Transcript unbounded EDIT + per-token messages | Long-chat memory/latency | Coalesce tokens, cap/rotate transcript, virtual view |
| TD-07 | P1 | Three Vulkan device selectors | Budget/device mismatch | Shared device selection with UUID |
| TD-08 | P3 | No cross-process GPU budget | In-process ledger covers Engines; other processes are invisible | Platform GPU telemetry / external scheduler |
| TD-09 | P1 | API Server is single-threaded | Concurrent health requests and bounded SSE/generation are supported, but Engine serializes generation |
| TD-10 | P2 | No TLS | LAN API traffic is plaintext | Add TLS or a documented reverse proxy |
| TD-11 | P1 | No GPT-2/Qwen/Gemma tokenizer/graph | Model compatibility limited | Tokenizer + architecture tests per model |
| TD-12 | P3 | CLI/server paths fixed for UTF-8 | Non-ASCII paths use wide argv + path helper; legacy ANSI-only callers still need conversion | Keep path conversion in new entry points |
| TD-13 | P2 | Settings rename not fully atomic | Rare settings loss | temp + ReplaceFile/rename retry |
| TD-14 | P1 | No clean Windows 11 VM E2E | Same-host isolated profile passes, but OS/driver/SmartScreen state is unverified | Use a clean VM or Windows Sandbox runner |
| TD-15 | P1 | Real LAN/public CA untested | Host-only virtual LAN passes; production DNS/certificate/proxy behavior is unverified | Test with a second host and public certificate |
| TD-16 | P2 | GitHub-hosted CI not executed | Static workflow validation and local builds pass; runner-only failures unknown | Push with approval and run the workflow |
| TD-14 | P2 | Download manager busy race | Rapid start/close | Set busy before thread launch |
| TD-15 | P2 | System-DPI scaling only | Per-monitor transitions/visual acceptance not automated | Manual high-DPI matrix + WM_DPICHANGED handling |
| TD-16 | P2 | Hub UI automation partial | HubUiTest covers launch/nav/history open/delete; visual/DPI/dialog interactions not covered | Expand UI automation and add manual visual checklist |
| TD-17 | P2 | CI workflow not executed | No independent gate | Configure remote runner |
| TD-18 | P2 | `docs/LICENSES.md` stale Runtime version | Documentation accuracy | Update at release |
| TD-19 | P3 | Multi-GPU planner first-fit heuristic | Suboptimal placement | Backtracking/bin packing |
| TD-20 | P3 | Benchmark history unbounded | Disk/UI growth | Retention/compaction |
