# Implementation Status

Date: 2026-12-04
Legend: **A** implemented/tested, **B** implemented/unverified, **C** partial,
**D** not implemented. Tests do not replace manual terminal/IME/DPI acceptance.

## Runtime

| Item | State | Notes |
|---|---|---|
| llama CPU inference | A | Existing + tests |
| llama Vulkan inference | A/B | Tests require Vulkan hardware/model |
| qwen2/gemma2/phi3 inference | D | Metadata only |
| Batched prefill | A | CPU/Vulkan paths |
| Paged KV | A | CPU/Vulkan |
| CPU prefix reuse | A | Exact output equality, token cap, cancellation test |
| GPU prefix reuse | A | Full-GPU and hybrid 1/5-layer Vulkan rewind; identical greedy output test |
| KV quantization | D | - |
| Speculative decoding | D | - |
| Warmup API | C | First-run cost only |
| Prefill cancellation | A | New |
| Decode cancellation | A | Existing |
| GPU dispatch cancellation | D | Blocking driver call |
| Cache/TTFT stats | A | New fields |

## Shared services

| Item | State | Notes |
|---|---|---|
| Answer language | A | `preferences.ini` |
| Context plan/thresholds | A | Reserve-aware, target ratio, extractive |
| Context metrics | A | Used/max/percent/near-limit |
| Model catalog metadata | A | 7 verified references |
| Catalog Hub UI | A | Models page Catalog toggle; no one-click DL |
| Hardware auto plan | A/B | Shared `plan_hardware`; advisory/estimated |

## Clients

| Item | State | Notes |
|---|---|---|
| TUI context compression | A | Request-time, original history preserved |
| TUI prefix-cache display | A | `/stats`, status |
| TUI `/lang`, `/catalog` | A | ConPTY tested |
| TUI differential redraw | A | Idle no full clear |
| TUI mouse wheel | B | Source implemented; manual check |
| Hub multi-turn context | A | Two-turn test with model |
| Hub context meter/compression | A | Shared policy |
| Hub model/installed filter | A | Core + UI tests |
| Hub page/white-flash fix | B | Double buffer + sequencing; visual check required |
| Hub sidebar icons/tooltips | B | Source fix; visual check required |
| Hub catalog view | A | Models page toggle; no one-click download |
| Hub Dashboard/Logs/About | A/B | Controls + bounds/UI tests; visual acceptance pending |
| Hub Performance/Developer API labels | A | Renamed with existing pages |
| API chat/completions/models/health | A | Existing tests |
| API embeddings (pooled opt-in) | A/B | Experimental; not a dedicated embedding model |
| API structured output | A/B | Validated after generation; not constrained decoding |
| API stateful sessions | A | In-memory default; optional JSON-file persistence |
| API tool calling | A | Prompt-based JSON protocol; caller executes |
| API model status | A | `/v1/models/{id}/status` |
| API model load/unload/cancel | A/B | Owning CLI server; cooperative cancellation at phase boundaries |
| Python SDK | A | 7 contract tests |
| TypeScript SDK | A | 6 tests; local package generation |
| C++ SDK | A/B | 3 WinSock stub tests; Windows/WinHTTP only |
| MCP server | A | 6 tests; stdio tools/resources |
| MCP client/agent framework | D | - |
| Official website | A/B | Phase 2 content synced; 28-page build/links/HTTP pass; visual/a11y manual |

## Verification snapshot

- CTest: 271/271.
- ASAN/UBSAN (Windows clang64, CPU): 214 passed, 20 skipped, 0 failed.
- Installed binaries refreshed; backup `nexus-phase2-backup-20261204-212237`.
- Python SDK: 7/7; TypeScript SDK: 6/6; C++ SDK: 3/3; MCP: 6/6.
- Shared tests: 22 (preferences/catalog/context/hardware).
- TUI tests: 13.
- TUI ConPTY UX: 57/57 checks.
- Hub: 9 UI + 2 surface; added Dashboard/Logs/About and updated navigation tests.
- Mistral-7B: not available, not measured.

## Known risks

1. Extractive summaries can omit a subtle instruction; UI labels them.
2. Hub history parsing is line-based; unusual transcripts may lose turns.
3. Context/TTL eviction and cross-process session writers are not implemented.
4. Compression decisions are recomputed each turn; no persistent summary.
5. API Server sessions use the Context Manager; single stateless requests do not.
6. Real IME, Narrator, legacy Console, DPI, and Hub visual acceptance remain
   manual.
7. Full Linux sanitizer/rebuild, installer PATH E2E, and soak remain.

## Next work (highest value)

1. Mistral-7B benchmark with the fixed methodology.
2. KV cache quantization and speculative-decoding research.
3. Hub catalog explicit-download flow and full visual/a11y acceptance.
4. Model architecture coverage (qwen2 first).
5. MCP client/agent loop and TS/C++ SDK polish.
6. Full Linux sanitizer/rebuild, installer E2E, soak.
