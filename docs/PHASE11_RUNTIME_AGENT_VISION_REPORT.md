# Phase 11 窶・Runtime / GPU / Agent / Vision report

Date: 2026-12-06
Starting commit: `30321b6`
Branch: `development`

## Implemented in this phase

### Agent orchestration

Added `mcp/nexus_agent_orchestrator.py` with six tests:

- explicit task graph (`AgentTask`, `AgentTaskResult`, `AgentRun`)
- dependency ordering
- unknown dependency and cycle detection
- task-count limit
- result sharing through completed dependency results
- cancellation between tasks
- stop-on-error isolation
- JSON serialization for resume
- bounded, explicit tasks only; no fake automatic planner

The runner is injected, so the same coordinator can wrap `NexusMCPAgent`
without coupling the library to HTTP or the model client. NEXUS Runtime
serializes generation, so orchestration is intentionally sequential.

Tests: `python -m unittest` 竊・**24/24 MCP tests pass** (18 existing + 6 new).

### Runtime compatibility diagnostics

Unsupported model reasons now identify the concrete missing capability:

- qwen2: requires GPT-2 BPE tokenizer and attention bias support
- gemma2: requires Gemma2 soft-capping and graph
- gemma/phi2/phi3: requires the respective graph/tokenizer

Existing GGUF preflight already rejects malformed/truncated files, missing
architecture, unsupported tokenizer, unsupported tensor formats, F32-only norm
constraints, RoPE scaling, and bias tensors before allocation.

New test: `GgufModelTest.UnsupportedArchitectureExplainsBlocker`.

### Chat-side regression coverage

The previous pass already added `DroppedAttachmentShowsChipAndCanBeRemoved`;
it remains part of the Hub UI suite.

## Audited but not implemented

### Qwen2 / Gemma2 / Phi-3 inference

Blocked by real architecture work, not API wiring:

- Qwen2 needs GPT-2 BPE tokenizer, tokenizer merges, attention/output bias
  tensors, and a validated Qwen2 graph.
- Gemma2 needs its attention soft-capping and graph.
- Phi-2/Phi-3 need their tokenizer and graph.
- Current engine has one Llama transformer implementation and one
  SentencePiece tokenizer path.

No architecture was marked as supported. The registry still reports these as
metadata-only, and the UI/runtime reason is explicit.

### KV cache quantization

Not implemented. Current CPU/GPU KV is F32, CPU paged and GPU paged/trimmed.
No Q8/Q4 KV path, no measured memory saving to report.

### Speculative decoding

Not implemented. No draft model, no verification path, no measured speedup.

### GPU work

Validated:
- Vulkan on AMD RX 9060 XT
- CPU/full-GPU/hybrid Llama
- batched prefill
- paged KV
- CPU/GPU prefix reuse

Not implemented:
- CUDA/HIP/Intel kernels
- multi-GPU
- GPU dispatch cancellation inside a blocking driver call
- tiled high-throughput GEMM
- KV quantization on GPU

No NVIDIA/Intel hardware is available in this environment, so support cannot
be claimed.

### Vision

Not implemented end-to-end. There is no image encoder, projector, multimodal
token insertion, or image-capable model metadata path. The Hub rejects image
selection with an explicit unsupported message rather than corrupting binary
data or pretending success.

## Tests run

- Windows CTest: 290/290 CTest entries, 0 failed.
- Hub UI: 10/10 with stories260K.
- Hub surface: 3/3 + real Mistral Tool Approval E2E 407 s.
- Linux ASAN: 226/226, 0 failed.
- TUI: 13/13; UX script PASS.
- MCP: 24/24 (includes 6 orchestrator tests).
- Gguf unsupported-architecture diagnostic: PASS.
- Attachment drop/remove UI test: PASS.

## Git

- Branch: `development`
- Starting HEAD: `30321b6`
- No push, tag, release, or RC artifact change.
- No model/history deletion.

## Next work

1. Qwen2 tokenizer + bias + graph, validated against the local Qwen2.5 GGUF.
2. Gemma2/Phi3 graph work only after a model-specific reference harness exists.
3. KV quantization design + numerical comparison, then CPU path, then GPU.
4. Speculative decoding with a bounded draft model and acceptance tests.
5. CUDA/HIP/Intel only when hardware is available for validation.
6. Image encoder/projector and a real vision-capable model path.
7. Wire the multi-agent orchestrator into a CLI/UI with approval and logs.

