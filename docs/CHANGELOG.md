# Changelog

This file records user-facing changes. Internal phase reports, release-candidate logs, and temporary build artifacts are not part of the public changelog.

## CLI unification and installer auto-launch (development branch)

### Changed
- NEXUS now starts the interactive CLI directly with `nexus`; the separate
  `nexus tui` and `nexus chat` modes were removed. Automation can use
  `nexus --plain ...`.
- The screen is split into four independent regions: a toggleable menu
  (New Session, Sessions, Models, Agents, Commands, Settings, Help, recent
  sessions), session tabs, an independently scrolling conversation, a
  composer labelled `Message NEXUS...`, and a status bar under the input.
- The visual structure follows OpenCode's terminal session closely: a
  42-column raised sidebar (36-72 range), session header with right-aligned
  context usage, heavy-left-rule user blocks on a raised surface, 3-column
  assistant Markdown, a left-ruled composer with agent/model/backend metadata,
  an interrupt/shortcut footer, and the dark `opencode` palette mapped to the
  xterm-256 palette. The implementation remains NEXUS C++20; see
  `third_party/OpenCode/`.
- Installer and model downloads show real progress bars: overall installation
  percentage from ZIP bytes and model bytes, current phase, per-model bytes,
  speed, ETA, resume offset, and separate download/verify/complete states.
  Unknown sizes use an indeterminate bar rather than a fake percentage.
- `Ctrl+P` opens a fuzzy command palette; `Ctrl+X` chords toggle the sidebar
  (`B`), model picker (`M`), session picker (`L`), agent picker (`A`), and the
  terminal-status note (`T`). `Ctrl+N` opens a new session tab; `Ctrl+O` opens
  recent sessions.
- Added Plan/Build agent modes: Plan is read-only planning, Build adds
  `/write` file creation. NEXUS never executes code or tests in either mode.
- Added `/new`, `/undo`, `/redo`, `/agent`, `/attach`, `/write`, and
  `/commands`. Messages sent during a generation are queued and run next;
  `/cancel` drops the queue.
- Installer: Standard / All / Portable modes, hardware detection, and
  install-time model selection from a verified Hugging Face catalog with
  exact-size + SHA-256 checks, resume, and safe retry.
- `/models` remains removed. `/model` opens an arrow-key model selector;
  `/model <name|index|path>` still loads directly.
- Added `/copy` to copy the last NEXUS reply to the Windows clipboard, including
  Markdown and code blocks. Non-Windows builds return a clear error.
- Left/Right keys now navigate suggestion/model/session panels in addition to
  Up/Down; arrow keys are not inserted as text.
- The installer now starts NEXUS immediately after a successful install. The
  installed executable is invoked directly, so PATH propagation is not required
  for the first launch.
- Settings moved to `cli-settings.ini` with automatic migration from the old
  `tui-settings.ini`; logs use `nexus-cli.log`.
- The legacy Hub GUI was removed from source, build options, CI, website,
  installer, tests, and documentation. The asset icon moved to `assets/`.
- The legacy NSIS installer and GUI-only test scripts were removed. PowerShell
  portable ZIP installation is the only distribution path.
- The public installer and updater now require a unified-CLI distribution
  marker, reject the legacy `24fdc1...` TUI ZIP by SHA-256, and stop with an
  explicit suspension message instead of installing an old package.
- The version string is now `1.0.0` for release packages.

### Fixed
- Interactive answers no longer include `finish: eos` or token/s metadata;
  generation details stay in the log/status. Runtime notices (load, catalog,
  errors) render in a notice band above the composer, not inside the answer.
- Long lines, URLs, code blocks, Japanese text, and emoji wrap by display width
  from 40 to 200 columns; headers/status ellipsize only when the terminal is
  genuinely too narrow, and the status switches to a compact `RAM · Ctx` form
  under 60 columns.
- Headings, bullet lists, quotes, rules, inline emphasis/backticks, and fenced
  code blocks render without leaking Markdown markers; model ANSI/control
  bytes are stripped before display.
- Fixed thousands grouping for 5- and 6-digit counts (`32,768` was rendered as
  `3,2,768`), which also corrupted context usage in the header/status.

### Verification
- Windows CTest: **311/311 PASS**.
- Linux CPU CTest: **255/255 PASS**; ASAN/UBSAN **255/255 PASS**.
- Coverage: **64.68%** total, gate PASSED.
- PowerShell 5.1 / 7.7 distribution verifiers: PASS, including Standard/All/
  Portable modes, loopback model-download/resume/hash-mismatch checks, and
  progress bar/phase/percentage assertions.
- Installer auto-launch: verified with the installed executable.
- `/copy`: real clipboard copy verified on Windows.
- Interactive UX (tmux): tabs, sidebar toggle, fuzzy palette, model picker,
  agent toggle, queued message, `/undo` verified.
- Real Qwen2.5-1.5B CPU/Vulkan inference remains PASS.

## NEXUS 1.0.0

### Added
- Independent C++20 local inference runtime with CPU and Vulkan backends.
- Interactive CLI and scriptable non-interactive commands as the primary interfaces.
- Local HTTP API server with OpenAI-compatible chat/completions endpoints.
- Python, TypeScript, and C++ SDKs.
- MCP server/client integration.
- PowerShell-based Windows installation, update, uninstall, and portable ZIP distribution workflow.
- Environment diagnostics and benchmark commands.
- `nexus uninstall` with `--help`, `--purge-user-data`, `--yes`, and
  `--install-dir PATH`. User data is preserved by default; purge asks for an
  explicit `DELETE` confirmation unless `--yes` is supplied.
- Uninstaller post-checks for the install directory, NEXUS PATH entries,
  uninstall registry key, and NEXUS shortcuts. Locked files are handled by
  waiting for the CLI process to exit.
- Uninstaller refuses drive roots, the user-data directory, and directories that
  do not contain NEXUS markers; a missing install exits without changing PATH or
  registry.
- `nexus sessions` lists saved CLI conversation files; `nexus models` aliases
  `models list`.

### Improved
- CLI session persistence, streaming output, cancellation, model selection, and narrow-terminal handling.
- CLI status, model discovery, diagnostics, and non-interactive generation workflows.
- API generation admission control and bounded queue behavior.
- Windows and Linux automated build/test coverage.

### Verification
- Windows product CTest: **310/310**.
- Linux CPU: **254/254**; Linux ASAN/UBSAN: **254/254**.
- Coverage: **64.68% total** (engine 82.44%, shared 79.52%); gate passed.
- Qwen2.5-1.5B CPU prefill weight-row reuse: **14.35 s -> 8.46 s**
  (1.70x prompt processing) at 240 prompt tokens, 8 threads; generation
  throughput unchanged. See `docs/PERFORMANCE_QWEN2_CPU_PREFILL.md`.
- PowerShell 5.1 and PowerShell 7.7 distribution verifiers: PASS.
- Purge confirmation/cancel, `--yes`, `--install-dir`, CLI help/invalid option,
  and argument mapping: PASS.
- Portable ZIP: version/status/doctor/CLI help/runtime selftest PASS.

### Known limitations
- Model weights are not bundled and are not automatically downloaded.
- CUDA, HIP/ROCm, Metal, multi-GPU, Vision, and Audio are outside the 1.0.0 scope.
- KV-cache quantization and speculative decoding are not included.
- Linux CPU builds are tested in CI, but an official Linux installer is not part of the initial distribution.

**Release status:** NEXUS 1.0.0 has not yet been published as a GitHub Release.
