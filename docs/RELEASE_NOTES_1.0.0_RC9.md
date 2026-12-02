# NEXUS 1.0.0-rc.9 Release Notes

Release date: 2026-12-03
Status: Release Candidate RC.9. Not official 1.0.0.
Baseline: NEXUS 1.0.0-rc.8 (`v1.0.0-rc.8`, commit `5de3a02`).

## Changes since RC.8

### Runtime correctness

- A max-token cutoff that lands inside a multi-byte UTF-8 sequence now drops
  the incomplete trailing bytes instead of emitting U+FFFD. This was reproduced
  with a Japanese Mistral completion and is covered by the Japanese quality run.
- No inference math, backend selection, or API surface changed.

### Verification additions

- Hub UI test for synthetic `WM_DPICHANGED` at 125/150/200% (120/144/192 DPI)
  with control-bounds checks.
- Long saved transcript/code-fence opening check.
- Long Japanese model filename deletion/layout path.
- Installer smoke now covers CLI CPU inference, CLI Vulkan inference when a
  compute device is present, external user-data preservation, reinstall, and a
  second uninstall.
- Hub API Server passes the generated key to the child through
  `NEXUS_API_KEY`, not the command line, and reports `Starting` → `Running` →
  `Server stopped` state transitions.
- Japanese quality script now includes code, keigo, and 128-token long-form
  prompts. Results are separated by model.
- CI workflow now builds the NSIS installer and SDK, verifies the SDK, and
  uploads both artifacts. `scripts/build-sdk.ps1` was added.

### Documentation

- `docs/JAPANESE_QUALITY_REPORT.md` expanded to eight prompts and the UTF-8
  cutoff fix.
- `docs/UI_REDESIGN_REPORT.md` remains the RC.8 UI design record; RC.9 adds
  automated DPI/long-content checks.
- CI, installer, and manual-verification evidence updated for RC.9.

## Test snapshot

- Windows Vulkan runtime, all fixtures: **212 / 212 PASS / 0 SKIP**.
- Windows CPU-only runtime: **194 PASS / 15 SKIP / 209 total**.
- Linux CPU: **164 PASS / 26 SKIP / 190 total**.
- Hub core: **5 / 5 PASS**.
- Hub UI automation: **7 / 7 PASS**.
- Linux ASAN/UBSAN: **164 PASS / 26 SKIP**, no sanitizer report.
- GGUF fuzz smoke: PASS (separate run).
- Installer E2E: PASS, including reinstall, RC.8→RC.9 upgrade, and user-data
  retention.
- Caddy 2.11.9 and local TLS proxy smoke: PASS; API load 24+4: PASS.

## Known limitations

- Windows ASAN/UBSAN remains **BLOCKED**; no MSVC/Windows SDK is installed.
- No clean Windows VM physical E2E, physical 100/125/150/200% per-monitor
  visual/Narrator acceptance, or native-speaker Japanese sign-off.
- Caddy was verified locally with a self-signed certificate; public CA,
  certificate renewal, and a second LAN host remain manual.
- Artifacts are **not code-signed**. Defender custom scan completed without a
  reported threat; SmartScreen is NOT RUN.
- No GitHub-hosted runner execution; actionlint and local CI-equivalent builds
  pass.
- No built-in TLS, external security audit, NVIDIA/Intel/ARM64/Linux GPU
  inference, real multi-GPU, P2P, or additional model families.
- A 1-hour four-phase CPU/Vulkan/low-VRAM stress passed: 6191 iterations,
  0 errors, 30 cancellations, hybrid placement under 2 GiB and 256 MiB caps,
  and 1/4 KV pages in Vulkan phases. This is recorded in
  `docs/MEMORY_OPTIMIZATION_REPORT.md`; several-hour fragmentation/thermal
  soak remains open.

## Artifacts

```text
release/rc9/NEXUS-1.0.0-rc.9-Setup.exe
release/rc9/NEXUS-1.0.0-rc.9-SDK.zip
release/rc9/SHA256SUMS.txt
```

SHA-256 values are recorded in `release/rc9/SHA256SUMS.txt` and the final
release report, not embedded in this file (the installer contains this file).

RC.4–RC.8 artifacts remain unchanged.

## Release decision

RC.9 is tagged as `v1.0.0-rc.9` for manual verification. Official `v1.0.0` is
withheld until the manual release gates in `docs/MANUAL_VERIFICATION_QUEUE.md`
are completed. No `v1.0.0` tag is created.
