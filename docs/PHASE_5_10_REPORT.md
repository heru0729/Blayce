# Phase 5–10 Completion Report — Hub, Productization, Final Validation

Date: 2026-12-01
Version: NEXUS 0.5.0

## 1. Result

NEXUS now has a native Windows Hub application and a per-user installer. The
Runtime and Hub share the same `Engine`, benchmark, model-inspection and
hardware APIs; Hub does not require a localhost inference server.

Completed in this phase:

- Phase 5: Win32 Hub with Chat, Models, Hardware, Benchmarks and Settings tabs,
  asynchronous load/generation, token streaming, stop/cancel, backend and
  hybrid-layer selection.
- Phase 6: local model manager (list, inspect, import, delete, use in chat) and
  a direct-URL download manager with progress, pause/resume via HTTP Range,
  cancel, optional SHA-256 and license notice.
- Phase 7: real hardware/process/GPU information and a benchmark center with
  persistent measured results.
- Phase 8: atomic settings persistence, last-conversation persistence,
  benchmark history, saved chat files.
- Phase 9: NSIS per-user installer and uninstaller, Start Menu/desktop
  shortcuts, uninstall registry entry, first-run guidance and offline
  verification script.
- Phase 10: Release build, Vulkan and CPU-only test suites, real-model smoke
  tests, installer install/uninstall verification and documentation.

## 2. Hub implementation

Executable: `build/hub/NEXUSHub.exe` (installed as `NEXUSHub.exe`).

- Win32 Unicode GUI, common controls v6 manifest, embedded NEXUS icon.
- No Qt/ImGui/browser runtime and no local HTTP server.
- Generation and benchmark work run on a worker thread; the UI processes
  messages while weights load and tokens stream.
- Chat:
  - model/backend/thread/context/sampling controls
  - streaming transcript, stop, clear, save
  - automatic/manual GPU layer placement
  - stats after each generation
- Models:
  - ListView with name, size, architecture, quantization and readiness
  - details pane with readiness reason
  - import/delete/use/open-folder
  - direct URL download UI
- Hardware:
  - CPU/RAM/process, Vulkan device/VRAM, loaded model/GPU placement
  - 2-second refresh while visible, unavailable temperature shown honestly
- Benchmarks:
  - Runtime `benchmark_model()` on a worker
  - per-run and mean timings
  - `benchmarks.tsv` persistence and history list
- Settings:
  - models/download directories, default backend, threads, context
  - atomic `settings.ini`
  - first-run prompt

## 3. Persistence layout

```text
%LOCALAPPDATA%\NEXUS\
├─ settings.ini
├─ benchmarks.tsv
├─ conversations\
│  ├─ last-chat.txt
│  └─ YYYYMMDD-HHMMSS.txt
└─ models\                  (default; configurable)
```

`NEXUS_HUB_DATA_DIR` overrides the data directory for portable/testing use.
Model files and settings are preserved by the uninstaller.

## 4. Installer

`dist\NEXUS-0.5.0-Setup.exe` (SHA-256
`90289988377d3ee2220263fb9ddbad67eefa9d14f303bc090f4067d6dc848fcc`)

- NSIS 3.11, per-user (`RequestExecutionLevel user`), no admin required.
- Installs Hub, CLI, MinGW runtime DLLs and documentation to
  `%LOCALAPPDATA%\Programs\NEXUS`.
- Start Menu folder with Hub, CLI and Uninstall shortcuts; optional Desktop
  shortcut.
- Uninstall entry in HKCU with display name/version/publisher/icon.
- Embedded manifest/icon.
- Silent install supported with `/S /D=<path>`.

Verified in this phase:

- silent install to a test directory exited 0
- installed Hub launched successfully and showed the first-run guidance dialog
- installed `nexus.exe --version` reported 0.5.0
- Start Menu shortcut created
- `verify-offline.ps1` passed, including CPU selftest and GPU reporting
- silent uninstall exited 0
- application files and shortcuts removed
- user settings/data preserved

## 5. Tests

Vulkan build:

```text
155/155 tests passed, ~44 s
```

CPU-only build (`-DNEXUS_ENABLE_VULKAN=OFF`):

```text
155 tests, 0 failed, 8 Vulkan/GPU tests skipped, ~16 s
```

Added Hub tests:

- settings save/load roundtrip, missing-file defaults
- real GGUF inspection
- import, scan and delete

Existing Runtime tests (CPU, quantized, K-quant, engine, tokenizer, sampling,
KV, attention, GPU compute, GPU Llama, benchmark API) remain unchanged and
pass.

## 6. Real-model smoke tests

- TinyLlama-1.1B Q4_K_M full GPU through Hub: loaded 22/22 layers, generated
  and streamed 256 tokens at about 54.5 tok/s; Stop produced
  `finish: cancelled` with partial text.
- TinyLlama Q4_K_M benchmark from Hub with `Auto`: full GPU, 3 runs,
  mean generation about 55.6 tok/s, history persisted.
- Conversation auto-save produced `%LOCALAPPDATA%\NEXUS\conversations\
  last-chat.txt`.
- Download test from a local HTTP server: SHA-256 verified, file appeared in
  the model list as ready.
- Installer used the current Release binaries and docs.

## 7. Known limitations

- No chat template/system-prompt UI.
- One active conversation; no conversation browser.
- Download manager is direct-URL only, no catalog/search.
- Pause/resume requires server Range support; otherwise restart.
- No TLS certificate pinning; standard Windows certificate validation is used.
- No theme switcher or localization.
- No auto-update.
- Hub model import/download uses the UI process; very large downloads are
  possible but not resumable across Hub restarts.
- Runtime limitations from Phase 4 remain: GPU F32 weights, no GPU quantized
  kernels, no batched prefill, no 7B+ validation.

## 8. Release status

Version 0.5.0 is the verified Hub + Vulkan release. The installer, offline
verification and CPU-only build are reproducible from the repository. A final
clean-build check is recorded in `docs/PROJECT_PROGRESS.md`.
