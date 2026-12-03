# NEXUS Project Progress

Last updated: 2026-12-03
Version: 1.0.0-rc.9 (development branch; RC.4 baseline preserved)
Release status: **Release Candidate** (not official 1.0.0; unvalidated vendors
remain).

## Current phase

**Phase 14 — Inference acceleration: COMPLETE (AMD CPU/Vulkan scope).**

Phases 11–14 and 17 have real validated results on AMD CPU/GPU. Phase 16 is
partial and Phase 15 (multi-GPU) is not implemented because the machine has one
GPU. NVIDIA/Intel GPU, CUDA, HIP/ROCm and ARM64 are not available, so no
cross-vendor claim is made.

## Post-RC.4 development (Phase 15–21)

| Phase | Status | Summary |
|---|---|---|
| 15 Multi-GPU | PARTIAL | real device metadata/enumeration; pipeline/tensor/hybrid planning + tests; **no multi-device execution** |
| 16 Performance/Memory | PARTIAL | paged/trimmed Vulkan KV + process-wide GPU reservation + VRAM/RAM budgets + DXGI shared budget display; 2-hour and 1-hour mixed CPU/Vulkan/low-VRAM soaks passed, several-hour/fragmentation stress open |
| 17 Cross-platform/Model | PARTIAL | richer Vulkan capabilities; Windows x64 only validated; no GPT-2/Qwen/Gemma |
| 18 Security/QA/Maintainability | PARTIAL | API server hardening, reliable 429/503 error delivery, fuzz smoke, Windows Clang64 ASAN/UBSAN, Linux ASAN/UBSAN/Valgrind, host-only virtual-LAN/TLS, CI graph validation; **hosted CI and MSVC-ABI sanitizers open** |
| 19 Hub UI/UX | PARTIAL | native dark/light redesign, seven pages, responsive Chat inspector, custom list headers/rows/buttons, empty state, onboarding, History/Models, API Server management, 8 HubUiTest tests, tab-order/UIA probes; physical per-monitor DPI and Narrator acceptance open |
| 22 CLI TUI | PARTIAL | `nexus tui` full-screen/plain modes, streaming, models, sessions, commands, status/metrics, JSON/stdin generation; real terminal/IME/Narrator acceptance open |
| 20 Distributed | PARTIAL | local API server + SSE streaming + `/v1/node` + Hub start/stop page; **no P2P discovery/auth/scheduler** |
| 21 Product Integration | PARTIAL | server built/tested; `NEXUS-1.0.0-rc.9` Setup/SDK produced and smoke-tested |

New components:
- `nexus-server` (`server/`): loopback HTTP API, `/health`, `/v1/models`,
  `/v1/node`, `/v1/completions`, `/v1/chat/completions`, SSE streaming, and a
  bounded worker pool.
- `multi_gpu.h/.cpp`: placement simulation, explicitly not executable.
- `nexus gpu plan`, `runtime memory`, richer `gpu info`.
- Hub dark theme/sidebar, copy/regenerate/edit-last/code-copy in
  `hub/src/main.cpp`.
- `path_from_utf8` / `path_to_utf8` for Windows Unicode paths.
- Linux CPU build and Clang/libFuzzer harnesses (`fuzz/`).

Actual gtest counts on this branch:
- Windows Vulkan runtime, all fixtures: 212 passed, 0 skipped (212 total;
  separate GGUF fuzz smoke 1/1).
- Windows Vulkan runtime, no model fixture: 179 passed, 33 skipped.
- Windows CPU-only runtime: 194 passed, 15 skipped (209 total).
- Linux CPU: 164 passed, 26 skipped (190 total).
- Hub core: 5/5; Hub UI automation: 9/9 (two invoke real model fixtures;
  includes Japanese core-label coverage).
- Windows Clang64 ASAN/UBSAN: 213/213 including fuzz, Hub core 5/5, Hub UI
  8/8 at that run (current development 9/9), CLI TUI 8/8.
- Host-only virtual LAN/TLS: 27/27 checks.
- Isolated-profile installer E2E: 25/25; installer recovery: 13/13.
- 30-minute API stress: 14,144 health + 354 generations, 0 errors, RSS 11.5–11.8 MiB.
- CLI TUI: 8 unit tests + 34 plain-mode checks; Windows CPU/Vulkan and Linux build.
- Workflow graph validator: PASS; `act -l`: 6 jobs. Hosted runner execution: NOT RUN.
- MSVC-ABI ASAN/UBSAN: BLOCKED (no MSVC CRT/SDK/runtime).
- Clean Windows 11 VM: NOT RUN.

The all-fixture run sets `NEXUS_TEST_MODEL=stories260K.gguf` together with the
TinyLlama and quant directories. The CPU-only build skips the 15 Vulkan/GPU tests
by design. The GGUF fuzz smoke passed separately.

## RC.1 quality verification

RC.1 was clean-built and fully tested. Two issues were found and fixed:

1. Hub settings Save did not propagate threads/context/backend to Chat until a
   Hub restart. Fixed; re-tested with 6 threads / 512 context.
2. CLI CMake still produced `-rc.1` while the Runtime header was `-rc.2`.
   Fixed; `nexus --version` reports 1.0.0-rc.2.

RC.2 was rebuilt, clean-built and re-tested: Vulkan 159/159, CPU-only 159 with
8 expected skips, real-model parity, Hub workflows, and installer
fresh/upgrade/uninstall with model/user-data preservation. Full report:
`docs/RC1_QUALITY_REPORT.md`, results: `docs/RC1_TEST_RESULTS.md`.

## Phase status

| Phase | Status | Summary |
|---|---|---|
| 1–10 | COMPLETE | CPU/GPU Llama, K-quants, Hub, installer, 0.5.0 |
| 11 GPU quantized | COMPLETE (Vulkan) | direct Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/Q6_K GEMV |
| 12 large models / vendors | PARTIAL | Mistral 7B CPU/GPU, 16K CPU; no NVIDIA/Intel/ARM |
| 13 tokenizer / chat templates | PARTIAL | Mistral/ChatML/Llama3/Gemma formatting; SentencePiece only |
| 14 acceleration | COMPLETE (AMD) | batched prefill, Flash Attention, paged CPU KV, GPU sampling, transfer reduction |
| 15 multi-GPU | NOT IMPLEMENTED | one GPU only; no fake claim |
| 16 optimization/stability | PARTIAL | 7B 256-token, memory/VRAM measured; 2-hour soak, Linux ASAN/Valgrind |
| 17 security/license/QA | COMPLETE (scope) | URL validation, clamps, SHA-256, MIT license, tests |
| 18 productization | RC.4 COMPLETE | RC installer/SDK/docs/build validation |

## Phase 11 evidence

- Vulkan shader decodes packed GGUF blocks directly.
- Supported: Q4_0, Q4_1, Q5_0, Q5_1, Q8_0, Q4_K, Q5_K, Q6_K.
- TinyLlama Q4_K_M full GPU:
  - 601 MiB GPU weights (vs 3.85 GiB F32)
  - ~0.5 s load (vs 6.8 s F32)
  - 113.8 tok/s (20-token measured; F32 was 55.3)
  - 20-token output exactly matched llama.cpp
- Q4_0 175.8 tok/s; Q5_0 151.9; Q5_K_M 84.4; Q6_K 60.8.
- All five tested formats passed direct-storage GPU tests.

## Phase 12 evidence

Mistral-7B-Instruct-v0.3 Q4_K_M (Apache-2.0, 4.37 GB):

- CPU context 4096, 64 tokens: 3.59 tok/s generation, 5.02 GiB peak.
- Full Vulkan GPU context 4096: 24.37 tok/s, 4.00 GiB weights + 1.00 GiB KV.
- Raw 32-token completion matched llama.cpp exactly.
- 256-token GPU generation completed.
- CPU context 8192/16384 loaded and generated.
- GPU context 8192 validated with Flash Attention; Vulkan KV supports paged
  physical pages with a flat fallback.
- No NVIDIA/Intel/ARM/3B/8B/14B validation.

## Phase 13 evidence

- Runtime `chat_template.h` detects Mistral, ChatML, Llama 3, Gemma.
- Exact formatting tests for all four + Raw.
- EngineInfo exposes detected template.
- Hub Chat has Template and System Prompt controls.
- Mistral chat completion with system prompt matched llama.cpp exactly for
  20 tokens.
- GPT-2 BPE / tiktoken-family tokenizers are not implemented.

## Phase 14 evidence

- CPU and Vulkan batched prefill; sequential-output parity on TinyLlama,
  stories15M Q4_0, and F32 test models.
- Vulkan Flash Attention online-softmax kernels; TinyLlama/Mistral greedy
  outputs unchanged, Mistral context 8192 executed.
- CPU paged KV: lazy pages, free-list reuse, fragmentation/exception tests;
  112 positions used 4.81 MiB (TinyLlama/512) and 28.00 MiB (Mistral/4096) vs
  22.00 MiB and 1.00 GiB capacity.
- GPU sampling matches the CPU sampler on identical logits; greedy CPU/Vulkan
  output is token-identical.
- Full-GPU transfer path: GPU sampling readback 512 B vs 7.81 MiB for CPU
  sampling on a 64-token TinyLlama run.
- Measured: TinyLlama Vulkan 64 tok 115.17→128.49 tok/s; Mistral 19.95→20.52;
  TinyLlama 338-token Vulkan prefill 118.33→201.53 tok/s; Mistral 20.14→25.69.
- Vulkan KV supports paged Flash Attention (128-position pages, flat fallback).

## Tests and builds

- Vulkan build: **212 tests, 212 PASS, 0 SKIP** with all fixtures configured;
  179 PASS / 33 SKIP without a model fixture.
- CPU-only build: **209 tests, 194 PASS, 15 SKIP** (GPU tests skipped by design).
- Linux CPU: 190 tests, 164 PASS, 26 SKIP.
- Hub core: 5 tests; Hub UI automation: 8 tests.
- Added: batched-prefill parity, Flash Attention, paged/trimmed KV,
  exception tests, process-wide reservation, SSE streaming, API queue
  backpressure, UTF-8 paths, GPU sampler parity, RC.4 regression coverage.

## RC artifact

```text
release\rc9\NEXUS-1.0.0-rc.9-Setup.exe
release\rc9\NEXUS-1.0.0-rc.9-SDK.zip
release\rc9\SHA256SUMS.txt
release\rc4\  (RC.4 Setup/SDK preserved unchanged)
```

RC.9 installer/offline/Hub-API/reinstall/uninstall verification results and hashes are
recorded in `docs/RELEASE_READINESS_REPORT.md` and
`release/rc9/SHA256SUMS.txt`.

## Backend status

| Backend | Compiled | Available | Validated |
|---|---|---|---|
| CPU AVX2/FMA | yes | yes | yes (AMD 5700X) |
| Vulkan | yes | yes | yes (AMD RX 9060 XT) |
| CUDA | no | no | no NVIDIA GPU/toolchain |
| HIP | no | no | no ROCm toolchain |
| Intel GPU | no | no | no Intel GPU/toolchain |
| Multi-GPU | no | no | one GPU only |

`nexus backend list/test`, `nexus info`, `nexus config`, `nexus models import`
are implemented. Unavailable backends report reasons and are not selectable.

## Security/license

- NEXUS original code: MIT (`LICENSE`).
- Download URL scheme restricted to HTTP/HTTPS.
- Download filename sanitization, `.part` atomic rename, optional SHA-256.
- Hub threads/context clamps.
- GGUF parser validation and malformed corpus tests remain.
- Third-party/model licenses documented in `docs/LICENSES.md`.
- No external security audit or signed binaries.

## Known limitations

- NVIDIA/Intel GPUs, CUDA/HIP/Intel backends: not built or validated.
- ARM64: not built or validated.
- Multi-GPU: not implemented.
- GPU context limit 4096; CPU long context works.
- GPU F32 weights path still exists for F32 tensors; quantized weights use
  packed storage.
- Vulkan KV pages are retained for reuse until Engine destruction; there is no
  explicit driver trim yet. Flat KV remains available as a fallback.
- GPU sampling falls back to CPU for vocab > 32768, top_k outside 1–128, or an
  active repetition penalty.
- Stochastic CPU/Vulkan token streams are not bit-identical because backend
  logits differ; greedy is exact.
- GPT-2 BPE/tiktoken tokenizers not implemented; Qwen2 graph not implemented.
- 3B/8B/14B models not validated.
- No 7B+ official cross-vendor performance claim.
- Hub download is direct-URL only.
- Windows Clang64 ASAN/UBSAN, Linux ASAN/UBSAN/Valgrind, and a 2-hour soak passed; Windows LeakSanitizer/Valgrind are unavailable. MSVC-ABI sanitizers are blocked; a clean Windows VM and real LAN/public CA remain manual.
- Git repository initialized; RC.2 baseline commit preserved.

## Immediately next (if continuing)

1. Implement CUDA/HIP/Intel backends on real hardware with toolchains.
2. Run a several-hour/fragmented paged-KV/RAM soak and cross-process GPU pressure tests.
3. Implement multi-GPU layer/tensor parallelism and validate.
4. Implement GPT-2 BPE/tiktoken tokenizers and Qwen2 graph/bias support.
5. Validate 3B/8B/14B models.
6. Run a several-hour soak; Windows Clang64 ASAN/UBSAN, Linux ASAN/UBSAN/Valgrind, virtual-LAN, and installer-recovery automation are complete. A clean Windows VM, MSVC-ABI sanitizer, hosted CI, and real LAN/public CA remain open.
7. Build final 1.0.0 only after the above are validated.

## Relevant docs

- `docs/PHASE_11_REPORT.md`
- `docs/PHASE_12_REPORT.md`
- `docs/PHASE_13_REPORT.md`
- `docs/PHASE_14_REPORT.md`
- `docs/PHASE_15_REPORT.md`
- `docs/PHASE_16_REPORT.md`
- `docs/PHASE_17_REPORT.md`
- `docs/PHASE_18_REPORT.md`
- `docs/FINAL_QUALITY_REPORT.md`
- `docs/RELEASE_NOTES_1.0.0.md`
- `docs/PHASE_5_10_REPORT.md`
- `docs/PHASE_4_REPORT.md`
- `docs/VULKAN_BACKEND.md`
- `docs/BENCHMARK_REPORT.md`
- `docs/HUB.md`
- `docs/TUI.md`
- `docs/INSTALL.md`
- `docs/LIMITATIONS.md`
- `docs/SUPPORT_MATRIX.md`
