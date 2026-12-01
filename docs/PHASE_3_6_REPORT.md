# Phase 3.6 Completion Report — K-Quant Inference

Date: 2026-12-01
Version: NEXUS 0.4.0
Scope: CPU Q4_K/Q5_K/Q6_K inference. Vulkan is Phase 4.

## 1. Result

Phase 3.6 is complete for the verified CPU path:

- Q4_K, Q5_K and Q6_K block decoders implemented from the GGML block layout.
- 256-element super-blocks with scale/min restoration.
- Scalar reference and AVX2/FMA direct quantized matmul.
- Direct 256-block matmul does not expand whole tensors to F32.
- Quantized embedding lookup supports K blocks.
- Transformer projections, FFN, LM head and token embedding accept K weights.
- Mixed F32/quantized and mixed K/legacy formats are accepted.
- Real TinyLlama-1.1B K models generate text matching llama.cpp on tested
  prompts.
- All 141 automated tests pass with real-model environment variables.

## 2. Implementation

New DTypes:

- `q4_k`: 256 elements / 144-byte block
- `q5_k`: 256 elements / 176-byte block
- `q6_k`: 256 elements / 210-byte block

Decoders:

- `quant_internal.hpp` carries `BlockQ4_K`, `BlockQ5_K`, `BlockQ6_K`,
  `get_scale_min_k4`, K dequantization and scale validation.
- Q4_K/Q5_K: 8 sub-blocks of 32, 6-bit packed scales/minima.
- Q6_K: 16 sub-blocks of 16, 8-bit signed scales and 6-bit quants.

Kernels:

- Scalar: block decode to a 256-float stack buffer + dot.
- AVX2/FMA: integer K unpack, 32/16-element sub-block AVX2 dots, time
  per-sub-block scale/min. No 256-float dequant scratch.
- Output rows are distributed across the thread pool.
- Non-finite scales/minima and non-finite results are rejected.

Integration:

- `ops::matmul_quantized` accepts block sizes 32 and 256.
- `ops::embedding_lookup` supports K blocks.
- `LlamaModel` weight loader accepts native-compute K types.
- Inference readiness and registry report Q4_K/Q5_K/Q6_K as direct-compute and
  inference-capable.
- Mixed format validation remains per tensor; norms must be F32.

## 3. Validation

Known synthetic block decoder tests:

- Q4_K: 8 sub-block scales and low/high nibbles.
- Q5_K: 5th-bit plane, scales and minima.
- Q6_K: 16 signed sub-block scales.

Direct matmul vs dequantized-F32 reference (max / mean absolute error, random
blocks, scalar error independent of AVX2 path):

| Format | Scalar max (mean) | AVX2 max (mean) |
|---|---|---|
| Q4_K | 4.89e-05 (1.25e-05) | 1.14e-05 (4.88e-06) |
| Q5_K | 1.56e-04 (2.77e-05) | 1.58e-05 (7.00e-06) |
| Q6_K | 1.45e-04 (6.86e-05) | 7.81e-05 (3.43e-05) |

Scalar vs AVX2 differences are at most about 1.8e-4 for random 256-element
blocks; the test threshold is 3e-4. Known-block decoder tests are exact.

Real model validation:

- TinyLlama-1.1B-Chat-v1.0 (Apache-2.0) derivatives:
  Q4_K_M, Q5_K_M, Q6_K, produced from the locally obtained Q4_0 file with
  llama-quantize. The reference engine used the same files.
- Raw completion `Once upon a time`, 20 tokens, greedy:
  - Q4_K_M: `, there was a young girl named Lily. Lily was a kind and gentle girl who loved` — exact
  - Q5_K_M: `, there was a young girl named Lily. Lily was a kind and gentle girl, always` — exact
  - Q6_K: `, there was a young girl named Lily. Lily was a kind and gentle girl who loved` — exact

## 4. Tests

Command:

```powershell
$env:NEXUS_TEST_MODEL = "D:\models\stories260K.gguf"
$env:NEXUS_TEST_QUANT_DIR = "D:\models\quant"
$env:NEXUS_TEST_TINYLLAMA_DIR = "D:\models\tinyllama"
ctest --test-dir build --output-on-failure
```

Result: **141/141 passed**, about 15.8 s. Prior 138 tests remain and pass.
Added: Q4_K/Q5_K/Q6_K decoder tests, K direct matmul cases, K invalid-scale
cases, TinyLlama K integration cases.

## 5. Performance

TinyLlama-1.1B, context 2048, prompt 38, greedy, threads 8, single measured
runs after K AVX2 optimization:

| Model | TTFT ms | Prompt tok/s | Gen tok/s | Weight MiB | Peak MiB | CPU |
|---|---|---|---|---|---|---|
| Q4_K_M | 1770 | 21.5 | 20.9 | 636.18 | 712.45 | 514% |
| Q5_K_M | 1870 | 20.3 | 20.4 | 745.11 | 813.61 | 528% |
| Q6_K | 1679 | 22.6 | 22.4 | 860.86 | 921.03 | 507% |

Before the K-specific AVX2 optimization, measured Q4_K_M/Q5_K_M/Q6_K generation
was approximately 13.5/12.2/5.4 tok/s. The optimized K6 path improved most.
These are 1.1B CPU measurements, not 7B or GPU claims. Timing is single-run and
varies with desktop load.

## 6. Known limitations

- Q2_K/Q3_K/Q8_K and IQ/TQ are still unsupported.
- K-quant performance is below Q4_0/Q8_0 direct kernels on the same model.
- No GPU/KV-cache GPU path.
- No 7B+ model validation yet.
- K models here are derived from a Q4_0 base, not the canonical high-bit source;
  they are used only for engine verification and are not redistributed.
- No ASAN/Valgrind.
