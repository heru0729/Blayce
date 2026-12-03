# Competitive Roadmap

Date: 2026-12-04
Branch: `development`
Status: planning + implemented slices. No release/tag/push.

## P0 - Runtime, context, model range, API, integration

| Item | State | Next action |
|---|---|---|
| CPU prompt-prefix KV reuse | Implemented and tested | Measure on Mistral-7B; consider GPU rewind |
| Prefill cancellation | Implemented and tested | Add GPU dispatch timeout research |
| Unified context planning | Implemented (shared) | Use in API Server stateful sessions |
| Automatic context compression | Implemented (extractive) | Add optional model-generated summary with explicit opt-in |
| Context metrics in CLI/TUI/Hub | Implemented | Add screenshot/visual acceptance |
| Hub multi-turn context | Implemented | Verify long-conversation UX manually |
| Architecture coverage | Gap | Implement qwen2 inference next, then gemma2/phi3 |
| KV quantization | Gap | Start with CPU Q8 K/V prototype + numeric tests |
| GPU prefix reuse | Gap | Implement KV length rewind in Vulkan backend |
| Model catalog | CLI + shared data | Add Hub catalog page and approval-gated download |
| Hardware auto optimizer | Partial | Add explicit pre-load RAM/VRAM plan dialog |
| API embeddings/tools/structured output | Gap | Embeddings first (separate runtime path) |
| API model management | Gap | Add load/unload/status endpoints without weakening auth |
| CLI/GUI shared settings | Answer language done | Extend to reasoning/speed mode and context policy |

## P1 - Developer platform

1. `/v1/embeddings` using a supported GGUF embedding architecture.
2. Tool-call schema + permission model; no shell/file tool without approval.
3. JSON Schema constrained decoding or validated retry (must be measured).
4. MCP client only after tool permission model exists.
5. Python SDK generated from the HTTP contract.
6. Stateful chat/session REST API with explicit context budget.

## P2 - Deferred

- Multi-agent orchestration.
- Distributed inference and real multi-GPU (ADR 0003 keeps these out of 1.0).
- Plugin ecosystem.
- Advanced model evaluation dashboards.

## Dependency order

```text
Tokenizer/context metrics
  -> Context Manager / compression
  -> prefix/KV reuse
  -> GPU KV rewind
  -> KV quantization
  -> speculative decoding
  -> API stateful sessions
  -> tools/structured output
```

## Rules for the next phase

- Do not add a catalog entry without a verified repository, license, and
  explicit runtime status.
- Do not claim GPU support for a KV format until AMD Vulkan is measured.
- Do not make a model download automatic.
- Do not add a feature that cannot be disabled or bounded by memory.
- Every performance claim must include model, quantization, context, backend,
  warmup state, and measurement count.
