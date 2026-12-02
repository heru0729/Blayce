# Release Readiness Report (Post-RC.4 Development)

Date: 2026-12-02
Baseline: NEXUS 1.0.0-rc.6, commit `4eecbce`, tag `v1.0.0-rc.6`
Development branch: `development` (version `1.0.0-rc.7`)
RC.4 artifacts: **unchanged** (`release/rc4/`, SHA-256 previously recorded)

## Decision

**Not ready for official 1.0.0. RC.7 candidate is tagged `v1.0.0-rc.7` for
manual verification.** The development branch has passed additional
memory-safety, fuzzing, Linux CPU, API concurrency, Hub UI automation,
Unicode-path, installer, SDK, TLS proxy, and 2-hour soak checks, but
Windows-specific sanitizers, a clean-VM install, Hub visual acceptance, and
external TLS proxy verification remain open. P2P and real multi-GPU are outside
the 1.0.0 scope under ADR 0003 and do not block the single-PC release. No
`v1.0.0` tag is created.

## Phase status

| Phase | Status | Evidence / gap |
|---|---|---|
| 15 Multi-GPU | PARTIAL (out of 1.0 scope) | detection + planning + unit tests; no multi-device execution; 1.x candidate |
| 16 Performance/Memory | PARTIAL | paged/trimmed Vulkan KV, process-wide GPU reservation, VRAM/RAM budgets, DXGI shared budget display, 2-hour model-switch soak; cross-process accounting and several-hour fragmentation stress missing |
| 17 Cross-platform/compat | PARTIAL | Windows x64 GPU/CPU + Linux x64 CPU validated; no Linux GPU, ARM64, NVIDIA/Intel, GPT-2/Qwen/Gemma |
| 18 Security/QA | PARTIAL | Linux ASAN+UBSAN/Valgrind pass, Cppcheck, 60 s JSON/GGUF libFuzzer runs, CI hardened; Windows sanitizers and CI execution unavailable |
| 19 Hub UI/UX | PARTIAL | dark theme + sidebar + generation + copy/regenerate/edit-last/code-copy + basic RichEdit Markdown + History open/delete/export + Ctrl+Enter/Escape + per-monitor DPI + HubUiTest; full Markdown/HTML, virtualized transcript, exhaustive visual automation open |
| 20 Distributed | PARTIAL (out of 1.0 scope) | local API server + SSE + rate limit + bounded client pool/node info; P2P is a 1.x candidate |
| 21 Product integration | PARTIAL | RC.7 Setup/SDK built and smoke-tested; installer includes server; docs updated |

## Test counts

| Build | Passed | Skipped |
|---|---:|---:|
| Windows Vulkan + Hub + Server, all fixtures | 212 | 0 |
| Windows Vulkan + Hub + Server, no model fixture | 193 | 19 |
| Windows CPU-only + Hub + Server | 194 | 15 |
| Linux CPU (GCC, no Windows server tests) | 164 | 25 |
| Hub core tests (TinyLlama env) | 4 | 0 |
| Hub UI automation | 2 | 0 |

Actual gtest counts; CTest's "passed" summary counts skips as passed. The
all-fixture Windows run sets `NEXUS_TEST_MODEL=stories260K.gguf` plus the
TinyLlama and quant directories, so the three hard-coded reference fixtures run
rather than skip. The CPU-only build skips the 15 Vulkan/GPU tests by design.
The GGUF fuzz smoke was run separately and passed. See
`docs/MEMORY_OPTIMIZATION_REPORT.md` for Mistral measurements.

## Memory safety and fuzzing

| Check | Result |
|---|---|
| Linux CPU GCC 15.2 build | 189 tests / 164 PASS / 25 SKIP |
| Linux CPU Clang 21 ASAN+UBSAN | 164 PASS / 25 SKIP; no report |
| ASAN real quantized models (TinyLlama K-quants, stories15M) | PASS |
| Valgrind (engine/KV/quant + stories15M) | 0 errors, no definite/indirect leaks |
| libFuzzer JSON, 60 s | 3,348,308 executions, no crash |
| libFuzzer GGUF, 60 s | 449,046 executions, no crash |
| Cppcheck static analysis | No critical findings; minor style/performance suggestions |
| Windows ASAN/UBSAN | BLOCKED — MinGW compiler-rt lacks runtimes |
| GitHub Actions | NOT RUN — no runner configured |

Windows-specific code paths are covered by unit/integration tests and the
installer smoke test, but not by a Windows sanitizer.

## Release criteria checklist

| Criterion | Status |
|---|---|
| No critical known bug | RC.3 top-p bug fixed in RC.4; development branch not fully audited |
| Major regression tests PASS | Yes on this machine |
| Exact test/skip counts reported | Yes in this report |
| Memory issues resolved | Partial - paged/trimmed Vulkan KV, in-process reservation, VRAM/RAM budgets, 2-hour soak; cross-process GPU use and several-hour fragmentation stress missing |
| Major leaks verified | **Linux CPU: PASS** (ASAN/UBSAN + Valgrind, no leak); Windows-specific paths not sanitized |
| Hub UI major functions work | Chat/settings/nav/copy/regenerate/edit-last/code-copy, History open/delete, and model delete automated; export/import dialogs and visual/DPI acceptance manual |
| CPU/Vulkan inference | Yes on Windows AMD hardware; CPU inference also built and tested on Linux |
| SDK usable | Yes (RC.4/RC.5/RC.6/RC.7 SDK link probes; static ABI) |
| CLI usable | Yes, including UTF-8/Japanese/space paths |
| Installer/uninstaller | RC.4/RC.5 verified; RC.7 installer built and smoke-tested |
| Security critical issues | API server hardened for local use, bounded pool, rate limit, mandatory LAN key, TLS proxy smoke; no built-in TLS/external audit |
| License accuracy | `LICENSES.md` updated for RC.7; models are not redistributed |
| Supported/unsupported environments documented | Yes (`SUPPORT_MATRIX.md`, `LIMITATIONS.md`) |
| Known issues documented | Yes, across reports |
| Artifact SHA-256 recorded | Yes for RC.4–RC.7 (`release/rc7/SHA256SUMS.txt`) |

## Release artifacts

RC.7 artifacts are stored under `release/rc7/` with SHA-256 values in
`release/rc7/SHA256SUMS.txt`:

- `NEXUS-1.0.0-rc.7-Setup.exe`
- `NEXUS-1.0.0-rc.7-SDK.zip`

Silent install to a Japanese/space-containing path, restricted-PATH CLI and
server checks, offline verification, installed-server key-file/Unicode model
load, SDK compile/link, and uninstall were re-run with these artifacts. RC.4
artifacts are unchanged under `release/rc4/`.

## Supported declaration (current, conservative)

- Windows 11 x64 (Hub, CLI, API Server, Vulkan).
- Linux x64 CPU build (CLI/Runtime tests, ASAN/UBSAN/Valgrind).
- AMD Ryzen CPU with AVX2/FMA.
- AMD Vulkan GPU (RX 9060 XT tested); Linux GPU untested.
- Llama architecture, SentencePiece BPE tokenizer, validated quantizations.
- Local API server on loopback; LAN only with a key or TLS reverse proxy.

Everything else is unsupported/unvalidated.

## Next gates

1. Run a several-hour/fragmented KV/GPU soak and cross-process GPU pressure test
   (the 2-hour model-switch soak is complete).
2. Run a clean Windows VM install/uninstall and Windows sanitizer build where
   available; run GitHub Actions on a real runner.
3. Complete Hub visual/DPI/accessibility and Markdown/history acceptance.
4. Verify the documented TLS reverse-proxy deployment and LAN key enforcement.
5. Add CI execution evidence and resolve any runner-only failures.
6. 1.x candidates: real multi-GPU execution, P2P discovery/auth/scheduler, and
   additional model families. These are not 1.0.0 release gates.
