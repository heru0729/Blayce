# Phase 18 Report — NEXUS 1.0.0 Release Candidate

Date: 2026-12-01
Version: 1.0.0-rc.2 (historical)
Status: RELEASE CANDIDATE.

> Historical RC.2 report. Phase 14 acceleration was completed in RC.3; see
> `docs/PHASE_14_REPORT.md` and `docs/RC3_TEST_RESULTS.md`.

## Product

NEXUS Hub:
- Chat, Models, Hardware, Benchmarks, Settings
- System Prompt / Chat Template selector
- Model Manager, direct-URL downloads, SHA-256
- Hardware/backend status (CPU, Vulkan, unavailable CUDA/HIP/Intel)
- Persistent settings, conversations, benchmark history

NEXUS Runtime:
- Independent static library and C++ API
- CPU backend (scalar/AVX2/FMA)
- Vulkan backend with packed quantized GEMV
- Full GPU / hybrid / CPU selection
- F32 and Q8_0/Q4_0/Q4_1/Q5_0/Q5_1/Q4_K/Q5_K/Q6_K inference
- GGUF loader, SentencePiece tokenizer, KV cache, sampling, streaming
- Benchmark API and backend registry

CLI:
- `info`, `hardware`, `backend list`, `backend test`, `models list/import/info/
  verify`, `generate`, `benchmark`, `config`, `gpu info/selftest/benchmark`,
  `version`, `help`

## Release artifact

```text
dist\NEXUS-1.0.0-rc.2-Setup.exe
dist\NEXUS-1.0.0-rc.2-SDK.zip
dist\SHA256SUMS.txt
```

Per-user NSIS installer; Start Menu/optional Desktop shortcuts; uninstaller;
first-run guidance; offline verification script; LICENSE and LICENSES.md.

## Validation

- 159/159 tests on Vulkan build.
- 151 passed / 8 skipped on CPU-only build.
- TinyLlama 1.1B and Mistral 7B real-model inference.
- Vulkan quantized formats validated against CPU/reference.
- Hub load/generation/cancel/benchmark/download/settings/template flows.
- Installer silent install/uninstall and offline verification.

## What blocks official 1.0.0

- NVIDIA GPU / CUDA backend not built or validated.
- Intel GPU / Level Zero/oneAPI backend not built or validated.
- ARM64 CPU not built or validated.
- Multi-GPU not implemented/validated.
- GPT-2 BPE/tiktoken tokenizers and Qwen2 graph not implemented.
- Batched prefill / Flash Attention / Paged KV not implemented.
  Post-RC.4 update: all three are implemented and tested, including paged KV
  trimming and VRAM/RAM budgets.
- 3B/8B/14B models not validated.
- No external security audit, ASAN/Valgrind, or long-duration soak.

## Decision

Ship as **1.0.0-rc.2** for AMD CPU/GPU testing. Do not label it official 1.0.0
until the blocked items above are implemented and validated on real hardware.
