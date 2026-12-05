# NEXUS Feature Parity Matrix

Date: 2026-12-05
Legend: **A** = implemented and tested, **B** = implemented but not fully
verified, **C** = partial, **D** = not implemented.
"Tested" means the repository has an automated test for the stated behavior; it
does not mean real-terminal, real-IME, or competitor-equivalent acceptance.

## Runtime and inference

| Feature | Status | Evidence / limitation |
|---|---|---|
| GGUF metadata inspection | A | Runtime tests, Hub model store |
| llama architecture inference (CPU) | A | Mistral-7B Q4_K_M: 2.76 tok/s, 4.33 GiB working set |
| llama architecture inference (Vulkan) | A | Mistral Full GPU: 18-19.7 tok/s; tested on RX 9060 XT 8 GB |
| llama architecture inference (hybrid Vulkan) | A/B | Mistral 8/32 layers: 3.5 tok/s; 1,218-token prefill 436.5 s |
| qwen2 / gemma2 / phi3 inference | D | Metadata inspectable; Qwen2.5 GGUF present, transformer inference not implemented |
| Quantized weight matmul (Q4/Q5/Q6/Q8) | A | Runtime tests |
| Paged KV cache | A | KV tests, page reuse stats |
| Prefill batching | A | Prefill tests |
| CPU prompt-prefix reuse | A | `EngineTest.ReusesCpuPromptPrefixWithoutChangingOutput` |
| GPU prompt-prefix reuse | A | Mistral Full GPU 89.74%, hybrid 8/32 90.24%; Greedy outputs matched |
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
| API Server context compression | C | Stateful sessions use Context Manager; stateless requests do not. 416/512 observed with system prompt preserved |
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
| Model management REST endpoints | A/B | Status/load/unload/cancel implemented; fixed startup context can reject smaller models |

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
| Hub tool approval / permissions | A | UI test executes clock only after approval; denial executes nothing; defaults off |
| Hub Tools page | A | Clock/echo/system-info permissions, rounds, timeout |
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
| Embeddings | A/B | Experimental pooled token embeddings; explicit opt-in |
| Tool calling | A/B | Prompt-based JSON; caller executes; Hub real-Mistral approval; 17/17 quality cases |
| Real-model tool quality | A | Mistral-7B-Instruct Q4_K_M 17/17; unnecessary echo, missing location, and wrong-type coercion corrected by policy + schema rejection |
| MCP external peer | A | 9/9 tests: reconnect, timeout, large response, malformed response, schemas, denial |
| Structured outputs/JSON Schema | A/B | Post-generation validation; no constrained decoding |
| MCP | A | Server, client, single-loop agent; 9 external-peer tests; multi-agent not implemented |
| SDK | A | Python, TypeScript, cross-platform C++ (WinHTTP / POSIX) |
| Model load/unload/download REST | A/B | Status/load/unload/cancel; no download endpoint; large-to-large zero-downtime switch unproven |
| Generation admission / backpressure | A | Strict FIFO; 1 active + 1 waiter default; 503 server_busy + Retry-After; disconnect removes the ticket; control plane independent |
| OpenAPI / API Explorer / metrics | A | OpenAPI 3.1 validator; browser E2E; Prometheus `/metrics` with disconnected counter |

## Stability and delivery

| Feature | Status | Evidence / limitation |
|---|---|---|
| CTest suite | A | Windows clean 289/289; Linux clean 225/225 |
| ASAN/UBSAN changed targets | A | Windows 232 Pass/20 Skip; Linux 171 Pass/28 Skip; SDK 3/3 |
| Full clean ASAN rebuild | A | Windows clang64 and Linux GCC |
| Windows CPU/Vulkan Mistral | A | CPU/full GPU/hybrid measured; 8 GB VRAM tested |
| Linux build | A | WSL Ubuntu CPU clean build/tests |
| Installer compile | A | `makensis` exit 0; Phase 4 dev installer rebuilt |
| Installer PATH E2E | A | Install/uninstall/reinstall/user-data/PATH verification passed |
| Long-duration soak | A | 30-minute Mistral API soak; see Phase 4 verification |
| Competitor benchmark | D | Ollama/LM Studio/llama.cpp not installed for equal-condition run |
