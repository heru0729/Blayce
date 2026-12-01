# NEXUS 1.0.0-rc.1 Quality Verification Report

Date: 2026-12-01
Verification target: NEXUS 1.0.0-rc.1 source and artifacts
Final artifact after fixes: NEXUS 1.0.0-rc.2
Decision: **RC.2 is required and has been produced.** Official 1.0.0 is still
withheld because NVIDIA/Intel/ARM/Multi-GPU and several tokenizer/optimization
items remain unvalidated.

## 1. Scope and method

No new features were added. The existing Runtime, Hub, CLI, tests and installer
were inspected; clean builds were made; tests and real models were run on the
available AMD machine. Failures were investigated before any change. The only
product code changes were fixes for two verified defects (Hub settings
propagation and a CLI version-definition inconsistency).

Environment:

- Windows 11 x64
- AMD Ryzen 7 5700X, 8C/16T, AVX2/FMA
- AMD Radeon RX 9060 XT, Vulkan 1.4.359, AMD proprietary driver 2.0.416,
  7.95 GiB device-local
- MinGW-w64 GCC 15.2.0, CMake 4.3.3, Ninja 1.12.1, Release builds
- No NVIDIA/Intel GPU, ARM64, CUDA, HIP/ROCm or Level Zero toolchain

## 2. Clean builds

| Build | Directory | Result | Warnings/errors |
|---|---|---|---|
| Vulkan RC.1 | `build-rc1-vulkan` | success | none |
| CPU-only RC.1 | `build-rc1-cpu` | success | none |
| Vulkan RC.2 | `build-rc2-vulkan` | success | none |
| CPU-only RC.2 | `build-rc2-cpu` | success | none |

RC.2 `nexus --version` reports `1.0.0-rc.2`.

## 3. Automated tests

Command environment:

```powershell
$env:NEXUS_TEST_MODEL = "D:\NEXUS\.cache\models\stories260K.gguf"
$env:NEXUS_TEST_QUANT_DIR = "D:\NEXUS\.cache\models\quant"
$env:NEXUS_TEST_TINYLLAMA_DIR = "D:\NEXUS\.cache\models\tinyllama"
```

| Build | Registered | Passed | Failed | Skipped | Time |
|---|---|---|---|---|---|
| RC.1 Vulkan | 159 | 159 | 0 | 0 | 36.2 s |
| RC.1 CPU-only | 159 | 151 | 0 | 8 | 17.3 s |
| RC.2 Vulkan | 159 | 159 | 0 | 0 | 37.7 s |
| RC.2 CPU-only | 159 | 151 | 0 | 8 | 17.8 s |

CPU-only skipped tests (all reason: **Vulkan device unavailable**):

- VulkanTest.EnumeratesDeviceWithoutClaimingGpuInference
- VulkanComputeTest.ReportsDeviceAndMemoryHonestly
- VulkanComputeTest.GpuMatmulMatchesCpuAndReusesBuffers
- VulkanComputeTest.RejectsInvalidArguments
- TinyLlamaGpuTest.FullGpuMatchesReferenceCompletion
- TinyLlamaGpuTest.HybridGpuMatchesReferenceCompletion
- TinyLlamaGpuTest.QuantizedFormatsUseDirectGpuStorage
- TinyLlamaGpuTest.AutomaticBackendUsesVulkanWhenAvailable

No test was deleted, disabled or skipped to improve results. The 8 skips are the
expected absence of a Vulkan device in the CPU-only build.

## 4. Vulkan validation on AMD RX 9060 XT

`vulkaninfo --summary`:

```text
GPU0: AMD Radeon RX 9060 XT
apiVersion 1.4.359
driverVersion 2.0.416
deviceType DISCRETE_GPU
driverName AMD proprietary driver
```

`nexus gpu info`:

- Vulkan compute available
- Device-local VRAM 7.95 GiB
- Compute queue yes
- Timestamp queries yes

`nexus gpu selftest`: PASS

| Shape | Max abs error vs CPU | GPU ms |
|---|---|---|
| 37x53x29 | 9.54e-07 | 0.025 |
| 64x48x96 | 3.81e-06 | 0.068 |
| 128x128x128 | 6.68e-06 | 0.118 |

`nexus gpu benchmark --size 512 --runs 5`:

- GPU ms min/mean: 0.721 / 0.824
- Throughput: 325.94 GFLOP/s
- Max abs error vs CPU: 3.8e-5

This is the reference matmul shader, not token generation.

## 5. CPU vs Vulkan generation parity

Same model, prompt `Once upon a time`, greedy, threads 8:

| Model | Context | Tokens | Result |
|---|---|---|---|
| TinyLlama-1.1B Q4_K_M | 512 | 32 | exact match |
| Mistral-7B Q4_K_M | 512 | 32 | exact match |

The RC.2 clean build repeated both comparisons with exact matches.

## 6. Quantization format matrix

CPU vs Vulkan, 20 greedy tokens. Q4_0/Q5_0/Q4_K/Q5_K/Q6_K use TinyLlama
(context 512); Q4_1/Q5_1/Q8_0 use stories15M (context 128 because that model's
metadata limit is 128).

| Format | Model | CPU/GPU match | GPU weights | GPU context |
|---|---|---|---|---|
| Q4_0 | TinyLlama | yes | 586.51 MiB | 22 MiB KV |
| Q4_1 | stories15M | yes | 9.07 MiB | 1.69 MiB KV |
| Q5_0 | TinyLlama | yes | 702.01 MiB | 22 MiB KV |
| Q5_1 | stories15M | yes | 10.88 MiB | 1.69 MiB KV |
| Q8_0 | stories15M | yes | 15.40 MiB | 1.69 MiB KV |
| Q4_K | TinyLlama | yes | 601.02 MiB | 22 MiB KV |
| Q5_K | TinyLlama | yes | 702.14 MiB | 22 MiB KV |
| Q6_K | TinyLlama | yes | 809.59 MiB | 22 MiB KV |
| mixed | stories15M | yes | 10.28 MiB | 1.69 MiB KV |

An initial Q4_1/Q5_1/Q8_0 attempt used context 512 and correctly failed with
`requested context 512 exceeds model context 128`. That was a verification
condition error, not a product bug; the re-run at context 128 passed.

## 7. Real models

### TinyLlama-1.1B Q4_K_M

- Vulkan full GPU, 22/22 layers, 601 MiB weights, 22 MiB GPU KV at context 512.
- CPU 64-token benchmark: 19.47 tok/s, peak 646.52 MiB.
- Vulkan 64-token benchmark: 114.91 tok/s, peak 750.25 MiB.
- 1024-token Vulkan generation at context 2048 completed at 113.50 tok/s.

### Mistral-7B-Instruct-v0.3 Q4_K_M

- Vulkan full GPU, 32/32 layers, 4.00 GiB weights, 1.00 GiB GPU KV at context
  4096; CPU 1.00 GiB KV.
- CPU 64-token benchmark: 3.10 tok/s, peak 5.02 GiB.
- Vulkan 64-token benchmark: 23.09 tok/s, peak 5.23 GiB.
- Repeated GPU runs observed 20.1–23.1 tok/s; CPU runs 3.1–3.5 tok/s.
  These variations are environment-dependent and are not presented as a fixed
  performance guarantee.
- 512-token Vulkan generation completed at 20.18 tok/s.
- CPU context 8192 and 16384 loaded/generated. GPU context is limited to 4096.

## 8. Hub verification

Isolated `NEXUS_HUB_DATA_DIR` was used.

### Settings

Saved models directory, download directory, threads 6 and context 512; the file
was written correctly.

**Defect found:** after Save, Chat still showed threads 0 / context 0 and used
the model's default context; values were applied only after a Hub restart.
**Fix:** `save_settings_from_fields()` now calls `update_settings_fields()` so
Chat threads/context/backend immediately reflect saved settings. Re-test showed
Chat 6 / 512 and a loaded model at context 512.

### Models

- Model list loaded 8 TinyLlama files; readiness details displayed.
- A temporary `delete-me.gguf` model was deleted through the Hub UI and the list
  became empty.
- Import/scan/delete core paths are covered by HubModelStoreTest; the GUI file
  dialog itself was not fully automated (see unverified).

### Conversation history

- Generation was cancelled after 107 tokens; `last-chat.txt` contained the load
  line, user prompt, partial model output and stats.
- Hub was restarted with the same data directory; the transcript was restored
  from `last-chat.txt` (verified by screenshot).

### Download

- Local HTTP server with Range support and throttling.
- Download paused at 2,686,976 bytes of a 20,971,520-byte file; `.part` existed.
- Resume completed the file; final SHA-256 matched
  `77f7afbc3abf2e41929b7109b870fbf30b5a823fd55a909acca8b61409507686`.
- No crash or corrupted file.

### Chat template

- Mistral template detection and system prompt produce the same 20-token chat
  completion as llama.cpp `/v1/chat/completions` (validated before this RC
  verification; formatter tests remain in the 159-test suite).
- TinyLlama's embedded template is not one of the recognized families, so Hub
  correctly shows `Custom (raw)` rather than guessing.

## 9. Installer

Tested with RC.1 and final RC.2 installers, per-user silent install.

| Check | Result |
|---|---|
| Fresh install | exit 0; Hub/CLI/DLLs/docs/LICENSE installed |
| Installed CLI version | `nexus 1.0.0-rc.2` |
| Upgrade install over existing | exit 0; CLI still 1.0.0-rc.2 |
| Offline verification | PASSED (runtime info/selftest/Hub/GPU report) |
| Uninstall | exit 0; application directory removed |
| Start Menu shortcut removal | verified |
| User settings preserved | yes |
| User model marker preserved | yes (`%LOCALAPPDATA%\NEXUS\models\...`) |
| User chat marker preserved | yes |

The uninstaller intentionally preserves `%LOCALAPPDATA%\NEXUS`.

## 10. Memory, VRAM and stability

- TinyLlama 64-token GPU peak: 750.25 MiB; CPU peak: 646.52 MiB.
- Mistral 7B 64-token GPU peak: 5.23 GiB; CPU peak: 5.02 GiB.
- Engine-reported GPU allocations: 4.00 GiB weights + 1.00 GiB KV for 7B;
  601 MiB + 22 MiB for TinyLlama at context 512.
- Two concurrent 7B Vulkan processes both completed on this AMD driver, but the
  second load took 6.9 s vs 2.4 s and its 1-token prefill took 2.9 s vs 0.2 s.
  This is driver-level VRAM oversubscription, not coordinated NEXUS sharing.
  An earlier concurrent case produced `VK_ERROR_OUT_OF_DEVICE_MEMORY`; behavior
  is driver/occupancy-dependent.
- No abnormal termination occurred during 512-token Mistral, 1024-token
  TinyLlama, repeated loads, or invalid context-limit tests.
- Invalid context requests fail with a typed error, not a crash.

## 11. Issues found and fixes

| ID | Severity | Issue | Fix / status |
|---|---|---|---|
| Q-01 | Medium | Hub Save Settings did not apply threads/context/backend to Chat until restart | Fixed in `hub/src/main.cpp`; re-verified 6/512 and context 512 |
| Q-02 | Low | CLI CMake version suffix stayed `-rc.1` while the Runtime header became `-rc.2` | Fixed `cli/CMakeLists.txt`; `nexus --version` now 1.0.0-rc.2 |
| Q-03 | Test only | Q4_1/Q5_1/Q8_0 initially run at context 512 against a 128-context model | Re-ran at 128; product behavior was correct |
| Q-04 | Known limitation | Concurrent 7B processes can oversubscribe/pressure VRAM; performance degrades and OOM can occur | Not fixed; documented. NEXUS has no cross-process VRAM coordinator |
| Q-05 | Known limitation | Performance varies with desktop load (Mistral GPU 20.1–23.1 tok/s) | Reported as range, not a fixed claim |
| Q-06 | Test limitation | Hub file-dialog Import was not automated end-to-end; core import is tested | Listed as unverified GUI interaction |

## 12. Unverified / not claimed

- NVIDIA GPU, CUDA, Tensor Core, FP8
- Intel GPU, Level Zero/oneAPI
- ARM64 NEON/SVE
- Multi-GPU / heterogeneous GPU
- GPT-2 BPE/tiktoken tokenizers, Qwen2 QKV-bias graph
- Real-model validation of ChatML/Llama 3/Gemma templates
- 3B/8B/14B models
- GPU context >4096
- Batched prefill, Flash Attention, Paged KV, GPU sampling
- ASAN/Valgrind, external security audit, code signing
- Full GUI automation of Import and every error dialog

## 13. RC.2 decision

**RC.2 is required and has been produced.**

Reasons:

1. Q-01 changed product code after the RC.1 artifact.
2. Q-02 showed the RC.1 build pipeline could produce a CLI version inconsistent
   with the Runtime header.
3. The final artifact therefore needed a clean rebuild, full regression and
   installer re-verification.

RC.2 results: Vulkan 159/159, CPU-only 159/0 failed/8 skipped, installer
fresh/upgrade/uninstall passed, user model/chat data preserved, offline
verification passed.

Official 1.0.0 is still not declared because the vendor/tokenizer/multi-GPU
items above remain unvalidated.
