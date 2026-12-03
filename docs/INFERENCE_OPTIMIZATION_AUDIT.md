# Inference Optimization Audit

Date: 2026-12-04
Scope: `engine/src/engine/engine.cpp`, KV cache, prefill/decode, GPU path.

## Current generation flow

1. Acquire the per-Engine generation mutex.
2. Tokenize the formatted prompt with the model tokenizer.
3. Validate `prompt_tokens + max_new_tokens <= context`.
4. Reset or restore the KV cache.
5. Prefill the prompt in chunks (CPU batch, Vulkan batch, or per-token).
6. Sample the first token (TTFT ends here).
7. Decode loop: callback, stop/EOS checks, cancel checks, forward, sample.
8. Return `GenerationResult` with exact prompt/generated/prefix-cache stats.
9. Trim/update KV statistics.

## Implemented in this phase

### CPU and full-GPU prefix reuse

- `EngineOptions::prefix_cache` defaults to `true`.
- After a successful generation, the Engine retains the token ids whose KV
  entries are actually in the cache (`prompt + forwarded generated tokens`).
- On the next generation, the new prompt token ids are compared with that
  cached prefix. A common prefix of at least 8 tokens is reused when at least
  one new token remains to be forwarded.
- CPU: `KVCache::set_length(common)` keeps pages; the suffix is prefilled.
- Full-GPU Vulkan: `GpuLlama::rewind_kv_cache(common)` returns logical pages
  beyond the requested length to the free list; the suffix is prefilled from
  the new position. Flat KV needs no page-table change because addressing is by
  absolute position.
- Hybrid placement (some layers on GPU, some on CPU) currently falls back to a
  full prefill; the CPU and GPU KV cannot be safely rewound as one unit yet.
- Output tokens are unchanged; tests compare against an engine with
  `prefix_cache=false`.
- Exceptions/cancellations clear the reusable prefix so a later call cannot
  trust a partially modified cache.
- `Engine::clear_prefix_cache()` drops the prefix explicitly.
- `prefix_cache_max_tokens` bounds the retained prefix (0 = context). The first
  `N` tokens are retained, so the next common prefix is still safe.

Measured on `stories260K.gguf` (1.12 MiB weights), greedy, `max_new_tokens=2`:

CPU, context 2048, 5 turns, final prompt 1,248 tokens:

| Configuration | Cached / prefilled | TTFT | Generation |
|---|---:|---:|---:|
| Prefix reuse | 998 / 250 (79%) | 498.3 ms | 447.7 tok/s |
| No prefix reuse | 0 / 1,248 (0%) | 1,441.4 ms | 375.7 tok/s |

Full GPU Vulkan (AMD Radeon RX 9060 XT), context 1024, 3 turns, final prompt
760 tokens:

| Configuration | Cached / prefilled | TTFT | Generation |
|---|---:|---:|---:|
| Prefix reuse | 506 / 254 (66%) | 33.5 ms | 316.4 tok/s |
| No prefix reuse | 0 / 760 (0%) | 54.7 ms | 498.0 tok/s |

These are tiny-model measurements and are not extrapolated to Mistral-7B. GPU
initialization is excluded from the per-turn TTFT shown by the TUI.

### Prefill cancellation

Cancellation is polled before prefill and between prefill chunks/tokens. A
cancelled prefill returns `FinishReason::cancelled`, `generated_tokens=0`, and
measured tokenization/prefill time. A single GPU dispatch remains blocking.

### Exact statistics

`GenerationStats` now includes:

- `cached_prompt_tokens`
- `prefill_tokens`
- existing `prompt_tokens`, `generated_tokens`, TTFT, prefill/decode, tok/s.

`prompt_tokens_per_second` uses the actually-prefilled token count so a cache
hit does not inflate the reported prefill speed.

## Not implemented

| Item | State | Constraint |
|---|---|---|
| GPU prefix reuse | Implemented for full GPU | Paged KV rewind; hybrid falls back |
| KV quantization | Not implemented | No F16/Q8/Q4 KV storage path |
| Speculative decoding | Not implemented | Needs draft model/N-gram verification and measured win |
| Explicit warmup API | Not implemented | First GPU use still pays initialization cost |
| Cross-conversation cache sharing | Not implemented | Cache belongs to one Engine instance |
| Prefix cache persistence | Not implemented | In-memory only |
| Token-level prefill cancellation inside GPU dispatch | Not implemented | Driver call is synchronous |

## Safety bounds

- Prefix reuse only on CPU (`gpu_layers == 0` without a GPU engine).
- At least 8 shared tokens before reuse to avoid overhead on trivial prompts.
- Reuse only when a new token remains, so fresh logits are always computed.
- Cache is discarded on model unload (Engine destruction) and on cancellation.
- No unbounded cache: pages remain bounded by the configured context.

## Next optimization order

1. Add Vulkan KV rewind and use the same prefix comparison on GPU.
2. Measure Mistral-7B Q4_K_M TTFT/throughput with the exact benchmark method.
3. Prototype CPU Q8 KV with numeric tolerance tests before any default.
4. Evaluate speculative decoding only with a local draft model and an automatic
   fallback when the measured win is absent.
5. Add an explicit warmup command/API that is off by default.
