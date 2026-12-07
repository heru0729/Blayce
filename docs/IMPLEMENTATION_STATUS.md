# Implementation Status

Date: 2026-12-06
Legend: **A** implemented/tested, **B** implemented/unverified, **C** partial,
**D** not implemented. Tests do not replace manual terminal/IME/DPI acceptance.

> Product direction update (2026-12-07): the TUI and CLI are the primary
> interfaces. The Win32 Hub is legacy: it is not built or shipped by default and
> receives no new development. Hub rows below describe retained legacy source.
>
> TUI update: local GGUF files and runtime-supported catalog candidates are
> listed separately; startup restores the last model or falls back to a
> recommended local model; a concise default prompt reduces unrequested
> examples; session lines that look like role prefixes or Markdown headings are
> escaped so transcripts round-trip.
>
> Distribution update: a portable Windows x64 ZIP and PowerShell
> install/update/uninstall path are implemented. The public install URL is
> deployed, but installation requires an approved GitHub Release with
> `NEXUS-windows-x64.zip` and `checksums.txt`. PS5.1/PS7 local verification and
> the release-package workflow pass without creating a tag.

## Runtime

| Item | State | Notes |
|---|---|---|
| llama CPU inference | A | Mistral-7B Q4_K_M: 2.76 tok/s, 4.33 GiB WS |
| llama Vulkan inference | A | Mistral Full GPU: 18-19.7 tok/s, 4.5 GiB WS |
| llama hybrid inference | A/B | Mistral 8/32 layers: 3.5 tok/s; 1,218-token prefill 436.5 s |
| qwen2 inference (CPU + Vulkan) | A | Real Qwen2.5-1.5B Q4_K_M: GPT-2 BPE, attention bias, NeoX RoPE; English/Japanese verified on CPU, full GPU and hybrid |
| Qwen2 GPU bias/NeoX RoPE | A | Vulkan add-bias + NeoX RoPE shaders; 28/28 and 8/28 layers, Tokyo/Japanese matched |
| Qwen2 multi-row quantized prefill | A/B | Decoded-weight reuse and precomputed activation sums; measured 1.8-2.2x prefill, 1.05-1.10x decode vs old kernel under load |
| gemma2/phi2/phi3 inference | D | Metadata only; no local GGUF and no verified graph |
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
| Hub conversation-first redesign | A/B | Right user bubbles, left NEXUS mark/name, fixed composer, model search popover, attachment chip/drop, generation drawer, light/dark/Japanese; visual/IME review pending |
| Hub sidebar icons/tooltips | A | New brand icon and semantic glyphs; screenshot verified |
| Hub catalog view | A | Models page toggle; no one-click download |
| Hub Dashboard/Logs/About/Tools | A/B | Controls, bounds, and tool approval UI tests; visual acceptance pending |
| Hub Performance/Developer API labels | A | Renamed with existing pages |
| Hub tool approval/permissions | A | Real Mistral approve/deny/parallel E2E passed; default all off |
| Hub image/vision attachment | D | UI explicitly rejects images; no image encoder/projector/runtime path |
| API chat/completions/models/health | A | Existing tests |
| API embeddings (pooled opt-in) | A/B | Experimental; not a dedicated embedding model |
| API structured output | A/B | Validated after generation; not constrained decoding |
| API stateful sessions | A | JSON persistence, backup/recovery, process lock, limits, compression |
| API tool calling | A/B | Prompt-based JSON; real Mistral 17/17 after policy/schema fixes |
| API context-budget error | A | 422 `context_error`; 713 tiny / 364 Mistral prompt tokens |
| API model status | A | `/v1/models/{id}/status` |
| API model load/unload/cancel | A/B | Mistral CPU/full GPU; large-to-large zero-downtime switch not proven |
| API generation admission | A | FIFO 1 active + bounded waiter default; 503 server_busy + Retry-After; queued client disconnect releases the ticket; Health tested during generation |
| API metrics/OpenAPI | A | Prometheus `/metrics`; OpenAPI 3.1 + local API Explorer; exact-origin opt-in CORS |
| Python SDK | A | 7 tests Windows/Linux |
| TypeScript SDK | A | 6 tests + strict tsc; local package generation |
| C++ SDK | A | 3 stub-server tests on Windows and 3 on Linux; WinHTTP / POSIX transports |
| MCP server | A | 6 tests; stdio tools/resources |
| MCP client + single-loop agent | A | 12 tests incl. 9 external-peer; approval required |
| MCP external integration | A | External tools/resources/reconnect/timeout/large/error |
| Multi-agent orchestration | A | Bounded explicit task graph, dependencies/cycle detection, result sharing, cancel, stop-on-error, JSON resume; CLI `--plan` mode executes it through `NexusMCPAgent`; 8 orchestrator + 1 CLI integration test; Hub UI not wired |
| Official website | A/B | 30-page build/links/HTTP; Contact and Explorer; unified brand mark/favicon/OG; axe 0 violations; manual SR/visual pending |

## Verification snapshot

- Windows clean build: CTest 302/302 (with `NEXUS_TEST_QWEN_MODEL`). An earlier
  serial run hit one known transient CppSdk WinHTTP failure; its single rerun
  and the following full serial rerun passed.
- Linux clean CPU build (WSL Ubuntu, ASAN/UBSAN): CTest 238/238 (including C++ SDK).
- ASAN/UBSAN Windows clang64: 232 passed, 20 skipped, 0 failed.
- ASAN/UBSAN Linux GCC: 238/238 CTest (including C++ SDK).
- GitHub Actions build-and-test: **all jobs pass** (windows-cpu,
  windows-vulkan, windows-asan, linux-cpu, linux-asan, linux-coverage,
  linux-fuzz-smoke).
- Website live: **https://blayce.f5.si** (HTTP 200, HTTPS/HSTS); CNAME to
  `heru0729.github.io`.
- Python SDK: 7/7 Windows and Linux; TypeScript: 6/6 + strict tsc; C++: 3/3
  Windows and 3/3 Linux; MCP: 27/27 (including 8 orchestrator and 1 plan-CLI
  integration test).
- Developer examples: 4/4 Python/TypeScript basic/streaming against stories260K.
- TUI ConPTY: 4/4; TUI UX: PASS; CLI verification: PASS.
- Hub: 10 UI + 4 surface including real-Mistral tool E2E.
- Real Mistral prompt-based tool calling: 17/17 after policy and JSON Schema fixes.
- Real external MCP agent: approved echo executed, side-effect denied.
- Security local checks: 9/9.
- Installer: `NEXUS-1.1.0-phase4-dev-Setup.exe`; final SHA256 is recorded in
  `docs/PHASE4_VERIFICATION.md`; install/uninstall/reinstall/PATH and recovery
  PASS. Development artifact only.
- Installed binaries refreshed after the final build; exact hashes are in
  `docs/PHASE4_VERIFICATION.md`.
- Website: 38 pages (English/Japanese) with Contact, API Explorer, Features,
  Download status, Privacy, and Terms; link/SEO/HTTP PASS.
- Coverage gate PASS: engine 82.30%, shared 78.80%, SDK 71.68%, non-test total
  64.06% against a 60% threshold.
- Soak: **PASS**. 60-minute final soak: 17,600 requests, 0 failures, 6,893
  expected 503, 240 expected 422, 0 timeouts/5xx/crash; p95 2,031 ms. A
  10-minute final-code FIFO soak added 2,966 requests, 0 failures. The earlier
  30-minute high-load run remains 68,350 requests, 0 failures, 29,560 expected
  503. Pre-admission timeout runs are historical.

## Known risks

1. Extractive summaries can omit a subtle instruction; UI labels them.
2. Hub history parsing is line-based; unusual transcripts may lose turns.
3. Session TTL eviction and schema migration beyond v1 are not implemented.
4. Compression decisions are recomputed each turn; no persistent summary.
5. API Server sessions use the Context Manager; single stateless requests do not.
6. Real IME, Narrator, legacy Console, DPI, Hub visual, and screen-reader
   acceptance remain manual.
7. Prompt-based tool calling is 17/17 on the current Mistral set, but it is not
   native tool-token calling and fresh prompts can still produce invalid JSON.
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

1. Keep the 17/17 prompt set and schema fixes regression-tested; extend the set
   with fresh prompts without hiding failures.
2. Mistral-7B competitor benchmark under equal model/context/hardware
   conditions, if the competitors can be installed.
3. KV cache quantization and speculative-decoding research (not implemented).
4. Hub catalog explicit-download flow and full visual/a11y acceptance.
5. Qwen2 CPU prefill/decode kernel optimization; Qwen2 GPU bias + NeoX-RoPE shaders.
6. Gemma2/Phi3 graphs and tokenizers (needs a local GGUF plus reference outputs).
7. Multi-agent Hub UI integration.
8. Image/vision capability: model metadata, image encoder/projector, runtime path.
9. Full Linux GPU/Vulkan, installer release build, and repeated soak.
