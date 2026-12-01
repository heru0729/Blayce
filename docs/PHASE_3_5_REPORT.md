# Phase 3.5 Completion Report — Quantized Inference

Date: 2026-12-01
Version: NEXUS 0.3.0
Scope: NEXUS Runtime, CPU only. Vulkan/GPU and Hub UI remain out of scope.

## 1. Result

Phase 3.5 is complete for the verified CPU path:

- F32 inference from Phase 3 is preserved.
- Direct quantized-weight inference is implemented without full F32 expansion
  for Q8_0, Q4_0, Q4_1, Q5_0 and Q5_1.
- Real GGUF quantized models generate text.
- F32 norms + quantized projections and mixed formats in one model work.
- Token embedding and LM head may be quantized; embedding lookup decodes only
  the selected row.
- Direct quantized matmul accuracy, scalar vs AVX2, invalid blocks and memory
  behavior are tested.
- Benchmarks compare F32 and quantized models under identical prompt/context/
  token/thread settings.

Not implemented: K-quants, IQ/TQ, F16/BF16/Q8_1 inference, GPU, Hub.

## 2. Formats and capability separation

| Format | Inspect | Dequantize to F32 | Direct quantized matmul | Full inference |
|---|---|---|---|---|
| F32 | yes | copy | F32 kernels | yes |
| Q8_0 | yes | yes | yes (int8 AVX2) | yes |
| Q4_0 | yes | yes | yes (nibble AVX2) | yes |
| Q4_1 | yes | yes | yes (nibble + min) | yes |
| Q5_0 | yes | yes | yes (5th-bit AVX2) | yes |
| Q5_1 | yes | yes | yes (5-bit + min) | yes |
| Q8_1 | yes | yes | no | no |
| F16/BF16 | yes | yes | no | no |
| Q2_K–Q6_K, IQ/TQ | inspect only | no | no | no |

`GgufModel::inference_status()` and `Engine::load()` enforce these distinctions.
Normalization tensors must be F32.

## 3. Implemented quantized compute

### Direct kernels

- Q8_0: block scale + int8 quants → float conversion → AVX2/FMA dot.
- Q4_0/Q4_1: nibble unpack with SSE/AVX2, int8→float, AVX2/FMA dot; Q4_1 adds
  `m * sum(x)`.
- Q5_0/Q5_1: nibble + 5th-bit mask decoded with an AVX2 bit-expansion table,
  int8→float, AVX2/FMA dot; Q5_1 adds the minimum term.
- Scalar reference: block decode into a 32-float stack buffer + scalar dot.
- Runtime dispatch chooses scalar or AVX2 based on CPU features.
- Output elements are split across the thread pool.
- No full-tensor or per-matmul F32 weight copy.

### Transformer integration

- All matmul weights dispatch by tensor dtype:
  `attn_q`, `attn_k`, `attn_v`, `attn_output`, `ffn_gate`, `ffn_up`,
  `ffn_down`, `output.weight`.
- Token embedding supports F32 or supported quantized storage; only one row is
  dequantized per token.
- RMSNorm tensors are required to be F32.
- Mixed models (different formats per tensor) are loaded and executed.
- F32 path uses the existing `cpu::matmul`, unchanged.

### Invalid data

- Non-finite half scales or minimums fail with `Error(malformed_file)`.
- Matmul output is checked for finiteness.
- Unsupported quantized dtypes and shape mismatches fail explicitly.
- Unrelated unexpected tensors and bias tensors are rejected.
- Q8_1 decodes for inspection/conversion but is rejected for inference.

## 4. Implementation files

New:

- `engine/src/tensor/quant_internal.hpp` — shared BLOCK structs/decoders,
  scale validation, direct-compute capability check
- `engine/src/backend/cpu/kernels_quant.hpp`
- `engine/src/backend/cpu/kernels_quant_scalar.cpp`
- `engine/src/backend/cpu/kernels_quant_avx2.cpp`
- `tests/test_quant_matmul.cpp`
- `tests/test_quantized_inference.cpp`
- `tests/test_tinyllama.cpp`
- `docs/PHASE_3_5_REPORT.md`

Changed:

- `engine/include/nexus/runtime/ops.h` — `matmul_quantized`,
  `embedding_lookup`
- `engine/src/backend/cpu/ops.cpp` — validation, dispatcher, threading
- `engine/src/tensor/quant.cpp` — shared decoder refactor
- `engine/src/transformer/llama_model.{hpp,cpp}` — mixed F32/quantized weights,
  embedding lookup, per-weight dispatch
- `engine/src/gguf/registry.cpp` — direct-compute capability flags
- `engine/src/gguf/gguf_model.cpp` — model-level inference readiness for mixed
  F32/quantized graphs
- `engine/src/tokenizer/sentencepiece_tokenizer.cpp` — ignore harmless extra
  `merges` metadata for SPM
- CMake source/test lists
- CLI readiness wording/help
- README, ARCHITECTURE, ROADMAP, LIMITATIONS, SUPPORT_MATRIX, BUILD, LICENSES
- version 0.3.0

## 5. Models used

All model files are kept in the local development cache and are not committed.

| Model | Source | License | Size |
|---|---|---|---|
| stories15M F32 | HF `ggml-org/models` (CI models, now models-moved) | no explicit weight license found | 98,357,920 B |
| stories15M Q8_0/Q4_0/Q4_1/Q5_0/Q5_1 | derived from the F32 file with `llama-quantize` | same source caveat | 14.5–26.7 MB |
| stories15M mixed | derived with per-tensor quant overrides | same source caveat | 21.3 MB |
| stories260K F32 | HF `ggml-org/models` | same caveat | 1,185,376 B |
| TinyLlama-1.1B-Chat Q4_0/Q5_0 (output Q8_0) | `TheBloke/TinyLlama-1.1B-Chat-v1.0-GGUF` | Apache-2.0 | 653.6/782.9 MB derived files |
| llama.cpp b12859 | reference binary only | MIT | not linked/shipped |

The stories models come from a llama.cpp CI repository explicitly marked "do
not use in production" and have no clear model-card license. They are used only
locally for validation and are not redistributed. TinyLlama is Apache-2.0 and is
also not redistributed by NEXUS.

## 6. Tests

Command with real models:

```powershell
$env:NEXUS_TEST_MODEL = "D:\models\stories260K.gguf"
$env:NEXUS_TEST_QUANT_DIR = "D:\models\quant"
ctest --test-dir build --output-on-failure
```

Result: **138/138 passed**, about 11.0 seconds, including TinyLlama-1.1B
Q4_0/Q5_0. Without the real-model environment variables, 133 pass and 5 skip.

New/expanded tests:

- Direct quantized matmul vs dequantized-F32 reference for every format and
  M=1/3
- Scalar vs AVX2 numerical comparison
- Quantized embedding lookup
- Llama SPM tokenizer with a harmless extra merges array (TinyLlama)
- Invalid scales for all five formats
- Unsupported dtype/shape/error paths
- Real F32/Q8_0/Q4_0/Q4_1/Q5_0/Q5_1/mixed model generation
- Two-prompt greedy comparison and determinism
- Top-1/top-5 logprob comparison
- F32-vs-quantized first-token logits
- Weight-byte check preventing silent full-F32 expansion
- TinyLlama-1.1B (Apache-2.0) real model, Q4_0 and Q5_0
- All prior 130 regression tests

### Direct matmul numeric results

Synthetic block tests, direct quantized matmul vs double-precision reference on
dequantized weights (max absolute error):

| Format | Scalar max (mean) | AVX2 max (mean) | Scalar vs AVX2 |
|---|---|---|---|
| Q8_0 | 3.02e-06 (9.16e-07) | 1.08e-06 (3.78e-07) | 2.86e-06 |
| Q4_0 | 1.02e-07 (4.73e-08) | 9.19e-08 (4.06e-08) | 1.79e-07 |
| Q4_1 | 2.54e-07 (8.00e-08) | 1.61e-07 (3.84e-08) | 2.38e-07 |
| Q5_0 | 3.97e-07 (8.67e-08) | 1.58e-07 (6.10e-08) | 3.58e-07 |
| Q5_1 | 5.33e-07 (2.42e-07) | 7.77e-07 (2.01e-07) | 9.54e-07 |

All values are well below the 2e-4 test threshold.

### Real-model greedy and logprob agreement

Reference: llama.cpp b12859, temperature 0, 1 thread, same model/prompt/BOS.

| Format | "Once upon a time" greedy | "Hello" greedy | Top-5 logprob max error |
|---|---|---|---|
| Q8_0 | exact | exact | 0.0490 |
| Q4_0 | exact | exact | 0.1236 |
| Q4_1 | exact | exact | 0.0920 |
| Q5_0 | exact | differs at first token | 0.0831 |
| Q5_1 | common prefix 71/80 chars | exact | 0.1060 |
| mixed | exact | common prefix 44/75 chars | 0.0258 |

The differences are consistent with NEXUS using F32 activations while
llama.cpp quantizes activations in its quantized dot kernels. They are not
hidden. Top-1 token agreement for the first "Once upon a time" token was exact
for all formats, and F32 vs quantized first-token logits were measured:

| Format | F32-vs-quant max logit diff | mean abs diff |
|---|---|---|
| Q8_0 | 0.196 | 0.071 |
| Q4_0 | 2.963 | 0.548 |
| Q4_1 | 2.449 | 0.161 |
| Q5_0 | 1.134 | 0.326 |
| Q5_1 | 1.120 | 0.096 |
| mixed | 2.377 | 0.236 |

## 7. Benchmarks

Environment: Windows 11, Ryzen 7 5700X (8C/16T), 32 GB, no GPU use. Release
build, GCC 15.2.0. Conditions: stories15M, context 128, prompt 38 tokens,
generated 64 tokens, greedy, threads=8, 3 runs; values are medians. TTFT includes
tokenization + prefill + first sample. Generation tok/s = (generated-1)/decode.
Model load time is mmap + validation, not full page-in.

| Model | Load ms | TTFT ms | Prompt tok/s | Gen tok/s | Weight MiB | Peak working set MiB | CPU (1 core=100%) |
|---|---|---|---|---|---|---|---|
| F32 | 11.55 | 144.0 | 264 | 297 | 93.11 | 77.12 | ~100% |
| Q8_0 | 11.57 | 91.9 | 415 | 400 | 24.74 | 34.54 | 271–298% |
| Q4_0 | 11.01 | 86.3 | 442 | 412 | 13.11 | 27.23 | 256–341% |
| Q4_1 | 13.90 | 96.7 | 394 | 361 | 14.56 | 28.24 | 256–322% |
| Q5_0 | 10.68 | 93.8 | 406 | 374 | 16.01 | 29.11 | 324–390% |
| Q5_1 | 10.56 | 99.3 | 384 | 353 | 17.47 | 29.91 | 310–354% |
| mixed | 10.55 | 98.5 | 387 | 359 | 19.62 | 29.48 | 269–360% |

All KV caches were 1.69 MiB for this model/context. Measured peak process
working set equaled the after-generation value in these single-run peak
measurements.

Single-thread note: quantized matmul is parallelized over output rows; F32 M=1
matmul is effectively one-core. With threads=1, Q8_0 was about 1.2× F32
generation speed, Q4_0 similar, and Q5_1 slower; Q5 kernels remain the weakest.
The threads=8 results above show the practical configuration on the target CPU.

These are measurements of a 15M model, not predictions for 7B models. Timing on
a desktop varied noticeably; medians and conditions are recorded above.

### TinyLlama-1.1B practical-model check

Source/license:

- `TheBloke/TinyLlama-1.1B-Chat-v1.0-GGUF`
- base model `TinyLlama/TinyLlama-1.1B-Chat-v1.0`
- license Apache-2.0
- files are not redistributed

The published Q4_0/Q5_0 files contain a Q6_K `output.weight`, which NEXUS does
not decode. Those files were rejected as unsupported. For validation, only
`output.weight` was requantized to Q8_0 with the external llama.cpp quantizer,
producing `*.output-q8.gguf`. NEXUS loaded the mixed F32-norm/Q4_0 or Q5_0 +
Q8_0-output graph. The reference engine used the same derived files.

Raw completion comparison (`Once upon a time`, 20 tokens, greedy, threads 1):

| Model | Reference raw completion | NEXUS |
|---|---|---|
| TinyLlama Q4_0.output-q8 | `, there was a young girl named Lily. Lily was a kind and gentle girl who loved` | exact |
| TinyLlama Q5_0.output-q8 | `, there was a young girl named Lily. She lived in a small village, surrounded by fields` | exact |

Benchmark conditions: context 2048, prompt 38 tokens, max_new 64, greedy,
threads 8. Both models reached EOS after 45 generated tokens. Three runs;
values are medians.

| Model | Load ms | TTFT ms | Prompt tok/s | Gen tok/s | KV MiB | Weight MiB | Peak MiB | CPU |
|---|---|---|---|---|---|---|---|---|
| TinyLlama Q4_0.output-q8 | 28.1 | 1948 | 19.5 | 19.9 | 88.0 | 621.66 | 698.0 | 470–513% |
| TinyLlama Q5_0.output-q8 | 26.1 | 2367 | 16.1 | 16.5 | 88.0 | 744.98 | 813.5 | 498–521% |

This is a real 1.1B quantized model generating coherent text locally. The speed
is low because prefill/decode are token-by-token and attention/softmax remain
scalar. No GPU was used. It is not a 7B performance claim.

## 8. Memory behavior

- Quantized weights remain mmap-backed; `weight_bytes` equals block storage.
- Test assertions require quantized weight bytes < F32 baseline.
- Working set dropped from 77.12 MiB (F32) to 27.23 MiB (Q4_0) and 34.54 MiB
  (Q8_0) in the benchmark.
- KV cache remains F32 and context-sized (1.69 MiB here).
- No full F32 dequantization buffer is allocated at load or during matmul.
- Temporary storage is limited to block scratch/registers and the fixed
  workspace.
- No VRAM is used.

## 9. Unimplemented / limitations

- Q2_K/Q3_K/Q4_K/Q5_K/Q6_K/Q8_K and IQ/TQ inference are not implemented.
  The original TinyLlama Q4_0/Q5_0 outputs used Q6_K and were rejected until the
  test derivative requantized only that tensor to Q8_0.
- F16/BF16/Q8_1 inference is not enabled.
- No activation quantization; this causes small numerical differences from
  llama.cpp's quantized dot kernels.
- No GPU/Vulkan/VRAM budget.
- No NEXUS Hub/UI/downloads/Benchmark Center/persistence.
- No batched prefill, Flash Attention, K-quant acceleration, prefix cache reuse.
- No 7B+ model validation or 8 GB VRAM test.
- No ASAN/Valgrind leak validation.
- Q5 kernels remain slower than Q4/Q8.
- The stories model license is unclear; do not redistribute those files.

## 10. Recommended next work

1. Add Q4_K/Q5_K/Q6_K decoding and inference (the practical 7B format).
2. Add scalable quantized activation dot/kernel improvements, especially Q5.
3. Validate a license-clear 7B-class quantized model once K-quants exist.
4. Then Phase 4 Vulkan: device/VRAM management, quantized matmul shaders,
   CPU/GPU layer placement, AMD RX 9060 XT measurement.
5. Add chat templates and additional tokenizer families before Hub chat.
