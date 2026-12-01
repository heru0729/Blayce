# NEXUS 1.0.0 Final Quality Report

Date: 2026-12-01
Version: 1.0.0-rc.2
Decision: **Release Candidate, not official 1.0.0.**

## Final completion matrix

| # | Requirement | Status | Evidence |
|---|---|---|---|
| 1 | Runtime works independently | PASS | `nexus_runtime` static library, CPU-only build |
| 2 | Hub uses Runtime | PASS | Win32 app links `nexus_runtime`, no server |
| 3 | CPU-only inference | PASS | 159 tests, 8 GPU skips; real models |
| 4 | AMD GPU | PASS | RX 9060 XT Vulkan full/hybrid, 7B |
| 5 | NVIDIA GPU | NOT VALIDATED | no NVIDIA device/toolchain |
| 6 | Intel GPU | NOT VALIDATED | no Intel device/toolchain |
| 7 | No-GPU operation | PASS | CPU-only build and tests |
| 8 | CPU/GPU hybrid | PASS | TinyLlama/F32 and quantized paths |
| 9 | Multi-GPU | NOT IMPLEMENTED | one GPU only; no fake claim |
| 10 | Quantized GGUF inference | PASS | CPU 8 formats; Vulkan 8 formats |
| 11 | Multiple tokenizers | PARTIAL | SentencePiece validated; GPT-2 BPE missing |
| 12 | Multiple chat templates | PARTIAL | 4 formatters; Mistral real-model validated |
| 13 | Automatic backend | PASS | VRAM/model-based full/hybrid/CPU, reason exposed |
| 14 | Manual backend | PASS | CPU/Vulkan selectable; unavailable rejected |
| 15 | Model management | PASS | list/inspect/import/delete/download |
| 16 | Benchmark | PASS | Runtime API, Hub center, persisted history |
| 17 | Settings/history | PASS | atomic INI, chats, benchmark TSV |
| 18 | Security | PARTIAL | parser/URL/clamp/SHA-256; no audit/ASAN |
| 19 | Licenses | PASS | MIT for NEXUS; third-party/model docs |
| 20 | Installer | PASS | NSIS per-user install/uninstall tested |
| 21 | Offline inference | PASS | no network needed; offline verify script |
| 22 | Tests | PASS | 159/159 Vulkan; 151/8 CPU-only |
| 23 | Documentation | PASS | reports, limitations, support matrix, RC notes |

Because items 5, 6, 9, 11 and parts of 12/14/18 are unmet, NEXUS is released as
**1.0.0-rc.2**, not official 1.0.0.

## Validated hardware

- CPU: AMD Ryzen 7 5700X, AVX2/FMA, 8C/16T.
- GPU: AMD Radeon RX 9060 XT, Vulkan 1.4.359, 7.95 GiB device-local.
- OS: Windows 11 x64; MinGW-w64 GCC 15.2.0; Release build.

Not validated: Intel/AMD/ARM CPUs other than the above, NVIDIA/Intel GPUs,
multi-GPU, ROCm/HIP, CUDA, Level Zero, ARM NEON/SVE.

## Tests

- Vulkan build: **159/159 passed** with real models.
- CPU-only build: 159 tests, 0 failed, 8 Vulkan/GPU skipped
  (151 passed / 8 skipped).
- Real models: TinyLlama-1.1B F32/Q4_0/Q5_0/Q4_K_M/Q5_K_M/Q6_K,
  Mistral-7B-Instruct-v0.3 Q4_K_M.
- 7B GPU 256-token run, CPU 16K context, Hub chat/benchmark/download/settings.
- Installer install/uninstall and offline verification.

## Security/license

- NEXUS code: MIT (`LICENSE`).
- Third-party/model terms: `docs/LICENSES.md`.
- Download URL restricted to HTTP/HTTPS; filename sanitization; `.part`
  rename; optional SHA-256.
- Settings clamps; explicit backend failures.
- No external audit, code signing, ASAN/Valgrind, or fuzzing framework.

## Installer

```text
dist\NEXUS-1.0.0-rc.2-Setup.exe
dist\NEXUS-1.0.0-rc.2-SDK.zip   (Runtime static library + public headers)
dist\SHA256SUMS.txt
```

## RC.1 verification outcome

The RC.1 quality pass found two product-pipeline issues:

1. Hub settings Save did not propagate threads/context/backend to Chat until a
   restart. Fixed in `hub/src/main.cpp` and re-verified.
2. The CLI CMake definition still used `-rc.1` after the Runtime moved to
   `-rc.2`. Fixed in `cli/CMakeLists.txt`; `nexus --version` now reports
   1.0.0-rc.2.

RC.2 was therefore required. RC.2 passes 159/159 Vulkan tests, 151/8 CPU-only,
real-model parity, Hub workflows and installer fresh/upgrade/uninstall tests.
See `docs/RC1_QUALITY_REPORT.md` and `docs/RC1_TEST_RESULTS.md`.

## Release decision

This is a Release Candidate. It is suitable for testing on the documented AMD
CPU/GPU configuration. It must not be presented as validated NVIDIA, Intel,
ARM or Multi-GPU software until those validations are performed.
