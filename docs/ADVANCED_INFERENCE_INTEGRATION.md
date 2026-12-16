# Advanced Inference Integration Status

Date: 2026-12-04
This document ties the previous Advanced Inference Optimization work to the
current Runtime.

## Integrated now

| Capability | State | Location | Verification |
|---|---|---|---|
| Batched CPU prefill | Existing | `engine/src/transformer/llama_model.cpp` | `test_prefill.cpp` |
| Batched Vulkan prefill | Existing | `gpu_llama.cpp` / `engine.cpp` | GPU tests when available |
| Paged CPU KV cache | Existing | `kv_cache.cpp` | KV tests |
| Paged Vulkan KV | Existing | `gpu_llama.cpp` | GPU tests when available |
| Prefix-cache reuse (CPU) | New | `engine.cpp` | Engine prefix test, CLI measurement |
| Prefill cancellation | New | `engine.cpp` | Engine cancellation tests |
| Exact cache/TTFT stats | New fields | `GenerationStats` | Engine + benchmark |
| Context planning/compression | New | `shared/context.*` | 4 shared tests |

## Design choices

- Prefix reuse is limited to the CPU path because the Vulkan KV has reset/trim
  but no length rewind. A GPU implementation needs an explicit
  `truncate/replay` API and AMD measurement before being enabled.
- Reuse requires at least 8 matching tokens and at least one new token to
  forward, so the first sampled logits are always fresh.
- A cancelled or failed generation clears the reusable prefix. Correctness is
  preferred over retaining a possibly partial cache.
- Context compression is extractive and deterministic. It does not call the
  model, does not consume tokens, and cannot hallucinate a summary. A
  model-generated summary is a separate opt-in feature.
- The client, not the Runtime, owns conversation history and persistence.

## Not integrated

| Capability | Why not |
|---|---|
| KV quantization | Opt-in F16 CPU KV storage exists; GPU F16 and Q8/Q4 KV do not, and real-model accuracy data is missing |
| Speculative decoding | Opt-in greedy CPU draft+verify exists; non-greedy/GPU paths and a measured real-model win are missing |
| GPU prefix reuse | Missing Vulkan KV rewind |
| Warmup API | No explicit lifecycle command yet |
| Stateful API sessions | Server is stateless; context compression is client-side |
| Tool calling/structured output | Requires an output constraint/permission design |
| Embeddings | Requires a separate embedding architecture path |

## Next integration steps

1. Vulkan KV rewind + prefix reuse with AMD measurements.
2. Mistral-7B benchmark using `docs/BENCHMARK_METHODOLOGY.md`.
3. Optional model-generated summary with a token/time budget and explicit UI
   opt-in.
4. Q8 KV prototype with CPU numeric tests before any default.
5. Stateful chat API reusing the Context Manager.
