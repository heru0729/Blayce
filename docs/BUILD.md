# Build Guide

## Verified toolchain

| Tool | Version / path |
|---|---|
| OS | Windows 11 |
| CPU | AMD Ryzen 7 5700X (8C/16T, AVX2/FMA) |
| GPU | AMD Radeon RX 9060 XT, Vulkan 1.4 driver |
| Compiler | MinGW-w64 GCC 15.2.0 (`C:\msys64\mingw64\bin\g++.exe`) |
| CMake | 4.3.3 |
| Generator | Ninja 1.12.1 (`tools/ninja.exe`) |
| Test framework | GoogleTest v1.15.2 (BSD-3-Clause) |
| Vulkan runtime | dynamic `vulkan-1.dll`; **no Vulkan SDK/import library required** |

MSVC and Linux builds are not validated in this milestone.

## Dependencies

Runtime library: C++20 standard library, OS APIs, threads.

Optional Vulkan backend:

- Khronos Vulkan-Headers, vendored in `third_party/vulkan-headers`.
- volk, vendored in `third_party/volk` (MIT).
- No import library is linked; `vulkan-1.dll` is loaded at runtime.

Tests: GoogleTest. CMake uses `third_party/googletest` when present, otherwise
fetches v1.15.2 with `FetchContent`. That fetch is build-time only.

Installer (optional): NSIS 3.11 (`C:\msys64\mingw64\bin\makensis.exe`).
NSIS is build-time only and is not distributed with NEXUS.

## Configure and build

From a shell with CMake, Ninja and MinGW on `PATH`:

```powershell
$env:PATH = "C:\msys64\mingw64\bin;D:\NEXUS\tools;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Or use the helper:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

CPU-only build (no Vulkan headers/volk required, GPU tests skip):

```powershell
cmake -S . -B build-cpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_ENABLE_VULKAN=OFF
cmake --build build-cpu
ctest --test-dir build-cpu --output-on-failure
```

## Run tests

```powershell
$env:NEXUS_TEST_MODEL = "D:\models\stories260K.gguf"
$env:NEXUS_TEST_QUANT_DIR = "D:\models\quant"
$env:NEXUS_TEST_TINYLLAMA_DIR = "D:\models\tinyllama"
ctest --test-dir build --output-on-failure
```

- Vulkan build: **159/159 passed** on the validation machine, about 44 s.
- CPU-only build: 151 passed, 8 Vulkan/GPU tests skipped, about 16 s.
- Without real-model env vars, real-model integration tests skip. Do not count
  skips as passes.

`NEXUS_TEST_QUANT_DIR` must contain:

```text
stories15M.gguf            F32 reference
stories15M.Q8_0.gguf
stories15M.Q4_0.gguf
stories15M.Q4_1.gguf
stories15M.Q5_0.gguf
stories15M.Q5_1.gguf
stories15M.mixed.gguf      mixed quantized formats
```

`NEXUS_TEST_TINYLLAMA_DIR` must contain the TinyLlama-1.1B (Apache-2.0) test
derivatives:

```text
tinyllama-1.1b-chat-v1.0.Q4_0.output-q8.gguf
tinyllama-1.1b-chat-v1.0.Q5_0.output-q8.gguf
tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf
tinyllama-1.1b-chat-v1.0.Q5_K_M.gguf
tinyllama-1.1b-chat-v1.0.Q6_K.gguf
tinyllama-1.1b-chat-v1.0.F32.gguf
```

The Q4_0/Q5_0 files were derived by requantizing only `output.weight` to Q8_0
because the published files contained an unsupported Q6_K output tensor. K
variants were produced locally with `llama-quantize` from the Q4_0 file. The F32
file is used for full-GPU/hybrid validation. The reference engine used the same
derived files. NEXUS does not download models during tests and does not
redistribute them.

Run individual tests:

```powershell
.\build\tests\nexus_runtime_tests.exe --gtest_filter=CpuOpsTest.*
.\build\tests\nexus_runtime_tests.exe --gtest_filter=TinyLlamaGpuTest.*
```

## Run inference

```powershell
.\build\cli\nexus.exe models info D:\models\model.gguf
.\build\cli\nexus.exe generate D:\models\model.gguf `
  --prompt "Once upon a time" --max-new-tokens 32 --temperature 0 --threads 8 `
  --backend auto
.\build\cli\nexus.exe benchmark D:\models\model.gguf `
  --prompt "The quick brown fox jumps over the lazy dog. " `
  --max-new-tokens 64 --threads 8 --backend vulkan
```

Backend options:

- `--backend auto` (default): full GPU if the F32 model fits VRAM, otherwise
  hybrid, otherwise CPU.
- `--backend cpu`: CPU only.
- `--backend vulkan`: require Vulkan; fail if unavailable or VRAM is too small.
- `--gpu-layers N`: force a hybrid split (reduced if N does not fit).

GPU diagnostics:

```powershell
.\build\cli\nexus.exe gpu info
.\build\cli\nexus.exe gpu selftest
.\build\cli\nexus.exe gpu benchmark --size 512 --runs 5
```

## Shader regeneration

Precompiled SPIR-V and `engine/src/vulkan/shaders_spv.h` are committed, so
normal builds do not need `glslc`. To edit shaders:

```powershell
$env:PATH = "C:\msys64\mingw64\bin;$env:PATH"
powershell -ExecutionPolicy Bypass -File engine\shaders\build_shaders.ps1
```

Keep shader sources BOM-free. A UTF-8 BOM before `#version` causes glslc to
fail with a confusing built-in parse error.

## CMake options

| Option | Default | Meaning |
|---|---|---|
| `NEXUS_BUILD_TESTS` | `ON` | build GoogleTest suites |
| `NEXUS_BUILD_CLI` | `ON` | build `nexus.exe` |
| `NEXUS_WARNINGS_AS_ERRORS` | `ON` | `-Werror` / `/WX` for project code |
| `NEXUS_ENABLE_VULKAN` | `ON` | build Vulkan backend when headers + volk exist |
| `NEXUS_BUILD_HUB` | `OFF` | build the legacy Win32 NEXUS Hub GUI on Windows |

## Runtime DLLs

MinGW builds link dynamically to libstdc++/libgcc/winpthread. Run from a shell
where `C:\msys64\mingw64\bin` is on `PATH`, or copy the required DLLs next to
`nexus.exe`. `vulkan-1.dll` comes from the GPU driver and is not bundled.

Self-contained installer packaging is implemented in Phase 9:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1
```

Output: `dist\NEXUS-1.0.0-rc.9-Setup.exe`. See `docs/INSTALL.md`.

## Fuzzers and sanitizers (Clang/Linux)

```bash
cmake -S . -B build-fuzz -G Ninja \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DNEXUS_BUILD_FUZZERS=ON -DNEXUS_BUILD_TESTS=OFF \
  -DNEXUS_BUILD_CLI=OFF -DNEXUS_ENABLE_VULKAN=OFF
cmake --build build-fuzz
./build-fuzz/fuzz/nexus_fuzz_json -max_total_time=60 corpus-json
./build-fuzz/fuzz/nexus_fuzz_gguf -max_total_time=60 corpus-gguf
```

The harnesses link `-fsanitize=fuzzer,address,undefined` and are validated on
Linux. The default Windows mingw64 GCC toolchain has no sanitizer runtime;
Windows ASAN/UBSAN uses the MSYS2 Clang64 toolchain described below.

## Legacy Hub

> The Hub is legacy and not part of new development. It is OFF by default and is
> not shipped by the installer.

`build\hub\NEXUSHub.exe` is built only with `-DNEXUS_BUILD_HUB=ON` on Windows.
It links `nexus_hub_core` and `nexus_runtime` directly and does not need a local
server. Hub tests are registered in CTest (`HubSettingsTest.*`,
`HubModelStoreTest.*`) only when that option is enabled.

## Clean rebuild

```powershell
Remove-Item -Recurse -Force build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Troubleshooting

**CMake cannot find Ninja**
Install Ninja or place `ninja.exe` in `tools\`. `scripts\build.ps1` handles the
local tool path.

**CMake cannot find a compiler**
Ensure `g++.exe --version` works. For MSYS2:
`$env:PATH = "C:\msys64\mingw64\bin;$env:PATH"`.

**GoogleTest fetch fails**
Only the test build needs it. Clone manually:
```powershell
git clone --depth 1 --branch v1.15.2 https://github.com/google/googletest.git third_party/googletest
```
or configure with `-DNEXUS_BUILD_TESTS=OFF` for a runtime-only build.

**Vulkan headers/volk missing**
Clone `https://github.com/KhronosGroup/Vulkan-Headers` into
`third_party/vulkan-headers` and `https://github.com/zeux/volk` into
`third_party/volk`, or configure with `-DNEXUS_ENABLE_VULKAN=OFF`.

**glslc fails with "Unable to parse built-ins"**
The shader source likely has a UTF-8 BOM. Rewrite it without a BOM and rerun
`build_shaders.ps1`.

**GPU not used**
Check `nexus gpu info` and `nexus hardware`. `--backend vulkan` fails rather than
silently using CPU. Model size, context > 4096, or `head_dim > 128` can prevent
GPU placement.

**`nexus.exe` fails to start with a missing DLL**
Add `C:\msys64\mingw64\bin` to `PATH`.

## Sanitizers / leak tooling

Windows ASAN+UBSAN is supported with the MSYS2 Clang64 toolchain:

```powershell
$env:PATH = "C:\msys64\clang64\bin;C:\msys64\mingw64\bin;C:\msys64\usr\bin;$env:PATH"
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

Verified Phase 1 result: 213/213 runtime tests including Vulkan, Hub core 5/5,
Hub UI 9/9, CLI TUI 8/8; no ASAN/UBSAN report. Windows LeakSanitizer is
unsupported, so Linux ASAN/Valgrind remain the leak-detection evidence. This is
the LLVM MinGW-w64 Clang64 ABI, not MSVC/clang-cl; an MSVC-ABI run is still a
separate gap.
