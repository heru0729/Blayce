# Release Readiness Report (Post-RC.4 Development)

Date: 2026-12-02
Baseline: NEXUS 1.0.0-rc.4, commit `7774b3f`, tag `v1.0.0-rc.4`
Development branch: `development` (version `1.0.0-rc.5`)
RC.4 artifacts: **unchanged** (`release/rc4/`, SHA-256 previously recorded)

## Decision

**Not ready for official 1.0.0. RC.5 candidate is prepared and tagged
`v1.0.0-rc.5`.** The development branch has passed additional memory-safety,
fuzzing, Linux CPU, API concurrency, Unicode-path, and installer checks, but
Windows-specific sanitizers, a clean-VM install, Hub Markdown/history
completion, built-in TLS/P2P, and real multi-GPU remain open. No `v1.0.0` tag is
created.

## Phase status

| Phase | Status | Evidence / gap |
|---|---|---|
| 15 Multi-GPU | PARTIAL | detection + planning + 10 unit tests; no multi-device execution; one GPU |
| 16 Performance/Memory | PARTIAL | paged/trimmed Vulkan KV, process-wide GPU reservation, VRAM/RAM budgets, mixed soak; cross-process accounting and multi-hour soak missing |
| 17 Cross-platform/compat | PARTIAL | Windows x64 GPU/CPU + Linux x64 CPU validated; no Linux GPU, ARM64, NVIDIA/Intel, GPT-2/Qwen/Gemma |
| 18 Security/QA | PARTIAL | Linux ASAN+UBSAN/Valgrind pass, 60 s JSON/GGUF libFuzzer runs, CI hardened; Windows sanitizers and CI execution unavailable |
| 19 Hub UI/UX | PARTIAL | dark theme + sidebar + generation + copy/regenerate/edit-last/code-copy + basic RichEdit Markdown styling + History tab + HubUiTest; no full Markdown/HTML renderer, DPI rework, or exhaustive UI automation |
| 20 Distributed | PARTIAL | local API server + SSE + bounded client pool/node info; no P2P discovery/auth/scheduler/execution |
| 21 Product integration | PARTIAL | RC.5 Setup/SDK built, tagged, installed, and smoke-tested; installer includes server; docs updated |

## Test counts

| Build | Passed | Skipped |
|---|---:|---:|
| Windows Vulkan + Hub + Server | 203 | 3 |
| Windows CPU-only + Hub + Server | 175 | 28 |
| Linux CPU (GCC, no Windows server tests) | 163 | 24 |
| Hub core tests (TinyLlama env) | 4 | 0 |

Actual gtest counts; CTest's "passed" summary counts skips as passed. The full
runs left `NEXUS_TEST_MODEL` unset because the reference fixtures are pinned to
a Mistral v0.2 checkpoint; only v0.3 is available locally. The seven API/server
tests, prefill/benchmark tests, UTF-8 path tests, queue backpressure test, and
the GGUF fuzz smoke were run separately with TinyLlama Q4_K_M and passed. See
`docs/MEMORY_OPTIMIZATION_REPORT.md` for Mistral measurements.

## Memory safety and fuzzing

| Check | Result |
|---|---|
| Linux CPU GCC 15.2 build | 187 tests / 163 PASS / 24 SKIP |
| Linux CPU Clang 21 ASAN+UBSAN | 163 PASS / 24 SKIP; no report |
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
| Memory issues resolved | Partial - paged/trimmed Vulkan KV, in-process reservation, VRAM/RAM budgets; cross-process GPU use and multi-hour soak missing |
| Major leaks verified | **Linux CPU: PASS** (ASAN/UBSAN + Valgrind, no leak); Windows-specific paths not sanitized |
| Hub UI major functions work | Chat/settings/nav/copy/regenerate/edit-last/code-copy verified by build and manual paths; import/delete dialogs not automated |
| CPU/Vulkan inference | Yes on Windows AMD hardware; CPU inference also built and tested on Linux |
| SDK usable | Yes (RC.4 and RC.5 SDK link probes; static ABI) |
| CLI usable | Yes, including UTF-8/Japanese/space paths |
| Installer/uninstaller | RC.4 verified; RC.5 installer built and smoke-tested |
| Security critical issues | API server hardened for local use, bounded pool, key file/env; no built-in TLS/external audit |
| License accuracy | `LICENSES.md` updated for RC.5; models are not redistributed |
| Supported/unsupported environments documented | Yes (`SUPPORT_MATRIX.md`, `LIMITATIONS.md`) |
| Known issues documented | Yes, across reports |
| Artifact SHA-256 recorded | Yes for RC.4 and RC.5 (`release/rc5/SHA256SUMS.txt`) |

## Release artifacts

RC.5 artifacts are stored under `release/rc5/` with SHA-256 values in
`release/rc5/SHA256SUMS.txt`:

- `NEXUS-1.0.0-rc.5-Setup.exe`
- `NEXUS-1.0.0-rc.5-SDK.zip`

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

1. Run a multi-hour KV/GPU soak and add cross-process GPU budget telemetry.
2. Add real multi-GPU execution only with hardware; keep planning labeled
   simulation until then.
3. Add GPT-2 BPE/Qwen/Gemma support with model-level validation.
4. Complete Hub UI (Markdown, conversation browser, accessible dialogs, DPI,
   UI automation).
5. Implement P2P discovery/authentication/scheduler before claiming distributed
   inference.
6. Run a clean Windows VM install/uninstall and Windows sanitizer build where
   available; run GitHub Actions on a real runner.
7. Decide whether built-in TLS is required for 1.0.0 or document the supported
   TLS reverse-proxy deployment as the release boundary.
