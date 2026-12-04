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
| Hub Dashboard/Logs/About/Tools | A/B | Controls, bounds, and tool approval UI tests; visual acceptance pending |
| Hub Performance/Developer API labels | A | Renamed with existing pages |
| Hub tool approval/permissions | A | Per-call approval; default all off; clock/echo/system info only |
| API chat/completions/models/health | A | Existing tests |
| API embeddings (pooled opt-in) | A/B | Experimental; not a dedicated embedding model |
| API structured output | A/B | Validated after generation; not constrained decoding |
| API stateful sessions | A | JSON persistence, backup/recovery, process lock, concurrent tests |
| API tool calling | A | Prompt-based JSON protocol; caller executes |
| API context-budget error | A | 422 `context_error`; tool overhead measured |
| API model status | A | `/v1/models/{id}/status` |
| API model load/unload/cancel | A/B | Owning CLI server; cooperative cancellation; CPU/full-GPU manual checks |
| Python SDK | A | 7 tests Windows/Linux |
| TypeScript SDK | A | 6 tests + strict tsc; local package generation |
| C++ SDK | A/B | 3 WinSock stub tests; Windows/WinHTTP only |
| MCP server | A | 6 tests; stdio tools/resources |
| MCP client + single-loop agent | A | 3 tests; approval required; real subprocess |
| Multi-agent orchestration | D | - |
| Official website | A/B | 28-page build/links/HTTP; axe 0 violations; manual SR/visual pending |

## Verification snapshot

- Windows clean build: CTest 277/277.
- Linux clean CPU build (WSL Ubuntu): CTest 222/222.
- ASAN/UBSAN Windows clang64: 220 passed, 20 skipped, 0 failed.
- ASAN/UBSAN Linux GCC: 171 passed, 28 skipped, 0 failed.
- Python SDK: 7/7 Windows and Linux; TypeScript: 6/6 + strict tsc; C++: 3/3; MCP: 9/9.
- TUI ConPTY: 4/4; TUI UX: PASS; CLI verification: PASS.
- Hub: 9 UI + 3 surface; tool approval/denial executed and denied paths tested.
- Installer: `NEXUS-1.1.0-phase3-dev-Setup.exe` install/uninstall/reinstall PASS.
- Website: 28 pages; link/SEO/HTTP PASS; axe 0 WCAG A/AA violations.
- Mistral-7B: not available, not measured.
- Installed binaries refreshed; backup `%TEMP%\nexus-phase3-backup-20261204-225655`.
- Soak: final 30-minute run **96,553 requests / 0 failures / p95 125 ms / max 375 ms / 13.7 MB working set**; a prior run also had 0 failures.

## Known risks

1. Extractive summaries can omit a subtle instruction; UI labels them.
2. Hub history parsing is line-based; unusual transcripts may lose turns.
3. Session TTL eviction and schema migration beyond v1 are not implemented.
4. Compression decisions are recomputed each turn; no persistent summary.
5. API Server sessions use the Context Manager; single stateless requests do not.
6. Real IME, Narrator, legacy Console, DPI, Hub visual, and screen-reader
   acceptance remain manual.
7. No instruct GGUF is present locally; real instruct-model tool-calling quality
   is not verified.
8. Tool definitions consume context: 283 tokens for a forced clock prompt, so
   context 256 returns 422. Use a larger context or fewer tools.
9. Full Linux GPU/Vulkan and second-machine LAN/TLS acceptance remain
   unavailable.

## Next work (highest value)

1. Run the real instruct-model tool-calling validation once a GGUF is provided.
2. Mistral-7B benchmark with the fixed methodology.
3. KV cache quantization and speculative-decoding research.
4. Hub catalog explicit-download flow and full visual/a11y acceptance.
5. Model architecture coverage (qwen2 first).
6. Multi-agent orchestration and remaining MCP features.
7. Full Linux GPU/Vulkan, installer release build, soak/regression repeat.
