# Compatibility Report (Phase 17)

Date: 2026-12-02
Branch: `development` (RC.4 baseline `7774b3f`)

## Platform status

| Platform | Build | Runtime validation |
|---|---|---|
| Windows 11 x64 | Yes (GCC 15.2.0 MinGW-w64) | Yes, AMD CPU/GPU real hardware |
| Windows 10 x64 | Expected by code, not tested in this session | No |
| Linux x86_64 | CPU-only CMake path exists; not built/validated in this session | No |
| macOS | Not supported/validated | No |
| ARM64 | Not built/validated | No |

CI workflow definitions for Windows and Linux CPU are added, but they were not
executed because this environment has no GitHub runner/remote configured.

## CPU

- x86_64 scalar/SSE/AVX/AVX2/FMA paths exist and are runtime-dispatched.
- AVX-512, VNNI, ARM NEON/SVE/SVE2 are **not implemented/validated**.
- CPU-only build and tests pass on AMD Ryzen 7 5700X.

## GPU

- AMD Vulkan is the only validated GPU backend.
- `enumerate_vulkan_devices()` now reports all enumerated devices and richer
   metadata (vendor/device ID, type, limits, heaps).
- NVIDIA/Intel Vulkan devices may enumerate but were not available for testing.
- CUDA, HIP/ROCm, Level Zero, oneAPI: not built or tested.
- Multi-GPU detection/planning exists; execution is not implemented.
- Vulkan KV is paged (128-position default) with page reuse, post-generation
  trimming, and flat fallback.
- API server supports SSE streaming and a bounded client worker pool; no TLS
  or parallel generations (Engine serializes).

## Models and tokenizers

Validated in RC.4/earlier:
- Llama architecture with SentencePiece BPE (`tokenizer.ggml.model=llama`).
- TinyLlama 1.1B, Mistral 7B, stories15M/260K.
- F32, Q8_0, Q4_0, Q4_1, Q5_0, Q5_1, Q4_K, Q5_K, Q6_K weights.

Not implemented/validated:
- GPT-2 BPE / tiktoken tokenizers.
- Qwen/Qwen2, Gemma, Phi graphs and their tokenizers.
- IQ/TQ quantizations, Q2_K/Q3_K/Q8_K, F16/BF16 inference.
- Sliding-window attention, RoPE scaling, non-causal graphs, bias tensors.
- 3B/8B/14B+ models beyond Mistral 7B.

The 1.0.0 support declaration must remain limited to the validated AMD
CPU/Vulkan Llama/Mistral scope.

## API surface

New in this branch:
- Separate `nexus-server` process with `/health`, `/v1/models`, `/v1/node`,
  `/v1/completions`, `/v1/chat/completions`.
- SSE streaming is implemented for `stream=true` over the HTTP socket; direct
  `handle_request()` calls have no sink and still return 501.
- Bounded worker pool with HTTP 503 backpressure; still no TLS and generation
  is serialized by the Engine.
- The public Engine/SDK headers remain source-compatible; fields were added to
  `ProcessMemoryInfo` and `VulkanDeviceInfo` without removing existing fields.

## File formats and data

- GGUF v3 Llama models only.
- Hub settings/benchmark/chat formats remain backward compatible.
- No model file migration is required.
- No API schema/version negotiation beyond the OpenAI-like path shape.
