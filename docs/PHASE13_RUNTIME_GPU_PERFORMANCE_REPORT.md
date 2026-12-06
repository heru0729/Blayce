# Phase 13 — Runtime performance, GPU acceleration, and feature status

Date: 2026-12-07
Starting commit: `df4ed69`
Branch: `development`

## Phase 13-A — Qwen2 CPU performance

Implemented in `engine/src/backend/cpu/`:

- Multi-row quantized kernel (`dot_quant_row_multi_avx2`) that decodes a
  Q4_K/Q5_K/Q6_K weight block once and reuses it for every prefill row.
- Prefill traversal over output columns so each task keeps one weight row hot.
- Precomputed activation sub-block sums for Q4_K/Q5_K so the min term is not
  recomputed for every output column.
- Deferred horizontal sums: four vector accumulators per row, combined once per
  256-element block.
- Decode path reuses the same precomputed activation sums in the single-row
  kernel.
- Scalar fallback and non-AVX2 behavior are preserved; `use_avx2()` still gates
  every optimized path.
- `NEXUS_DISABLE_MULTIROW_QUANT=1` is a diagnostic A/B switch only; default
  behavior is the optimized path.

Correctness:

- `QuantMatmulTest` compares scalar, AVX2, and F32 results for Q4_K/Q5_K/Q6_K at
  m=1 and m=3; all pass with the same error scale as before.
- Real Qwen2 CPU `Tokyo` test and Japanese generation still pass.
- Mistral-7B Q4_K_M and TinyLlama Q4_K_M still generate correctly.

Measurement method: the machine was running a game and background software
(~6 CPU-seconds/second in other processes), so absolute numbers are
load-limited. Old/new kernels were alternated in the same period with the
diagnostic switch, 3 runs each, and medians were compared.

| Workload | Prefill old | Prefill new | Prefill ratio | Decode old | Decode new | Decode ratio |
|---|---:|---:|---:|---:|---:|---:|
| short, ctx 2048, 21 prompt tokens | 15.90 tok/s | 30.42 tok/s | **1.91x** | 12.25 tok/s | 13.42 tok/s | **1.10x** |
| long, ctx 8192, 370 prompt tokens | 15.30 tok/s | 27.65 tok/s | **1.81x** | 10.66 tok/s | 11.44 tok/s | **1.07x** |

Across repeated A/B runs the prefill ratio ranged from **1.81x to 2.22x** and
decode from **1.04x to 1.10x**. No change was made to thread count.

Reference on the same machine/model/8 threads, bundled llama.cpp:

| Engine | pp512 | tg32 |
|---|---:|---:|
| llama.cpp b12859 CPU | 252.40 tok/s | 24.29 tok/s |
| NEXUS Qwen2 CPU (new kernel) | ~28-30 tok/s | ~13-14 tok/s |

The gap narrowed but is still large: roughly 8x on prefill and 1.8x on decode.
NEXUS did not reach llama.cpp parity. The remaining prefill cost is the generic
per-row FMA/load path; a fully blocked quantized GEMM and a vectorized weight
decode are still missing.

## Phase 13-B — Qwen2 Vulkan

Implemented:

- `add_bias.comp`: broadcast `[cols]` bias over `[rows, cols]`, safe in-place.
- `rope_neox.comp` and `rope_neox_batch.comp`: GPT-NeoX half-split RoPE.
- `GpuLlama` now uploads q/k/v bias tensors, applies bias after GEMV in both
  decode and batched prefill, and selects NeoX RoPE when the model needs it.
- `add_bias_pipeline`, `rope_neox_pipeline`, `rope_neox_batch_pipeline` are
  created optionally; a Qwen2 model fails clearly if a required shader is
  unavailable.
- `GpuLlama::estimate_layer_bytes` includes bias bytes.
- Engine no longer rejects attention-bias models on Vulkan. VRAM exhaustion
  still falls back to CPU for automatic selection and fails explicitly for
  `--backend vulkan`.

Real results on AMD Radeon RX 9060 XT (Vulkan 1.4, 7.95 GiB device-local):

| Case | Layers | TTFT | Prefill | Decode | Output |
|---|---:|---:|---:|---:|---|
| Full GPU, English | 28/28 | 301 ms | 300.5 ms | 40.77 tok/s | `Tokyo` |
| Full GPU, Japanese | 28/28 | 306 ms | 305.5 ms | 40.97 tok/s | `「ありがとう」は英語で "thank you" です。` |
| Hybrid, Japanese | 8/28 | 1,890 ms | 1,889.5 ms | 16.69 tok/s | same text |
| CPU, Japanese | 0/28 | 978 ms | 977.7 ms | 14.55 tok/s | same text |

Full-GPU reservation: **1.20 GiB** (weights 934.69 MiB, paged KV 28 MiB at
context 2048). Hybrid 8/28 reserved 282.47 MiB.

CPU vs Vulkan benchmark (same model/prompt/threads/context, median of 3):

| Workload | CPU TTFT | CPU pp | CPU tg | Vulkan TTFT | Vulkan pp | Vulkan tg | Speedup |
|---|---:|---:|---:|---:|---:|---:|---:|
| short, ctx 2048 | 696 ms | 30.2 tok/s | 13.7 tok/s | 216 ms | 97.6 tok/s | 39.9 tok/s | 3.23x pp / 2.92x tg |
| long, ctx 8192, 370 tokens | 13,315 ms | 27.8 tok/s | 11.3 tok/s | 3,590 ms | 103.1 tok/s | 38.0 tok/s | 3.71x pp / 3.37x tg |

Regression checks:

- `gpu selftest` PASS.
- Mistral-7B Q4_K_M Vulkan hybrid (18/32 layers) still produces the same text.
- New gated test `Qwen2VulkanModelTest.GeneratesTokyoAndJapaneseOnGpu` passes
  with 28/28 layers.
- Explicit `--backend vulkan --vram-budget-mib 50` fails with a clear
  out-of-range error; automatic selection falls back to CPU.

`llama.cpp` in this repository is CPU-only, so there is no same-machine Vulkan
reference. GPU utilization percentage was not captured; VRAM reservation and
layer placement are reported instead.

## Phase 13-C — KV cache quantization

**Not implemented.** CPU and Vulkan KV caches remain F32. No Q8/Q6/Q4 cache,
no accuracy comparison, no memory-saving measurement, and no long-context
quantized-KV stability result exist. F32 remains the only cache format.

## Phase 13-D — Speculative decoding

**Not implemented.** There is no draft model, proposal/verification loop,
acceptance sampling, KV consistency handling, or performance comparison. No
speedup is claimed. A compatible draft model is not present locally (TinyLlama
uses a different vocabulary from Qwen2).

## Phase 13-E — Gemma2 runtime

**Not implemented/verified.** No Gemma2 GGUF exists locally and no model was
downloaded. The architecture is still metadata-only; soft-capping, Gemma2
tokenization, and its graph were not added or claimed.

## Phase 13-F — Phi-3 runtime

**Not implemented/verified.** No Phi-2/Phi-3 GGUF exists locally. No graph,
tokenizer, or RoPE variant was added. Phi-2 and Phi-3 are not conflated in the
registry; both remain metadata-only.

## Phase 13-G — Multi-Agent Hub UI

**Not implemented in Hub.** Phase 12's bounded orchestrator and
`nexus_mcp_client --plan` CLI remain the execution engine and are still tested
(8 orchestrator tests + 1 plan-CLI integration test). The Hub has no plan
editor, task list, dependency graph, run log viewer, approval panel, resume UI,
or per-task error retry. No second agent implementation was created.

## Phase 13-H — Vision runtime

**Not implemented.** There is no vision GGUF or `mmproj` locally, and no image
encoder, projector, multimodal token insertion, preprocessing, or image-token
context management. The API still rejects multimodal content arrays with HTTP
400 and the Hub still rejects image selection. The existing 400 regression test
remains; it was not converted into a success test because no capable model is
available.

## Phase 13-I — Runtime/Hub quality improvements

No new Markdown table, math, syntax highlighting, or code horizontal-scroll
rendering was added. Existing Chat UI design, model metadata, settings, context
and KV displays, diagnostics, and localization were left intact. These remain
open items from earlier phases.

## Phase 13-J — Verification

- Windows CTest: **297/297**, 0 failed, with `NEXUS_TEST_QWEN_MODEL` set
  (includes CPU and Vulkan Qwen2 real-model tests).
- Linux ASAN/UBSAN CTest: **233/233**, 0 failed.
- MCP: **27/27**, 0 failed.
- Real Qwen2 CPU: English `Tokyo`, Japanese translation, arithmetic `4`.
- Real Qwen2 Vulkan: full GPU (28/28) and hybrid (8/28), English and Japanese.
- Real Mistral CPU and Vulkan hybrid still correct.
- GPU selftest PASS; 10 Vulkan/GPU unit tests PASS.
- Quantized matmul correctness tests PASS at m=1 and m=3.
- Security script `verify-phase4-security.py`: PASS.

Temporary/environmental failures: earlier in Phase 12 the Hub UI layout test and
the C++ SDK WinHTTP test each failed once under heavy system load and passed on
individual rerun. In this phase the full serial Windows run passed 297/297.
Absolute performance numbers were affected by a concurrently running game
(~5.6 cores busy); A/B ratios were measured by alternating kernels.

## Security re-audit (Phase 13)

- GGUF tokenizer/merge validation from Phase 12 is unchanged.
- New GPU code only adds fixed-shape buffers and dispatch; bias buffers are
  validated by the CPU loader (shape/F32) before upload.
- Add-bias and NeoX shaders use bounds checks and fixed push constants.
- No new network, dependency, secret, download, or arbitrary-code path.
- Plan JSON validation and MCP approval/allowlist/timeout are unchanged.
- Not performed: third-party CVE scan (no dependency changes), external
  penetration test, clean-VM/UAC/Defender acceptance.

## Not complete / not verified

- llama.cpp parity on CPU (still ~8x prefill / ~1.8x decode gap).
- KV cache quantization, speculative decoding.
- Gemma2 and Phi-3 runtime.
- Multi-Agent Hub UI and Vision runtime.
- NVIDIA/Intel Vulkan, CUDA/HIP, multi-GPU.
- GPU utilization percentage, long soak on Vulkan, mixed-DPI/IME/Narrator.

## Changed files (this phase)

Runtime:
- `engine/src/backend/cpu/kernels_quant.hpp`
- `engine/src/backend/cpu/kernels_quant_scalar.cpp`
- `engine/src/backend/cpu/kernels_quant_avx2.cpp`
- `engine/src/backend/cpu/ops.cpp`
- `engine/src/transformer/gpu_llama.cpp`
- `engine/src/engine/engine.cpp`
- `engine/src/gguf/registry.cpp`
- `engine/shaders/add_bias.comp` (new)
- `engine/shaders/rope_neox.comp` (new)
- `engine/shaders/rope_neox_batch.comp` (new)
- `engine/shaders/*.spv` (regenerated)
- `engine/shaders/build_shaders.ps1`
- `engine/src/vulkan/shaders_spv.h` (regenerated)

Tests / CLI:
- `tests/test_qwen2.cpp`
- `cli/src/main.cpp`

Docs:
- `docs/PHASE13_RUNTIME_GPU_PERFORMANCE_REPORT.md` (this file)
- `docs/IMPLEMENTATION_STATUS.md`
- `docs/LIMITATIONS.md`
- `docs/ARCHITECTURE.md`
- `docs/UNIFIED_DEVELOPMENT_PROGRESS.md`
