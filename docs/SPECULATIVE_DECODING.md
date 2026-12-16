# Speculative decoding and F16 KV cache (v2 engine work)

Status: implemented on `feat/v2-engine`, CPU only, both features opt-in
and disabled by default. Real-model speed/quality numbers are **not yet
measured**; correctness is covered by synthetic-model tests
(`tests/test_speculative.cpp`, `tests/test_kv_cache.cpp`,
`tests/test_engine.cpp`).

## Speculative decoding

A small draft model proposes `k` tokens; the target model verifies them
in one batched forward and emits the accepted prefix plus one target
token (correction or bonus). Output is exactly the target model's
greedy sequence regardless of draft quality — a wrong draft only costs
time.

Enable via `EngineOptions`:

```cpp
options.speculative_draft_model_path = "draft.gguf"; // empty = disabled
options.speculative_draft_tokens = 4;                // 1..32, per round
```

or the management commands:

```powershell
nexus benchmark target.gguf --backend cpu --draft-model draft.gguf --draft-tokens 4
nexus generate target.gguf --prompt "..." --temperature 0 --draft-model draft.gguf
```

Requirements and limits (enforced with explicit errors, never silent
fallback):

- Greedy only (`temperature 0`). Non-greedy speculative sampling needs
  draft/target distributions and a rejection rule; not implemented.
- No repetition penalty, no reasoning-token cap (forced `</think>`
  injection is not modelled in a round yet).
- CPU placement only. An explicit Vulkan request with a draft model is
  rejected at load; `automatic` selects CPU and says so in
  `backend_reason`.
- Draft and target must share the exact tokenizer token list and
  vocabulary (checked at load), and the draft context must cover the
  target context.
- The draft KV cache is rebuilt from the prompt each generation (no
  prefix-cache participation). Long prompts therefore pay one draft
  prefill per generation.
- Batched verification can differ from single-token forwards in
  floating-point summation order, so a near-tie argmax could in
  principle flip versus plain decoding. This is a kernel property, not
  an acceptance-rule approximation.

`GenerationStats` reports `speculative_drafted_tokens`,
`speculative_accepted_tokens`, and `speculative_rounds` (acceptance
rate = accepted / drafted). Speedup needs a draft that is much cheaper
per token than the target **and** a high acceptance rate; with a poor
draft this is slower than plain decoding. Measure with `nexus
benchmark` (greedy, `--runs 3`) before enabling anywhere by default.

### How a round works

State: `position` indexes the last committed token `t`, which the
target has not forwarded yet.

1. Sync the draft KV cache to the committed prefix before `t`
   (first round: draft-prefill the prompt).
2. Draft forwards `t, d1, ..., d(k-1)` sequentially, proposing
   `d1..dk` by greedy argmax.
3. Target runs one batched forward over `[t, d1, ..., dk]`
   (`LlamaModel::forward_batch_logits`), producing `k+1` logits rows.
   Row `i` judges draft token `d(i+1)`; the last row is the bonus.
4. `verify_greedy_draft` accepts the matching prefix and appends the
   correction (first mismatch) or bonus (all matched).
5. KV lengths are rewound to the committed prefix; the
   correction/bonus token is forwarded by the next round at its own
   position, overwriting any rejected draft row. No KV rows are copied.

Verified tokens are queued and streamed through the normal
emit path (stop sequences, EOS, reasoning separation, callbacks), so
streaming behaviour is unchanged apart from arriving in bursts.

### Remaining work

- Non-greedy speculative sampling (rejection sampling).
- GPU draft and/or GPU batched verification.
- Draft prefix-cache reuse across generations.
- Adaptive draft length from observed acceptance.
- Real-model benchmark (e.g. a 0.5B draft for a 7B target with the same
  tokenizer) on the user's machine.

## F16 KV cache

`EngineOptions::kv_cache_dtype = KvCacheDType::f16` stores CPU KV rows
as IEEE half precision: half the resident KV footprint and attention
bandwidth. Attention arithmetic stays F32; stored elements are rounded
on write (round-to-nearest-even, relative error up to 2^-11 per
element, overflow to infinity beyond ~65504).

Default stays F32 because F16 changes model numerics and real-model
quality is unverified. The Vulkan KV cache is still F32; in hybrid
placements only CPU layers use this setting. GPU F16 KV (shader +
storage changes) is future work.

```powershell
nexus benchmark model.gguf --backend cpu --kv-cache-dtype f16
```

Numerical validation in tests: synthetic random-weight model, F32 vs
F16 cache — per-position logits compared over a 15-token forward, plus
row-level round-trip bounds in the KV cache tests. Measured on that
synthetic model: max absolute logits error 2.3e-4, max relative error
1.2e-3 (for |logit| > 0.1), greedy argmax identical at all 15
positions. Do not extrapolate this to real models without measuring;
long contexts accumulate more rounding through attention.
