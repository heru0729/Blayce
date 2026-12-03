# Release Readiness Report (Post-RC.4 Development)

Date: 2026-12-03
Baseline: NEXUS 1.0.0-rc.8, commit `5de3a02`, tag `v1.0.0-rc.8`
Development branch: `development` (version `1.0.0-rc.9`)
RC.4–RC.8 artifacts: **unchanged** (`release/rc4/`–`release/rc8/`)

## Decision

**Not ready for official 1.0.0. RC.9 candidate is tagged `v1.0.0-rc.9` for
manual verification.** The development branch has passed memory-safety, fuzzing, Linux
CPU, API concurrency, Caddy TLS reverse-proxy smoke, Unicode/Japanese path,
installer, SDK, Hub UI automation, 2-hour soak, and a 1-hour mixed
CPU/Vulkan/low-VRAM stress (6191 iterations, 0 errors) checks. Windows
ASAN/UBSAN and Hub/API tests pass with Clang64. An automated expansion added a
host-only virtual-LAN/TLS run (27 checks), an isolated-profile installer E2E
(25 checks), installer interruption/recovery tests (13 checks), UIA/tab-order
tests, a 30-minute API stress (14,144 health + 354 generations, 0 errors), and a
workflow graph validator. A clean-VM install/upgrade, physical
per-monitor DPI/visual acceptance, a native-speaker Japanese review, MSVC-ABI
sanitizers, and a real GitHub Actions run remain open. P2P and real multi-GPU
are outside the 1.0.0 scope under ADR 0003 and do not block the single-PC
release. No `v1.0.0` tag is created.

## Phase status

| Phase | Status | Evidence / gap |
|---|---|---|
| 15 Multi-GPU | PARTIAL (out of 1.0 scope) | detection + planning + unit tests; no multi-device execution; 1.x candidate |
| 16 Performance/Memory | PARTIAL | paged/trimmed Vulkan KV, process-wide GPU reservation, VRAM/RAM budgets, DXGI shared budget display, 2-hour model-switch soak, and 1-hour CPU/Vulkan/low-VRAM stress; cross-process accounting and several-hour fragmentation stress missing |
| 17 Cross-platform/compat | PARTIAL | Windows x64 GPU/CPU + Linux x64 CPU validated; no Linux GPU, ARM64, NVIDIA/Intel, GPT-2/Qwen/Gemma |
| 18 Security/QA | PARTIAL | Windows/Linux ASAN+UBSAN, Linux Valgrind, Cppcheck, 60 s JSON/GGUF libFuzzer runs, virtual-LAN/TLS smoke, Caddy, CI graph validation; hosted CI execution and MSVC-ABI sanitizers unavailable |
| 19 Hub UI/UX | PARTIAL | full native redesign: dark/light palette, seven pages, custom list headers/rows/buttons, responsive Chat inspector, empty state, TaskDialog onboarding, API Server management, themed History/Models; 8 UI automation tests, tab-order and UIA probes; physical per-monitor DPI and Narrator acceptance open |
| 20 Distributed | PARTIAL (out of 1.0 scope) | local API server + SSE + rate limit + bounded client pool + Hub start/stop page; P2P is a 1.x candidate |
| 21 Product integration | PARTIAL | RC.9 Setup/SDK built and smoke-tested; installer includes server; API page starts installed server; docs updated |
| 22 CLI TUI | PARTIAL | `nexus tui` full-screen/plain modes, streaming, models, sessions, commands, status/metrics, JSON/stdin generation; real terminal/IME/Narrator acceptance open |

## Test counts

| Build | Passed | Skipped |
|---|---:|---:|
| Windows Vulkan runtime, all fixtures | 213 | 0 |
| Windows Vulkan runtime, no model fixture | NOT RUN | - |
| Windows CPU-only runtime | 195 | 15 |
| Windows Clang64 ASAN/UBSAN runtime | 213 | 0 |
| Linux CPU (GCC, no Windows server tests) | 164 | 26 |
| Hub core tests (TinyLlama env) | 5 | 0 |
| Hub UI automation (TinyLlama env) | 8 | 0 |
| CLI TUI unit tests (new) | 8 | 0 |
| GGUF fuzz smoke (separate run) | 1 | 0 |

Actual gtest counts; CTest's "passed" summary counts skips as passed. The
all-fixture Windows run sets `NEXUS_TEST_MODEL=stories260K.gguf` plus the
TinyLlama and quant directories, so the three hard-coded reference fixtures run
rather than skip. The CPU-only build skips the 15 Vulkan/GPU tests by design.
The GGUF fuzz smoke was run separately and passed. See
`docs/MEMORY_OPTIMIZATION_REPORT.md` for Mistral measurements. CTest aggregate
on the same Vulkan build was **220/220 passed** (CTest counts SKIP as passed;
the direct gtest table above is authoritative).

RC.9 also passed an RC.8→RC.9 in-place upgrade test with preserved settings and
conversation files, plus the extended installer sequence: Japanese/space path,
Hub launch/resize, CLI CPU/Vulkan generation, installed API key/auth/generation,
external user-data retention, uninstall, reinstall, and second uninstall.

### Post-RC.9 automation expansion

| Check | Result |
|---|---|
| Host-only virtual LAN (auth, SSE, 16 clients, 4 processes, 429/503, timeout, TLS) | **27/27 PASS** |
| Same virtual-LAN suite against the ASAN/UBSAN server | **27/27 PASS** |
| RC.9 installer E2E (CLI CPU/Vulkan, API, Hub, uninstall/reinstall) | **PASS** |
| Isolated temporary profile installer E2E (real `%LOCALAPPDATA%` untouched) | **25/25 PASS** |
| Installer corruption/interruption/ACL recovery | **13/13 PASS** |
| 30-minute API stress (4 clients, health + generation) | **PASS** — 14,144 health / 354 generations / 0 errors; RSS 11.5–11.8 MiB |
| UI Automation tree, names/IDs, welcome dialog | **54 PASS, 1 warning** |
| Hub UI tests (including tab chain and Japanese labels) | **PASS** (9 UI tests total) |
| CLI TUI unit tests | **8/8 PASS** |
| CLI TUI plain-mode verification | **34/34 PASS** |
| Locally rebuilt installer contains `nexus tui` | **PASS** (staged install/help/uninstall; not a release artifact) |
| Workflow static graph/permissions/timeouts/artifacts | **PASS** |
| `act -l` job graph | **PASS** (6 jobs); execution blocked by no Docker |
| MSVC-ABI ASAN/UBSAN | **BLOCKED** (no MSVC CRT/SDK/runtime) |
| Clean Windows 11 VM | **NOT RUN** (no Sandbox/Hyper-V management/Windows ISO) |

## Memory safety and fuzzing

| Check | Result |
|---|---|
| Linux CPU GCC 15.2 build | 190 tests / 164 PASS / 26 SKIP |
| Linux CPU Clang 21 ASAN+UBSAN | 164 PASS / 26 SKIP; no report |
| ASAN real quantized models (TinyLlama K-quants, stories15M) | PASS |
| Valgrind (engine/KV/quant + stories15M) | 0 errors, no definite/indirect leaks |
| libFuzzer JSON, 60 s | 3,348,308 executions, no crash |
| libFuzzer GGUF, 60 s | 449,046 executions, no crash |
| Cppcheck static analysis | No critical findings; minor style/performance suggestions |
| Windows ASAN+UBSAN (Clang64) | **PASS** — Phase 1 current run: 213 runtime tests including Vulkan, Hub core 5/5, Hub UI 9/9, CLI TUI 8/8; no sanitizer report. Windows LeakSanitizer unsupported |
| MSVC-ABI ASAN/UBSAN | **BLOCKED** — no MSVC CRT/SDK or MSVC sanitizer runtime |
| Virtual LAN/TLS | **PASS** — 27/27 checks on a host-only adapter; real LAN/public CA not tested |
| 30-minute API stress | **PASS** — 14,144 health + 354 generations, 0 errors, RSS 11.5–11.8 MiB |
| GitHub Actions | NOT RUN — actionlint, graph validator, `act -l`, and local CI-equivalent builds pass; no pushed runner run |

Windows-specific code paths are covered by sanitizer-instrumented Win32,
Winsock, Hub, Server/API, and Vulkan tests. Leak detection remains covered by
Linux ASAN/Valgrind because Windows LeakSanitizer is unavailable.

## Release criteria checklist

| Criterion | Status |
|---|---|
| No critical known bug | RC.3 top-p bug fixed in RC.4; development branch not fully audited |
| Major regression tests PASS | Yes on this machine |
| Exact test/skip counts reported | Yes in this report |
| Memory issues resolved | Partial - paged/trimmed Vulkan KV, in-process reservation, VRAM/RAM budgets, 2-hour soak; cross-process GPU use and several-hour fragmentation stress missing |
| Major leaks verified | **Linux CPU: PASS** (ASAN/UBSAN + Valgrind, no leak); Windows ASAN/UBSAN passes, Windows LeakSanitizer unavailable |
| Hub UI major functions work | Chat/settings/nav/copy/regenerate/edit-last/code-copy, History open/delete, model delete, onboarding, minimum-size layout, and real Hub inference automated; visual/per-monitor DPI/Narrator acceptance manual |
| CPU/Vulkan inference | Yes on Windows AMD hardware; CPU inference also built and tested on Linux |
| SDK usable | Yes (RC.4–RC.9 SDK link probes; static ABI) |
| CLI usable | Yes, including UTF-8/Japanese/space paths; interactive TUI and JSON/stdin modes added, terminal/IME acceptance manual |
| Installer/uninstaller | RC.9 Setup silently installed to a Japanese/space path, Hub first launch/resize, installed API key/generation, reinstall, data retention, and uninstall passed; isolated-profile, interrupted install/uninstall, corrupted-file repair, ACL-denied, and invalid-path recovery passed |
| Security critical issues | API server hardened for local use, bounded pool, reliable 429/503 delivery, mandatory LAN key, virtual-LAN/TLS and Caddy smoke; no built-in TLS/external audit |
| License accuracy | `LICENSES.md` updated for RC.9; models are not redistributed |
| Supported/unsupported environments documented | Yes (`SUPPORT_MATRIX.md`, `LIMITATIONS.md`) |
| Known issues documented | Yes, across reports including `docs/CODE_SIGNING.md` and `docs/JAPANESE_QUALITY_REPORT.md` |
| Artifact SHA-256 recorded | Yes for RC.4–RC.9 (`release/rc9/SHA256SUMS.txt`) |

## Release artifacts

RC.9 artifacts are stored under `release/rc9/` with SHA-256 values in
`release/rc9/SHA256SUMS.txt`:

- `NEXUS-1.0.0-rc.9-Setup.exe`
- `NEXUS-1.0.0-rc.9-SDK.zip`

Silent install to a Japanese/space-containing path, restricted-PATH CLI,
offline verification, Hub launch/resize, installed-server
API-key/generation, SDK compile/link, reinstall, and uninstall were re-run with
these artifacts. RC.4–RC.8 artifacts are unchanged. Post-RC.9 commits include a
server error-path fix (reliable 429/503 delivery), a Hub keyboard-accessibility
fix, the CLI TUI, and the current Hub localization/chat/memory work.

The latest local development installer, rebuilt after the Phase 1 TUI/icon
fixes for verification only, is 2,058,266 bytes with SHA-256
`738B3BC6B7A10F6DB952A7CA709BD06AB38EC195AFE495E9DD6EFCC73A3B4AC5`.
`verify-installer.ps1` (install, CPU/Vulkan CLI, API, Hub smoke, uninstall,
reinstall, user-data retention), `verify-installer-recovery.ps1`, and
`verify-isolated-profile.ps1` passed with this local build. The installer
scripts now preserve the real Start Menu/Desktop shortcuts and registry.
The RC.9 Setup and SDK bytes remain:
`6D34554694D05B39F0EBC8A8B5C0994BFE7D8BC0F826CC1B259EE2D67DE33007` and
`22BC233431396180AF5C0EDF4E023D800123F8FAD2B5776251FE7804B83195FE`.
A final `v1.0.0` build must be regenerated after the remaining manual gates.

## Supported declaration (current, conservative)

- Windows 11 x64 (Hub, CLI, API Server, Vulkan).
- Linux x64 CPU build (CLI/Runtime tests, ASAN/UBSAN/Valgrind).
- AMD Ryzen CPU with AVX2/FMA.
- AMD Vulkan GPU (RX 9060 XT tested); Linux GPU untested.
- Llama architecture, SentencePiece BPE tokenizer, validated quantizations.
- Local API server on loopback; host-only virtual-adapter LAN tested; real LAN
  only with a key or TLS reverse proxy.

Everything else is unsupported/unvalidated.

## Next gates

1. Run a several-hour/fragmented KV/GPU soak and cross-process GPU pressure test
   (the 2-hour model-switch soak is complete).
2. Run a clean Windows VM install/uninstall; run GitHub Actions on a real
   runner. Windows Clang64 ASAN/UBSAN is complete; MSVC-ABI sanitizers remain
   blocked by the missing toolchain.
3. Complete physical per-monitor DPI/Narrator/visual acceptance and a
   native-speaker Japanese review; the 1100x720 automated layout and dark/light
   captures are complete.
4. Verify the documented TLS reverse-proxy deployment with a public certificate
   and a second LAN host; local Python and Caddy 2.11.9 smoke passed.
5. Run the CI workflow on a real runner and resolve any runner-only failures;
   actionlint and CI-equivalent local builds pass.
6. Run an MSVC-ABI ASAN/UBSAN build if MSVC Build Tools/Windows SDK and the
   MSVC sanitizer runtime become available. The Clang64 PASS is separate.
7. 1.x candidates: real multi-GPU execution, P2P discovery/auth/scheduler, and
   additional model families. These are not 1.0.0 release gates.
