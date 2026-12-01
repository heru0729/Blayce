# NEXUS 1.0.0-rc.2 Release Notes

Release date: 2026-12-01
Status: Release Candidate RC.2. Not official 1.0.0.

## RC.2 changes

RC.1 quality verification found and fixed:

- Hub Save Settings did not apply threads/context/backend to Chat until restart.
- CLI CMake version definition still said rc.1 while the Runtime header was rc.2.

RC.2 is the rebuilt artifact with both fixes. See `docs/RC1_QUALITY_REPORT.md`.

## Highlights

- **Direct Vulkan quantized inference**: Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/
  Q6_K packed GGUF weights are decoded on the GPU without F32 expansion.
- **TinyLlama Q4_K_M GPU**: 601 MiB weights, 113.8 tok/s, exact reference.
- **Mistral-7B-Instruct-v0.3 Q4_K_M**: CPU 3.59 tok/s, full GPU 24.37 tok/s at
  context 4096; 32-token raw completion matched llama.cpp exactly.
- **Hub**: System Prompt and Chat Template selector; Mistral formatting matched
  llama.cpp.
- **Backend registry/CLI**: `info`, `backend list`, `backend test`, `config`,
  `models import`; unavailable CUDA/HIP/Intel are reported honestly.
- **MIT license** for NEXUS original code.
- 159/159 Vulkan tests; 151 passed / 8 skipped on CPU-only.

## Validated environment

- AMD Ryzen 7 5700X, 8C/16T, AVX2/FMA
- AMD Radeon RX 9060 XT, Vulkan 1.4.359, 7.95 GiB device-local
- Windows 11 x64, MinGW-w64 GCC 15.2.0

## Not validated / not implemented

- NVIDIA and Intel GPUs; CUDA, HIP/ROCm and Intel GPU backends.
- ARM64 CPU.
- Multi-GPU / heterogeneous GPU execution.
- GPT-2 BPE/tiktoken tokenizers and Qwen2 graph/bias support.
- Batched prefill, Flash Attention, Paged KV, GPU sampling.
- 3B/8B/14B models; GPU context >4096.
- External security audit, code signing, ASAN/Valgrind, thermal soak.

## Performance (measured, one run unless stated)

| Case | Backend | Generation |
|---|---|---|
| TinyLlama Q4_K_M | CPU AVX2 | 20.6 tok/s |
| TinyLlama Q4_K_M | Vulkan F32 path | 55.3 tok/s |
| TinyLlama Q4_K_M | Vulkan direct quantized | 113.8 tok/s |
| TinyLlama Q4_0 | Vulkan direct quantized | 175.8 tok/s |
| Mistral 7B Q4_K_M | CPU AVX2 | 3.59 tok/s |
| Mistral 7B Q4_K_M | Vulkan direct quantized | 24.37 tok/s |

See `docs/BENCHMARK_REPORT.md` for conditions and caveats.

## Install

```text
dist\NEXUS-1.0.0-rc.2-Setup.exe
dist\NEXUS-1.0.0-rc.2-SDK.zip   (Runtime static library + headers)
dist\SHA256SUMS.txt
```

Per-user installation, no administrator rights. Models/settings are preserved
on uninstall. Model files are not bundled.

## Release decision

Official 1.0.0 is withheld until the unvalidated vendor/back-end, tokenizer,
multi-GPU and optimization gaps are completed and verified on real hardware.
