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

`NEXUS_TEST_MODEL` is model-specific. The reference tests expect a Mistral v0.2
checkpoint; with only v0.3 available they SKIP. SKIP is never counted as PASS.
Use `--gtest_filter` to run API/server, paged KV, or reservation tests
separately with TinyLlama.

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

## Installer/SDK

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1 -BuildDirectory build
```

Install silently to a temporary path, run `verify-offline.ps1`, then run
`Uninstall.exe /S`. SDK link verification is in [`SDK.md`](SDK.md).

## Reporting

Use PASS / FAIL / SKIP / NOT RUN / BLOCKED exactly. Do not count SKIP or NOT RUN
as PASS. Performance values must be measured on the same machine/conditions;
cross-session GPU numbers are references, not controlled deltas.
