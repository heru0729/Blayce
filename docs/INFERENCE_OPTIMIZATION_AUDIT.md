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

### CPU prompt-prefix reuse

- `EngineOptions::prefix_cache` defaults to `true`.
- After a successful CPU generation, the Engine retains the token ids whose KV
  entries are actually in the cache (`prompt + forwarded generated tokens`).
- On the next generation, the new prompt token ids are compared with that
  cached prefix. A common prefix of at least 8 tokens is reused when at least
  one new token remains to be forwarded.
- `KVCache::set_length(common)` keeps the pages; the suffix is prefilled and
  writes the remaining positions. No new allocation is required for existing
  pages.
- Output tokens are unchanged because the retained KV entries belong to the
  exact same token ids; the test compares against a fresh Engine.
- Exceptions/cancellations clear the reusable prefix so a later call cannot
  trust a partially modified cache.
- `Engine::clear_prefix_cache()` drops the prefix explicitly.

Measured on `stories260K.gguf` (1.12 MiB weights), CPU, 5 turns, context 2048,
greedy, `max_new_tokens=2`, 1,248-token final prompt:

| Configuration | Cached / prefilled | TTFT | Generation |
|---|---:|---:|---:|
| Prefix reuse | 998 / 250 (79%) | 498.3 ms | 447.7 tok/s |
| No prefix reuse | 0 / 1,248 (0%) | 1,441.4 ms | 375.7 tok/s |

This is a tiny model and prompt processing is dominated by CPU prefill. It is
not a Mistral-7B claim.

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
| GPU prefix reuse | Not implemented | Vulkan KV cache has reset/trim, no length rewind |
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
