# Testing

Date: 2026-12-08

NEXUS 1.0.0 product testing covers the Runtime, interactive CLI, non-interactive
CLI, API Server, SDKs, MCP, PowerShell distribution, and website.

## Windows build and CTest

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_BUILD_SERVER=ON -DNEXUS_BUILD_CLI=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Current result: **310/310 CTest PASS** on the reference Windows 11 machine.

## Interactive CLI

```powershell
.\build\cli\nexus.exe --plain --no-color --data-dir "$env:TEMP\nexus-cli-test"
```

The plain mode accepts scripted `/help`, `/model`, `/copy`, `/session`,
`/lang`, `/catalog`, `/settings`, `/stats`, `/hardware`, and `/exit` commands.
The interactive mode adds arrow-key selection, command completion, streaming
cancellation, session switching, and the model picker.

Automated command/rendering/session tests:

```powershell
.\build\tests\nexus_cli_tui_tests.exe --gtest_brief=1
```

End-to-end plain-mode verification:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-cli-tui.ps1 `
  -Nexus .\build\cli\nexus.exe `
  -ModelPath C:\models\tinyllama.gguf
```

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

Current result: **254/254 Linux CPU** and **254/254 ASAN/UBSAN**.
Coverage is **64.68% total** with the existing engine/shared/total gates.

## PowerShell distribution

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package-release.ps1 -BuildDirectory build
powershell -ExecutionPolicy Bypass -File scripts\verify-powershell-distribution.ps1
pwsh -NoProfile -ExecutionPolicy Bypass -File scripts\verify-powershell-distribution.ps1
```

Covered: fresh install, same-version update, new-version update, SHA-256
mismatch, corrupt ZIP, traversal ZIP, download failure, rollback, uninstall,
reinstall, purge confirmation, `--yes`, `--install-dir`, PATH cleanup,
user-data preservation, and CLI uninstall.

## Website

```bash
node website/build.mjs
node website/verify.mjs
node website/verify-http.mjs
```

The current build has 36 pages. Download buttons appear only when a stable
GitHub Release with the expected assets exists.
