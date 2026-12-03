# Testing and Verification

## Windows build and gtest

```powershell
$env:PATH = "D:\NEXUS\tools;C:\msys64\mingw64\bin;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
$env:NEXUS_TEST_TINYLLAMA_DIR = "D:\models\tinyllama"
$env:NEXUS_TEST_QUANT_DIR = "D:\models\quant"
ctest --test-dir build --output-on-failure
```

Set `NEXUS_TEST_MODEL` to the `stories260K.gguf` checkpoint for a complete
Windows run. The three hard-coded reference fixtures use that model; if it is
unset they SKIP. SKIP is never counted as PASS. With all fixtures configured the
Vulkan suite is 212/212 PASS; the CPU-only build is 194 PASS / 15 GPU SKIP.
The separate GGUF fuzz smoke adds 1/1 PASS (213 total when included).

## Linux CPU

```bash
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNEXUS_ENABLE_VULKAN=OFF -DNEXUS_BUILD_HUB=OFF -DNEXUS_BUILD_SERVER=OFF
cmake --build build-linux
./build-linux/tests/nexus_runtime_tests --gtest_brief=1
```

## ASAN/UBSAN (Linux)

```bash
cmake -S . -B build-asan -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined" \
  -DNEXUS_ENABLE_VULKAN=OFF -DNEXUS_BUILD_HUB=OFF -DNEXUS_BUILD_SERVER=OFF
cmake --build build-asan
ASAN_OPTIONS=detect_leaks=1:allocator_may_return_null=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
./build-asan/tests/nexus_runtime_tests --gtest_brief=1
```

`allocator_may_return_null=1` is required because one memory-pool test
intentionally requests an impossible allocation.

## ASAN/UBSAN (Windows, Clang64)

```powershell
$env:PATH = "C:\msys64\clang64\bin;C:\msys64\mingw64\bin;$env:PATH"
cmake -S . -B build-asan -G Ninja `
  -DCMAKE_BUILD_TYPE=RelWithDebInfo `
  -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_BUILD_HUB=ON -DNEXUS_BUILD_SERVER=ON `
  -DNEXUS_BUILD_TESTS=ON -DNEXUS_BUILD_CLI=ON `
  -DCMAKE_C_COMPILER=C:/msys64/clang64/bin/clang.exe `
  -DCMAKE_CXX_COMPILER=C:/msys64/clang64/bin/clang++.exe `
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" `
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan
$env:ASAN_OPTIONS = "detect_leaks=0:allocator_may_return_null=1"
$env:UBSAN_OPTIONS = "halt_on_error=1:print_stacktrace=1"
.\build-asan\tests\nexus_runtime_tests.exe --gtest_brief=1
.\build-asan\hub\nexus_hub_tests.exe --gtest_brief=1
.\build-asan\hub\nexus_hub_ui_tests.exe --gtest_brief=1
```

Result: 212/212 runtime tests including Vulkan, Hub core 5/5, Hub UI 8/8 at
that run (current development 9/9), CLI TUI 8/8, plus the separate GGUF fuzz
smoke 1/1 (213 runtime total), with no sanitizer report. The installer and
isolated-profile scripts suppress native CLI stderr from being reported as a
PowerShell `NativeCommandError` so their PASS/FAIL result and process exit code
agree. LeakSanitizer is unavailable on
Windows (`detect_leaks=0`); Linux ASAN and Valgrind provide leak detection.
This is the Clang64 MinGW-w64 ABI, not an MSVC/clang-cl ABI run.

## Valgrind

```bash
valgrind --leak-check=full --errors-for-leak-kinds=definite,indirect \
  --error-exitcode=99 ./build-linux/tests/nexus_runtime_tests \
  --gtest_filter='EngineTest.*:KV*:QuantMatmulTest.*'
```

## Fuzzing

```bash
cmake -S . -B build-fuzz -G Ninja \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DNEXUS_BUILD_FUZZERS=ON -DNEXUS_BUILD_TESTS=OFF \
  -DNEXUS_BUILD_CLI=OFF -DNEXUS_ENABLE_VULKAN=OFF
cmake --build build-fuzz
./build-fuzz/fuzz/nexus_fuzz_json -max_total_time=60 corpus-json
./build-fuzz/fuzz/nexus_fuzz_gguf -max_total_time=60 corpus-gguf
```

## Hub UI

```powershell
build\hub\nexus_hub_ui_tests.exe
```

The eight UI tests launch `NEXUSHub.exe` and cover RichEdit/History navigation,
long transcripts, minimum-size bounds on all seven pages, synthetic
125/150/200% DPI, first-run onboarding, real model loading/generation, API
Server page start/stop, long Unicode model names, model deletion, and the
keyboard tab chain. Set `NEXUS_TEST_MODEL` for the two model-dependent tests;
they SKIP without it. `scripts/verify-uia.ps1` additionally checks UI
Automation names/AutomationIds, the transcript `Document`, and the welcome
dialog. Physical per-monitor visual, Narrator, and Japanese IME checks are
manual; see [`MANUAL_VERIFICATION_QUEUE.md`](MANUAL_VERIFICATION_QUEUE.md) and
[`UI_AUTOMATION_REPORT.md`](UI_AUTOMATION_REPORT.md).

## CLI TUI

```powershell
build\cli\nexus.exe tui --plain --data-dir "$env:TEMP\nexus-tui" `
  --model C:\models\stories260K.gguf --max-tokens 2
```

Non-interactive TUI unit tests:

```powershell
build\tests\nexus_cli_tui_tests.exe
```

Full TUI verification:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-cli-tui.ps1 `
  -Nexus build\cli\nexus.exe -ModelPath C:\models\stories260K.gguf
```

Coverage includes help, plain startup, ANSI-free output, model listing/loading,
streaming, session save/open/rename/delete, commands, Japanese input,
cancellation, JSON, stdin, invalid arguments, and legacy no-argument behavior.
Full-screen raw-terminal visual/IME/Narrator checks are manual; see
[`TUI.md`](TUI.md) and [`MANUAL_VERIFICATION_QUEUE.md`](MANUAL_VERIFICATION_QUEUE.md).

## Japanese generation quality

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-japanese.ps1 `
  -Nexus build\cli\nexus.exe `
  -TinyLlama C:\models\tinyllama.gguf `
  -Mistral C:\models\mistral-7b-instruct.gguf
```

The script writes UTF-8 outputs and prints character/Japanese/replacement
counts. See [`JAPANESE_QUALITY_REPORT.md`](JAPANESE_QUALITY_REPORT.md) for the
current results and subjective/manual boundary.

## SDK link test

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-sdk.ps1 `
  -BuildDirectory build -OutputDirectory dist-sdk
powershell -ExecutionPolicy Bypass -File scripts\verify-sdk.ps1 `
  -SdkZip dist-sdk\NEXUS-1.0.0-rc.9-SDK.zip
```

The script extracts the SDK, compiles a UTF-8 path/version probe against the
static library, runs it, and verifies the non-zero exit path.

## API load smoke

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-api-load.ps1 `
  -Server build\server\nexus-server.exe -Model C:\models\tinyllama.gguf
```

Starts a CPU server with 8 workers, a 24-client queue, and rate limiting
disabled, then verifies 24 concurrent health clients and 4 concurrent
generation requests. Generation is serialized by the Engine; this checks
accept/worker/queue behavior, not parallel decode.

## API stress

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-api-stress.ps1 `
  -Server build\server\nexus-server.exe -Model C:\models\stories260K.gguf `
  -Minutes 30
```

Runs concurrent health/generation clients, records RSS/private bytes each
10 seconds, and fails on any request error or server exit. The 30-minute
post-RC.9 run is recorded in `docs/RELEASE_READINESS_REPORT.md`.

## Virtual LAN / TLS

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-virtual-lan.ps1 `
  -Server build\server\nexus-server.exe `
  -Model C:\models\stories260K.gguf
```

Uses a host-only adapter (not a real LAN), tests auth, SSE, 16 concurrent
clients, 4 separate processes, 429/503, timeout, trusted/untrusted
certificates, wrong hostname, and disconnect/reconnect. See
[`VIRTUAL_LAN_VERIFICATION.md`](VIRTUAL_LAN_VERIFICATION.md).

## TLS reverse proxy smoke

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-tls.ps1 `
  -Server build\server\nexus-server.exe `
  -Model C:\models\tinyllama.gguf
```

This starts the HTTP server with a key, creates a self-signed certificate, runs
a local TLS-terminating reverse proxy (`scripts/tls_reverse_proxy.py`), and
verifies HTTPS health, 401 without a key, 200 with a key, generation, SSE
`data:`/`[DONE]`, and recovery after a client disconnect.

The same checks can be run with an actual Caddy binary:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-caddy.ps1 `
  -Server build\server\nexus-server.exe `
  -Model C:\models\tinyllama.gguf `
  -Caddy C:\tools\caddy.exe
```

Caddy 2.11.9 passed locally. Certificate trust/CA policy, firewall behavior,
and a production LAN deployment remain manual.

## Installer/SDK

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1 -BuildDirectory build
powershell -ExecutionPolicy Bypass -File scripts\verify-installer.ps1 `
  -Setup release\rc9\NEXUS-1.0.0-rc.9-Setup.exe `
  -ModelPath C:\models\tinyllama.gguf

# Upgrade from the frozen RC.8 setup to RC.9
powershell -ExecutionPolicy Bypass -File scripts\verify-upgrade.ps1 `
  -OldSetup release\rc8\NEXUS-1.0.0-rc.8-Setup.exe `
  -NewSetup release\rc9\NEXUS-1.0.0-rc.9-Setup.exe `
  -InstallDirectory "$env:TEMP\nexus-upgrade-test"
```

The verification installs silently, checks binaries/runtime DLLs/docs, runs the
installed CLI and server versions, runs `verify-offline.ps1`, checks a
Unicode/space model path, uninstalls, and verifies the directory is removed.

Additional installer coverage:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-isolated-profile.ps1 `
  -Setup release\rc9\NEXUS-1.0.0-rc.9-Setup.exe `
  -ModelPath C:\models\stories260K.gguf
powershell -ExecutionPolicy Bypass -File scripts\verify-installer-recovery.ps1 `
  -Setup release\rc9\NEXUS-1.0.0-rc.9-Setup.exe
```

The isolated-profile test redirects `USERPROFILE`/`LOCALAPPDATA`/`APPDATA`/
`TEMP`, verifies the real `%LOCALAPPDATA%\NEXUS` is untouched, and covers
install/CLI/Hub/API/corrupted settings/invalid model/uninstall/reinstall. The
recovery test covers interrupted install/uninstall, truncated files, invalid
paths, ACL-denied targets, and final cleanup.

## Workflow validation

```powershell
actionlint .github\workflows\ci.yml
python scripts\verify_workflow.py .github\workflows\ci.yml
act -l
```

`act -l` lists the six jobs. `act -n`/local execution requires Docker, which is
not available to the Windows `act` binary in this environment; hosted runner
execution is **NOT RUN**.

## Reporting

Use PASS / FAIL / SKIP / NOT RUN / BLOCKED exactly. Do not count SKIP or NOT RUN
as PASS. Performance values must be measured on the same machine/conditions;
cross-session GPU numbers are references, not controlled deltas.
