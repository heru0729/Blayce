# Manual Verification Queue

This queue is for checks that cannot be completed by the automated test suite in
the current environment. Automated work continues independently; these items are
presented together at release time to minimize manual effort.

Automated support scripts: `scripts/verify-cli.ps1`,
`scripts/verify-installer.ps1`, `scripts/verify-sdk.ps1`, plus `HubUiTest`,
ASAN/UBSAN/Valgrind and libFuzzer harnesses.

Automated evidence completed for RC.9: Windows Vulkan/CPU gtests, Windows
Clang64 ASAN/UBSAN (runtime 212/212 plus fuzz 1/1, Hub core 5/5, Hub UI 7/7), Linux CPU
gtests, Hub core/UI tests (including seven-page minimum layout, synthetic
125/150/200% DPI, onboarding, long transcript/model names, and real Hub
inference), CLI smoke, installer install/offline/Hub/API/uninstall, SDK link
probe, Valgrind, Cppcheck, JSON/GGUF fuzzing, Python and
Caddy TLS reverse-proxy smoke, API load smoke, Japanese quality test set, a
2-hour four-phase TinyLlama/Mistral model-switch soak (12270 + 3247
generations, 0 errors), and a 1-hour mixed CPU/Vulkan/low-VRAM stress (6191
iterations, 0 errors). Manual items below remain. The Hub API page start/stop
path was exercised against the installed server; health 200, no-key 401, and
key 200 were observed.

Status values: PENDING, READY, REQUIRED, COMPLETED, BLOCKED, CANCELLED.

| ID | Verification | Priority | Environment | Estimated | Release required | Status |
|---|---|---|---|---|---|---|
| MVQ-01 | Clean Windows 11 VM end-to-end: install, Hub launch, model load/inference, CLI, API Server, update, uninstall, user-data retention, Japanese/space paths | P0 | Clean Windows 11 x64 VM, no MinGW/Vulkan SDK | 30-45 min | Yes | READY |
| MVQ-02 | Windows-specific memory-safety run: ASAN/UBSAN covering Win32, Winsock, Hub, Server/API, and Vulkan | P1 | Windows with Clang64 ASAN/UBSAN runtime | 30-60 min | Yes | COMPLETED (Clang64) |
| MVQ-03 | Hub visual/DPI/accessibility acceptance: 100/125/150/200% scaling, resize, keyboard focus, Markdown/code styling, History open/delete/new, copy/regenerate/edit-last | P1 | Windows desktop, 1080p and high-DPI display | 20-30 min | Yes | READY |
| MVQ-04 | TLS reverse-proxy/LAN security: certificate validation, API key, SSE unbuffered, 401/429/503, client disconnect/cancel, multiple clients | P1 | Second machine or LAN + Caddy/nginx + certificate | 20-30 min | Yes if LAN is supported | READY |
| MVQ-05 | Code signing / SmartScreen / Defender scan of Setup and executables | P2 | Signing certificate and clean Windows VM | 15 min | Recommended | PENDING |
| MVQ-06 | Subjective output quality/Japanese generation on TinyLlama/Mistral, CPU and GPU, long prompt | P2 | Validated AMD machine + models | 15 min | Recommended | READY |
| MVQ-07 | CI execution on a real runner (GitHub Actions or self-hosted) with artifacts and failed-test propagation | P1 | Remote repository/runner and push approval | 20-30 min | Yes | BLOCKED |
| MVQ-08 | NVIDIA/Intel/ARM64/Linux GPU, real multi-GPU, P2P multi-PC | P3 | Unavailable hardware/network | - | No (1.x scope) | CANCELLED |
| MVQ-09 | Final release approval: confirm manual results, authorize `v1.0.0` tag and any push/publication | P0 | User decision | Review report and approve | 5 min | Yes | PENDING |

## Details and fallback evidence

### MVQ-01 - Clean Windows VM

- **Why not automated:** The current machine has MinGW, Vulkan drivers, cached
  models, and existing user settings. A clean VM detects missing redistributables,
  first-run issues, SmartScreen, and user-data/update behavior.
- **Automatic fallback already done:** RC.9 Setup silently installed to a
  Japanese/space-containing path, launched/resized Hub with a Unicode data
  directory, ran with restricted PATH, passed `verify-offline.ps1`, started the
  installed API with a key and generated text, linked the SDK, and uninstalled
  completely. `verify-installer.ps1`, `verify-upgrade.ps1`, and
  `verify-hub-smoke.ps1` automate this sequence; RC.8 to RC.9 in-place upgrade
  passed with preserved settings/conversations. A fresh Windows VM remains
  required to catch OS/driver/installer state not present on the build machine.
- **Impact if skipped:** Unknown clean-machine deployment failure.
- **Checklist:** install both default and custom Unicode path; launch Hub; import
  a model; generate once on CPU and once on Vulkan; run `nexus --version`,
  `nexus runtime selftest`, `nexus server --version`; start API server and call
  `/health`; reinstall after uninstall; verify external user data survives;
  uninstall again. RC.9 automates this sequence; the clean-VM OS state and actual
  `%LOCALAPPDATA%\NEXUS` retention still need manual confirmation.

### MVQ-02 - Windows sanitizers

- **Automated result:** Windows Clang64 21.1.8 ASAN+UBSAN build completed.
  Sanitizer-instrumented runtime tests: 212/212 PASS including Vulkan; Hub core:
  5/5 PASS; Hub UI automation: 7/7 PASS; separate GGUF fuzz smoke: 1/1 PASS.
  No ASAN/UBSAN report was produced.
- **Leak detection:** LeakSanitizer is not supported on Windows
  (`detect_leaks=0`); Linux ASAN/UBSAN and Valgrind remain the leak evidence.
- **Toolchain note:** This is the LLVM Clang64 MinGW-w64 ABI, not MSVC/clang-cl.
  Win32/Winsock/Hub/Server paths were executed, but a separate MSVC-ABI
  sanitizer run is not available in this environment.
- **CI:** A `windows-asan` job using the same Clang64 configuration was added.
  GitHub-hosted execution remains `MVQ-07`.

### MVQ-03 - Hub visual/DPI/accessibility

- **Why not automated:** `HubUiTest` verifies window/control presence,
  History/Chat navigation, conversation open, and delete confirmation, but it
  cannot judge clipping, contrast, focus order, or Markdown readability.
- **Automatic fallback already done:** Hub build, startup, RichEdit availability,
  History tab navigation, control presence, seven-page minimum-size bounds, synthetic DPI changes,
  onboarding, model import/delete paths, real Hub inference, and headless API
  tests. Dark and light captures were inspected at 1440x900 and 1100x720.
  Physical per-monitor transitions and Narrator remain manual.
- **Impact if skipped:** Usability/DPI defects may remain despite functional
  correctness.
- **Checklist:** resize to minimum and maximized; switch tabs; open/delete a
  conversation; generate Markdown with headings/bold/code; test copy/regenerate/
  edit-last/code-copy; tab through controls; check 100/125/150/200% scaling.

### MVQ-04 - TLS reverse proxy and LAN

- **Why not automated:** Requires a second host/proxy/certificate trust chain and
  real network buffering behavior.
- **Automatic fallback already done:** loopback HTTP tests, API-key tests, rate
  limit (429), worker queue (503), SSE, disconnect cancellation, request limits,
  a 24-health/4-generation concurrent load smoke, a self-signed local TLS
  reverse-proxy test (`verify-tls.ps1`), and an actual Caddy 2.11.9 test
  (`verify-caddy.ps1`) covering HTTPS health, 401/200 auth, generation, SSE
  `[DONE]`, and disconnect recovery.
- **Impact if skipped:** LAN deployment could fail TLS/SSE or expose plaintext.
- **Checklist:** follow `docs/API_SERVER_SECURITY.md`; verify certificate chain,
  `Authorization`, SSE without proxy buffering, 429/503, disconnect cancellation,
  and that plaintext LAN without a key is refused.

### MVQ-05 / MVQ-06 / MVQ-07

- Code signing/SmartScreen and subjective output quality are recommended release
  checks; automated output-reference tests pass for supported models. RC.9
  artifacts are NotSigned; Defender scanned them without a reported threat. The
  Japanese automated set is in `docs/JAPANESE_QUALITY_REPORT.md`; native-speaker
  scoring remains manual.
- CI is implemented and passes `actionlint` plus local CI-equivalent builds.
  GitHub-hosted execution is not performed. Pushing the repository or
  configuring a runner requires explicit user approval; no push has been
  performed.

### MVQ-08 - Out of 1.0.0 scope

ADR 0003 defines 1.0.0 as a single-PC local runner. NVIDIA/Intel/ARM64/Linux GPU,
real multi-GPU execution, and P2P are 1.x extension candidates and must not be
claimed as 1.0.0 features.
