# NEXUS 1.0.0-rc.4 Release Notes

> Development snapshot `1.1.0-dev` (branch `development`) adds paged Vulkan KV,
> VRAM budget cap, local API server, Hub dark theme/sidebar, multi-GPU planning,
> and sanitizer CI definitions. It is not a tagged release. See
> `docs/RELEASE_READINESS_REPORT.md` and `docs/CHANGELOG.md`.

Release date: 2026-12-01
Status: Release Candidate RC.4. Not official 1.0.0.

## RC.4 changes (from RC.3)

- **Fixed GPU top-p sampling.** When the extracted top-k probability mass did
  not reach `top_p`, RC.3 collapsed to one survivor. RC.4 keeps all ranked
  entries, matching CPU sampling, and adds a regression test.
- **Fixed Hub version labels.** Window and first-run titles now derive from the
  Runtime version instead of the hardcoded RC2 string.
- **Corrected test reporting.** Actual gtest counts replace CTest's
  skip-counted-as-pass totals.
- **Download user agent** updated to 1.0.0.
- Version bumped to `1.0.0-rc.4`.
- Independent RC.3 verification reports added:
  `docs/RC3_QUALITY_REPORT.md`, `docs/RC3_TEST_RESULTS.md`,
  `docs/RC3_SECURITY_REPORT.md`, `docs/RC3_PERFORMANCE_REPORT.md`,
  `docs/RELEASE_READINESS.md`.

RC.2 and RC.3 artifacts remain unchanged under `release/rc2/` and
`release/rc3/`.

## Phase 14 acceleration retained

- CPU and Vulkan batched prefill with sequential-output parity.
- Vulkan Flash Attention with online-softmax tiling and legacy fallback.
- Paged CPU KV cache with lazy allocation, free-list reuse, fragmentation and
  exception accounting. Vulkan KV remains flat and is not claimed as paged.
- GPU sampling for greedy, temperature, top-k, and top-p with CPU fallback.
- Full-GPU token path removes intermediate hidden-state round trips; GPU
  sampling reads back only the 8-byte token result.

## Measured improvements (controlled same-session RC.2 vs RC.4)

| Workload | RC.2 | RC.4 |
|---|---:|---:|
| TinyLlama Q4_K_M 64 tok, Vulkan | 116.21 tok/s | 135.61 tok/s |
| Mistral 7B Q4_K_M 64 tok, Vulkan | 23.67 tok/s | 24.07 tok/s |
| TinyLlama 338-token prefill, Vulkan | 125.23 tok/s | 200.63 tok/s |
| Mistral 7B 338-token prefill, Vulkan | 23.20 tok/s | 25.81 tok/s |
| TinyLlama 64 tok, CPU | 18.94 tok/s | 19.22 tok/s |
| Mistral 7B 64 tok, CPU | 3.11 tok/s | 3.18 tok/s |

GPU performance varies between sessions; see
`docs/RC3_PERFORMANCE_REPORT.md` for ranges and caveats.

## Validated environment

- AMD Ryzen 7 5700X, 8C/16T, AVX2/FMA
- AMD Radeon RX 9060 XT, Vulkan 1.4.359, 7.95 GiB device-local
- Windows 11 x64, MinGW-w64 GCC 15.2.0

## Not validated / not implemented

- NVIDIA and Intel GPUs; CUDA, HIP/ROCm and Intel GPU backends.
- ARM64 CPU.
- Multi-GPU / heterogeneous GPU execution.
- Vulkan paged KV (CPU KV paging only).
- GPU sampling with vocabulary > 32768, top-k outside 1-128, or an active
  repetition penalty (falls back to CPU).
- Unicode CLI model paths (ANSI argv).
- GPT-2 BPE/tiktoken tokenizers and Qwen2 graph/bias support.
- 3B/8B/14B models.
- ASAN/Valgrind, coverage-guided GGUF fuzzing, external security audit,
  code signing, long-duration thermal soak.

## Install

```text
dist\NEXUS-1.0.0-rc.4-Setup.exe
dist\NEXUS-1.0.0-rc.4-SDK.zip   (Runtime static library + headers)
dist\SHA256SUMS.txt
release\rc4\                     (preserved artifacts + SHA256SUMS)
```

Per-user installation, no administrator rights. Models/settings are preserved
on uninstall. Model files are not bundled.

## Release decision

Official 1.0.0 is withheld until the unvalidated vendor/back-end, tokenizer,
multi-GPU, memory-safety and product gaps are completed and verified on real
hardware.
