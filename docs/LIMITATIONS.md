# Known Limitations (1.0.0-rc.9)

This list is intentionally blunt. A missing item must not be presented as
working in UI, CLI output, documentation, or release notes.

## Inference scope

- Implemented transformer runtimes: `llama` (including Mistral weight
  layouts), `qwen2`, `gemma2`, and `phi3`.
- `gemma2` runs on CPU only: embedding scaling by sqrt(hidden),
  attention/final logit soft-capping from GGUF metadata, alternating
  sliding-window (even layers) and global attention, GeGLU, pre/post
  attention and FFN RMSNorms (GGUF norm weights already include the
  +1 of the HF form), GQA with a declared `attention.key_length`,
  NeoX RoPE, and tied embeddings. Validated on synthetic GGUF models
  only; the real Gemma-2-9B-it file has not been run yet.
- `phi3` runs on CPU only: fused `attn_qkv` and fused gate+up
  (`ffn_up`) projections (split layouts also accepted), optional
  biases, partial NeoX RoPE, and LongRoPE short/long factor tensors
  selected by allocated context versus
  `rope.scaling.original_context_length` (with
  `rope.scaling.attn_factor` on the long factors). Validated on
  synthetic GGUF models only; the real Phi-3.5-mini-instruct file has
  not been run yet, and long-context (>4k) behaviour is unverified.
- The Vulkan graph implements only the `llama`/`qwen2` switches.
  `gemma2`/`phi3` with automatic backend selection fall back to CPU
  with the reason recorded in the engine info/log; an explicit Vulkan
  request fails rather than silently producing wrong GPU results.
- `qwen2` runs on CPU and Vulkan (full-GPU and hybrid). The graph implements
  GPT-2 byte-level BPE (`tokenizer.ggml.pre=qwen2` or `deepseek-r1-qwen`), q/k/v attention bias,
  NeoX half-split RoPE, and the standard RMSNorm/SwiGLU/GQA decoder. Other
  `tokenizer.ggml.pre` values and tied-output Qwen2 models are rejected.
- The Vulkan path implements attention-bias broadcast and NeoX RoPE for both
  single-token decode and batched prefill. VRAM exhaustion falls back to CPU
  for automatic backend selection and fails explicitly for `--backend vulkan`.
- `gemma`, `phi2`, and `mistral` as a distinct architecture have no
  implemented transformer runtime in this build.
- Only models whose GGUF tokenizer is `tokenizer.ggml.model=llama`
  (SentencePiece BPE with scores/token_type; llama/gemma2/phi3, with
  `tokenizer.ggml.add_space_prefix` honoured) or `gpt2` with
  `pre=qwen2`/`deepseek-r1-qwen` are accepted.
- CPU inference supports F32 and directly-computed Q8_0, Q4_0, Q4_1, Q5_0,
  Q5_1, Q4_K, Q5_K, Q6_K matmul weights.
- GPU inference accepts the same formats and stores packed quantized weights;
  F32 tensors use the F32 path.
- Normalization tensors must be F32. F16/BF16/Q8_1 inference, Q2_K/Q3_K/Q8_K,
  IQ and TQ are not supported.
- For `llama`, bias tensors, unexpected extra tensors (for example
  `rope_freqs.weight`), RoPE scaling, sliding-window attention, and non-causal
  graphs are rejected. For `qwen2`, only `blk.N.attn_q/k/v.bias` are allowed;
  any other bias or extra tensor is rejected. For `gemma2`, bias tensors
  are rejected and the four per-layer norms are required. For `phi3`,
  only the documented optional biases and rope factor tensors are
  allowed beyond the decoder weights.
- Chat template formatting exists for Mistral/ChatML/Llama 3/Gemma/Phi-3.
  ChatML is validated with real Qwen2.5 (English and Japanese); Mistral
  is validated on a
  real model. Native tool-token calling is not implemented; prompt-based JSON
  tool calling is implemented and tested separately.
- `generate` is raw completion by default. `--chat`, `--system` and
- Mixed F32/quantized per-tensor graphs are accepted. The common F32 norms +
  quantized projection layout is tested; arbitrary mixtures are handled by the
  loader but not all combinations are individually benchmarked.
- NEXUS does not quantize activations. Its quantized matmul uses F32
  activations and dequantized block values. llama.cpp uses its own activation
  quantization; top logprob differences of roughly 0.02–0.13 and occasional
  greedy-token divergence were measured. This is not hidden.

## Quantized compute

- Q8_0/Q4_0/Q4_1/Q5_0/Q5_1 and Q4_K/Q5_K/Q6_K have direct CPU paths.
- K-quant kernels use integer unpack and per-sub-block scale/min; they do not
  expand a whole tensor to F32. They are still slower than the best legacy
  AVX2 kernels on some formats (see the benchmark report).
- Vulkan now decodes Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/Q6_K directly from
  packed GGUF blocks. F32 tensors still use the F32/transposed path.
- Vulkan Flash Attention uses tiled online softmax; context 8192 was validated.
  The legacy attention fallback is limited to context 4096 by shared memory.
- Batched prefill is implemented for CPU and Vulkan. GPU KV remains flat and
  preallocated; paged KV is CPU-only. GPU sampling supports any vocabulary
  size (the top-k mask is a global buffer) with top-k 1-128 for non-greedy
  sampling; repetition penalty or top-k outside that range uses CPU sampling.
- CUDA/HIP/Intel GPU kernels do not exist in this build.
- GPU matmul/GEMV uses a bandwidth-oriented reference kernel, not a tiled
  high-throughput GEMM. The 512³ reference shader measured 313 GFLOP/s, far
  below the hardware peak.
- No activation quantization and no fused attention/FFN beyond the single
  SiLU-mul fusion. Vulkan attention is Flash-style tiled online softmax.

## Not implemented in the Phase 12 audit

- KV cache quantization beyond opt-in F16 CPU storage (see below): GPU KV
  remains F32 and there is no Q8/Q4 KV storage.
- Speculative decoding beyond the opt-in greedy CPU path (see below): no
  acceptance sampling for non-greedy decoding. No speedup is claimed.
- Vision: there is no image encoder, multimodal projector (`mmproj`) loader,
  selection. The API returns HTTP 400 for multimodal content arrays instead of
  treating them as text. No vision GGUF/mmproj is present locally.
- Qwen2 GPU coverage is validated on the AMD RX 9060 XT (Vulkan 1.4). Other
  Vulkan devices, including NVIDIA and Intel, are not validated.
- Multi-agent: the bounded orchestrator and the `nexus_mcp_client --plan` CLI
  task planner or parallel model execution (the Runtime serializes generation).

## Model loading / memory

- GGUF weights are mmap-backed and read-only. CPU inference does not copy the
  whole model.
- CPU KV cache is paged and F32 by default; pages are allocated on demand and
  reused across generations. Opt-in F16 CPU KV storage
  (`kv_cache_dtype` / `--kv-cache-dtype f16`) halves the CPU KV footprint but
  changes numerics and is not yet validated on real models. GPU KV is F32,
  paged by default, and trimmed to the used pages after generation unless
  `gpu_kv_trim_after_generation=false`.
- Speculative decoding is opt-in, greedy-only, and CPU-only (draft model with
  the same tokenizer; see `docs/SPECULATIVE_DECODING.md`). Non-greedy
  speculative sampling, GPU draft/verification, and reasoning-cap support are
  not implemented, and real-model speedup is unmeasured.
- GPU weights and GPU KV cache are device-local; quantized weights keep their
  packed storage and F32 activations/workspaces add a few tens of MiB.
- Full GPU is practical only when the model plus its estimated full-context KV
  and scratch fits in the usable VRAM budget (device-local heap minus 512 MiB or
  10%, optionally capped by `--vram-budget-mib`). Otherwise NEXUS uses hybrid or
  CPU. In-process Engines share a reservation ledger; cross-process GPU use is
  still not tracked.
- `--ram-budget-mib` enforces an estimate of weights + CPU KV + workspaces. It
  does not shrink the workspace or account for shared GPU memory.
  and non-local shared GPU budget (process usage). These are OS budgets, not
  Vulkan allocations, and `shared_gpu_bytes` remains informational.
- There is no model sharding, paging, dynamic weight streaming or Multi-GPU.
  ADR 0003 scopes 1.0.0 to a single PC; multi-GPU execution and P2P are 1.x
  extension candidates, not 1.0.0 features.
- Mistral-7B Q4_K_M is validated on CPU, full GPU and hybrid. Qwen2.5-1.5B
  Instruct Q4_K_M is validated on CPU, full GPU and hybrid (Vulkan). 3B/8B/14B
  and larger are not validated. A 7B F32 model still needs about 28 GB VRAM, so
  quantized weights or CPU/hybrid are required on 8 GB cards.

## Vulkan / GPU

- Vulkan is optional at build time and loaded dynamically at runtime.
- GPU attention supports `head_dim` up to 128; context 8192 was validated with
  Flash Attention.
- Prompt prefill is batched on CPU and Vulkan. The Vulkan prefill path supports
  full-GPU execution; hybrid prefill remains token-by-token for CPU layers.
- Tokenization and scheduling stay on the CPU. GPU sampling keeps logits on the
  device and reads back an 8-byte result; CPU sampling fallback still copies
  logits once per token.
- Full GPU runs all layers on one device. Hybrid is a simple first-N-layer
  split, not a tuned per-node placement or automatic profiling.
- No GPU timestamp per-op profiler; timings are whole-token wall-clock.
- No validation layers in release; a 2-hour stability soak passed, but no
  multi-hour/several-hour thermal or fragmentation soak.
- AMD RX 9060 XT is the only validated GPU. NVIDIA/Intel GPUs, ARM64 and
  Multi-GPU are not validated; CUDA/HIP/Intel backends are not built.
- Vulkan device enumeration can list other Vulkan devices, but inference
  placement uses one device.
- If Vulkan initialization fails under `automatic`, NEXUS falls back to CPU
  with a log warning. Explicit `--backend vulkan` fails instead of silently
  changing behavior.

## CPU inference performance

- Generation is memory-bandwidth-bound for large models.
- Quantized matmul is parallelized over output rows; small matrices may not
  saturate all cores.
- K-quant performance depends on format and block count; measured numbers are
  in `docs/BENCHMARK_REPORT.md`.
- No NUMA tuning, huge-page tuning, or CPU affinity control.

## Engine / API

- One Engine serializes generation with a mutex; concurrent `generate()` calls
  do not run in parallel.
- Prefix reuse is implemented for CPU and GPU; reused tokens require an
  identical leading prompt and are reported in Runtime stats. There is no
  persistent conversation-state store beyond that prefix cache.
- Only one context length/KV capacity per Engine.
- Cancellation is checked between tokens, not inside a long kernel.


## CLI / benchmark

- `nexus benchmark` is a single-run measurement, not a statistically controlled
  suite.
- `nexus gpu benchmark` measures only the reference matmul shader, not token
  generation.
- The Web GUI has a dark theme only; a light theme is not implemented.
- GUI conversations are stored in the browser (localStorage); saved
  `.txt` conversations can be imported but are not written back.
- Installer model downloads cover only the verified catalog entries; models
  whose file list could not be confirmed are shown as references without a
  download URL, never with a guessed one.
  history in `benchmarks.tsv`.
- No automatic upload of telemetry; nothing is sent to a network service.

## Data / security / quality

- No sandboxing of downloaded models; users must verify sources and licenses.
- Model files are memory-mapped read-only. The installer verifies SHA-256 and
  exact size before a downloaded model is registered; manually imported models
  are not re-hashed at load time.
- Download checksum verification is mandatory for installer downloads; HTTPS
  uses standard Windows certificate validation, with no certificate pinning.
- Model files are not signed or sandboxed; verify sources and licenses.
- Release executables and the installer are not Authenticode signed. Defender
  custom scans completed without a reported threat; SmartScreen reputation is
  untested. See `docs/CODE_SIGNING.md`.
- Japanese output quality is model-dependent. Mistral 7B produced usable
  Japanese in the automated set; TinyLlama did not answer in Japanese. See
  `docs/JAPANESE_QUALITY_REPORT.md`; native-speaker review remains manual.
- Windows ASAN/UBSAN passes with the MSYS2 Clang64 toolchain. Windows
  LeakSanitizer and Valgrind are unavailable; Linux ASAN/UBSAN and Valgrind
  were run for leak detection. MSVC-ABI ASAN/UBSAN is **BLOCKED** because the
  MSVC CRT/SDK and MSVC sanitizer runtime are not installed; see
  `docs/MSVC_ABI_SANITIZER.md`.
- A 2-hour four-phase TinyLlama/Mistral soak passed, but no several-hour
  thermal/fragmentation soak was run. Mistral 7B completed 256 tokens on GPU;
  CPU context 16384 was loaded/generated. A 30-minute API client stress
  (14,144 health + 354 generations, 0 errors) passed after the server error-path
  fix; it is CPU-only and does not measure GPU/KV/thermal behavior.
- Host-only virtual-LAN/TLS tests pass (27 checks), including 429/503 delivery,
  SSE, disconnect/reconnect, and certificate rejection. A real second host,
  public CA, and production proxy deployment remain untested.
- Administrator CLI smoke tests are automated; Japanese IME, Narrator,
  and SSH terminal differences remain manual.
- Vulkan KV is flat and fully preallocated; CPU KV is paged. GPU context 8192
  was validated; CPU long context works.
- CPU temperature is not reported; no supported sensor API is wired.
- Windows 11 x64 is the primary target; Linux/macOS are untested.

## Public repository

- The public `development` history removed tracked `learning/` reference data
  and RC2-RC8 Setup/SDK binaries. RC9 and `release/dev` remain; RC2-RC8
  `SHA256SUMS.txt` files are retained and the binaries are backed up outside
  the repository.
- Local tags and the non-development branches still reference pre-cleanup
  commits. They are not pushed; pushing them would reintroduce the removed
  blobs.
- `query_gpu_memory_budget()` distinguishes whether each DXGI memory segment
  query succeeded (`local_segment_available`,
  `non_local_segment_available`). A successful query may legitimately report a
  zero budget.

## Test coverage gaps

- GPU tests require a Vulkan device and real TinyLlama files; they skip on
  machines without them.
- Benchmark coverage now includes a synthetic tiny-model run; the real-model
  benchmark still requires `NEXUS_TEST_MODEL`.
- No fuzzing of GGUF metadata or shader inputs.
  minimum-size bounds, onboarding, tab-chain structure, and real model
  generation, offline verification, uninstall, isolated-profile data paths,
  interrupted install/uninstall, corrupted-file repair, invalid paths, and
  ACL-denied targets. Physical per-monitor DPI, Narrator, Japanese IME, and a
  clean Windows VM remain manual/NOT RUN.
