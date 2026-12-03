# NEXUS Roadmap

Status as of 2026-12-01. A phase is not marked complete until its acceptance
criteria pass and the result is recorded with real measurements.

## Phase 1 — Project foundation: COMPLETE

- repository layout and CMake build
- C++20 library target `nexus_runtime`
- public interface, version, logging, typed errors
- CPU/OS information
- persistent thread pool
- GoogleTest integration
- CLI foundation

Acceptance: clean Release build with warnings as errors; CTest runs; library
usable without Hub or a server.

## Phase 2 — Runtime foundation: COMPLETE

- Tensor, Shape, DType, aligned MemoryPool with accounting
- read-only memory mapping
- GGUF v2/v3 parser, metadata, tensor directory, validation
- quantization decode: F32/F16/BF16/Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q8_1
- capability registry
- CPU Backend with scalar and AVX2 kernels
- F32 ops: matmul NN/NT, add, mul, scale, RMSNorm, LayerNorm, SiLU, GELU,
  softmax, dot
- CLI: runtime info, hardware, runtime selftest, models list/info/verify

Acceptance: 82 tests at the time; AVX2 vs scalar/double references; malformed
GGUF rejection; real GGUF inspected; CPU matmul measured.

## Phase 3 — Inference (F32 Llama CPU reference): COMPLETE

- GGUF SentencePiece BPE tokenizer for `tokenizer.ggml.model=llama`
- Sampler: greedy, temperature, top-k, top-p, repetition penalty, seed
- F32 KV cache per layer with capacity/accounting
- Llama reference transformer: embedding, RMSNorm, RoPE (GGML NORMAL),
  Q/K/V, GQA, causal attention, SwiGLU FFN, residuals, output norm, LM head
- strict weight/shape/F32/bias-free validation
- streaming Engine API: callback, EOS, stop sequences, max tokens, cancel,
  stats
- CLI `generate` and single-run `benchmark`
- readiness reporting that rejects unsupported models

Acceptance checked: 130/130 tests, tokenizer IDs and greedy text matched
llama.cpp, top-8 logprob max abs error 0.0019568, measured TTFT/RAM/KV/CPU.

## Phase 3.5 — Legacy quantized CPU inference: COMPLETE

- direct block-wise quantized matmul for Q8_0, Q4_0, Q4_1, Q5_0, Q5_1
- scalar reference + AVX2/FMA kernels, no full-tensor F32 expansion
- quantized token embedding row lookup
- mixed F32/quantized Llama graph
- real stories15M and TinyLlama models
- 138/138 tests at the time

## Phase 3.6 — K-quant CPU inference: COMPLETE

- Q4_K/Q5_K/Q6_K 256-element blocks, direct quantized kernels
- integer unpack + sub-block scale/min application
- mixed F32/legacy/K tensors
- real TinyLlama Q4_K_M/Q5_K_M/Q6_K generation matching llama.cpp
- 141/141 tests at the time

## Phase 4 — Vulkan backend and GPU transformer: COMPLETE

- dynamic Vulkan loader (`vulkan-1.dll` + volk), optional CMake build
- device enumeration, VRAM and compute-queue reporting
- compute context, shader pipelines, descriptors, fences, staging
- GEMV, RMSNorm, RoPE, GQA causal attention, residual add, SiLU-mul shaders
- device-local F32 weights and KV cache; quantized weights expanded on upload
- full-GPU Llama (all layers + attention + KV + final head)
- hybrid first-N-layers mode with CPU remainder
- automatic full/hybrid/CPU selection with VRAM reserve
- `nexus gpu info|selftest|benchmark`
- Runtime benchmark API (`benchmark.h`)
- real TinyLlama F32 and Q4_K_M generation matching llama.cpp
- 155/155 tests on the Vulkan build; CPU-only build passes and skips 8 GPU tests

Not included: GPU quantized storage/kernels, batched prefill, GPU sampling,
7B+ validation. See `docs/PHASE_4_REPORT.md`.

## Phase 5 — NEXUS Hub GUI and Chat: COMPLETE

- native Win32 desktop application directly linking Runtime (no localhost
  inference server)
- Dashboard with runtime/GPU/model status
- Chat view: load model, stream tokens, stop, clear, context and sampling
  controls, backend selection (auto/CPU/Vulkan, hybrid layer count)
- async generation so the UI never freezes
- honest unavailable states (no fake temperatures, GPU data, or tok/s)

Acceptance: full chat with a real model, token streaming, cancel, CPU and
Vulkan selection, and no UI freeze during load/generation.

## Phase 6 — Model Manager and downloads: COMPLETE

- list local GGUF files, sizes, architecture, quantization, readiness
- import/copy, delete, verify (checksum optional)
- download manager: URL, progress, pause/resume/cancel, checksum, license note
- resume across restarts where the server supports ranges
- explicit error states and disk-space checks

Acceptance: a real model can be downloaded or imported, verified, selected and
loaded through Hub without touching the CLI.

## Phase 7 — Hardware Monitor and Benchmark Center: COMPLETE

- CPU/RAM/process/GPU engine state from real APIs
- model load, TTFT, prefill/decode speed, RAM, GPU layer/VRAM usage
- benchmark runs persisted with model/backend/date, comparison view
- no estimated values presented as measured

Acceptance: benchmark results survive restart and match the Runtime API values.

## Phase 8 — Settings, persistence, optimization: COMPLETE

- settings storage (models directory, default backend, threads, context,
  theme, download directory)
- conversation/benchmark persistence with atomic writes
- first-run defaults and validation
- performance work only when correctness tests pass and improvements are
  measured (GPU quantized path, batched prefill, Flash Attention are candidates)

## Phase 9 — Installer and first-run setup: COMPLETE

- Windows installer and uninstaller
- install Runtime/Hub/CLI, Start Menu entry, optional model directory
- first-run setup: hardware check, Vulkan availability, models directory,
  backend default
- offline install/verification path
- uninstall preserves user models/settings by default

## Phase 10 — Final release validation: COMPLETE for 0.5.0

- clean Release build from scratch
- full test suite and CPU-only build
- real-model smoke tests on CPU and Vulkan
- offline verification (no network needed for inference)
- final documentation, licenses, support matrix, known limitations
- installer smoke test and final versioned artifact

## Phase 11 — GPU quantized inference: COMPLETE (Vulkan)

- Direct Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/Q6_K GEMV.
- Packed GGUF storage uploaded without F32 expansion.
- Q4_K_M TinyLlama 601 MiB GPU weights vs 3.85 GiB F32; 113.8 vs 55.3 tok/s.
- Real-model 20-token parity for all five tested quantized model variants.

## Phase 12 — Large models and cross-vendor validation: PARTIAL

- Mistral-7B-Instruct-v0.3 Q4_K_M validated on AMD CPU and Vulkan GPU.
- CPU 3.59 tok/s; GPU 24.37 tok/s at context 4096; 256 tokens stable.
- CPU context 8192/16384 validated; GPU context 8192 validated with Flash
  Attention. Vulkan KV remains flat.
- NVIDIA, Intel, ARM, 3B/8B/14B not validated.

## Phase 13 — Tokenizer and chat templates: PARTIAL

- Template detection/formatting: Mistral, ChatML, Llama 3, Gemma, Raw.
- Hub System Prompt and Template selector.
- Mistral chat formatting validated against llama.cpp.
- GPT-2 BPE/tiktoken tokenizer and Qwen2 graph not implemented.

## Phase 14 — Inference acceleration: COMPLETE (AMD CPU/Vulkan scope)

- GPU quantized GEMV and packed weight storage are implemented and measured.
- CPU and Vulkan batched prefill with sequential parity.
- Vulkan Flash Attention with online-softmax tiling and legacy fallback.
- Paged CPU KV cache with lazy allocation, free-list reuse, fragmentation and
  exception-safety tests. Vulkan KV remains flat and is not claimed as paged.
- GPU sampling for greedy/temperature/top-k/top-p with CPU fallback.
- Full-GPU token path removes intermediate hidden-state round trips; GPU
  sampling removes per-token logits readback.
- NVIDIA/Intel/ARM and multi-GPU remain unverified.

## Phase 15 — Multi-GPU: NOT IMPLEMENTED / NOT VALIDATED

- One AMD GPU available. No multi-GPU layer/tensor parallelism is claimed.
- No dummy multi-GPU behavior.
- Post-RC.4 update: detection, placement planning, CLI `gpu plan`, and unit
  tests were added; execution is still not implemented.

## Phase 16 — Optimization/stability: PARTIAL

- 7B 256-token GPU run, memory/VRAM measurements, Hub model unload before
  benchmark.
- Post-RC.4 update: Windows Clang64 ASAN/UBSAN, Linux ASAN/UBSAN/Valgrind, a
  2-hour model-switch soak, paged/trimmed Vulkan KV, process-wide GPU
  reservation, and VRAM/RAM budgets were added. Several-hour fragmentation
  stress remains open.

## Phase 17 — Security/license/QA: COMPLETE for available scope

- MIT license selected for NEXUS code.
- HTTP/HTTPS URL validation, download filename sanitization, SHA-256, settings
  clamps, explicit backend unavailability.
- No external audit or signed binaries.

## Phase 18 — 1.0.0 productization: RELEASE CANDIDATE

- 1.0.0-rc.4 Hub/Runtime/CLI/installer/docs.
- Official 1.0.0 withheld until NVIDIA/Intel/ARM/Multi-GPU and remaining
  tokenizer/optimization gaps are validated.

## Post-RC.4 Phase 15–21 development status

| Phase | Status | Notes |
|---|---|---|
| 15 Multi-GPU | PARTIAL (1.x) | detection + planning simulation; no multi-device execution/hardware |
| 16 Performance/Memory | PARTIAL | paged/trimmed Vulkan KV, process-wide reservation, VRAM/RAM budgets, DXGI shared display; 2-hour soak passed, several-hour/fragmentation stress open |
| 17 Cross-platform/Model | PARTIAL | Windows x64 GPU/CPU + Linux CPU; no GPT-2/Qwen/Gemma/ARM/Linux GPU |
| 18 Security/QA | PARTIAL | ASAN/UBSAN (Windows Clang64 + Linux), Valgrind (Linux), virtual-LAN/TLS (27 checks), Cppcheck, fuzz, CI graph validation; hosted CI and MSVC-ABI sanitizers missing |
| 19 Hub UI/UX | PARTIAL | dark theme/sidebar, copy/regenerate, History/export, Markdown, 8 HubUiTest tests, UIA/tab-order probes; physical DPI/Narrator manual |
| 20 Distributed | PARTIAL (1.x) | local API server + SSE + rate limit; P2P is 1.x |
| 21 Integration | PARTIAL | RC.9 Setup/SDK built/tested; final 1.0.0 gated by manual queue |
| 22 CLI TUI | PARTIAL | `nexus tui` full-screen/plain, streaming, models, sessions, JSON/stdin; real terminal/IME/Narrator acceptance open |

## Cross-cutting constraints

- Windows 11 x64 primary; Linux/macOS untested.
- AMD Vulkan first; NVIDIA/Intel untested.
- 8 GB VRAM and 32 GB RAM require quantized CPU inference or GPU F32/hybrid
  placement with explicit memory limits.
- Every performance claim must come from measured runs with conditions.
- Unsupported paths fail explicitly or fall back only where documented; they are
  never reported as available without a successful dispatch/generation.
