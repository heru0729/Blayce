# NEXUS Feature Parity Matrix

Date: 2026-12-04
Legend: **A** = implemented and tested, **B** = implemented but not fully
verified, **C** = partial, **D** = not implemented.
"Tested" means the repository has an automated test for the stated behavior; it
does not mean real-terminal, real-IME, or competitor-equivalent acceptance.

## Runtime and inference

| Feature | Status | Evidence / limitation |
|---|---|---|
| GGUF metadata inspection | A | Runtime tests, Hub model store |
| llama architecture inference (CPU) | A | Engine/tiny-model tests |
| llama architecture inference (Vulkan) | A | GPU tests when Vulkan/model available |
| qwen2 / gemma2 / phi3 inference | D | Metadata inspectable; architecture registry says inference not implemented |
| Quantized weight matmul (Q4/Q5/Q6/Q8) | A | Runtime tests |
| Paged KV cache | A | KV tests, page reuse stats |
| Prefill batching | A | Prefill tests |
| CPU prompt-prefix reuse | A | `EngineTest.ReusesCpuPromptPrefixWithoutChangingOutput` |
| GPU prompt-prefix reuse | A | Full-GPU paged KV rewind; hybrid falls back |
| KV quantization (F16/Q8/Q4) | D | Not implemented |
| Speculative decoding | D | Not implemented |
| Warmup API | C | Implicit first-run cost; no explicit warmup/API |
| Cancellation between decode tokens | A | Engine tests |
| Cancellation between prefill chunks | A | Prefill checkpoint code; tiny-model measured |
| Cancellation inside one blocking GPU dispatch | D | Driver call cannot be interrupted |
| Exact TTFT/prefill/decode stats | A | GenerationStats + benchmark |
| Prefix cache hit/miss stats | A | `cached_prompt_tokens`, `prefill_tokens` |

## Context intelligence

| Feature | Status | Evidence / limitation |
|---|---|---|
| Exact token counting | A | Runtime tokenizer + context tests |
| Context used/max/percent display | A | Shared formatter; TUI/Hub |
| 60/75/85/95 policy thresholds | A | Shared Context Manager tests |
| Automatic context compression | A (extractive) | TUI/Hub plan; no model-generated summary |
| Preserve constraints/decisions in summary | A (heuristic) | Keyword extraction tests |
| Original history retained | A | Compression never mutates input; saved sessions unchanged |
| Compression metrics | A | original/planned/removed/time in `/stats` and status |
| API Server context compression | D | Server handles one request; no cross-request history |
| Model-generated summary | D | Not implemented |
| Conversation persistence | A | TUI/Hub text sessions |
| Context warning before overflow | A | Warning/prepare/rebuild actions |
| Hard refusal when message alone exceeds context | A | TUI/Hub return a visible error before generation |

## Model management and catalog

| Feature | Status | Evidence / limitation |
|---|---|---|
| Local model scan/metadata | A | Hub/TUI/CLI |
| Load/unload/switch | A | TUI/Hub/CLI; Hub test |
| Import/delete local GGUF | A | Hub tests |
| Direct-URL download/resume/checksum | B | Implemented; server Range support varies |
| Verified reference catalog | A | 7 entries, shared tests |
| Catalog search/filter | A | CLI `/catalog`; Hub local-model filter only |
| Hub catalog view | A | Catalog toggle on Models; no one-click download |
| Hardware fit estimate / auto plan | A (estimated) | Shared catalog fit + `plan_hardware`; advisory |
| Model runtime support levels | A | Per-architecture status, catalog text |
| Favorites/search history | D | Not implemented |
| Model management REST endpoints | D | Only list/generate endpoints |

## CLI / TUI / Hub

| Feature | Status | Evidence / limitation |
|---|---|---|
| Slash completion/palette/argument completion | A | TUI tests + ConPTY |
| Differential redraw | A | ConPTY idle-clear check |
| Mouse-wheel scroll | B | Windows implementation; manual hardware check |
| Shift+Enter / Ctrl+J / IME guard | B | Automated key paths; real IME manual |
| `/lang` shared preference | A | Shared + ConPTY tests |
| `/catalog` | A | Shared + ConPTY tests |
| Context meter + compression notice | A | ConPTY compression test |
| Hub collapsed sidebar icons/tooltips | B | Source fix; Hub UI tests; visual manual |
| Hub page-switch flash fix | B | Double buffering + page sequencing; visual manual |
| Hub model search | A | Hub core filter test; UI control test |
| Hub multi-turn context | A | Two-turn Hub UI test with `NEXUS_TEST_MODEL` |
| Hub answer-language selector | A | Hub surface test persists `response_language` |
| History open/export/delete | A | Hub UI tests |
| API Server page/start/stop | A | Hub UI test |
| Per-message edit/regenerate | C | Edit last/regenerate last only |
| Chat bubbles/multi-agent UI | D | Not implemented |

## API and developer platform

| Feature | Status | Evidence / limitation |
|---|---|---|
| `GET /health` | A | Server tests |
| `GET /v1/models` | A | Server tests |
| `POST /v1/completions` | A | Server tests |
| `POST /v1/chat/completions` | A | Server tests |
| SSE streaming | A | Server tests |
| Bearer API key + LAN guard | A | Server tests/ADR |
| Request IDs/error codes | B | Existing server behavior; not reprofiled here |
| Embeddings | D | Not implemented |
| Tool calling | D | Not implemented |
| Structured outputs/JSON Schema | D | Not implemented |
| MCP | D | Not implemented |
| SDK | D | Not implemented |
| Model load/unload/download REST | D | Not implemented |

## Stability and delivery

| Feature | Status | Evidence / limitation |
|---|---|---|
| CTest suite | A | 232/232 at previous phase; refreshed in this phase |
| ASAN/UBSAN changed targets | A | TUI/shared/CLI rebuilt and run |
| Full clean ASAN rebuild | B | Not performed |
| Windows CPU/Vulkan | B | Tests; Mistral-scale hardware run absent |
| Linux build | B | Previous CI evidence; not rebuilt this phase |
| Installer compile | A | `makensis` exit 0 |
| Installer PATH E2E | D | Not run; manual queue |
| Long-duration soak | D | Not run |
| Competitor benchmark | D | Ollama/LM Studio not installed |
