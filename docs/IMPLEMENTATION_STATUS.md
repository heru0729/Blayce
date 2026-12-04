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
| GPU prefix reuse | A | Full-GPU paged KV rewind; hybrid fallback |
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
| API chat/completions/models/health | A | Existing tests |
| API embeddings (pooled opt-in) | A/B | Experimental; not a dedicated embedding model |
| API structured output | A/B | Validated after generation; not constrained decoding |
| API stateful sessions | A/B | In-memory; shared Context planning |
| API model status | A | `/v1/models/{id}/status` |
| API model load/unload | D | Explicit 501 |
| Python SDK | A | Dependency-free; contract tests |
| TypeScript/C++ SDK | D | Planned |
| MCP/Agent framework | D | - |
| Official website | A/B | 28-page build/links/HTTP pass; visual/a11y manual |

## Verification snapshot

- CTest: 254/254.
- ASAN/UBSAN (Windows clang64, CPU): 201 passed, 19 skipped, 0 failed.
- Installed binaries refreshed; backup `nexus-developer-platform-backup-20261204-201701`.
- Shared tests: 22 (preferences/catalog/context/hardware).
- TUI tests: 13.
- TUI ConPTY UX: 57/57 checks.
- Hub: 9 UI + 1 surface; model-dependent two-turn test passed manually with
  `NEXUS_TEST_MODEL`.
- ASAN/UBSAN: changed targets only.
- Mistral-7B: not available, not measured.

## Known risks

1. Extractive summaries can omit a subtle instruction; UI labels them.
2. Hub history parsing is line-based; unusual transcripts may lose turns.
3. Hybrid GPU prefix reuse still falls back to full prefill.
4. Compression decisions are recomputed each turn; no persistent summary.
5. API Server sessions use the Context Manager; single stateless requests do not.
6. Real IME, Narrator, legacy Console, DPI, and Hub visual acceptance remain
   manual.
7. Full Linux sanitizer/rebuild, installer PATH E2E, and soak remain.

## Next work (highest value)

1. Mistral-7B benchmark with the fixed methodology.
2. Hybrid GPU KV rewind / prefix reuse.
3. KV cache quantization and speculative-decoding research.
4. Hub catalog explicit-download flow.
5. Model architecture coverage (qwen2 first).
6. TypeScript/C++ SDK and tool-calling design.
7. Full Linux sanitizer/rebuild, installer E2E, soak.
