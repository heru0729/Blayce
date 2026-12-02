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

## Linux CPU

```bash
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNEXUS_ENABLE_VULKAN=OFF -DNEXUS_BUILD_HUB=OFF -DNEXUS_BUILD_SERVER=OFF
cmake --build build-linux
./build-linux/tests/nexus_runtime_tests --gtest_brief=1
```

## ASAN/UBSAN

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

The UI test launches `NEXUSHub.exe`, verifies RichEdit/History navigation, and
closes it. Visual/DPI/accessibility checks are manual; see
[`MANUAL_VERIFICATION_QUEUE.md`](MANUAL_VERIFICATION_QUEUE.md).

## SDK link test

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-sdk.ps1 `
  -SdkZip release\rc6\NEXUS-1.0.0-rc.6-SDK.zip
```

The script extracts the SDK, compiles a UTF-8 path/version probe against the
static library, runs it, and verifies the non-zero exit path.

## API load smoke

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-api-load.ps1 `
  -Server build\server\nexus-server.exe -Model C:\models\tinyllama.gguf
```

Starts a CPU server with 4 workers and rate limiting disabled, then verifies 24
concurrent health clients and 4 concurrent generation requests. Generation is
serialized by the Engine; this checks accept/worker/queue behavior, not parallel
decode.

## TLS reverse proxy smoke

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-tls.ps1 `
  -Server build\server\nexus-server.exe `
  -Model C:\models\tinyllama.gguf
```

This starts the HTTP server with a key, creates a self-signed certificate, runs
a local TLS-terminating tunnel (`scripts/tls_tunnel.py`), and verifies HTTPS
health, 401 without a key, 200 with a key, and SSE `data:`/`[DONE]`. Certificate
trust/CA policy and a production Caddy/nginx deployment remain manual.

## Installer/SDK

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1 -BuildDirectory build
powershell -ExecutionPolicy Bypass -File scripts\verify-installer.ps1 `
  -Setup release\rc6\NEXUS-1.0.0-rc.6-Setup.exe `
  -ModelPath C:\models\tinyllama.gguf
```

The verification installs silently, checks binaries/runtime DLLs/docs, runs the
installed CLI and server versions, runs `verify-offline.ps1`, checks a
Unicode/space model path, uninstalls, and verifies the directory is removed.

## Reporting

Use PASS / FAIL / SKIP / NOT RUN / BLOCKED exactly. Do not count SKIP or NOT RUN
as PASS. Performance values must be measured on the same machine/conditions;
cross-session GPU numbers are references, not controlled deltas.
