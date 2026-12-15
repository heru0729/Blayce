# NEXUS Support Matrix (1.0.0-rc.9)

This matrix reflects code paths that exist and are tested. Anything not listed
is unsupported, even if a future build might enable it.

## Inference contract

Enabled CPU inference:

- architectures `llama`, `qwen2`, `gemma2`, `phi3`
- tokenizer metadata `tokenizer.ggml.model = llama` (SentencePiece BPE,
  llama/gemma2/phi3) or `gpt2` with `tokenizer.ggml.pre = qwen2` or `deepseek-r1-qwen`
  (byte-level BPE, qwen2 / DeepSeek-R1-Distill-Qwen)
- F32 **or directly-supported quantized matmul weights**
  - Q8_0, Q4_0, Q4_1, Q5_0, Q5_1
  - Q4_K, Q5_K, Q6_K
- normalization tensors (`*_norm.weight`) must be F32
- bias tensors only where the architecture defines them (qwen2 q/k/v
  attention biases; optional phi3 fused/output biases)
- no unexpected extra tensors
- sliding-window attention and logit soft-capping for `gemma2`
  (alternating local/global layers), LongRoPE short/long factors for
  `phi3`; other RoPE scaling types are rejected
- tied embeddings (no `output.weight`) for `gemma2`/`phi3`
- GGUF v2/v3

`gemma2` and `phi3` CPU inference is validated on synthetic GGUF models
(graph wiring, soft-capping bounds, sliding-window masking, LongRoPE
factor selection, decode/prefill consistency). The real
Gemma-2-9B-it and Phi-3.5-mini-instruct GGUF files have **not** been run
yet, so real-model output quality is unverified.

Mixed models are accepted when each matmul/embedding tensor is F32 or one of
the supported quantized dtypes. F32 norms + quantized projections is the common
llama.cpp layout and is tested.

Enabled Vulkan inference adds (llama/qwen2 graphs only; `gemma2` and
`phi3` run on CPU — automatic backend selection falls back to CPU with
the reason recorded, and an explicit Vulkan request fails instead of
producing wrong GPU results):

- same Llama graph and weight formats
- quantized tensors are uploaded as packed GGUF blocks and decoded directly by the GPU GEMV shader
- full GPU or first-N-layer hybrid
- context <= 4096, `head_dim <= 128`
- single-token prefill/decode; CPU sampling

## Storage, conversion, and inference

| GGUF type | NEXUS dtype | Inspect | Dequantize to F32 | Direct CPU matmul | CPU inference | GPU inference |
|---|---|---|---|---|---|---|
| F32 (0) | `f32` | yes | copy | n/a (F32) | **yes** | **yes** |
| F16 (1) | `f16` | yes | yes | no | no | no |
| Q4_0 (2) | `q4_0` | yes | yes | **yes** | **yes** | **yes** (direct) |
| Q4_1 (3) | `q4_1` | yes | yes | **yes** | **yes** | **yes** (direct) |
| Q5_0 (6) | `q5_0` | yes | yes | **yes** | **yes** | **yes** (direct) |
| Q5_1 (7) | `q5_1` | yes | yes | **yes** | **yes** | **yes** (direct) |
| Q8_0 (8) | `q8_0` | yes | yes | **yes** | **yes** | **yes** (direct) |
| Q8_1 (9) | `q8_1` | yes | yes | no | no | no |
| Q4_K (12) | `q4_k` | yes | yes | **yes** | **yes** | **yes** (direct) |
| Q5_K (13) | `q5_k` | yes | yes | **yes** | **yes** | **yes** (direct) |
| Q6_K (14) | `q6_k` | yes | yes | **yes** | **yes** | **yes** (direct) |
| BF16 (30) | `bf16` | yes | yes | no | no | no |
| Q2_K/Q3_K/Q8_K | — | inspect only | no | no | no | no |
| IQ*, TQ*, repacked layouts | — | inspect only | no | no | no | no |
| I8/I16/I32/I64/F64 | — | inspect only | no | no | no | no |

`GgufModel::open` still rejects unsupported storage formats by default.
Inference-ready status reports a reason for any rejected dtype or unverified
tokenizer/graph combination.

## Architectures and tokenizers

| Architecture | GGUF inspection | Tensor access | CPU inference | GPU inference |
|---|---|---|---|---|
| llama | yes | yes | yes (F32/Q8_0/Q4_0/Q4_1/Q5_0/Q5_1/Q4_K/Q5_K/Q6_K) | yes (same formats, packed quantized GPU storage) |
| mistral | yes | yes | no (Mistral GGUF uses architecture `llama`) | no |
| qwen2 | yes | yes | yes | yes |
| gemma | yes | yes | no | no |
| gemma2 | yes | yes | yes (synthetic-validated; real file unverified) | no (CPU fallback) |
| phi2 | yes | yes | no | no |
| phi3 | yes | yes | yes (synthetic-validated; real file unverified) | no (CPU fallback) |
| unknown | generic parser only | if storage supported | no | no |

| Tokenizer metadata | Encode/decode | Inference |
|---|---|---|
| `tokenizer.ggml.model=llama` + scores + token_type | yes | yes (llama/gemma2/phi3; honours `tokenizer.ggml.add_space_prefix`) |
| same, with an extra unused `merges` array | yes (ignored) | yes |
| `tokenizer.ggml.model=gpt2` + `pre=qwen2`/`deepseek-r1-qwen` + merges | yes | yes (qwen2) |
| `tokenizer.ggml.model=gpt2` with another `pre` value | no | no |
| missing tokens/scores/token_type | no | no |

Chat templates (formatting supported; Mistral and ChatML validated on real models):

| Family | Detection | Formatting | Real-model validation |
|---|---|---|---|
| Mistral `[INST]` | yes | yes | yes (Mistral 7B vs llama.cpp) |
| ChatML | yes | yes | yes (Qwen2.5) |
| Llama 3 headers | yes | yes | no |
| Gemma turns | yes | yes | no |
| Phi-3 `<|system|>/<|user|>/<|assistant|>` | yes | yes | no |
| Raw / unknown | Raw fallback | yes | n/a |

## Quantized CPU compute specifics

- Weight storage is read in-place from the mmap; there is no full-tensor F32
  expansion at load or per matmul.
- Q8_0: direct int8-to-float AVX2/FMA dot with per-block half scale.
- Q4_0/Q4_1/Q5_0/Q5_1: nibble/high-bit unpack in SSE/AVX2 registers, int8 to
  float conversion, AVX2/FMA dot. Q4_1/Q5_1 add the block minimum term.
- Q4_K/Q5_K: 256-element super-blocks, integer unpack, 32-element sub-block
  scale/min; Q6_K: 16-element sub-blocks with signed scales.
- Scalar block decoder and scalar dot are the reference path.
- Output rows are distributed across the CPU thread pool.
- Embedding lookup dequantizes only the selected row for CPU; GPU upload
  expands the whole tensor to F32.
- Non-finite block scales are rejected with `Error(malformed_file)`.
- NEXUS does not quantize activations; llama.cpp may use quantized activation
  dot products. Small logit differences and occasional greedy divergence are
  expected and recorded.

## Backends

| Backend | Available | Notes |
|---|---|---|
| CPU scalar | yes | reference kernels |
| CPU AVX2 + FMA | yes, runtime-dispatched | quantized and F32 kernels |
| CPU thread pool | yes | quantized matmul parallelized over output rows |
| Vulkan full GPU | yes, measured on RX 9060 XT | packed Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/Q6_K or F32 weights, GPU KV, CPU sampling |
| Vulkan hybrid | yes | first N layers GPU, remainder CPU |
| Automatic selection | yes | full/hybrid/CPU based on VRAM |
| CUDA | no | not built; no NVIDIA GPU/toolchain in validation environment |
| HIP / ROCm | no | not built; no ROCm toolchain |
| Intel GPU backend | no | not built; no Intel GPU/toolchain |
| Metal | no | none |
| Multi-GPU | no | one GPU only; no validated implementation |

Vulkan is optional at build time (`-DNEXUS_ENABLE_VULKAN=OFF` builds a CPU-only
runtime). It is loaded dynamically at runtime; no Vulkan SDK/import library is
required.

## Inference operations

| Feature | CPU | Vulkan | Notes |
|---|---|---|---|
| Token embedding | yes | CPU lookup + GPU upload | GPU copy of hidden vector |
| RMSNorm | yes | yes | GPU shader |
| RoPE | yes | yes | GGML NORMAL adjacent-pair |
| Q/K/V projection | yes | yes | GPU GEMV (M=1) |
| GQA | yes | yes | GPU attention supports head_dim <= 128 |
| Causal attention | yes | yes | GPU shared-memory softmax |
| Softmax | yes | yes | inside attention shader |
| Attention output | yes | yes | GPU GEMV |
| SwiGLU FFN | yes | yes | GPU fused SiLU-mul |
| Output norm / LM head | yes | yes | full GPU; CPU in hybrid |
| KV cache | yes | yes | GPU device-local per layer |
| Sampler / EOS / stop / cancel | yes | CPU | GPU logits copied to CPU |
| Prefix cache across requests | no | no | full prompt prefill each call |
| Batched prefill | no | no | one token decode loop |
| Flash Attention | no | no | no claim |
| GPU quantized weights | n/a | **yes (Vulkan)** | packed block GEMV; CPU is reference |
| 7B validation | yes (Mistral 7B) | yes (Mistral 7B Q4_K_M) | 14B/8B/3B not validated |

## CLI

Implemented:

- `nexus --help`, `--version`, `info`, `config`
- `nexus runtime info`, `runtime selftest`
- `nexus backend list`, `backend test`
- `nexus models list`, `models import`, `models info`, `models verify`
- `nexus generate <model> --prompt ... [--backend auto|cpu|vulkan] [--gpu-layers N] [--chat] [--system TEXT] [--chat-template NAME] [--json] [--prompt -|--stdin]`
- Web GUI served by `nexus-server` (chat with streaming, model load/unload,
  model view, dashboard; see `gui/README.md`)
- `nexus benchmark <model>` (single-run measured values; same backend options)
- `nexus hardware` (CPU/RAM/Vulkan device)
- `nexus gpu info|selftest|benchmark`

Not implemented in the CLI:

- Engine Manager diagnostics beyond info
- GUI: catalog download UI (see `gui/README.md` for the full list)


## Tested models

| Model | Storage | Result |
|---|---|---|
| stories260K | F32 | Phase 3 reference, tokenizer/generation |
| stories15M | F32 | reference greedy/logprobs |
| stories15M.Q8_0 | F32 norms + Q8_0 | exact reference greedy on two prompts; top-5 logprob error <= 0.049 |
| stories15M.Q4_0 | F32 norms + Q4_0 | exact reference greedy on two prompts; top-5 logprob error <= 0.124 |
| stories15M.Q4_1 | F32 norms + Q4_1 | exact reference greedy on two prompts; top-5 logprob error <= 0.093 |
| stories15M.Q5_0 | F32 norms + Q5_0 | exact on one prompt; second differs at low-bit boundary; top-5 error <= 0.084 |
| stories15M.Q5_1 | F32 norms + Q5_1 | one prompt prefix 71/80 chars; top-5 error <= 0.106 |
| stories15M.mixed | F32 + Q8_0/Q4_0/Q4_1/Q5_0/Q5_1 | exact reference greedy on one prompt, prefix 44/75 on second |
| TinyLlama-1.1B Q4_0.output-q8 | F32 norms + Q4_0 + Q8_0 output | exact reference raw completion, 20 tokens |
| TinyLlama-1.1B Q5_0.output-q8 | F32 norms + Q5_0 + Q8_0 output | exact reference raw completion, 20 tokens |
| TinyLlama-1.1B Q4_K_M | F32 norms + Q4_K/Q6_K | exact reference raw completion, 20 tokens (CPU and full GPU) |
| TinyLlama-1.1B Q5_K_M | F32 norms + Q5_K/Q6_K | exact reference raw completion, 20 tokens |
| TinyLlama-1.1B Q6_K | F32 norms + Q6_K | exact reference raw completion, 20 tokens |
| TinyLlama-1.1B F32 | F32 | exact reference raw completion, 20 tokens (CPU and full GPU); 4-layer hybrid exact |
| TinyLlama-1.1B Q4_K_M full GPU | direct Q4_K/Q6_K | exact 20-token reference; 113.8 tok/s measured |
| TinyLlama-1.1B Q4_K_M hybrid 8/16 layers | direct Q4_K/Q6_K + CPU K | exact 20-token reference; 23.5/32.2 tok/s measured |
| Mistral-7B-Instruct-v0.3 Q4_K_M | direct Q4_K/Q6_K | exact 32-token llama.cpp reference; CPU 3.59 / GPU 24.37 tok/s |

TinyLlama source: TheBloke/TinyLlama-1.1B-Chat-v1.0-GGUF (Apache-2.0). The
published Q4_0/Q5_0 files had an unsupported Q6_K `output.weight`; only that
tensor was requantized to Q8_0 for those tests. K variants were produced locally
from the Q4_0 file with llama-quantize. The reference engine used the same
derived files. The files are not redistributed.

Real-model validation above covers `llama` and `qwen2` families.
`gemma2`/`phi3` are validated only on synthetic GGUF models so far; the
catalog Gemma-2-9B-it and Phi-3.5-mini-instruct files still need a
real-model run (greedy output sanity, tokenizer round-trip, long-context
LongRoPE behaviour) before their support is claimed as verified.
