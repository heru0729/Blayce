# Phase 12 — Runtime and performance report

Date: 2026-12-06
Starting commit: `5b565ea`
Branch: `development`

## What was implemented and verified

### Qwen2 runtime (CPU)

Real inference works end-to-end with the local
`.cache/models/qwen15b/qwen2.5-1.5b-instruct-q4_k_m.gguf`
(1.04 GiB, Q4_K/Q6_K, 28 layers, 151,936-token vocabulary).

Implemented pieces:

- GPT-2 byte-level BPE tokenizer (`tokenizer.ggml.model=gpt2`).
- Qwen2 pre-tokenizer (`tokenizer.ggml.pre=qwen2`) with contraction,
  letter/number/punctuation/whitespace splitting and byte-level merges.
- `tokenizer.ggml.merges` parsing and ranked BPE application.
- Special-token scanning for `<|im_start|>`, `<|im_end|>`, `<|endoftext|>`,
  tool/FIM tokens, etc.
- q/k/v attention bias tensors (`blk.N.attn_q.bias`, `attn_k.bias`,
  `attn_v.bias`) in both single-token and batched-prefill paths.
- GPT-NeoX half-split RoPE for Qwen2 (Llama keeps adjacent-pair RoPE).
- GGUF preflight and diagnostics updated for Qwen2; the registry now reports
  `qwen2` inference as implemented.
- ChatML chat template is used for Qwen2 and was validated on a real model.

Tokenizer correctness was checked against the bundled llama.cpp
`llama-tokenize` reference:

- `Hello world` → `[9707, 1879]`
- `1234 5678` → `[16, 17, 18, 19, 220, 20, 21, 22, 23]`
- the full 30-token ChatML prompt
  `<|im_start|>system ... <|im_start|>assistant\n` matched exactly.

Real generation checks (greedy, temperature 0):

| Prompt | Output |
|---|---|
| What is 2+2? Answer with one word. | `4` |
| Name the capital of Japan. Answer with one word. | `Tokyo` |
| What is the capital of France? | `The capital of France is Paris.` |
| 「ありがとう」を英語に翻訳してください。 | 「ありがとう」は英語で "thank you" です。 |
| 日本語で自己紹介を一文でしてください。 | 私はAIアシスタントで、あなたの質問に答えたり、必要な情報を提供したりします。 |

The first implementation used adjacent-pair RoPE and produced `Tok`/truncated
answers; switching Qwen2 to NeoX half-split RoPE fixed it. This is why the
real-model assertion expects `Tokyo`, not just non-empty text.

### Multi-agent CLI integration

`mcp/nexus_agent_orchestrator.py` (from Phase 11) is now reachable from the
MCP agent CLI:

```powershell
python mcp/nexus_mcp_client.py --plan mcp/agent_plan.example.json \
  --allow-remote-tools --run-log run.json
```

- explicit task graph with dependency ordering and cycle detection
- prerequisite result text is injected into dependent task prompts
- per-task role, model, and `max_tokens`
- `--max-tasks`, `--continue-on-error`, `--run-log`
- Ctrl+C sets a cancellation event between tasks/tools
- approval/allowlist/timeout behavior of `NexusMCPAgent` is unchanged
- new tests: plan JSON loading (valid/invalid) and a full plan-CLI integration
  test against the stub API + real MCP subprocess

The Hub UI is not wired to the task graph.

### Vision handling

- No vision GGUF or `mmproj` projector exists locally, and none was downloaded.
- The API now has a regression test that a multimodal content array
  (`text` + `image_url`) returns HTTP 400 with a clear "content must be a
  string" error instead of silently treating it as text.
- Hub already rejects image selection explicitly.
- No image encoder, projector, token insertion, or image-capable runtime path
  was added. Vision remains unimplemented.

## Measured performance

Environment:

- Windows 11, MinGW-w64 Release build `build-phase4-final`
- CPU: 8 threads
- GPU: AMD Radeon RX 9060 XT (Vulkan 1.4, 7.95 GiB device-local)
- Model: Qwen2.5-1.5B-Instruct Q4_K_M (1.04 GiB)
- `nexus benchmark`, greedy, 32 new tokens, `--prefill-batch 64`
- Values are the median of 3 runs.

| Workload | Prompt tokens | TTFT | Prompt tok/s | Generation tok/s | Working set | KV capacity |
|---|---:|---:|---:|---:|---:|---:|
| short, ctx 2048 | 21 | 1,310.8 ms | 16.03 | 12.38 | 1,014 MiB | 112 MiB |
| short, ctx 8192 | 21 | 1,283.9 ms | 16.37 | 12.06 | 1,014 MiB | 448 MiB |
| long, ctx 8192 | 370 | 23,402.5 ms | 15.81 | 10.60 | 1,014 MiB | 448 MiB |

Model load was 70-108 ms. Qwen2 used 0 VRAM and 0 % GPU because this build
routes attention-bias models to the CPU.

Reference on the same machine, same model, CPU 8 threads, bundled llama.cpp
`llama-bench`:

| Engine | pp512 | tg32 |
|---|---:|---:|
| llama.cpp b12859 (CPU) | 252.40 tok/s | 24.29 tok/s |
| NEXUS Qwen2 (CPU) | ~15.8-16.4 tok/s (short prompt) | ~12.1-12.4 tok/s |

This is an honest gap, not an improvement claim: NEXUS prefill is roughly 16x
slower and decode roughly 2x slower than llama.cpp for this model. The
bottleneck is the generic per-output quantized dot-product path; a multi-row
AVX2 quantized GEMM is not implemented. No before/after comparison is possible
for Qwen2 because it did not run at all before this phase.

Existing Vulkan Llama/Mistral inference was re-checked for regression after the
graph changes: `gpu selftest` PASS and a Mistral Q4_K_M hybrid run
(18/32 layers) produced coherent text. That run was not a controlled benchmark.

## Tests

- Windows CTest: **296/296**, 0 failed, with `NEXUS_TEST_QWEN_MODEL` set.
- Linux ASAN/UBSAN CTest: **232/232**, 0 failed.
- MCP: **27/27** (18 original + 8 orchestrator + 1 plan-CLI integration).
- New C++ tests:
  - 4 synthetic GPT-2 tokenizer tests (merges, whitespace, contractions,
    special tokens, error cases)
  - 1 Qwen2 real-model test (load, tokenizer ground truth, round trip,
    greedy `Tokyo` generation)
  - 1 NeoX RoPE reference test
  - updated unsupported-architecture diagnostic test
  - 1 API multimodal-rejection test
- Real Japanese and English Qwen2 generation was inspected from UTF-8 output,
  not from a legacy console code page.

## Not implemented

These are not complete and are not claimed:

- Gemma2 and Phi-3 inference. No local GGUF exists, and no graph/tokenizer was
  added or validated. Small-model download was not performed without approval.
- Qwen2 on Vulkan. Bias broadcast and NeoX RoPE are CPU-only; `--backend
  vulkan` fails explicitly for Qwen2.
- KV cache quantization (Q8/Q4). KV remains F32.
- Speculative decoding.
- Multi-agent Hub UI, task-creation UI, dependency graph view, and run-history
  UI. Only the CLI plan mode exists.
- Automatic task planning or parallel model execution.
- Vision encoder/projector/multimodal path.
- CUDA/HIP/Intel GPU kernels. No validation hardware is available.
- Multi-GPU.
- Mixed-DPI/IME/Narrator/clean-VM acceptance.

## Changed files

Runtime:
- `engine/include/nexus/runtime/tokenizer.h`
- `engine/include/nexus/runtime/gguf.h`
- `engine/src/tokenizer/tokenizer_internal.hpp` (new)
- `engine/src/tokenizer/tokenizer_factory.cpp` (new)
- `engine/src/tokenizer/gpt2_bpe_tokenizer.cpp` (new)
- `engine/src/tokenizer/sentencepiece_tokenizer.cpp`
- `engine/src/gguf/gguf_model.cpp`
- `engine/src/gguf/registry.cpp`
- `engine/src/transformer/attention.hpp`
- `engine/src/transformer/attention.cpp`
- `engine/src/transformer/llama_model.hpp`
- `engine/src/transformer/llama_model.cpp`
- `engine/src/engine/engine.cpp`
- `engine/CMakeLists.txt`

Tests:
- `tests/test_qwen2.cpp` (new)
- `tests/test_transformer_math.cpp`
- `tests/test_gguf.cpp`
- `tests/test_api_server.cpp`
- `tests/CMakeLists.txt`

Agent:
- `mcp/nexus_agent_orchestrator.py`
- `mcp/nexus_mcp_client.py`
- `mcp/test_nexus_agent_orchestrator.py`
- `mcp/test_nexus_mcp_client.py`
- `mcp/agent_plan.example.json` (new)
- `mcp/README.md`

Docs:
- `docs/IMPLEMENTATION_STATUS.md`
- `docs/LIMITATIONS.md`
- `docs/UNIFIED_DEVELOPMENT_PROGRESS.md`
- `docs/PHASE12_RUNTIME_PERFORMANCE_REPORT.md` (this file)


## Security re-audit

- `scripts/verify-phase4-security.py` was re-run: **passed** (local checks
  including LAN auth, path handling, and secret exposure).
- New GGUF tokenizer inputs are length-delimited strings. UTF-8 is strictly
  validated, malformed/empty tokens and malformed merge rules are rejected, and
  merge rules containing an embedded NUL are rejected to avoid key ambiguity.
  Tokenization has no code execution, filesystem writes, or allocation driven by
  a value other than the already-parsed GGUF array sizes.
- Qwen2 attention biases are restricted to `blk.N.attn_q/k/v.bias`; any other
  bias or unexpected tensor is rejected before allocation.
- The multi-agent plan loader accepts JSON only, validates task shapes/types,
  caps tasks at 8 by default (64 maximum on the CLI), and does not `eval` any
  content. Non-interactive prompt/plan runs still require the explicit
  `--allow-remote-tools` approval flag; the existing MCP approval, allowlist,
  and timeout behavior is unchanged. Ctrl+C only sets a cancellation event.
- The API rejects multimodal content arrays with HTTP 400 before generation.
- No new third-party dependency, secret, credential, model download, or network
  service was added.
- Not performed: third-party CVE scan (no dependency changes), external
  penetration test, clean-VM/UAC/Defender acceptance.
