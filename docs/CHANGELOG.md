# Changelog

## PowerShell distribution and portable Windows package (development branch)

### Added
- `scripts/install.ps1`: admin-free Windows 11 x64 installer with HTTPS-only
  download, SHA-256 verification, ZIP path-traversal rejection, staged
  extraction, backup/rollback, user PATH update, legacy GUI cleanup, Start Menu
  shortcut, uninstall registry entry, and `nexus doctor`.
- `scripts/update.ps1`: version comparison, same-version no-op, verified update
  through the installer, rollback on failure, and user-data preservation.
- `scripts/uninstall.ps1`: app removal, PATH cleanup, shortcut/registry cleanup,
  and explicit `-PurgeUserData` opt-in. User data is preserved by default.
- `scripts/package-release.ps1`: portable `NEXUS-windows-x64.zip` with
  `bin/nexus.exe`, `bin/nexus-server.exe`, Runtime DLLs, docs, licenses,
  update/uninstall/offline scripts, and `VERSION`; generates `checksums.txt` and
  runs a portable extract test.
- `scripts/verify-powershell-distribution.ps1`: fresh install, update,
  same-version, SHA mismatch, corrupt/traversal ZIP, download failure, rollback,
  uninstall, reinstall, purge, PATH, GUI migration, and user-data checks.
- `.github/workflows/release-package.yml`: Windows x64 Hub-OFF/Vulkan/Server-ON
  build, CTest, package, PS5.1/PS7 verification, content inspection, artifact
  upload. It does not create a tag or publish a release.
- `nexus update` and `nexus uninstall` CLI commands start the installed
  PowerShell scripts in a new window and pass the current process ID so the
  script can wait for the CLI to exit.
- Website now serves `https://blayce.f5.si/install.ps1` and documents the
  PowerShell installation path.

### Verification
- PowerShell 5.1 distribution verifier: PASS.
- PowerShell 7.7 distribution verifier: PASS.
- Portable ZIP extract test: `version`, `status`, `doctor`, TUI help, runtime
  selftest PASS.
- ZIP contains no `NEXUSHub.exe`; path traversal and SHA mismatch are rejected.
- Legacy GUI migration removes `NEXUSHub.exe` while preserving
  `%LOCALAPPDATA%\NEXUS`.
- Windows product build and Linux/ASAN/coverage results remain recorded in the
  next section and the release checklist.

## TUI quality, model discovery, and concise responses (development branch)

### Fixed
- Multiline replies and fenced code blocks render with one role prefix; code
  lines keep their indentation and use a subtle `│` marker. Streaming an
  unterminated fence no longer duplicates the `NEXUS>` prefix.
- Session save/load now escapes and restores lines that begin with `You:`,
  `NEXUS:`, `Assistant:`, a backslash, or a Markdown heading, so transcripts
  round-trip without being split into extra turns. Plain-mode startup messages
  are printed instead of being cleared from the header.
- The TUI no longer starts with no model when a saved or local model exists.
  Startup order is explicit `--model`, saved `last_model`, recommended local
  model, then catalog guidance. Missing saved files fall back to another local
  model; a successful load persists `last_model`.
- The CLI model picker now shows local GGUF files separately from
  runtime-supported catalog candidates. Catalog entries are marked
  `(not downloaded)` and are never presented as runnable. `/models` lists both
  groups with source/setup commands; `/catalog download <n>` shows the source
  page, quantization, target directory, and the import step without starting a
  transfer.

### Improved
- A concise default system prompt reduces unrequested examples and
  multi-language code dumps for short inputs, while preserving normal model
  capability and explicit code requests. Japanese is preferred when the request
  language is ambiguous.
- The model catalog now reflects the Runtime: Qwen2/DeepSeek Qwen2 entries are
  marked runtime-supported, Qwen2.5-1.5B is added as the recommended small
  candidate, and Gemma2/Phi-3 remain explicitly unsupported.
- New `Ctrl+O` model picker and `Ctrl+R` recent-session shortcuts; the home
  screen shows local/catalog counts, the recommended model, and the working
  directory.

### Verification
- Windows product build (Hub OFF): **307/307 CTest**.
- Linux CPU: **251/251 CTest**; Linux ASAN/UBSAN: **251/251**.
- Linux coverage: **64.72% total** (engine 82.44%, shared 79.52%); gate passed.
- Real Qwen2.5-1.5B Q4_K_M CPU: `HelloWorld` returned `Hello, World!` in 5
  generated tokens; a Python Hello World request returned one fenced code block.
- `scripts/verify-cli-tui.ps1`: PASS, including streaming, cancellation,
  Japanese input, sessions, history, benchmark, JSON, and stdin.
- Website build/verify: 38 pages PASS.

## TUI/CLI-first product transition (development branch)

### Changed
- The TUI and CLI are now the primary interfaces. The legacy Win32 Hub is
  disabled by default (`NEXUS_BUILD_HUB=OFF`), receives no new development, and
  is no longer built or shipped by the installer. Hub source and tests remain in
  the repository and can be built explicitly with `-DNEXUS_BUILD_HUB=ON`.
- The installer stages `nexus.exe`, `nexus-server.exe`, the icon, and
  documentation; Start Menu/Desktop shortcuts and the Finish-page launch now
  start the TUI. The isolated installer E2E verifies CLI/TUI/server and that the
  Hub is absent.
- The TUI adds a wide-terminal sidebar (New Chat, recent sessions, Models,
  Agents, Settings, Help) with `Ctrl+B` focus and real actions. Narrow terminals
  hide it; all commands remain available through `/`.
- The CLI adds `chat` (TUI alias), `run` (non-interactive generate alias),
  `status`, `doctor`, `version`, and `models inspect`, with CTest smoke coverage.
- CI product jobs build with Hub OFF; a separate `windows-hub-legacy` job keeps
  the retained Hub tests runnable.
- README, architecture, build, install, quick-start, TUI, CLI, ADR 0003, and
  website copy now describe TUI/CLI as primary and mark the Hub as legacy.
- Qwen2 CPU/Vulkan inference is documented as available; Gemma2/Phi-3 inference
  remains unsupported.

### Verification
- Windows product build (Hub OFF): **298/298 CTest**.
- Linux CPU build: **242/242 CTest**; Linux ASAN/UBSAN: **242/242**.
- Isolated installer E2E: **25/25 PASS**, including CLI/TUI/server checks and
  "legacy Hub is not installed".
- Website build/verify: 38 pages PASS (links, SEO, HTTP, OpenAPI).
- Installer: `dist/NEXUS-1.0.0-rc.9-Setup.exe` (local development artifact; the
  build log records the final SHA-256).

## Repository hygiene and CI stabilization (development branch)

### Fixed
- Windows GPU memory budget reporting now exposes whether the local and
  non-local DXGI segment queries succeeded. A successful query with a zero
  budget (for example, a machine without shared GPU memory) is reported
  honestly instead of being treated as an unavailable GPU.
- Linux coverage gate raised with meaningful tests: synthetic Qwen2
  attention-bias/NeoX graph execution (decode + batched prefill), invalid-bias
  rejection, GPT-2 tokenizer punctuation/number/newline/error branches, and a
  tiny-model benchmark path. Engine 82.30%, shared 78.80%, SDK 71.68%, total
  64.06%.

### CI / website
- Installer and SDK verification resolve the active MSYS2 toolchain/MSYS2
  location instead of assuming `C:\msys64`.
- Coverage excludes generated build trees (gtest `_deps` under
  `build-ci-coverage`) from repository coverage; thresholds are unchanged.
- GitHub Actions `build-and-test` passes all jobs: windows-cpu,
  windows-vulkan, windows-asan, linux-cpu, linux-asan, linux-coverage, and
  linux-fuzz-smoke.
- GitHub Pages is live at https://blayce.f5.si (HTTP 200, HTTPS/HSTS).

### Repository maintenance
- Removed tracked `learning/` reference data and RC2-RC8 Setup/SDK binaries
  from the current tree and the rewritten `development` history for the public
  BLAYCE repository.
- Retained RC9 and `release/dev` artifacts. RC2-RC8 `SHA256SUMS.txt` files are
  retained as provenance; the removed binaries are backed up outside the
  repository.

### Verification
- Windows CTest 302/302 (clean serial rerun; one earlier run hit the known
  transient CppSdk WinHTTP failure, which passed on rerun).
- Linux ASAN/UBSAN CTest 238/238.
- Website build and link/SEO/HTTP verification pass (38 pages).
- MCP 27/27.

## Phase 1 installed-build verification (development branch)

### Fixed
- TUI full-screen input no longer enables `ENABLE_VIRTUAL_TERMINAL_INPUT`;
  Windows Terminal now delivers Shift+Enter and Ctrl modifiers correctly.
  ConPTY verification still passes.
- Hub icon resource `IDI_ICON1` is now numeric ID 1, so `LoadImageW` and
  `WM_SETICON` install the multi-size big/small icons.
- Installer verification scripts back up and restore the real Start Menu,
  Desktop shortcut, and NEXUS registry keys; temporary installs can no longer
  remove the user's actual shortcuts/registration.
- Hub UI test timeout raised to 90 seconds for loaded verification hosts.

### Verification
- Installed Hub/CLI/server hashes match the development build.
- Windows Terminal automated smoke covers Shift+Enter, Enter, Ctrl+C, Ctrl+D.
- Hub core 5/5, Hub UI 9/9, CTest 220/220, CPU runtime 195 PASS/15 SKIP,
  Vulkan runtime 213/213.
- ASAN/UBSAN: runtime 213/213, Hub core 5/5, Hub UI 9/9, CLI TUI 8/8.
- Local installer and installer recovery/isolated-profile verification pass.
- Manual visual/IME/DPI/Narrator checks remain NEEDS MANUAL.

## Hub UX and installation correction (development branch)

### Fixed
- The Start Menu-installed `nexus.exe` was an RC.9 build that predated the TUI
  command. It was backed up and replaced with the current build; `nexus tui`
  now works from the installed path.
- Hub Chat now starts with an empty prompt, sends on Enter, preserves
  Shift+Enter, ignores Enter during IME composition, loads the selected model
  on the first Send, and clears the prompt immediately.
- Changing the Hub model releases the loaded engine and reloads on the next
  Send.
- Hub now uses a multi-size 16-256 px ICO and explicit small/big window icons.
- TUI Windows input no longer drops pending key records; completion stats are
  shown in the full-screen transcript.

### Added
- Japanese/English Hub UI setting (`auto`, `en`, `ja`) with Windows auto
  detection and restart-safe persistence.
- `NEXUS_HUB_LANG` deterministic test override.
- Hardware `Unload Model` action for releasing the loaded engine.
- Japanese localization for core Hub pages, labels, buttons, statuses, empty
  states, and common dialogs.
- `HubUiTest.JapaneseLanguageLocalizesCoreChatControls`; Hub UI suite is 9/9.
- `scripts/verify-tui-conpty.py` (optional `pywinpty`/`pyte`) and
  `docs/CLI_FAILURE_ANALYSIS.md`.
- `docs/LEARNING_REFERENCE_ANALYSIS.md` and `docs/UI_UX_AUDIT.md`.

### Verification
- Hub core 5/5, Hub UI 9/9, CTest 220/220.
- TUI unit 8/8, `verify-cli-tui.ps1` 34/34, ConPTY 4/4.
- `verify-uia.ps1` 54 PASS / 1 Narrator warning.
- Local installer, installer recovery, and isolated-profile E2E pass; the
  installer scripts now keep CLI stderr info logs from producing a false
  PowerShell failure exit code.

## CLI Interactive TUI (development branch)

### Added
- `nexus tui` interactive terminal UI with header, chat viewport, multi-line
  input, status bar, streaming generation, model selection, sessions, settings,
  hardware, backend, stats, and benchmark commands.
- `nexus` with no arguments launches the TUI only on an interactive console;
  redirected/non-interactive invocation keeps the existing usage output.
- `--plain` line mode for pipes, dumb terminals, and automated tests.
- JSON output and stdin prompt input for non-interactive generation:
  `--json`, `--prompt -`, `--stdin`.
- Hub-compatible conversation files under
  `%LOCALAPPDATA%\NEXUS\conversations` using the `You:`/`NEXUS:` format.
- Multi-turn chat formatting in the public Runtime API
  (`format_chat_messages`).
- CLI TUI unit tests and `scripts/verify-cli-tui.ps1`.

### Changed
- CLI links a testable `nexus_tui` static library; Runtime inference and
  cancellation remain the only generation path.
- `generate` help now documents JSON/stdin output.

### Not changed
- RC.7/RC.8/RC.9 tags and artifacts are unchanged. No push or release tag was
  created.

## Post-RC.9 verification (development branch)

### Fixed
- The API server now half-closes and drains unread request bytes before closing
  429/503 error responses. This prevents Windows from turning rate-limit and
  queue-overflow responses into TCP resets under concurrent clients.
- Hub keyboard navigation routes `VK_TAB` through `IsDialogMessageW` and uses
  `WS_EX_CONTROLPARENT`; static labels are no longer tab stops.

### Added / verification
- Windows MSYS2 Clang64 ASAN+UBSAN build: 212/212 runtime tests including
  Vulkan, Hub core 5/5, Hub UI 8/8, and GGUF fuzz smoke 1/1; no sanitizer
  report. Windows LeakSanitizer is unsupported; Linux ASAN/Valgrind remain the
  leak-detection evidence.
- `windows-asan` GitHub Actions job using the same Clang64 configuration.
- Q6_K comparison tolerances account for Clang FMA contraction differences.
- Host-only virtual-LAN/TLS verification (27 checks), isolated-profile
  installer E2E (25 checks), installer interruption/recovery tests (13 checks),
  UIA/tab-chain verification, and a 30-minute API stress (14,144 health + 354
  generations, 0 errors, RSS 11.5 E1.8 MiB).
- `verify_workflow.py`, `actionlint`, and `act -l` workflow validation.
- MSVC-ABI sanitizer investigation is BLOCKED by missing MSVC CRT/SDK/runtime;
  this is separate from the Clang64 PASS. Clean Windows VM remains NOT RUN.

### Documentation
- Release readiness, security audit, CI, testing, build, limitations, roadmap,
  technical debt, and manual verification queue updated for the Clang64
  sanitizer and automation-expansion results. RC.9 tag and artifacts are
  unchanged.

## 1.0.0-rc.9  Edevelopment branch (after RC.8)

### Fixed
- Max-token cuts inside a multi-byte UTF-8 sequence now drop the incomplete
  trailing bytes instead of emitting U+FFFD. Reproduced with a Japanese Mistral
  completion.
- Hub settings and data directories use Unicode environment values.
- RichEdit transcript line spacing no longer pushes text outside the view.

### Added / verification
- Synthetic `WM_DPICHANGED` Hub test at 125/150/200% with control-bounds checks.
- Long transcript/code-fence and long Japanese model-filename UI coverage.
- Installer E2E coverage for CPU/Vulkan CLI inference, reinstall, external
  user-data preservation, and second uninstall.
- Hub API Server passes its generated key through `NEXUS_API_KEY` rather than
  the child command line, and reports Starting/Running/stopped states.
- CI installer/SDK build and SDK verification steps; `scripts/build-sdk.ps1`.
- Eight-prompt Japanese quality run including code, keigo, and 128-token
  long-form output.
- Additional 1-hour mixed CPU/Vulkan/reload/low-VRAM stress soak: 6191
  iterations, 0 errors, 30 cancellations, hybrid placement under 2 GiB and
  256 MiB caps.

### Artifacts
- `release/rc9/NEXUS-1.0.0-rc.9-Setup.exe`
- `release/rc9/NEXUS-1.0.0-rc.9-SDK.zip`
- `release/rc9/SHA256SUMS.txt`

RC.4–RC.8 artifacts remain unchanged.

## 1.0.0-rc.8  Edevelopment branch (after RC.7)

### Added
- Full native Hub UI redesign: dark/light palettes, 224 px navigation rail,
  responsive Chat generation inspector, seven pages, custom-drawn buttons/list
  headers/list rows, empty state, TaskDialog onboarding, and themed History,
  Models, Benchmarks, Hardware, and Settings.
- API Server page: start/stop installed `nexus-server.exe`, model/backend/bind/
  port selection, generated/copyable API key, endpoint reference, and LAN/TLS
  warning.
- Actual Caddy 2.11.9 TLS reverse-proxy verification
  (`scripts/verify-caddy.ps1`) covering health, key rejection, generation, SSE,
  and disconnect recovery.
- UI automation: minimum-size bounds on all seven pages, first-run onboarding,
  real Hub model load/generation, model delete, and Unicode data paths.
- Japanese quality test set/script and report; 2-hour soak retained.
- `docs/UI_REDESIGN_REPORT.md`, `docs/JAPANESE_QUALITY_REPORT.md`,
  `docs/CODE_SIGNING.md`, `docs/RELEASE_NOTES_1.0.0_RC8.md`.

### Fixed
- Hub settings now read `NEXUS_HUB_DATA_DIR` and `LOCALAPPDATA` as Unicode
  environment strings rather than ANSI `getenv` values.
- RichEdit transcript no longer uses an oversized paragraph line spacing that
  pushed content out of view.
- Native white list/header backgrounds no longer break the dark theme.
- Chat copy toolbar no longer clips `Copy Reply` at the minimum width.

### Artifacts
- `release/rc8/NEXUS-1.0.0-rc.8-Setup.exe`
- `release/rc8/NEXUS-1.0.0-rc.8-SDK.zip`
- `release/rc8/SHA256SUMS.txt`

RC.4–RC.7 artifacts remain unchanged.

## 1.0.0-rc.7  Edevelopment branch (after RC.6)

### Added
- `multi_gpu.h/.cpp`: pipeline, tensor, and hybrid placement planning with
  explicit `execution_available=false`.
- `nexus gpu plan` simulation command.
- Extended Vulkan device metadata (vendor/device ID, type, driver version,
  limits, heap/queue counts) and multi-device listing in `gpu info`.
- `nexus runtime memory` and private/commit/page-fault counters.
- `nexus-server` local HTTP API:
  - `/health`, `/v1/models`, `/v1/node`,
  - `/v1/completions`, `/v1/chat/completions`,
  - loopback default, mandatory API key for LAN, request limits, SSE.
- Hub dark theme, sidebar navigation, owner-draw active state, dark title bar,
  themed list views/progress, minimum window size, copy/regenerate/edit-last,
  code-block copy, Ctrl+Enter/Escape, per-monitor DPI handling, basic RichEdit
  Markdown styling, and a History tab with open/delete/export/new plus HubUiTest
  automation.
- API global rate limiting (`--rate-limit`), configurable socket timeouts,
  bounded client pool, and CLI `nexus server ...` launcher.
- CI workflow for Windows/Linux, GGUF fuzz smoke test, API server tests,
  multi-GPU planner tests.
- Reports: MULTI_GPU, MEMORY_OPTIMIZATION, UI_UX_REDESIGN, PERFORMANCE,
  COMPATIBILITY, SECURITY_AUDIT, MAINTAINABILITY, CI_CD,
  DISTRIBUTED_INFERENCE, RELEASE_READINESS, TECHNICAL_DEBT; ADRs.

### Runtime and product additions
- Paged Vulkan KV cache with page table, geometric growth, reuse, paged
  Flash Attention and batched Flash Attention shaders, and flat fallback.
  `EngineOptions::gpu_kv_paging` / `gpu_kv_page_size`; `--gpu-kv-paging` /
  `--gpu-kv-page-size`.
- GPU KV page trimming (`gpu_kv_trim_after_generation`, `--gpu-kv-trim`)
  compacts storage after generation by reallocating only the used pages and
  freeing the old buffers, with reuse/soak tests.
- SSE streaming for `/v1/completions` and `/v1/chat/completions`
  (`stream=true`), with final `[DONE]`, usage frame, and client-disconnect
  cancellation. Direct in-process `handle_request()` remains non-streaming.
- LAN binds now always require an API key; `--allow-insecure-lan` is deprecated
  and cannot bypass authentication.
- Bounded API client pool (`--workers`, `--max-queue`) with HTTP 503
  backpressure, token-bucket rate limiting (`--rate-limit`, HTTP 429), and a
  configurable socket timeout; generation remains serialized by the Engine.
- ADR 0003 fixes the 1.0.0 scope as a single-PC local runner; P2P and real
  multi-GPU execution are 1.x extension candidates, and unsupported vendors are
  documented rather than claimed.
- Automation: `scripts/verify-cli.ps1`, `verify-installer.ps1`,
  `verify-sdk.ps1`, `verify-tls.ps1`, `verify-api-load.ps1`, HubUiTest, Linux
  ASAN/UBSAN/Valgrind, and libFuzzer.
- `nexus server ...` forwards to the sibling `nexus-server.exe`, so the CLI can
  start the API Server without a separate shell.
- UTF-8/wide-argv path handling for CLI and API Server, including Japanese and
  space-containing model paths, plus a public `path_from_utf8` SDK helper.
- Clang/libFuzzer harnesses for the JSON and GGUF parsers
  (`NEXUS_BUILD_FUZZERS`), with ASAN/UBSAN.
- Linux CPU process-memory metrics (`/proc/self/statm`, `/proc/self/status`).
- Windows DXGI local/non-local GPU budget query (`query_gpu_memory_budget`);
  displayed by `nexus gpu info` and Hub Hardware. Enforcement remains
  Vulkan/placement based; shared memory is informational.
- VRAM budget cap (`MemoryBudgetOptions::vram_bytes`, `--vram-budget-mib`),
  process-wide GPU reservation ledger shared by all Engines, and automatic
  CPU fallback when a reservation or Vulkan allocation fails.
- RAM budget enforcement (`MemoryBudgetOptions::ram_bytes`, `--ram-budget-mib`)
  against estimated weights, CPU KV capacity, and workspaces. `EngineInfo`
  exposes `estimated_ram_bytes`, `gpu_reserved_bytes`, and
  `process_gpu_reserved_bytes`.

### Fixed
- GPU buffer accounting uses actual `VkMemoryRequirements::size` for both add
  and subtract (GpuLlama and VulkanCompute).
- `EngineInfo.gpu_allocated_bytes` refreshed after generation.
- Multi-GPU planner overflow/zero-byte edge cases and missing hybrid/tensor
  totals.
- Hub version label derived from `runtime::kVersionString` (RC.4 fix retained).

### Not yet implemented
- Driver-pressure telemetry and long-duration fragmented multi-model soak.
- Model Memory Manager with explicit unload API (Engine destruction is unload).
- Budget-limited workspace/model allocation; budgets reject placements but do
  not shrink the allocated workspace.
- Multi-GPU execution.
- P2P distributed inference.
- GPT-2/Qwen/Gemma tokenizers/graphs.
- Full conversation export beyond plain text, virtualized long-chat transcript,
  DPI/layout rework, and exhaustive UI automation; basic Markdown styling,
  code copy, edit-last, regenerate, and the History tab are implemented.
- ASAN/UBSAN/Valgrind on Windows (MinGW lacks sanitizer runtimes); Linux CPU
  ASAN/UBSAN/Valgrind runs are recorded in the readiness report. CI not run.

### Release candidate artifacts
- `release/rc7/NEXUS-1.0.0-rc.7-Setup.exe` (includes `nexus-server.exe`)
- `release/rc7/NEXUS-1.0.0-rc.7-SDK.zip`
- SHA-256 values and file sizes are in `release/rc7/SHA256SUMS.txt`.
- RC.4 and older artifacts remain unchanged under `release/rc4/`, etc.

## 1.0.0-rc.4
- Fixed GPU top-p sampling collapse for flat distributions.
- Fixed Hub RC2 version labels.
- Corrected actual gtest counts/skips.
- Added RC.3 verification reports.
