# Testing

Date: 2026-12-08

NEXUS product testing covers the Runtime, Web GUI, developer/administrator
CLI, API Server, SDKs, MCP, PowerShell distribution, and website.
(The interactive terminal CLI was removed on 2026-12-14; the section below
is historical.)

## Release package identity

- Package version: `1.0.0`
- `NEXUS-windows-x64.zip` SHA-256:
  `82744f3cbef98e8e0e94335444de0445c249536eab0af61fb7adf98c48d2e740`
- `checksums.txt` carries `# NEXUS distribution: unified-cli` and
  `# package-format: 2`.
- The ZIP bundles the SDK/MCP sources under `NEXUS/dev/` for the All install
  mode; the general Release still exposes only the three public assets.
- The known legacy `v1.0.0` ZIP
  (`24fdc1b02e067f121d57193df9c35174d9e0de7a0b9a299b0f6eadccaf05681a`)
  is rejected by the installer before any files are changed.

## Windows build and CTest

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_BUILD_SERVER=ON -DNEXUS_BUILD_CLI=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Current result: **311/311 CTest PASS** on the reference Windows 11 machine.

## Interactive CLI (historical, removed 2026-12-14)

```powershell
.\build\cli\nexus.exe --plain --no-color --data-dir "$env:TEMP\nexus-cli-test"
```

The plain mode accepts scripted `/help`, `/model`, `/copy`, `/new`, `/undo`,
`/redo`, `/agent`, `/attach`, `/write`, `/commands`, `/session`, `/lang`,
`/catalog`, `/settings`, `/stats`, `/hardware`, and `/exit` commands. The
interactive mode adds the four OpenCode-style regions (menu, session tabs,
scrolling conversation, composer, status), arrow-key selection, fuzzy command
palette, Plan/Build agent modes, file attachments, queued messages during
generation, and the model picker.

Historically, `nexus` with no arguments started the interactive CLI.
Since 2026-12-14 it prints usage plus Web GUI launch guidance instead.
Version output is `nexus 1.0.0`.

Renderer tests pin the OpenCode-style visual cues: the `NEXUS CLI · # title`
session header, the 42-column sidebar, the heavy-left-rule user block, the
`Message` composer with a left rule and `Build · model · backend` metadata row,
context usage in the header, tabs, and measured status values. Additional
renderer tests cover 40/50/60/70/80/100/120/140/160/200 columns at 12/25/40
rows, repeated resize up/down, long words and URLs, Japanese/emoji display
width, scrolling, Markdown headings/bullets/quotes/rules, code fences,
ANSI/control-byte stripping, and the absence of `finish:` in the answer body.

The interactive CLI and its tests (`nexus_cli_tui_tests`,
`scripts/verify-cli-tui.ps1`) were removed on 2026-12-14 in the GUI-first
transition. CLI coverage is now the CTest smoke entries (`CliNoArgsHelp`,
`CliStatus`, `CliDoctor`, `CliSessions`, etc.) plus CI CLI smoke steps.

Manual checks: Japanese IME composition, physical DPI changes, Narrator,
legacy Console, and SSH key differences.

## Runtime

CTest covers CPU/Vulkan inference, GGUF parsing and validation, tokenizer,
sampling, KV cache, context planning, prefix reuse, cancellation, memory
budgets, Qwen2 graphs, and malformed input rejection. Real-model checks use
`NEXUS_TEST_MODEL` when available; otherwise those tests skip explicitly.

## API, SDK, and MCP

- API: included in CTest when the server target is built.
- Python SDK: `cd sdk\python; python -m unittest -q test_client.py`.
- TypeScript SDK: `cd sdk\typescript; npm test`.
- C++ SDK: `sdk/cpp` tests are part of CTest.
- MCP: `python -m unittest discover -s mcp -p "test_*.py" -q`.

## Linux CPU, ASAN/UBSAN, coverage

```bash
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNEXUS_ENABLE_VULKAN=OFF -DNEXUS_BUILD_SERVER=OFF
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure
```

Current result: **255/255 Linux CPU** and **255/255 ASAN/UBSAN**.
Coverage is **64.68% total** (258/258 coverage CTest) with the existing
engine/shared/total gates.

## PowerShell distribution

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package-release.ps1 -BuildDirectory build
powershell -ExecutionPolicy Bypass -File scripts\verify-powershell-distribution.ps1
pwsh -NoProfile -ExecutionPolicy Bypass -File scripts\verify-powershell-distribution.ps1
```

Covered: fresh install, same-version update, new-version update, SHA-256
mismatch, corrupt ZIP, traversal ZIP, download failure, rollback, uninstall,
reinstall, purge confirmation, `--yes`, `--install-dir`, PATH cleanup,
user-data preservation, and CLI uninstall. The suite also verifies that
`checksums.txt` carries the unified-CLI marker, that a package without
`DISTRIBUTION` is rejected, and that the known legacy v1.0.0 ZIP
(`24fdc1b0...`) is blocked with an explicit suspension message.

The public installer was checked directly against the legacy release archive:
it exits nonzero before changing files and reports `NEXUS distribution is
suspended`.

New installer coverage: hardware-detection summary, `-Mode All` (dev SDK/MCP
components shipped and reported), `-Mode Portable` (PORTABLE marker, launcher
that keeps data inside the install directory, no user PATH change), and model
downloads against a loopback HTTP fixture: full download with SHA-256
verification, interrupted download resumed via HTTP 206, and a hash mismatch
that keeps only the `.part` file and registers no model. The fixture runs
without a network connection; the real catalog URLs stay HTTPS-only.

Progress display is verified from the real installer logs: the overall bar and
percentage, the `Verifying package identity` / `Extracting runtime files` /
`Installing runtime files` phases, per-model download bars with bytes and speed,
the `verifying SHA-256` state, `verified and installed`, `overall` progress for
multiple models, and `Resuming ... from ...` on a resumed download. Percentages
come from ZIP entry sizes and `Content-Length`/catalog sizes; unknown sizes use
the indeterminate bar.

## Website

```bash
node website/build.mjs
node website/verify.mjs
node website/verify-http.mjs
```

The current build has 36 pages. Download buttons appear only when the latest
stable GitHub Release has the expected assets and its `checksums.txt` carries
the approved unified-CLI marker. Both English and Japanese download pages show
the actual ZIP SHA-256 from `checksums.txt`.
