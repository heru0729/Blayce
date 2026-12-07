# NEXUS Architecture

Version 1.0.0-rc.6 — Phases 1–4 complete: F32, direct-quantized CPU inference,
and Vulkan full-GPU/hybrid Llama inference.

## 1. Goals and boundaries

NEXUS is split into two products with a strict dependency direction:

```text
NEXUS TUI / CLI (primary interfaces)               [1.0 product]
        |  direct C++ calls
NEXUS SDK / nexus-server (local HTTP API)
        |
        v
NEXUS Runtime public API (include/nexus/runtime)
        |
        v
Tokenizer / Engine / Llama Transformer / Sampler / KV Cache
        |                                   |
        |                                   +-- multi_gpu planning (simulation)
        v
Tensor Engine / CPU Backend / GGUF / Vulkan
```

The legacy Win32 Hub (`hub/`) remains in the repository for reference, but it is
outside the default product build and installer.

Rules:

1. Runtime is an independent static library. It does not depend on Hub, a GUI
   toolkit, or a daemon.
2. Inference never requires a network connection or a cloud service.
3. TUI, CLI, and the legacy Hub call the same Runtime API. Functionality is not
   duplicated.
4. Unsupported models, dtypes, architectures, tokenizers, and backends fail
   with explicit typed errors.
5. Capabilities are declared and checked at model level, not inferred from a
   filename or a generic architecture name.

## 2. Repository layout

```text
NEXUS/
├─ CMakeLists.txt
├─ engine/                         NEXUS Runtime library
│  ├─ include/nexus/runtime/       public API
│  └─ src/
│     ├─ core/                     version, errors, log, CPU/memory/mmap, threads
│     ├─ tensor/                   shape, dtype, quantization, pool, tensor
│     ├─ backend/cpu/              scalar + AVX2 kernels, ops, CPU backend
│     ├─ gguf/                     registry, parser, mapped model, readiness
│     ├─ tokenizer/                SentencePiece + GPT-2 byte-level BPE + chat
│     ├─ sampling/                 greedy/temperature/top-k/top-p/penalty
│     ├─ kv_cache/                 layer-wise F32 KV cache
│     ├─ transformer/              RoPE, GQA attention, Llama reference graph
│     └─ engine/                   streaming generation engine
├─ cli/                            nexus executable (foundation + generate)
├─ tests/                          GoogleTest suites + synthetic GGUF builder
├─ docs/
├─ third_party/googletest/         test-only dependency (not committed)
└─ tools/                          local build tools (not committed)
```

Implemented additions: TUI/CLI interfaces, retained legacy `hub/`, Vulkan
quantum storage, chat templates, downloads and benchmark/conversation storage.

## 3. Public API surface

| Header | Responsibility |
|---|---|
| `version.h` | version and compiler |
| `error.h` | stable `ErrorCode` + `Error` |
| `log.h` | process-wide logger (stderr/file) |
| `thread_pool.h` | persistent worker pool |
| `cpu.h` | CPU feature detection |
| `system.h` | system/process memory and CPU time |
| `mapped_file.h` | read-only mapping |
| `shape.h` / `dtype.h` / `tensor.h` | tensor model |
| `memory_pool.h` | aligned allocation + accounting |
| `backend.h` / `cpu_backend.h` | backend contract |
| `ops.h` | validated F32 ops + direct quantized-weight matmul/embedding lookup |
| `registry.h` | quantization/architecture capability registry |
| `backends.h` | compiled/available backend registry |
| `chat_template.h` | template detection and prompt formatting |
| `gguf.h` | GGUF inspection, model mapping, vocabulary, readiness |
| `tokenizer.h` | tokenizer interface + SentencePiece/GPT-2 BPE factories |
| `sampling.h` | sampling params and sampler |
| `kv_cache.h` | layer-wise KV cache |
| `engine.h` | generation/streaming API for TUI, CLI, and SDKs |

No header exposes Windows, Vulkan, or UI types.

## 4. Execution flows

### Inspection

```text
GGUF -> MappedFile -> parser -> GgufFileInfo -> readiness/status
```

No payload is loaded. Unsupported architecture/quantization is reported, not
hidden.

### Generation

```text
Engine::load
  -> GgufModel (mmap)
  -> create_tokenizer(vocabulary)
  -> LlamaModel::load (strict graph/shape/dtype validation)
  -> KVCache + workspace allocation

Engine::generate
  -> tokenizer.encode(prompt, BOS/special policy)
  -> prefill prompt tokens sequentially through LlamaModel
  -> sampler.sample(logits, history)
  -> decode loop: forward token, append KV, sample next
  -> token_to_piece -> UTF-8/stop buffer -> callback
  -> finish on EOS / stop / max_new / cancel
  -> stats
```

`Engine::generate` is synchronous on the calling thread. The TUI and CLI run it
on a worker thread (or directly for non-interactive runs); the callback streams
tokens as they arrive.

## 5. Tensor and memory model

- Tensors are contiguous, row-major; views are non-strided.
- GGUF dims are reversed on load (`ne[0]` is innermost).
- Quantized blocks must align with the innermost dimension.
- `MemoryPool` uses 64-byte alignment and tracks live/peak bytes.
- GGUF tensor payloads are zero-copy read-only mmap views. F32 and direct
  Q8_0/Q4_0/Q4_1/Q5_0/Q5_1 weights are used in place. F16/BF16 and Q8_1 are
  converted only on explicit request and are not enabled for inference.
- Quantized weight rows are never expanded to full F32 tensors. Embeddings
  decode one row; matmul decodes one 32-element block at a time.
- KV cache is one F32 tensor:
  `[layer][key|value][capacity][kv_heads * head_dim]`.
- Workspace tensors (hidden, q/k/v, attention, FFN, logits, scores) are
  allocated once per Engine and reused for every token. No per-token heap churn
  in the decode loop.

## 6. CPU execution

- Scalar reference kernels plus AVX2+FMA kernels selected at runtime.
- AVX2 covers matmul NN/NT, add/mul/scale, RMSNorm, LayerNorm and dot.
- Activations, softmax, attention and tokenization are scalar.
- F32 matmul with M=1 is effectively single-threaded. Quantized matmul
  parallelizes over output rows (M*N work), so quantized inference can use
  multiple cores.
- No batched prefill, Flash Attention, fused attention, quantized activation
  dots, K-quant kernels, or speculative decoding are enabled.

## 6.1 Quantized weight execution

- `q8_0`: direct int8→float AVX2/FMA dot with per-block half scale.
- Q4/Q5: nibble and 5th-bit unpack in SSE/AVX2 registers, int8→float conversion,
  AVX2/FMA dot. Q4_1/Q5_1 add the block minimum term.
- A scalar path decodes each block into a small stack buffer for reference.
- Non-finite block scales fail with `Error(malformed_file)`; matmul output is
  checked for finiteness.
- Threading splits independent output elements across the pool; no weight
  copies and no temporary full matrix are allocated.
- NEXUS keeps activations F32. llama.cpp quantizes activations in some kernels;
  this causes small numeric and occasional greedy differences, which are
  measured in the test suite.

## 7. GGUF and readiness

Parser properties:

- GGUF v2/v3, all metadata value types, recursive arrays with limits
- duplicate names, truncation, out-of-range offsets, invalid alignments,
  invalid dims, unsupported value types are rejected
- unsupported quantization/architecture remain inspectable
- tokenizer metadata is parsed on demand

Inference readiness (`evaluate_inference_status`) checks:

- architecture registry says inference is implemented (`llama`, `qwen2`)
- all tensors supported; normalization tensors must be F32; other matmul/
  embedding tensors are F32 or a direct-compute quantized dtype
- no bias or unexpected tensors, except `blk.N.attn_q/k/v.bias` for `qwen2`
- For `llama`: tokenizer model `llama`, tokens/scores/token_type present and
  consistent. For `qwen2`: tokenizer model `gpt2`, `pre=qwen2`, tokens/
  token_type consistent, and non-empty merges.
- required architecture metadata and tensor names (Qwen2 also requires the
  three attention biases)
- output projection present (tied output not enabled)

`GgufModel::inference_ready()` uses this status. `Engine::load` repeats the
checks with full shape validation and rejects any mismatch. F16/BF16/Q8_1 and
K-quant weights are reported as **not inference-ready**. Mixed F32 and supported
quantized weights are accepted.

## 8. Tokenizer

Two tokenizer models are implemented:

- `llama`: SentencePiece BPE with scores/token_type.
- `gpt2` with `tokenizer.ggml.pre=qwen2`: GPT-2 byte-level BPE with merges.

### SentencePiece (`llama`)

- Builds a normal-piece ID map, a byte-token map, and a sorted special-token
  table from the GGUF vocabulary.
- Validates scores and token types; duplicates/malformed byte tokens fail.
- Normalization: prepend U+2581, replace ASCII spaces with U+2581, validate UTF-8.
- SentencePiece BPE: repeatedly merge the adjacent pair whose concatenation is
  a normal vocabulary piece with the highest score. Ties choose the leftmost.
- Unrepresented symbols fall back to byte tokens, then unknown token, otherwise
  an error.
- Special tokens are matched longest-first outside BPE; segments are normalized
  independently.
- BOS is supplied by the caller/Engine; the Engine uses GGUF metadata when
  present, otherwise the Llama SentencePiece convention (true), and records it
  in `EngineInfo`.
- Decode replaces U+2581 with spaces and can skip control/user-defined tokens.

### GPT-2 byte-level BPE (`qwen2`)

- Maps all 256 bytes to printable Unicode code points (GPT-2 byte encoder).
- Applies the Qwen2 pre-tokenizer (contractions, optional leading non-letter,
  letters, single digits, punctuation runs, newline/whitespace alternatives)
  over validated UTF-8 code points.
- Applies ranked merges from `tokenizer.ggml.merges`, then maps symbols to IDs.
- Falls back to single byte-encoded code points; unknown text fails rather than
  silently guessing.
- Special tokens are scanned longest-first before pre-tokenization.
- Decode reverses the byte mapping. A leading space is preserved because it is
  real text in byte-level BPE.

This is the tokenizer type declared by the model. The code does not guess a
tokenizer from a model family name, and unsupported `pre` values are rejected.

## 9. Llama/Qwen2 transformer graph

Supported graph (F32 or direct-quantized matmul weights, unscaled RoPE;
normalization weights are F32):

```text
x = embedding[token]
for each layer:
    h = RMSNorm(x, attn_norm)
    q = h · Wq^T; k = h · Wk^T; v = h · Wv^T
    q += bq; k += bk; v += bv          # Qwen2 only
    rope(q), rope(k)
    append k/v to cache at position
    attn = causal GQA softmax attention over cached positions
    x += attn · Wo^T
    h = RMSNorm(x, ffn_norm)
    x += (SiLU(h · Wgate^T) * (h · Wup^T)) · Wdown^T
h = RMSNorm(x, output_norm)
logits = h · Wout^T
```

- `llama` uses adjacent-pair RoPE (`GGML_ROPE_TYPE_NORMAL`) and no biases.
- `qwen2` uses GPT-NeoX half-split RoPE and requires q/k/v attention biases.
- Biases are added in both the single-token and batched-prefill CPU paths.

Validation rejects:

- wrong rank/shape/name/dtype
- any `.bias` tensor except Qwen2 `attn_q/k/v.bias`
- RoPE scaling
- sliding-window attention
- non-causal metadata
- unsupported tokenizer/architecture

The Llama RoPE convention matches llama.cpp's `GGML_ROPE_TYPE_NORMAL`; Qwen2
matches `GGML_ROPE_TYPE_NEOX`. Attention scale is `1/sqrt(head_dim)`; GQA maps
query head `h` to KV head `h / (head_count / head_count_kv)`.
Qwen2 is supported on CPU and Vulkan. The Vulkan path has a bias-broadcast
shader and NeoX RoPE shaders for both decode and batched prefill; Llama keeps
its adjacent-pair RoPE and no bias pass.

## 10. Sampling and streaming

Sampler:

- greedy when temperature <= 0
- stable softmax over finite logits; NaNs/+Inf/empty/all-masked rejected
- top-k then top-p filtering, renormalization
- repetition penalty over unique tokens in the last N history entries
- deterministic `mt19937_64` seed

Streaming:

- `StopTextBuffer` accumulates raw pieces, keeps incomplete UTF-8 bytes, holds
  back `max_stop_length-1` bytes so stop sequences spanning tokens are not
  emitted, and searches stops before emitting.
- EOS stops generation; final result excludes EOS/stop text.
- Callback returns false or an atomic flag cancels between tokens.
- `GenerationStats` separates tokenization, prefill, TTFT, decode, total,
  prompt tok/s, generation tok/s and KV bytes.
- Generation tok/s is `(generated - 1) / decode_time` because the first token's
  time is TTFT.

## 11. Capability registry

- GGUF storage decode: F32, F16, BF16, Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q8_1 and
  Q4_K/Q5_K/Q6_K.
- Direct quantized CPU compute: Q8_0, Q4_0, Q4_1, Q5_0, Q5_1, Q4_K, Q5_K, Q6_K.
- Inference: `llama` with F32 or those directly computable quantized matmul
  dtypes. Quantized models may mix formats; normalization weights stay F32.
- Registry says `llama` inference implemented; model-level readiness still
  filters every dtype, tokenizer and graph requirement.
- Other architecture entries explicitly say inference is not implemented.

## 12. Vulkan backend

The Vulkan path is optional at build time (`NEXUS_ENABLE_VULKAN`) and dynamic at
runtime (`vulkan-1.dll` + volk). The CPU backend remains the fallback.

Components:

- `engine/src/vulkan/vulkan_backend.cpp` — physical-device enumeration, VRAM and
  compute-queue reporting.
- `engine/src/vulkan/vulkan_compute.cpp` — synchronous compute context and
  reference matmul self-test/benchmark.
- `engine/src/transformer/gpu_llama.cpp` — GPU Llama weights, pipelines,
  device-local KV cache, per-token dispatch and full/hybrid execution.
- `engine/shaders/*.comp` — GEMV, RMSNorm, RoPE, GQA attention, residual add,
  SiLU-gated multiply; SPIR-V is embedded in `shaders_spv.h`.

Memory model:

- Weights and KV cache live in device-local Vulkan memory.
- Host-visible coherent staging buffers handle model upload, hidden-state
  transfer and logits readback.
- Quantized GGUF tensors are uploaded as packed blocks. The Vulkan
  `gemv_quant.comp` shader decodes Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/Q6_K
  directly during GEMV. F32 tensors keep the transposed F32 path. VRAM cost is
  the packed GGUF size, not 4 bytes/parameter.

Execution:

1. CPU embedding lookup produces a hidden vector.
2. Full GPU: all layers, attention, KV append, final norm and output projection
   run on the GPU; logits return to the CPU for sampling.
3. Hybrid: layers `[0, N)` run on the GPU, hidden state returns to the CPU, and
   layers `[N, layer_count)` run with CPU kernels.
4. All dispatches for one token are recorded in one command buffer and submitted
   once, with explicit transfer/compute/host barriers.

Selection:

- Estimate F32 weight + KV + head bytes against the device-local heap minus
  512 MiB or 10%.
- Full GPU if everything fits; otherwise the largest hybrid split; otherwise CPU.
- Explicit `vulkan` fails if unavailable; `automatic` falls back to CPU.

GPU constraints: context <= 4096, `head_dim <= 128`, bias-free Llama graph,
single-token prefill, CPU sampling. See `docs/VULKAN_BACKEND.md`.

## 13. Legacy Hub

> The Hub is legacy. It is not built or shipped by default
> (`NEXUS_BUILD_HUB=OFF`) and does not receive new development. This section
> documents the retained source for reference.

Hub is a native Win32 desktop application linking the Runtime directly:

```text
Hub UI (Chat/Models/Hardware/Benchmarks/Settings)
        |
        v
nexus_hub_core: settings / model store / download manager
        |
        v
Runtime Engine / benchmark / GGUF / system / Vulkan APIs
        |
        v
local files, %LOCALAPPDATA%\NEXUS, no localhost inference server
```

- `hub/src/main.cpp`: Win32 UI, message loop, worker ownership, chat/benchmark
  orchestration.
- `hub/src/hub_settings.cpp`: atomic INI settings and data-directory logic.
- `hub/src/model_store.cpp`: GGUF inspection, import, scan, delete.
- `hub/src/download_manager.cpp`: WinHTTP direct-URL download with progress,
  pause/resume via Range, cancel and optional SHA-256.
- `nexus_hub_core` is also linked by Hub tests.

Threading:

- Engine load and generation run on a worker thread.
- Worker-to-UI communication uses posted `WM_APP` messages with owned string
  payloads; the UI thread only updates controls.
- Stop/cancel sets an atomic checked by `Engine::generate` between tokens.
- Closing the window cancels and joins workers before destroying the window.

Persistence:

- settings: `%LOCALAPPDATA%\NEXUS\settings.ini` (atomic temp+rename)
- benchmark history: `benchmarks.tsv`
- chats: `conversations\last-chat.txt` plus timestamped files
- `NEXUS_HUB_DATA_DIR` overrides the data directory for portable/testing use

Installer: NSIS 3.11 per-user installer/uninstaller, built by
`scripts/build-installer.ps1`; see `docs/INSTALL.md`.

## 14. Testing strategy

Current automated tests:

- dtype/shape/quantization/memory/thread pool
- CPU kernels vs double-precision references (scalar + AVX2)
- GGUF valid/malformed corpus
- tokenizer synthetic vocabulary + real llama.cpp token-ID reference
- sampler distributions, penalties, determinism, invalid inputs
- KV cache layout/bounds/accounting
- RoPE, causal attention, GQA
- independent Llama layer forward reference comparison
- Engine EOS/stop/streaming/cancel/context with synthetic GGUF
- real-model greedy generation + top-logprob comparison with llama.cpp
- direct quantized matmul vs dequantized F32 for legacy and K formats
- scalar vs AVX2 quantized output comparison
- invalid quantized scales and unsupported storage
- end-to-end real Q8_0/Q4_0/Q4_1/Q5_0/Q5_1/Q4_K/Q5_K/Q6_K inference
- mixed quantized-format model inference
- Vulkan device enumeration and GPU matmul vs CPU
- full GPU, hybrid, quantized-weight expansion and automatic selection on a
  real TinyLlama model
- benchmark API aggregation and validation
- process/system metrics

Not yet tested: 7B+ models, GPU quantized kernels, batched prefill, Hub,
installer, ASAN/Valgrind.

## 15. Recorded design decisions

| Decision | Rationale |
|---|---|
| Static Runtime library | no daemon/port, direct embedding |
| Memory mapping for GGUF | avoid model-size copies |
| Typed errors | actionable failures across Hub/CLI |
| Explicit model readiness | prevent unverified formats being shown as runnable |
| F32 reference first | correctness baseline before quantized kernels |
| Block-wise quantized compute | no full F32 expansion; 8GB/32GB constraint |
| F32 activations | prioritise accuracy over matching another engine's rounding |
| Format-specific capability flags | separate inspect/decode/direct/inference |
| llama.cpp as external reference only | independent engine, verified output |
| Scalar reference attention | correctness first; optimization later |
| Serialized Engine generation | one KV/workspace, simple correct state |
| Vulkan optional, dynamic loader | CPU-only builds and no SDK/import-lib dependency |
| GPU weights F32 for v1 | use existing quantized decode, avoid unfinished GPU quantized kernels |
| Full GPU or first-N hybrid | simple layer boundary, one hidden-state transfer per boundary |
| Per-token GPU dispatch | correctness before batched prefill |
| Win32 native Hub | no external GUI toolkit/runtime dependency |
