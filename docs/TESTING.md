# Testing

Date: 2026-12-08

NEXUS product testing covers the Runtime, Web GUI, developer/administrator
CLI, API Server, SDKs, MCP, PowerShell distribution, and website.

## Release package identity

- Package version: `2.0.0`
- `NEXUS-windows-x64.zip` SHA-256 is published in the release
  `checksums.txt` (verify the downloaded ZIP against it).
- `checksums.txt` carries `# NEXUS distribution: unified-cli` and
  `# package-format: 2`.
- The ZIP bundles the SDK/MCP sources under `NEXUS/dev/` for the All install
  mode; the general Release still exposes only the three public assets.
- Known unsupported ZIPs are rejected by the installer (by SHA-256)
  before any files are changed.

## Windows build and CTest

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_BUILD_SERVER=ON -DNEXUS_BUILD_CLI=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Current result (v2.0.0): Linux Release CTest **261 passed / 36 skipped /
0 failed of 297** (skips are GPU/device-dependent tests without a device);
Windows CPU/Vulkan/ASAN and the release package are verified by CI.

## Administrator CLI

`nexus` with no arguments prints usage plus Web GUI launch guidance.
CLI coverage is the CTest smoke entries (`CliNoArgsHelp`, `CliStatus`,
`CliDoctor`, `CliSessions`, etc.) plus CI CLI smoke steps. Version
output is `nexus 2.0.0`.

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
`DISTRIBUTION` is rejected, and that a known unsupported ZIP
(`24fdc1b0...`) is blocked with an explicit suspension message.

The public installer was checked directly against an unsupported archive:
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
