# NEXUS 0.5.0 Release Notes

Release date: 2026-12-01

## Highlights

- **NEXUS Hub**: native Win32 GUI linking Runtime directly, with Chat, Models,
  Hardware, Benchmarks and Settings tabs.
- **Full Vulkan GPU and hybrid inference**: F32 weights, device-local KV cache,
  GQA attention, RoPE, RMSNorm, GEMV and SwiGLU on the GPU. Quantized GGUF
  tensors are expanded to F32 during upload.
- **Automatic backend selection**: full GPU if the model fits usable VRAM,
  otherwise hybrid, otherwise CPU. CPU remains fully functional without Vulkan.
- **Model manager**: inspect/import/delete local GGUF files, readiness reasons,
  and direct-URL download with pause/resume, cancel and optional SHA-256.
- **Benchmark Center**: Runtime benchmark API, per-run/mean measured results,
  persistent history in `benchmarks.tsv`.
- **Persistence**: atomic settings, last conversation and timestamped chat
  saves.
- **Installer**: per-user NSIS installer/uninstaller with Start Menu/Desktop
  shortcuts, first-run guidance and offline verification.

## Verified models

- TinyLlama-1.1B-Chat-v1.0 (Apache-2.0): F32, Q4_0, Q5_0, Q4_K_M, Q5_K_M,
  Q6_K. F32 and Q4_K_M full-GPU completions matched llama.cpp on the tested
  prompt; 4-layer hybrid matched as well.
- stories260K / stories15M F32 and legacy quantized test models.

Model files are not bundled or redistributed.

## Measured performance

TinyLlama-1.1B Q4_K_M, context 2048, 64 tokens, 8 threads:

| Backend | Generation tok/s |
|---|---|
| CPU AVX2 | 20.6 |
| Vulkan full GPU | 55.3 |
| Vulkan hybrid 8/22 | 23.5 |
| Vulkan hybrid 16/22 | 32.2 |

Hub Benchmark Center, 3 runs: 55.64 tok/s mean, 56.06 tok/s max.
GPU reference matmul: 313 GFLOP/s at 512³.

See `docs/BENCHMARK_REPORT.md` for conditions and caveats.

## Tests

- Vulkan build: **155/155 passed**
- CPU-only build: 155 tests, 0 failed, 8 Vulkan/GPU tests skipped
- Hub settings/model tests and installer install/uninstall/offline verification

## Install

```text
dist\NEXUS-0.5.0-Setup.exe
SHA-256: 90289988377d3ee2220263fb9ddbad67eefa9d14f303bc090f4067d6dc848fcc
```

The installer is per-user and does not require administrator rights. Models and
settings are preserved on uninstall.

## Known limitations

- No chat template/system-prompt UI; raw completion.
- No GPU quantized storage/kernels; GPU weights are F32.
- GPU context limit 4096, `head_dim <= 128`.
- No batched prefill, GPU sampling or multi-GPU.
- No 7B+ real-model validation.
- Direct-URL downloads only; pause/resume requires server Range support.
- No theme switcher, localization or auto-update.

See `docs/LIMITATIONS.md` for the complete list.
