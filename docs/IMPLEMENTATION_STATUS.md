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
| Python SDK | A | 7 tests Windows/Linux |
| TypeScript SDK | A | 6 tests + strict tsc; local package generation |
| C++ SDK | A/B | 3 WinSock stub tests; Windows/WinHTTP only |
| MCP server | A | 6 tests; stdio tools/resources |
| MCP client + single-loop agent | A | 12 tests incl. 9 external-peer; approval required |
| MCP external integration | A | External tools/resources/reconnect/timeout/large/error |
| Multi-agent orchestration | D | - |
| Official website | A/B | 28-page build/links/HTTP; axe 0 violations; manual SR/visual pending |

## Verification snapshot

- Windows clean build: CTest 278/278.
- Linux clean CPU build (WSL Ubuntu): CTest 222/222.
- ASAN/UBSAN Windows clang64: 221 passed, 20 skipped, 0 failed.
- ASAN/UBSAN Linux GCC: 171 passed, 28 skipped, 0 failed.
- Python SDK: 7/7 Windows and Linux; TypeScript: 6/6 + strict tsc; C++: 3/3; MCP: 18/18.
- Developer examples: 4/4 Python/TypeScript basic/streaming against stories260K.
- TUI ConPTY: 4/4; TUI UX: PASS; CLI verification: PASS.
- Hub: 9 UI + 4 surface including real-Mistral tool E2E.
- Real Mistral tool calling: 14/17; 3 failures documented.
- Real external MCP agent: approved echo executed, side-effect denied.
- Security local checks: 9/9.
- Installer: `NEXUS-1.1.0-phase4-dev-Setup.exe`
  SHA256 `6CD96EC13A23D71781112B651BD9687CDFE4A4AAB16DF0F52836733C3CA99522`;
  install/uninstall/reinstall/PATH and recovery PASS. Development artifact only.
- Installed binaries refreshed after backup
  `%TEMP%\nexus-phase4-backup-20261205-010341`: CLI
  `71618963004482BB8912DAF450299EDFD1DD725AAAD3D59C284F6E8C46E9A05A`, Hub
  `85B7F40352A84AA6099567AAF22BEE840FAD04D3110181991D4562D4570AE8CD`, Server
  `9FFE5CA54893FFA727B6D74484445AEB7B88B509F274F1C0F908310DF533DDDE`.
- Website: 28 pages; link/SEO/HTTP PASS; axe 0 WCAG A/AA violations.
- Soak: **not a clean pass**. Mistral high-rate 43/1,565 client timeouts;
  lower-rate 1/1,531 and 1/1,086 timeouts, p95 19.1 s and 9.6 s. No HTTP 5xx or
  crash; see `docs/PHASE4_VERIFICATION.md`.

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
10. Sustained high-rate generation overloads the serialized Engine: 43/1,565
    client timeouts at 0.05 s intervals; no HTTP 5xx or crash. Use backpressure
    or a lower request rate.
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
