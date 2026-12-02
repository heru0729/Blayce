# NEXUS 1.0.0-rc.8 Release Notes

Release date: 2026-12-03
Status: Release Candidate RC.8. Not official 1.0.0.
Baseline: NEXUS 1.0.0-rc.7 (`v1.0.0-rc.7`, commit `ea09e36`).

## Changes since RC.7

### Hub UI

- Full native UI redesign based on the local `learning/` references:
  persistent navigation rail, page hierarchy, flat bordered cards, and a
  responsive Chat generation inspector.
- Dark and light themes with a persisted appearance setting.
- Custom owner-drawn buttons, navigation pills, list headers, and list rows.
  Native system-white list backgrounds no longer break the dark theme.
- Seven pages: Chat, Models, Hardware, Benchmarks, Settings, History, and API
  Server.
- Chat empty state, semantic success/warning/error statuses, and a TaskDialog
  onboarding flow.
- New API Server page starts/stops the installed `nexus-server.exe`, selects a
  model/backend/bind/port, generates and copies a 128-bit key, and shows the
  endpoint and TLS/LAN warning.
- Unicode `NEXUS_HUB_DATA_DIR`/`LOCALAPPDATA` handling fixed; Hub can use
  Japanese/space data paths.
- Hub inference is covered by UI automation (load model, generate, finish).

### API / security

- Actual Caddy 2.11.9 TLS-termination verification:
  `scripts/verify-caddy.ps1` checks HTTPS health, 401 without a key, 200 with a
  key, generation, SSE `data:`/`[DONE]`, and disconnect recovery.
- Dependency-free TLS reverse proxy smoke retained and updated for
  generation/disconnect.
- Hub API Server uses loopback by default and refuses LAN startup without a key.
- ADR 0004 remains the deployment model: built-in TLS is deferred; use a
  TLS-terminating reverse proxy.

### Quality / documentation

- UI audit and redesign report: `docs/UI_REDESIGN_REPORT.md`.
- Japanese generation report and reproducible script:
  `docs/JAPANESE_QUALITY_REPORT.md`, `scripts/verify-japanese.ps1`.
- Code-signing/SmartScreen status: `docs/CODE_SIGNING.md`.
- Installer smoke now covers Hub launch/resize, installed API health,
  no-key 401, key 200, generation, preserved data path, and uninstall.
- CI workflow now runs Hub core/UI steps, exports XML logs, and passes
  `actionlint` 1.7.12 locally.
- 2-hour four-phase TinyLlama/Mistral model-switch soak remains passed:
  12,270 + 3,247 generations, 0 errors, 76 cancellations.

## Test snapshot

- Windows Vulkan runtime, all fixtures: **212 / 212 PASS / 0 SKIP**.
- Windows CPU-only runtime: **194 PASS / 15 SKIP / 209 total**.
- Linux CPU: **164 PASS / 26 SKIP / 190 total**.
- Hub core: **5 / 5 PASS**; Hub UI automation: **5 / 5 PASS**.
- Linux ASAN/UBSAN: **164 PASS / 26 SKIP**, no sanitizer report.
- Caddy TLS smoke: PASS; API load: 24 health + 4 generation PASS.
- GGUF fuzz smoke: PASS (separate run).

## Known limitations

- Windows ASAN/UBSAN remains **BLOCKED** with the available MinGW toolchain;
  no MSVC/Windows SDK is installed locally.
- No clean Windows VM install/upgrade, physical per-monitor DPI/Narrator
  acceptance, or GitHub-hosted runner execution.
- The release artifacts are **not code-signed**; SmartScreen reputation is not
  measured.
- Japanese quality is model-dependent: Mistral 7B produces usable Japanese in
  the automated set; TinyLlama did not answer in Japanese. A native-speaker
  review remains manual.
- No built-in TLS, external security audit, NVIDIA/Intel/ARM64 GPU inference,
  real multi-GPU, P2P, or additional model families.
- Several-hour fragmentation/thermal soak remains open.

## Artifacts

```text
release/rc8/NEXUS-1.0.0-rc.8-Setup.exe
release/rc8/NEXUS-1.0.0-rc.8-SDK.zip
release/rc8/SHA256SUMS.txt
```

RC.4–RC.7 artifacts remain unchanged.

## Release decision

RC.8 is tagged as `v1.0.0-rc.8` for manual verification. Official `v1.0.0` is
withheld until the manual release gates in `docs/MANUAL_VERIFICATION_QUEUE.md`
are completed. No `v1.0.0` tag is created.
