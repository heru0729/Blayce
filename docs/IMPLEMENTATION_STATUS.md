# Implementation Status

Date: 2026-12-05
Legend: **A** implemented/tested, **B** implemented/unverified, **C** partial,
**D** not implemented. Tests do not replace manual terminal/IME/DPI acceptance.

## Runtime

| Item | State | Notes |
|---|---|---|
| llama CPU inference | A | Mistral-7B Q4_K_M: 2.76 tok/s, 4.33 GiB WS |
| llama Vulkan inference | A | Mistral Full GPU: 18-19.7 tok/s, 4.5 GiB WS |
| llama hybrid inference | A/B | Mistral 8/32 layers: 3.5 tok/s; 1,218-token prefill 436.5 s |
| qwen2/gemma2/phi3 inference | D | Metadata only; Qwen2.5 GGUF present and inspectable |
| Batched prefill | A | CPU/Vulkan paths |
| Paged KV | A | CPU/Vulkan |
| CPU prefix reuse | A | Mistral 89.19% reuse; Greedy outputs matched |
| GPU prefix reuse | A | Mistral Full GPU 89.74%; hybrid 90.24%; outputs matched |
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
| Hub tool approval/permissions | A | Real Mistral approve/deny/parallel E2E passed; default all off |
| API chat/completions/models/health | A | Existing tests |
| API embeddings (pooled opt-in) | A/B | Experimental; not a dedicated embedding model |
| API structured output | A/B | Validated after generation; not constrained decoding |
| API stateful sessions | A | JSON persistence, backup/recovery, process lock, limits, compression |
| API tool calling | A/B | Prompt-based JSON; real Mistral 14/17 |
| API context-budget error | A | 422 `context_error`; 713 tiny / 364 Mistral prompt tokens |
| API model status | A | `/v1/models/{id}/status` |
| API model load/unload/cancel | A/B | Mistral CPU/full GPU; large-to-large zero-downtime switch not proven |
| API generation admission | A | 1 active + 1 bounded waiter default; 503 server_busy + Retry-After; Health tested during generation |
| Python SDK | A | 7 tests Windows/Linux |
| TypeScript SDK | A | 6 tests + strict tsc; local package generation |
| C++ SDK | A/B | 3 WinSock stub tests; Windows/WinHTTP only |
| MCP server | A | 6 tests; stdio tools/resources |
| MCP client + single-loop agent | A | 12 tests incl. 9 external-peer; approval required |
| MCP external integration | A | External tools/resources/reconnect/timeout/large/error |
| Multi-agent orchestration | D | - |
| Official website | A/B | 28-page build/links/HTTP; axe 0 violations; manual SR/visual pending |

## Verification snapshot

- Windows clean build: CTest 280/280.
- Linux clean CPU build (WSL Ubuntu): CTest 222/222.
- ASAN/UBSAN Windows clang64: 223 passed, 20 skipped, 0 failed.
- ASAN/UBSAN Linux GCC: 171 passed, 28 skipped, 0 failed.
- Python SDK: 7/7 Windows and Linux; TypeScript: 6/6 + strict tsc; C++: 3/3; MCP: 18/18.
- Developer examples: 4/4 Python/TypeScript basic/streaming against stories260K.
- TUI ConPTY: 4/4; TUI UX: PASS; CLI verification: PASS.
- Hub: 9 UI + 4 surface including real-Mistral tool E2E.
- Real Mistral tool calling: 14/17; 3 failures documented.
- Real external MCP agent: approved echo executed, side-effect denied.
- Security local checks: 9/9.
- Installer: `NEXUS-1.1.0-phase4-dev-Setup.exe`
  SHA256 `30A2977CBDF0BF9AC7DE39CC55A7A679BC0F5E5B921CB5DFBAFF46A8E6EDBD68`;
  install/uninstall/reinstall/PATH and recovery PASS. Development artifact only.
- Installed binaries refreshed after backup
  `%TEMP%\nexus-final-backup-20261205-152529`: CLI
  `BF1DF22E92BEDC80D650C0A7099971BB2D4A9FC372ED584BD640ABF7C6D0D97D`, Hub
  `D29FBD5CA7D73A51E700BF0740F4261ADD5A8AE6E3B5C2538A562B4BEC71912E`, Server
  `E0CE70CFC134496DEE6574AB4BAFE2DC58FCAD52EA8A88A40EDDCCB8ECBD8B36`.
- Website: 28 pages; link/SEO/HTTP PASS; axe 0 WCAG A/AA violations.
- Soak: **PASS** for admission-enabled high-load: 68,350 requests, 0 failures,
  29,560 expected 503, 0 timeouts, 0 unexpected 5xx, 0 crashes, p95 32ms,
  working set 4.47GiB. Pre-admission timeout runs are documented as historical.

## Known risks

1. Extractive summaries can omit a subtle instruction; UI labels them.
2. Hub history parsing is line-based; unusual transcripts may lose turns.
3. Session TTL eviction and schema migration beyond v1 are not implemented.
4. Compression decisions are recomputed each turn; no persistent summary.
5. API Server sessions use the Context Manager; single stateless requests do not.
6. Real IME, Narrator, legacy Console, DPI, Hub visual, and screen-reader
   acceptance remain manual.
7. Real Mistral tool calling is 14/17: unnecessary echo use, an invented missing
   location, and wrong-type coercion remain.
8. Tool definitions plus policy consume context: 713 tiny-tokenizer tokens and
   364 Mistral tokens; context 512 returns 422 with the tiny model.
9. Hybrid 8/32 context 8192 prefill is 436.5 s for 1,218 tokens.
10. Pre-admission high-rate generation overloaded the serialized Engine:
    43/1,565 client timeouts. Admission now returns `503 server_busy` instead;
    the 30-minute admission-enabled run had 29,560 intentional 503s and 0
    timeouts.
11. A large-to-large zero-downtime model switch was not proven; VRAM may require
    unloading the old model first.
12. Full Linux GPU/Vulkan and second-machine LAN/TLS acceptance remain
    unavailable.

## Next work (highest value)

1. Improve real-model no-tool/missing-argument/wrong-type behavior without
   hiding the measured 14/17 result.
2. Mistral-7B competitor benchmark under equal model/context/hardware
   conditions, if the competitors can be installed.
3. KV cache quantization and speculative-decoding research.
4. Hub catalog explicit-download flow and full visual/a11y acceptance.
5. Model architecture coverage (qwen2 first).
6. Multi-agent orchestration and remaining MCP features.
7. Full Linux GPU/Vulkan, installer release build, and repeated soak.
