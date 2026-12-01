# NEXUS 1.0.0-rc.3 Release Notes

Release date: 2026-12-01
Status: Release Candidate RC.3. Not official 1.0.0.

## RC.3 changes

Phase 14 inference acceleration on the validated AMD CPU/Vulkan scope:

- CPU and Vulkan batched prefill with sequential-output parity.
- Vulkan Flash Attention (online-softmax tiling) with legacy fallback.
- Paged CPU KV cache: lazy page allocation, free-list reuse, fragmentation and
  exception-safety accounting. Vulkan KV remains flat and is not claimed as
  paged.
- GPU sampling for greedy, temperature, top-k, and top-p, with CPU fallback for
  unsupported parameter combinations.
- Full-GPU token path removes intermediate hidden-state round trips; GPU
  sampling reads back only the 8-byte token result.
- `--prefill-batch`, `--kv-page-size`, and transfer/KV statistics in the CLI.

RC.2 Setup and SDK remain unchanged in `release/rc2/`; their SHA-256 values
still match the RC.2 record.

## Measured improvements (AMD Ryzen 7 5700X + Radeon RX 9060 XT)

| Workload | RC.2 | RC.3 |
|---|---:|---:|
| TinyLlama Q4_K_M 64 tok, Vulkan | 115.17 tok/s | 128.49 tok/s |
| Mistral 7B Q4_K_M 64 tok, Vulkan | 19.95 tok/s | 20.52 tok/s |
| TinyLlama 338-token prefill, Vulkan | 118.33 tok/s | 201.53 tok/s |
| Mistral 7B 338-token prefill, Vulkan | 20.14 tok/s | 25.69 tok/s |
| TinyLlama 64 tok, CPU | 20.91 tok/s | 21.04 tok/s |
| Mistral 7B 64 tok, CPU | 3.55 tok/s | 3.44 tok/s |

GPU sampling reduced TinyLlama GPU→host traffic from 7.81 MiB to 512 B per
64-token run and measured 128.6 tok/s versus 114.5 tok/s for the CPU-sampling
fallback. Full details: `docs/PHASE_14_REPORT.md` and
`docs/RC3_TEST_RESULTS.md`.

## Highlights

- **Direct Vulkan quantized inference**: Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/
  Q6_K packed GGUF weights are decoded on the GPU without F32 expansion.
- **TinyLlama Q4_K_M GPU**: 601 MiB weights, 128.49 tok/s, exact greedy output.
- **Mistral-7B-Instruct-v0.3 Q4_K_M**: full GPU 20.52 tok/s at context 4096;
  338-token prefill 25.69 tok/s.
- **Hub**: System Prompt and Chat Template selector; Mistral formatting matched
  llama.cpp.
- **Backend registry/CLI**: `info`, `backend list`, `backend test`, `config`,
  `models import`; unavailable CUDA/HIP/Intel are reported honestly.
- **MIT license** for NEXUS original code.
- 174/174 Vulkan tests; 172/172 CPU-only tests in clean RC.3 builds.

## Validated environment

- AMD Ryzen 7 5700X, 8C/16T, AVX2/FMA
- AMD Radeon RX 9060 XT, Vulkan 1.4.359, 7.95 GiB device-local
- Windows 11 x64, MinGW-w64 GCC 15.2.0

## Not validated / not implemented

- NVIDIA and Intel GPUs; CUDA, HIP/ROCm and Intel GPU backends.
- ARM64 CPU.
- Multi-GPU / heterogeneous GPU execution.
- Vulkan paged KV (CPU KV paging only).
- GPU sampling with vocabulary > 32768, top-k outside 1–128, or repetition
  penalty (falls back to CPU sampling).
- GPT-2 BPE/tiktoken tokenizers and Qwen2 graph/bias support.
- 3B/8B/14B models.
- External security audit, code signing, ASAN/Valgrind, thermal soak.

## Install

```text
dist\NEXUS-1.0.0-rc.3-Setup.exe
dist\NEXUS-1.0.0-rc.3-SDK.zip   (Runtime static library + headers)
dist\SHA256SUMS.txt
```

Per-user installation, no administrator rights. Models/settings are preserved
on uninstall. Model files are not bundled.

## Release decision

Official 1.0.0 is withheld until the unvalidated vendor/back-end, tokenizer,
multi-GPU and optimization gaps are completed and verified on real hardware.
