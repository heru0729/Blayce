# Phase 3 Completion Report — F32 Llama CPU Inference

> Historical milestone report. Phase 3.5 adds direct quantized inference;
> statements below about F32-only inference describe the Phase 3 milestone.
> See `PHASE_3_5_REPORT.md` for current capabilities.

Date: 2026-11-30
Version: NEXUS 0.2.0
Scope: NEXUS Runtime only. Vulkan/GPU and Hub UI are not part of this phase.

## 1. Result

Phase 3 is complete for the explicitly supported inference path:

- GGUF Llama architecture
- SentencePiece tokenizer (`tokenizer.ggml.model = llama`)
- F32 weights
- CPU scalar/AVX2 reference execution
- greedy and sampled generation
- KV cache
- streaming callback and cancellation
- CLI `generate` and single-run measured `benchmark`

NEXUS Runtime actually generated text from two independent GGUF models. Greedy
token sequences match llama.cpp b12859 for every prompt tested, and top-token
log probabilities were compared numerically.

Not included: Vulkan, non-F32 inference, K-quants, chat templates, Hub UI.

## 2. Completion checklist

| Required condition | Status | Evidence |
|---|---|---|
| 1. GGUF vocabulary tokenizer | PASS | `test_tokenizer`, real-model reference IDs |
| 2. Sampling works | PASS | `test_sampling`, Engine generation tests |
| 3. KV cache works | PASS | `test_kv_cache`, causal attention tests |
| 4. Llama F32 reference inference | PASS | independent layer reference + real-model comparison |
| 5. Real GGUF text generation | PASS | stories260K and stories15M |
| 6. Streaming API | PASS | callback tests, CLI stream output |
| 7. Stop and EOS | PASS | synthetic engine tests for EOS, stop within/across tokens |
| 8. Existing tests plus new tests | PASS | 130/130 with `NEXUS_TEST_MODEL` |
| 9. Release build | PASS | GCC 15.2, warnings as errors |
| 10. Measured benchmark recorded | PASS | section 8 |

## 3. Implemented functionality

### Tokenizer (`tokenizer.h`)

- GGUF `tokens`, `scores`, `token_type`, BOS/EOS/UNK/PAD metadata
- SentencePiece BPE with score-priority adjacent merging
- UTF-8 validation and code-point splitting
- per-segment dummy prefix (U+2581) and space normalization
- byte fallback via `<0xNN>` tokens
- special-token scanning (control/user-defined), optional parsing
- BOS/EOS injection control
- detokenization and raw token pieces
- explicit rejection of unsupported tokenizer models (e.g. `gpt2` BPE)

Only the tokenizer type named by GGUF is accepted. No tokenizer model is guessed.

### Sampler (`sampling.h`)

- greedy (temperature 0)
- temperature
- top-k
- top-p
- repetition penalty over the last N history tokens
- deterministic seed (`std::mt19937_64`)
- finite-logit validation, stable softmax, empty/all-masked distribution errors

### KV Cache (`kv_cache.h`)

- F32 layout `[layer][key|value][capacity][kv_dim]`
- per-layer writes at absolute positions
- valid-length management, reset, truncation by length
- capacity/layer/position validation
- memory-usage query and allocator accounting
- reused within a generation, reset between `Engine::generate` calls

### Transformer (`engine/src/transformer`)

- Token Embedding
- RMSNorm with metadata epsilon
- Q/K/V projections
- Llama RoPE (`GGML_ROPE_TYPE_NORMAL`, adjacent pairs)
- Grouped-Query Attention with configurable KV heads
- causal attention and stable softmax
- attention output projection and residual
- SwiGLU FFN (gate/up/SiLU/down)
- output normalization and LM head
- strict validation of metadata, tensor names, shapes, dtypes
- explicit rejection of bias tensors, RoPE scaling, sliding-window attention
- F32-only inference guard

### Engine and streaming (`engine.h`)

- direct in-process C++ API for Hub (`Engine::load`, `Engine::generate`)
- token-level callback
- EOS, stop sequences, max-token stop, callback cancellation, atomic cancel
- UTF-8-safe streaming buffer and stop-sequence holdback
- per-generation stats: tokenization, prefill, TTFT, decode, total, tok/s
- cache reset and serialization of concurrent generation requests
- model graph remains loaded; no server or network process

### CLI and diagnostics

- `nexus generate`
- `nexus benchmark`
- process working set and process CPU time APIs
- `models info/list` now reports the real F32-Llama readiness reason

## 4. New and changed files

New public headers:

- `engine/include/nexus/runtime/tokenizer.h`
- `engine/include/nexus/runtime/sampling.h`
- `engine/include/nexus/runtime/kv_cache.h`
- `engine/include/nexus/runtime/engine.h`

New implementation:

- `engine/src/tokenizer/sentencepiece_tokenizer.cpp`
- `engine/src/sampling/sampler.cpp`
- `engine/src/kv_cache/kv_cache.cpp`
- `engine/src/transformer/attention.hpp`
- `engine/src/transformer/attention.cpp`
- `engine/src/transformer/llama_model.hpp`
- `engine/src/transformer/llama_model.cpp`
- `engine/src/engine/engine.cpp`

Changed:

- `engine/include/nexus/runtime/error.h` (unsupported tokenizer)
- `engine/include/nexus/runtime/gguf.h` (readiness status, vocabulary flags)
- `engine/include/nexus/runtime/system.h` (process RAM/CPU)
- `engine/include/nexus/runtime/version.h` (0.2.0)
- `engine/src/gguf/gguf_model.cpp` (readiness, tokenizer sentinel IDs)
- `engine/src/gguf/registry.cpp` (Llama inference enabled)
- `engine/src/core/log.cpp` (diagnostics to stderr)
- `engine/src/core/system.cpp` (process metrics)
- engine/root CMake files
- `cli/src/main.cpp` (generate, benchmark, readiness output)
- `README.md`, `docs/*`
- test CMake and existing test expectations

New tests:

- `tests/test_tokenizer.cpp`
- `tests/test_sampling.cpp`
- `tests/test_kv_cache.cpp`
- `tests/test_transformer_math.cpp` (RoPE, causal attention, GQA)
- `tests/test_llama_layer.cpp` (independent reference logits)
- `tests/test_engine.cpp` (stream, EOS, stop, cancel, context, synthetic model)
- `tests/test_reference_logits.cpp` (llama.cpp top-logprob comparison)
- `tests/llama_test_model.hpp` (synthetic GGUF builder)

## 5. Supported inference contract

Accepted:

- GGUF v2/v3
- `general.architecture = llama`
- `tokenizer.ggml.model = llama`
- all required tensors F32
- no bias tensors
- no unexpected extra tensors (for example `rope_freqs.weight`)
- no RoPE scaling / sliding window
- required metadata and tensor shapes match the Llama graph

Rejected with an explicit error:

- any non-F32 required weight (F16/BF16/Q4/Q5/Q8)
- K-quants, IQ, TQ, F64/integer weights
- non-Llama architectures
- unsupported tokenizer models
- unknown/malformed GGUF or missing tensors

Storage decode support remains F32/F16/BF16/Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q8_1.
Only F32 is enabled for inference.

## 6. Models used

| Model | Size | Config | Source |
|---|---|---|---|
| `stories260K.gguf` | 1,185,376 bytes | F32, 5 layers, 8 heads / 4 KV, hidden 64, vocab 512, context 2048 | Hugging Face `ggml-org/models` (now `ggml-org/models-moved`), path `tinyllamas/stories260K.gguf` |
| `stories15M.gguf` | 98,357,920 bytes | F32, 6 layers, hidden 288, vocab 32000, context 128 | same repository, `tinyllamas/stories15M.gguf` |

Source notes:

- Repository README: models for llama.cpp CI, "Do not use it in production".
- No explicit model-card license was found. Upstream `karpathy/llama2.c` is MIT,
  but the weight artifact license is not clearly declared. The models were used
  locally for validation only and are not redistributed by NEXUS.
- Reference engine: llama.cpp b12859 CPU binary, used only for comparison. Not
  linked, wrapped, or shipped with NEXUS Runtime.

## 7. Test and reference results

### Automated tests

Command:

```powershell
$env:NEXUS_TEST_MODEL = "D:\NEXUS\.cache\models\stories260K.gguf"
ctest --test-dir build --output-on-failure
```

Result: **130/130 passed**, about 2.0 seconds.

Without `NEXUS_TEST_MODEL`, 127 pass and 3 real-model integration tests skip.

### Tokenizer

Reference: `llama-tokenize` b12859. Token IDs matched exactly on stories260K for:

- `Hello world` → `[1,346,306,414,263,304,341]`
- `Once upon a time` → `[1,403,407,261,378]`
- `The cat sat on the mat.` → 10 IDs
- `  Hello  world  ` → 11 IDs
- `A<s>B` → `[410,447,1,368]`
- byte fallback and UTF-8 cases

### Greedy generation

Reference: `llama-completion` b12859, temperature 0, 1 thread, same model.

- stories260K: 5/5 prompts matched exactly (20 tokens each)
- stories15M: 3/3 prompts matched exactly (20 tokens each)
- Example stories260K, 30 tokens:
  `", there was a little girl named Lily. She loved to play outside in the park. One day,"`

### Numeric logits comparison

Reference: llama.cpp server b12859 `/completion`, prompt "Once upon a time",
BOS added, temperature 1, top-k 0, top-p 1, `n_probs=8`, 1 thread.

NEXUS top token was `432` (comma), matching the reference. Comparing the
log-softmax values of the reference top-8 tokens:

- maximum absolute log-probability error: **0.0019568**
- likely cause: float accumulation order in matmul/attention, not a tokenizer or
  graph mismatch
- test tolerance: 0.002

This is a logprob comparison, not a bitwise full-logit equality test.

## 8. Benchmarks (measured)

Environment:

- Windows 11, Ryzen 7 5700X (8C/16T), 32 GB, no GPU use
- Release build, MinGW-w64 GCC 15.2.0
- threads=8 (inference is effectively single-core), greedy
- no CPU pinning, desktop running, single-run samples repeated 3–4 times
- CPU utilization above 100% on one run reflects OS process-time granularity,
  not multi-core speedup
- TTFT includes tokenization + prefill + first sample
- generation tokens/s = (generated - 1) / decode time

### stories15M

Conditions: context 128, prompt 38 tokens (one sentence repeated 3 times),
generated 64 tokens, F32.

| Metric | Run range (3) |
|---|---|
| Model loading | 9.88–12.29 ms (mmap open/validation) |
| TTFT | 110.37–125.07 ms |
| Prompt processing | 304.6–345.3 tokens/s |
| Generation | 322.4–365.0 tokens/s |
| Decode time | 172.58–195.42 ms |
| KV cache | 1.69 MiB |
| Weight bytes | 93.11 MiB |
| Working set after generation | 77.09–77.12 MiB |
| Peak working set | 77.09–77.12 MiB |
| Process CPU utilization | 89.2–100.9% of one core |

### stories260K

Conditions: context 2048, prompt 292 tokens (one sentence repeated 10 times),
generated 256 tokens, F32.

| Metric | Run range (3) |
|---|---|
| Model loading | 0.88–1.25 ms |
| TTFT | 90.65–91.93 ms |
| Prompt processing | 3199–3245 tokens/s |
| Generation | 1268–1319 tokens/s |
| Decode time | 193.38–201.11 ms |
| KV cache | 2.50 MiB |
| Weight bytes | 1.12 MiB |
| Working set after generation | 10.04–10.05 MiB |
| System RAM total / available | 31.93 GiB / 17.5 GiB |
| Process CPU utilization | 90.3–102.8% of one core |

A separate stories260K run with 5 prompt tokens and 2000 generated tokens
measured 574 tokens/s generation and 100.07% CPU on one core. Generation speed
falls with context length because attention and cache traversal are O(T²).

These numbers are for tiny F32 reference models. They do not predict 7B-class
performance and are not Benchmark Center records.

## 9. Known limitations after Phase 3

- Only F32 Llama inference is enabled. F16/BF16/Q4/Q5/Q8 weights are rejected,
  even though they can be decoded to F32.
- No K-quant / IQ / TQ inference. Typical Q4_K_M models cannot run.
- No Mistral/Qwen/Gemma/Phi inference. Only architecture `llama`.
- No GPT-2 BPE / Llama 3 tokenizer; only `tokenizer.ggml.model=llama`.
- No chat template or chat UI; `generate` is raw completion.
- No Vulkan/GPU, no VRAM budgeting, no hybrid execution.
- No Hub UI, download manager, benchmark center, settings, or persistence.
- Prompt prefill is token-by-token, attention is scalar, and there is no
  batching/Flash Attention/quantized matmul; CPU inference is effectively
  single-threaded despite the thread pool.
- No prefix-cache reuse across separate requests; each generation re-prefills
  the prompt.
- The generation mutex serializes one Engine; concurrent generation is not
  parallel.
- Only two tiny public test models were validated. No 7B+ model was loaded.
- No ASAN/Valgrind run; memory checks are allocator accounting and lifetime
  tests. Model files are mmap'd and may block deletion until unload on Windows.
- The llama.cpp comparison is end-to-end/token/logprob based, not a full
  bitwise logits dump.

## 10. Recommended next work

Roadmap Phase 4 is Vulkan. However, 8 GB VRAM and practical model sizes make
quantized weight inference a prerequisite:

1. Add Q8_0 then Q4_0/Q4_1/Q5_x quantized matmul or efficient dequantization
   with verified numerical tolerances against llama.cpp.
2. Add Q4_K/Q5_K/Q6_K decoding and quantized inference.
3. Validate a larger real model (license-clear) end to end.
4. Add tokenizer variants (GPT-2 BPE/Llama 3) and a chat template layer.
5. Continue with Phase 4 Vulkan: device enumeration, VRAM budget, matmul/RMSNorm
   kernels, CPU/GPU hybrid layer placement, and AMD RX 9060 XT validation.
