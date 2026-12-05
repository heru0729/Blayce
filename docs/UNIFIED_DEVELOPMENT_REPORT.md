# Unified CLI + Hub Development Report

> Historical report (2026-12-04). Current verification results, including the
> 17/17 tool-calling run, OpenAPI/Explorer, Prometheus metrics, FIFO admission,
> C++ Linux transport, and 60-minute soak, are recorded in
> `docs/PHASE4_VERIFICATION.md` and
> `docs/AUTONOMOUS_DEVELOPMENT_FINAL_REPORT.md`. Numbers below that predate
> those changes are retained only as history.

Date: 2026-12-04
Branch: `development`
Scope: Runtime, shared Core services, CLI/TUI, Hub GUI, model catalog,
installer/PATH. No `v1.0.0` tag and no push/publication.

## 1. Baseline and final Git state

- Start HEAD: `6abca979e73680f196024a201b83cb02dcad94e7`
  (`TUI: add guided layout, command palette, and argument completion`).
- Implementation HEAD: `34ae5ce2d548c3a5f00dae8004d0489aca91b5f8`
  (`Unified CLI/Hub: shared language, context metering, and UI fixes`).
- Final HEAD: the docs/report commit that contains this file.
- Working Tree at implementation commit: clean.
- Existing tags were read only: `v1.0.0-rc.2` ... `v1.0.0-rc.9`. No tag was
  created, moved, or deleted. `release/rc*` and `dist/stage` were not modified.

## 2. Core / Runtime changes

- `Engine::generate` now checks cancellation before prefill and between prefill
  chunks, in addition to the existing between-token checks.
  - CPU batched prefill: per chunk.
  - CPU sequential prefill: per token.
  - Vulkan batched prefill: per chunk.
  - A cancelled prefill returns `FinishReason::cancelled`, `cancelled=true`,
    `generated_tokens=0`, and measured tokenization/prefill time.
- A single blocking GPU dispatch still cannot be interrupted inside the driver
  call; the check applies between dispatches.
- No change was made to KV layout, sampling, model loading, or the public Engine
  API, preserving CLI/Server compatibility.
- Exact context/token data already existed in `GenerationStats`; the new shared
  formatting consumes those measured values instead of estimating characters.

## 3. Shared Core services

New `nexus_shared` library used by both CLI/TUI and Hub:

- `preferences.ini` at `%LOCALAPPDATA%\NEXUS\preferences.ini`:
  `response_language=auto|ja|en|ko|zh|fr|de|es`.
- Language detection for instruction-shaped phrases ("answer in English",
  "日本語で", "한국어로", "用中文", "Réponds en français", etc.). Ordinary
  mentions such as "I am learning English" do not change the answer language.
- Priority: latest explicit request, earlier explicit request in the same
  conversation, saved preference, then automatic (follow input).
- System-prompt instruction injection preserves the detected chat template.
- Context formatting: used/max tokens, percentage, remaining, and a 90%
  near-limit warning. Maximum 0 renders `N/A`.
- Verified reference catalog (search, local-name matching, RAM/VRAM fit
  estimate). Entries are references, not downloads.

## 4. Model catalog

Verified against the Hugging Face model cards on 2026-12-04:

| Model | Quant | Size | License | NEXUS runtime status |
|---|---|---:|---|---|
| Mistral-7B-Instruct-v0.3 | Q4_K_M | 4.37 GB | Apache-2.0 | llama GGUF; exact file not run here |
| Llama-3.2-3B-Instruct | Q4_K_M | 2.02 GB | Llama 3.2 Community | llama GGUF; exact file not run here |
| Qwen2.5-7B-Instruct | Q4_K_M | 4.68 GB | Apache-2.0 | qwen2 inspectable; inference not implemented |
| Qwen2.5-Coder-7B-Instruct | Q4_K_M | 4.68 GB | Apache-2.0 | qwen2 inspectable; inference not implemented |
| Gemma-2-9B-it | Q4_K_M | 5.76 GB | Gemma Terms | gemma2 inspectable; inference not implemented |
| Phi-3.5-mini-instruct | Q4_K_M | 2.39 GB | MIT | phi3 inspectable; inference not implemented |
| DeepSeek-R1-Distill-Qwen-7B | Q4_K_M | 4.68 GB | MIT | qwen2 inspectable; inference not implemented |

- The GUI catalog page and one-click catalog download are **not implemented**.
  The CLI exposes `/catalog list|search|recommend|info`.
- `gpt-oss`, larger Qwen/Gemma variants, and other families were not added
  because their GGUF availability was not verified in this session. They are
  not claimed as available.
- Recommendations are estimates (file size + 1 GiB workspace) and are labelled
  as estimates.

## 5. CLI / TUI changes

- `/lang` with list/auto/ja/en/ko/zh/fr/de/es, shared persistence, status bar
  language, and explicit-message priority.
- `/catalog` list/search/recommend/info with local-match and fit labels.
- Exact context meter (`Context: used/max (pct)`), near-limit warning, and live
  prompt/stream counting during generation.
- Differential redraw: only changed rows are written; idle frames no longer
  clear the full screen. Resize, `Ctrl+L`, and color changes force a full frame.
- Mouse-wheel scrolling in Windows console input mode; native terminal
  selection remains available in Windows Terminal. Legacy Console
  QuickEdit/selection behavior is manual.
- Enter on a bare command (`/lang`, `/model`) runs it instead of silently
  accepting the first argument candidate.
- Fixed `last-chat` save deleting the file it had just written.
- Context/stat state resets on model change, clear, new session, and open.
- Language hint resets on clear/new/open.

## 6. Hub GUI changes

- Collapsed sidebar now selects the Segoe MDL2 icon font (root cause of
  dot/fallback icons), centers the glyph, and draws a keyboard focus border.
- Tooltips for all navigation buttons and the expand/collapse toggle.
- Top-level painting moved to a double-buffered `WM_PAINT` memory DC;
  `WM_ERASEBKGND` no longer paints the UI directly. This removes the white
  erase/flash mechanism.
- Page switching hides non-target pages before showing the target, suspends
  redraw, then performs one redraw; avoids Chat/Settings overlap during a
  switch.
- EDIT and RichEdit controls now receive dark/light theming; `WM_THEMECHANGED`
  reapplies themes. Native scrollbar/client-edge limits remain.
- Chat model search field filters the model combo by name/architecture/
  quantization; item data (not row index) maps a filtered row to a model.
- Models page search filters the installed list and reports visible/total.
- Chat composer shows the exact context meter and the shared answer language.
- Settings adds an Answer language selector persisted to `preferences.ini`.
- Settings card height was increased with the added row; minimum-window layout
  tests pass.
- History and API Server behavior were not changed. API authentication was not
  weakened.

## 7. Performance and cancellation measurements

Environment: Windows, Ryzen-class CPU, Vulkan-capable AMD GPU, 31.93 GiB RAM.
Only `stories260K.gguf` (1.12 MiB weights) is available locally; the
Mistral-7B Q4_K_M baseline model is **not present**, so its 24.09 tok/s and
627.6 ms TTFT figures were not reproduced. No Mistral before/after claim is
made.

Measured with `nexus benchmark`, 16 generated tokens, greedy:

| Backend | TTFT | Decode | Generation | Wall incl. load | Working set after gen | KV capacity |
|---|---:|---:|---:|---:|---:|---:|
| CPU | 2.050 ms | 1.266 ms | 11,848.3 tok/s | 4.404 ms | 11.06 MiB | 2.50 MiB |
| Vulkan | 0.996 ms | 9.152 ms | 1,639.0 tok/s | 180.347 ms | 77.61 MiB | 3.12 MiB |

These numbers are dominated by the tiny model and are not representative of
Mistral-7B. Vulkan wall time is dominated by first-use GPU initialization.

Cancellation measurement through ConPTY on the CPU tiny model, long prompt,
Ctrl+C immediately after Enter:

- Time from Enter+Ctrl+C to `Cancelled`: **149.8 ms**.
- `finish: cancelled | generated 0`.
- This exercises the new prefill checkpoint path. Mistral-scale cancellation
  latency was not measured.

## 8. Tests

- CTest: **232/232 passed**.
- `nexus_shared_tests`: **10/10**.
- `nexus_cli_tui_tests`: **13/13**.
- `verify-tui-ux.py`: **44/44** (ConPTY/pyte; language, catalog, context,
  differential redraw, palette, completion, sessions, no-color).
- `verify-tui-conpty.py`: **4/4** (startup, command Enter, streaming, exit).
- `verify-cli-tui.ps1`: **PASS** (34 checks; plain mode, sessions, Japanese,
  cancellation, JSON, legacy no-argument).
- Hub: `HubUiTest` **9/9**, `HubSurfaceTest` **1/1**, Hub core **4 passed /
  2 skipped** (skips require `NEXUS_TEST_MODEL`).
- ASAN/UBSAN (`build-asan-clang64-full`): shared 10/10, TUI 13/13, UX 44/44,
  ConPTY 4/4, no sanitizer report. This was a targeted rebuild of the changed
  CLI/shared/TUI targets, not a full clean sanitizer rebuild of every component.

## 9. Installer, PATH, and installed binaries

- `installer/nexus.nsi` now adds the exact install directory once to the
  per-user PATH, records `PathEntry`, broadcasts `WM_SETTINGCHANGE`, and removes
  only that entry on uninstall. Machine PATH is never modified.
- The installer script compiles successfully to a temporary output
  (`makensis /DOUTFILE=...`, exit 0).
- A full install → verify PATH → uninstall E2E was **not run** because it would
  overwrite/restore the real Start Menu shortcuts, registry, and user PATH. It
  remains in the manual queue.
- On the development machine, `%LOCALAPPDATA%\Programs\NEXUS` was added once to
  the user PATH (backup in `%TEMP%`), and `where.exe nexus` plus
  `nexus --version` resolve.
- Installed binaries were replaced after backups:
  - CLI `1FDE33E45DD06391A57631BEC100A2B05C1488F1896CB6B5AA33592FB1233668`
  - Hub `89EE0372A6A7674912699E878F659FFAD6FB7032647FBCDD60E64311F8B56C19`
  - Server `E767C8F01D8CBD4CBFF319F600D7C6D49B3F3B30F12BFCEB46D35085421C644B`
- Backup directory: `%TEMP%\nexus-unified-backup-20261204-032329`.
- Installed CLI passed the 44-check UX suite.

## 10. Not implemented / not verified

- Hub catalog page, one-click catalog download, and HTTP catalog fetching.
- Unverified catalog families such as gpt-oss; no fabricated entries.
- Measured language-compliance rate. Instruction injection is implemented;
  model compliance is not guaranteed or measured.
- Incremental KV/prefix reuse. The TUI still formats and prefills the full
  conversation each turn; the Hub still sends only the current prompt plus
  system instruction.
- Cancellation inside one blocking GPU dispatch.
- Live Hub UI-language switching. It remains restart-only; the overlap fix is
  page sequencing, not live localization.
- Installer PATH E2E, full clean sanitizer rebuild, Linux rebuild after these
  changes, and memory soak.
- Mistral-7B performance/cancellation measurements (model absent).
- Real Japanese IME candidate window, Narrator, legacy Console, physical
  per-monitor DPI, mouse selection/copy, Hub visual flash/whitespace acceptance,
  and SSH.

## 11. Manual verification

Use `docs/MANUAL_VERIFICATION_QUEUE.md`, especially:

- MVQ-10: terminal/IME/mouse/scroll and `/lang`, `/catalog`, context.
- MVQ-11: Hub↔TUI shared answer language and context consistency.
- MVQ-03: Hub visuals, DPI, Narrator, sidebar, page switching.
- Installer PATH install/uninstall E2E.

## 12. Release judgment

- Automated development verification passes for the changed areas.
- This is **not** a release approval. No `v1.0.0` tag, push, or publication was
  performed. RC.7/RC.8/RC.9 artifacts are unchanged.
- Release readiness still depends on the manual items above, a full sanitizer
  rebuild, Linux verification, installer E2E, and a Mistral-scale performance
  run.

## 13. Commit list (this phase)

1. `34ae5ce` Unified CLI/Hub: shared language, context metering, and UI fixes.
2. `55c6861` docs: record unified CLI/Hub development and manual verification.
3. `666055b` Runtime: add CPU prefix cache and shared context compression.
4. `0273cd5` docs: record prefix cache, context compression, and competitive audit.
5. `cec7f5a` Runtime: harden context budgets, GPU prefix cache, and Hub catalog.
6. The docs/status commit containing the final hashes and this section.

## 14. Advanced inference/context follow-up (2026-12-04)

Baseline for this slice: `55c6861cfcda8f6c708fdd89ac6bb176891f824f`.
Implementation commit for this slice: `666055b` (`Runtime: add CPU prefix
cache and shared context compression`). The docs/status commit follows it.

### Implemented

- Engine CPU prefix-cache reuse with exact output-equality test and
  `cached_prompt_tokens` / `prefill_tokens` statistics.
- `Engine::clear_prefix_cache()` and TUI `--no-prefix-cache` control option.
- Shared Context Manager: 60/75/85/95 policy, exact token counting through the
  caller tokenizer, contiguous recent window, extractive summary, hard refusal
  when the current message alone cannot fit.
- TUI uses the Context Manager for every request and reports compression and
  prefix-cache statistics in `/stats`.
- Hub now sends multi-turn conversation context through the same Context
  Manager, parses opened history into model history, and updates
  Regenerate/Edit/New Chat history semantics.
- API Server adds `GET /v1/models/{id}` with context/architecture/backend/KV
  metadata.
- New audit/design docs: `COMPETITIVE_AUDIT.md`, `COMPETITIVE_ROADMAP.md`,
  `FEATURE_PARITY_MATRIX.md`, `INFERENCE_OPTIMIZATION_AUDIT.md`,
  `CONTEXT_MANAGEMENT_AUDIT.md`, `PERFORMANCE_BASELINE.md`,
  `BENCHMARK_METHODOLOGY.md`, `UNIFIED_ARCHITECTURE.md`,
  `ADVANCED_INFERENCE_INTEGRATION.md`, `IMPLEMENTATION_STATUS.md`.

### Measured (tiny model only; Mistral-7B absent)

- 5-turn TUI, context 2048, final prompt 1,248 tokens:
  - prefix reuse: 998 cached / 250 prefilled (79%), TTFT 498.3 ms
  - `--no-prefix-cache`: 0 cached / 1,248 prefilled, TTFT 1,441.4 ms
  - relative TTFT improvement in this run: 65.4%
- Forced compression with context 256: 1,248 -> 248 tokens, 8 turns
  summarized, ~18 ms; final context 250/256 (97%).
- Cancellation, CPU tiny model, long prompt, Ctrl+C after Enter: 172-185 ms,
  `generated 0`.

No Mistral-7B, Ollama, LM Studio, AMD-Vulkan-prefix, KV-quantization, or
speculative-decoding measurement was made.

### Verification for this slice

- CTest: **237/237**.
- `nexus_shared_tests`: **14/14**; `nexus_cli_tui_tests`: **13/13**.
- `verify-tui-ux.py`: **56/56** (adds active prefix reuse and forced
  compression to the previous 44 checks).
- `verify-tui-conpty.py`: **4/4**.
- Hub: `HubUiTest` **9/9**, `HubSurfaceTest` **1/1**, and the model-dependent
  two-turn generation test passed with `NEXUS_TEST_MODEL`.
- API: `ServerApiTest.HealthIsOpenAndOtherRoutesRequireKey` passed, including
  `GET /v1/models/{id}` and 404 handling.
- ASAN/UBSAN: shared 14/14, TUI 13/13, UX 56/56, ConPTY 4/4, no report.

- `%LOCALAPPDATA%\Programs\NEXUS` remains on the per-user PATH; the installed
  CLI passed the 56-check UX suite. Installed binary backup for this slice:
  `%TEMP%\nexus-adv-backup-20261204-081805`.
- RC.7/RC.8/RC.9 artifacts, `dist/stage`, user data, and tags were not changed.

### Remaining high-priority work

- Vulkan KV rewind + GPU prefix reuse.
- Mistral-7B benchmark using the documented method.
- API embeddings/stateful sessions/tools/structured outputs.
- Hub catalog page and approval-gated catalog download.
- qwen2/gemma2/phi3 inference.
- Full clean sanitizer rebuild, Linux rerun, installer PATH E2E, soak.

## 15. Context reliability / GPU prefix / Hub catalog (2026-12-04)

Baseline: `0273cd5c28d17bfa2c0c6f73f75780205f0164ee`.
Implementation commit for this slice: `cec7f5a` (`Runtime: harden context
budgets, GPU prefix cache, and Hub catalog`). The docs/status commit follows.

### Context reliability

- `plan_context` now accepts `reserve_tokens` for the current user message plus
  generation headroom. Clients pass `max_new_tokens + current prompt tokens +
  template allowance`.
- Added `budget_tokens`, `fits`, and configurable `target_ratio` (default 0.80).
- The protected system prompt is never rewritten. If it alone cannot fit, the
  plan reports `fits=false` and the client refuses before generation.
- Compression failures never mutate the original history; only the request is
  planned. The newest message is never removed by the planner; if it alone is
  too large, the client asks the user to shorten it.
- Tests cover 256/512/1024/2048/4096 budgets, reserve headroom, target ratio,
  protected system prompt, impossible single-message fit, and no mutation.

Measured context 512, 5 long turns: 1,248 -> 311 tokens, 7 turns summarized,
~16 ms, final 313/512 (61%). Context 320 with a 293-token current message
correctly dropped history and finished at 295/320 (92%), demonstrating the
reserve instead of packing to 100%.

### Prefix cache reliability

- `prefix_cache_max_tokens` bounds retained prefix (0 = context).
- Tests: exact output equality, token cap, cancellation clears cache, sampling
  change does not invalidate KV, new Engine does not share cache.
- CLI/Hub are separate processes; caches are process-local by design and are not
  shared across model files, tokenizers, templates, or engines.
- Full-GPU Vulkan now has `GpuLlama::rewind_kv_cache`; logical pages beyond the
  prefix are returned to the free list. Hybrid placement falls back to full
  prefill.

Measured full AMD RX 9060 XT Vulkan, tiny model, context 1024, 3 turns:
- reuse: 506 cached / 254 prefilled (66%), TTFT 33.5 ms
- no reuse: 0 / 760, TTFT 54.7 ms
Outputs matched a reference engine with cache disabled.

### Hub Model Hub

- Models page gained a `Catalog` toggle using the shared verified catalog.
- Shows name/size/family/quantization/local-possible/reference/fit.
- Details show developer, parameters, context, license, source URL, runtime
  status, Japanese verification status, local state, and estimated fit.
- `Use in Chat` selects a locally matching file; otherwise it tells the user to
  download from the source and import. No automatic download.

### Hardware planner

- Added shared `plan_hardware`: auto threads/backend/context/GPU layers, memory
  estimates, manual-value preservation, and fit/warning notes.
- `/hardware` shows an advisory `Recommendation (estimated)`.
- Manual settings are not changed automatically.

### Developer platform design

Added `docs/DEVELOPER_PLATFORM.md` covering embeddings, tool calling,
structured outputs, stateful sessions, SDK, MCP, and agent dependencies. These
features are design-only and explicitly not implemented.

### Developer platform design

Added `docs/DEVELOPER_PLATFORM.md` covering embeddings, tool calling,
structured outputs, stateful sessions, SDK, MCP, and agent dependencies. These
features are design-only and explicitly not implemented.

### Verification

- CTest: **250/250**.
- Shared: **22/22**; TUI: **13/13**.
- `verify-tui-ux.py`: **57/57**; ConPTY: **4/4**.
- Hub: `HubUiTest` 9/9, `HubSurfaceTest` 1/1 (includes Catalog toggle), and the
  model-dependent two-turn test.
- GPU prefix test: passed on AMD Radeon RX 9060 XT.
- ASAN/UBSAN: shared 22/22, TUI 13/13, UX 57/57, ConPTY 4/4, no report.
- Mistral-7B: **not present**, not measured. No Mistral claim is made.
- Installed binaries were refreshed after this slice. Backup:
  `%TEMP%\nexus-phase4-backup-20261204-084912`. Installed CLI passed the
  57-check UX suite; `where.exe nexus` and `nexus --version` resolve.

### Remaining

- Mistral-7B real measurement.
- KV quantization and speculative decoding.
- GPU prefix reuse for hybrid placement.
- One-click catalog download (must remain explicit/approval-gated).
- Embeddings/tools/structured/stateful/SDK/MCP/agents.
- qwen2/gemma2/phi3 inference.
- Full clean sanitizer, Linux rerun, installer PATH E2E, soak, manual IME/DPI/
  Narrator/legacy Console.

## 16. Developer Platform + official website (2026-12-04)

Historical slice. See section 17 for current status where claims differ.

Baseline: `4c14eebae609ea999b49c45517e589c6bac63158`.

### Track A implemented

- **Embeddings**: real mean-token-embedding computation over model token
  embedding weights (`Engine::embed`). `POST /v1/embeddings` is disabled by
  default and requires `--embeddings pooled`. It is explicitly labelled
  experimental and not a dedicated embedding model. Single/batch input,
  1-64 inputs, token usage, dimension via vector length, invalid input/model
  errors.
- **Structured output**: `response_format` `json_object` and a supported
  `json_schema` subset. The schema is validated before generation, the output
  is parsed and validated after generation, invalid output returns 422
  `structured_output_error`. This is not grammar-constrained decoding;
  streaming structured output returns 400.
- **Stateful sessions**: in-memory create/list/get/add-message/completion/delete.
  Uses the shared Context Manager with reserve/compression. Sessions are
  isolated and serialized per session; lost on restart. No persistence claim.
- **Model management**: `GET /v1/models/{id}/status`; load/unload return an
  explicit 501 because the server owns one startup model.
- **Python SDK**: dependency-free client for chat, streaming, embeddings,
  sessions, model status, health, typed errors; contract tests pass.
- **Hardware/website integration**: no Runtime API break; existing 250-test
  suite extended to 254.

Measured embedding throughput on tiny model through the real local API:
30 single-input calls in 0.122 s = **4.08 ms/call including HTTP** (CPU,
context 512). This is not a large-model or dedicated-embedding benchmark.

### Track B implemented

- New independent static site at `website/`.
- 14 page types in English and Japanese (28 pages + 404 per language):
  Home, Products, Hub, Runtime, CLI, API Server, Performance, Developers,
  Documentation, Roadmap, Changelog, About, Contact.
- Dark brand system, responsive nav, cards, docs sidebar, code copy, language
  switch, browser-language first visit, manual preference persistence.
- SEO/OGP/Twitter/canonical/hreflang, sitemap, robots, favicon, 404,
  JSON-LD, locally generated 1200x630 `og.png`.
- Content status matches the repository: Available / Experimental / Planned /
  Not implemented. Tiny-model performance only; Mistral and competitor
  comparisons are marked not done.
- `https://nexus.example` is a reserved placeholder base URL; no domain,
  GitHub, contact, download, or license URL is claimed.
- Build/verify scripts have no npm dependencies.

### Verification

- CTest: **254/254**.
- Server API tests with model: **8/8** (embeddings opt-in, batch, structured
  validation, sessions, model status/lifecycle 501).
- ASAN/UBSAN (Windows clang64, CPU): **201 passed, 19 skipped, 0 failed**.
- Python SDK: **4/4** contract tests.
- Website: `verify.mjs` **PASS** (28 pages, links/assets/SEO/OGP/sitemap);
  `verify-http.mjs` **PASS** (26 EN/JA pages, assets, 404).
- Desktop and narrow screenshots inspected with local Chrome.
- Mistral-7B: not present, not measured.

### Installed binaries refreshed

- Backup: `%TEMP%\nexus-developer-platform-backup-20261204-201701`.
- `nexus.exe` SHA256 `2E139A911D80146E2627F1968A939F59574B9E8D9594F35F39C8A215CD9DC2B6`.
- `NEXUSHub.exe` SHA256 `FC36CFCCDCBB73E55353C85663FA39AB887F367D9A1CBACD646E4B00E76C636B`.
- `nexus-server.exe` SHA256 `713011C83A4C64C02D9E12525280FE9BD4A7DA180661CEA012DA1B0AF99D35B6`.
- Installed `nexus --version` reports `1.0.0-rc.9`; installed server smoke test
  returned health ok, `mean_token_embedding` (dimension 64), and loaded model
  status on the CPU backend.

### Not implemented / not verified

- Tool calling, MCP, TypeScript/C++ SDK, persistent sessions, REST hot
  load/unload, constrained decoding, KV quantization, speculative decoding,
  Qwen2/Gemma2/Phi-3 inference, hybrid GPU prefix reuse.
- Website domain, GitHub/download/contact URLs, public deployment, real
  browser accessibility audit, OG preview on social platforms.
- Full Linux ASAN/UBSAN/rebuild, installer PATH E2E, soak, real
  IME/Narrator/DPI acceptance.

## 17. Developer Platform Expansion + Product UX (Phase 2)

Baseline: `bf5e27959c2305d09d3fddd707a3246172cecd9e`. This section supersedes
the status claims in section 16 where they differ.

### Tool calling (implemented, caller-executed)

- `tools`, `tool_choice` (`auto`/`none`/`required`/forced function),
  `parallel_tool_calls`, and `max_tool_calls` on chat completions.
- Strict tool-name checks, duplicate rejection, JSON Schema subset validation,
  and OpenAI-shaped tool-call responses.
- Multi-turn assistant `tool_calls` and `tool` result messages are accepted and
  formatted through the detected chat template.
- The protocol is prompt-based JSON (`prompt_json_v1`), not native tool tokens.
- The server **never executes** a model-requested tool. Invalid envelopes,
  unknown tools, bad arguments, excess calls, or missing forced calls return
  HTTP 422 `tool_call_error` without fabricating results.
- Tool calling with `stream=true` is rejected explicitly. Limits: 32 tools,
  8 calls, max 128 messages.
- Python and TypeScript SDKs provide approval-gated `run_tool_loop` with
  per-call approval, tool timeouts, cancellation checks, bounded rounds, and
  real result history. The C++ SDK exposes manual history helpers.

### SDKs

- Python: typed tool calls, tool history helpers, approval/timeout loop, 7
  contract tests.
- TypeScript/JavaScript: dependency-free ESM client, `index.d.ts`, streaming,
  embeddings, sessions, structured output pass-through, tool calls and loop,
  typed errors, request timeout/abort, safe GET retries, local `npm pack`
  (6 tests, 6.8 kB tarball generated).
- C++: Windows WinHTTP client, self-contained JSON, chat/stream/async,
  embeddings, sessions, model lifecycle, tool history helpers, CMake target
  `NEXUS::CppSdk`, example, native WinSock stub tests (3 tests).

### Persistent sessions (implemented, opt-in)

- Default remains in-memory for backward compatibility.
- `--session-dir PATH` persists schema-1 JSON, one file per session.
- Atomic replacement, one `.bak` snapshot, corrupt-file quarantine, automatic
  backup recovery, capacity limits (`--session-max-count`,
  `--session-max-messages`, `--session-max-bytes`).
- Session model identity is enforced; a model switch returns
  `409 session_model_mismatch` for old sessions.
- Comparison: SQLite would add a native dependency and migration surface for a
  small local record set. JSON snapshots with atomic replacement and backups
  were chosen for this phase; schema versioning is explicit and only version 1
  is accepted. No silent migration is claimed. No cross-process writer lock.

### REST model lifecycle (implemented for the owning CLI server)

- New owning `ApiServer` constructor; the existing external-Engine constructor
  keeps explicit 501 semantics.
- Background load, old-model serving during load, `GET status` with real phase
  progress (`queued` through `ready`), cooperative cancel at phase boundaries,
  error state, unload, and safe in-flight engine snapshots.
- Engine load hooks add `EngineOptions::cancel` and `load_progress`.
- Failed loads leave the old model available. Load cancellation cannot
  interrupt a single large tensor copy.

### MCP

- `mcp/nexus_mcp.py`: dependency-free stdio JSON-RPC server.
- Protocol versions `2025-06-18`, `2025-03-26`, `2024-11-05`.
- Tools: health, models, model status; `nexus_chat` requires explicit
  allowlist. Resources: health, models, model-status template.
- No shell/filesystem tools. Unknown methods return `-32601`; uninitialized
  calls return `-32002`; prompts/sampling/subscriptions are not implemented.
- 6 tests including a subprocess stdio round trip.

### Hub UX

- Added Dashboard, Logs, and About pages; renamed visible Performance and
  Developer API sections.
- Dashboard shows runtime/model/backend/API state and quick actions.
- Logs reads the local startup log; About shows version, data paths, license,
  and principles. All new buttons are wired to real actions.
- Existing design system, DPI scaling, keyboard traversal, Japanese labels, and
  status colors are preserved. Hub UI/surface tests pass; visual acceptance
  remains manual.

### Runtime performance

- Hybrid Vulkan prefix reuse now uses the GPU KV rewind path for
  non-full-GPU placements instead of forcing full prefill.
- Greedy output with hybrid cache equals the no-cache baseline in the test.
- Measured on stories260K, RX 9060 XT, `--gpu-layers 1` (1/5 layers), single
  paired API run: 16/20 prefix tokens reused (80%), TTFT 8.6 ms -> 3.4 ms.
  This is a single tiny-model paired run, not a statistical or Mistral-scale
  benchmark.
- `cached_prompt_tokens` and `prefill_tokens` are now reported in API stats.

### Website

- Updated Products, Developers, Documentation, Roadmap, Changelog,
  Performance, and About content to match implemented status.
- Tool calling/MCP/SDK/persistent-session/model-lifecycle claims are qualified;
  unimplemented items remain Planned.
- Hybrid performance rows and the single-run caveat are shown.
- Placeholder domain remains `https://nexus.example`; no publication.

### Verification

- CTest: **271/271**.
- Server API tests: **10/10** (tool calling, persistence, lifecycle, existing).
- Tool-calling unit tests: **9/9**.
- Python SDK: **7/7**; TypeScript SDK: **6/6** plus strict `tsc --noEmit`; C++ SDK: **3/3**; MCP: **6/6**.
- Hybrid prefix test: identical greedy token IDs versus no-cache baseline.
- Website build, link/SEO verification, and HTTP verification pass.
- Hub UI/surface tests pass with Dashboard/Logs/About.
- ASAN/UBSAN: **214 passed, 20 skipped, 0 failed** (Windows clang64, CPU,
  Vulkan disabled).

### Installed binaries refreshed

- Backup: `%TEMP%\nexus-phase2-backup-20261204-212237`.
- `nexus.exe` SHA256 `385FCDDEC13896653DD6DD64C2CDDB4C8A95E8B3241DD77BEE1727F865B9189A`.
- `NEXUSHub.exe` SHA256 `287D2A254E26EA212C2B3CBDE64BED2CC7D2CBA7E94B6D68364F43DB1D764615`.
- `nexus-server.exe` SHA256 `829367C5C820CAD3F140AC8F6A55CCCDDAE9AF8C1D8FEEE44FCA5FAF728B1C86`.
- Installed server smoke: health ok; session created and persisted (`file`);
  embeddings dimension 64; model load/status reached `loaded`; forced tool call
  returned 422 `tool_call_error` without execution.

### Not implemented / not verified

- Native/constrained tool tokens, tool-call streaming, automatic tool execution,
  MCP client/agent orchestration.
- KV cache quantization, speculative decoding, Qwen2/Gemma2/Phi-3 transformer
  inference.
- Session TTL eviction, cross-process session writers, migration beyond schema 1.
- C++ SDK on Linux (WinHTTP only), full TypeScript compiler type-check (manual
  `.d.ts` provided; runtime tests only).
- Mistral-7B and competitor benchmarks; real-domain publication; full browser
  accessibility/OG preview; real IME/Narrator/DPI manual acceptance.

## 18. Phase 3 Product Integration & Release Readiness (2026-12-04)

Baseline: `c0cfb41`. This section records Phase 3 evidence and supersedes
section 17 where behavior changed.

### Hub Chat tool approval

- Hub Chat now parses the NEXUS prompt tool envelope, displays every requested
  tool name and formatted JSON arguments, and requires explicit Approve or Deny.
- Per-tool permissions live on a new Tools page and default to off. Clock, echo,
  and system-info are safe read-only built-ins; no shell/file tools exist.
- Approval executes only approved calls, records tool history, enforces the
  configured timeout, and stops after the configured round limit. Denial sends
  no result and records the denial.
- UI test verifies approval executes the clock tool and denial never executes.
  A test-only `NEXUS_HUB_TEST_TOOL` command synthesizes the request; normal
  operation still comes from model output.

### Real model tool-calling validation (blocked for instruct models)

Local models are `stories260K.gguf` and `stories15M.gguf`; no instruct GGUF is
present. No model was downloaded. Forced-clock results on stories260K:

| Context | Result |
|---|---|
| 256 | 422 `context_error` (283 prompt tokens + 1) |
| 512 / 1024 / 2048 | 422 `tool_call_error`: model did not return a tool call |
| 4096 | model load rejected; local model context is 2048 |

This validates failure handling and context accounting, not instruct-model tool
selection/argument quality.

### MCP client and single-loop agent

- `mcp/nexus_mcp_client.py`: stdio JSON-RPC client with initialize, tools/list,
  tools/call, resources/list, resources/templates/list, resources/read,
  connection retry, request timeout, and clean shutdown.
- Single-loop agent maps MCP tools to NEXUS tool names, requires approval for
  every call, bounds rounds, enforces tool timeout, and records results.
- 3 client/agent tests in addition to 6 MCP server tests. The agent test uses a
  real MCP server subprocess and a stub NEXUS API.

### REST lifecycle and sessions

- Added repeated load/unload/switch, load-failure-keeps-old-model, and
  concurrent-status tests.
- Manual CPU and full-GPU Vulkan loads of `stories15M` succeeded, served chat,
  unloaded, and reloaded `stories260K`. Startup `--context 0` uses each model's
  metadata context; an explicit larger context fails the switch.
- Persistent sessions now hold an exclusive `sessions.lock`. A second server on
  the same directory returns 503. Added 6-writer concurrent test and restart
  restore checks. TTL/migration remain unimplemented.

### Context budget

- Tool prompt overhead reduced from 435 to 283 tokens with the tiny tokenizer.
- Generation over context now returns 422 `context_error` with actionable text.
- Tested 256, 512, 1024, 2048; 4096 exceeds the local model context.

### Performance (5 paired trials, context 512)

| Placement | Cache | TTFT mean ± SD | Median | Reuse |
|---|---|---:|---:|---:|
| CPU | ON | 2.31 ± 0.52 ms | 2.08 ms | 94.03% |
| CPU | OFF | 12.29 ± 0.69 ms | 12.16 ms | 0% |
| Full GPU Vulkan | ON | 2.86 ± 1.14 ms | 3.39 ms | 94.37% |
| Full GPU Vulkan | OFF | 5.10 ± 0.63 ms | 4.97 ms | 0% |
| Hybrid Vulkan 1/5 | ON | 3.94 ± 0.87 ms | 3.72 ms | 94.74% |
| Hybrid Vulkan 1/5 | OFF | 42.80 ± 2.58 ms | 43.94 ms | 0% |

Greedy token IDs matched the no-cache baseline in the hybrid test. These are
tiny-model results, not Mistral-7B or competitor results.

### Security

- LAN local-IP test: no key 401, valid key 200; LAN bind without a key refuses
  to start.
- Session traversal attempt returned 404.
- Hub tools default off and require approval; MCP tools are allowlisted.
- Added a memory-pool oversized-allocation guard after Linux ASAN found an
  abort in the intentional invalid-request test.
- TLS reverse proxy and real second-machine LAN remain manual/blocked.

### Website

- axe-core 4.10.2 on 9 EN/JA pages: 0 WCAG A/AA violations; contrast remains
  incomplete on gradient backgrounds for manual review.
- Keyboard order, focus outline, 390px mobile navigation, metadata, and
  1200x630 OG image verified. See `docs/WEBSITE_ACCESSIBILITY.md`.
- Content updated for Hub tools, MCP client/agent, Linux, and repeated
  performance trials.

### Build/test summary

- Windows clean build: 277/277 CTest.
- Linux clean CPU build (WSL): 222/222 CTest.
- Windows ASAN/UBSAN: 220 passed, 20 skipped.
- Linux ASAN/UBSAN: 171 passed, 28 skipped.
- Python 7/7 (Windows/Linux), TypeScript 6/6 + strict tsc, C++ 3/3, MCP 9/9.
- Hub UI 9/9, surface 3/3; TUI ConPTY 4/4; TUI UX PASS; CLI PASS.
- Installer `NEXUS-1.1.0-phase3-dev-Setup.exe` built and install/uninstall/
  reinstall/PATH smoke passed. Recovery script passed repair/interruption/
  permission checks. RC artifacts untouched.
- Website axe-core 4.10.2: 0 WCAG A/AA violations on 9 audited pages; gradient
  contrast and screen-reader review remain manual.
- 30-minute API soak: **96,553 requests / 0 failures / 10,727 expected tool 422s
  / 10,728 sessions / p95 125 ms / max 375 ms / working set 13.7 MB**. A prior
  run also had 96,523 requests / 0 failures.
- Website axe-core 4.10.2: 0 WCAG A/AA violations on 9 audited pages; gradient
  contrast and screen-reader review remain manual.

- Backup: `%TEMP%\nexus-phase3-backup-20261204-225655`.
- CLI `71618963004482BB8912DAF450299EDFD1DD725AAAD3D59C284F6E8C46E9A05A`;
  Hub `675D413415FEAEEF672A5DCA2193F4E80E2FA37F5CDF5A0085FAC7821197EEA3`;
  Server `F3EA6ED304FE6EA23BA7D6036646812933B30B27DFD4F748B896E460E9446714`.
- Development installer `dist/NEXUS-1.1.0-phase3-dev-Setup.exe`
  `E393BF7ACD196694E7EF05B831154DC1CB319B29CE9128952DA4F422828CE966`.

### Installer and platform

- Built a development installer from the current clean build:
  `dist/NEXUS-1.1.0-phase3-dev-Setup.exe`.
- `verify-installer.ps1` passed install, offline binary checks, Hub smoke,
  user-data startup, uninstall, reinstall, and user-data retention. Per-user
  PATH is preserved/removed by the installer/uninstaller.
- This is a development artifact, not a public release; RC tags/artifacts were
  not changed.
- Linux CPU clean build and tests ran in WSL Ubuntu. Linux GPU/Vulkan and the
  Windows-only C++ SDK transport were not built on Linux.

### Not complete

- Instruct-model tool-calling quality validation.
- Native/constrained tool tokens, tool-call streaming, automatic execution.
- Multi-agent orchestration.
- Session TTL/migration.
- KV quantization, speculative decoding, Qwen2/Gemma2/Phi-3 inference.
- Linux GPU/Vulkan and C++ SDK Linux transport.
- Real IME/Narrator/DPI/legacy Console, second-machine LAN/TLS, and full screen
  reader review.

### Phase 3 commits

- `1fb0087` Hub approval-gated tool execution and permissions.
- `9a993e6` MCP stdio client and approval-gated single-loop agent.
- `3aa74e2` server DELETE/session lock/context-error/soak hardening.
- `05a99f5` repeated prefix-cache and API soak harnesses.
- Documentation and website synchronization follow in the final Phase 3 commit.


---

# Phase 4 - Real Model Validation, Reliability, and Release Hardening

Date: 2026-12-05

Phase 4 focused on the real local Mistral-7B-Instruct Q4_K_M, reliability,
security, and honest limits rather than adding features. No model was
downloaded; no push, tag, or public release was made.

## Real model discovery

The local archive contains Mistral-7B-Instruct-v0.3 Q4_K_M (llama, 4.37 GB),
TinyLlama-1.1B-Chat Q4_K_M (llama, 2048 context), Qwen2.5-1.5B-Instruct Q4_K_M
(qwen2, metadata only; inference not implemented), stories15M/260K, and
quantized test variants. Qwen2.5 is not usable for inference in this runtime.

Mistral was verified on CPU, Full Vulkan (32/32 layers), and Hybrid Vulkan
(8/32 layers). The model file SHA256 is
1270d22c0fbb3d092fb725d4d96c457b7b687a5f5a715abe1e818da303e562b6.

## Real tool calling and Hub E2E

- scripts/verify-real-tool-calling.py: **14/17** real Mistral cases on Full
  Vulkan, context 4096. Passed selection/arguments/parallel/forced choice/
  no-tool-choice/injection/follow-up/error/denial/timeout/cancel. Failed:
  unnecessary hub_echo for a general question, invented missing weather
  location, and coercing "banana" to 1.
- HubUiNewSurfaceTest.RealModelToolApprovalEndToEnd: **PASS** in 48.9 s.
  Approve executed only after the button; deny executed nothing; a two-tool
  request presented both and one approval executed both.
- The server never executes tools. Safe read-only tools are executed by the
  caller after explicit approval; the side-effecting send tool was denied.

## Runtime, memory, and context

- Mistral CPU: 2.76 tok/s, 4.33 GiB working set, concurrent 4/4 200.
- Mistral Full Vulkan: 18.0-19.7 tok/s, 4.5-4.7 GiB working set, GPU dedicated
  6.84-6.92 GiB including desktop; 977-token prefill 38.5 s.
- Mistral Hybrid 8/32, context 8192: 3.46 tok/s short prompts; 1,218-token
  prefill **436.5 s**; not interactive for long context.
- Session compression: 416/512,
ebuild, 9 messages removed, system prompt
  preserved. Limits return 507; lock returns 503; .bak recovery and corrupt
  isolation pass.
- Switching Mistral to TinyLlama and back succeeded on Full Vulkan. A switch to
  stories15M failed explicitly because its context is 128 vs the server's 2048;
  the old model stayed serving. Large-to-large zero-downtime switching was not
  proven.

## MCP external integration

The NEXUS client was tested against an independent external MCP server:
18/18 combined tests, including reconnect, timeout, malformed response,
1,000,000-byte response, schemas, and denial. A real Mistral agent auto-selected
mcp_ext_echo, executed after approval, returned mcp-phase4, and denied
mcp_ext_send without executing it.

## Security

scripts/verify-phase4-security.py passed 9/9: auth, key file, no key in log,
path traversal, 413 body limit, undeclared tool rejection, unload 503, LAN bind
without key refused, and LAN IP auth. A real defect was fixed: streamed early
errors were not sent, so unload then chat returned an empty reply; it now
returns JSON 503. Session byte-limit errors now return 507.

## Prefix cache performance

Real Mistral, context 2048, 5 trials, identical prompts, Greedy outputs matched:

| Placement | Cache | TTFT mean �} SD | Reuse | Gen tok/s |
|---|---|---:|---:|---:|
| CPU | ON | 1,353.4 �} 4.6 ms | 89.19% | 2.80 |
| CPU | OFF | 12,219.5 �} 115.7 ms | 0% | 2.81 |
| Full GPU | ON | 166.4 �} 6.4 ms | 89.74% | 20.68 |
| Full GPU | OFF | 1,516.4 �} 9.1 ms | 0% | 21.45 |
| Hybrid 8/32 | ON | 1,131.6 �} 8.4 ms | 90.24% | 3.53 |
| Hybrid 8/32 | OFF | 11,536.6 �} 78.8 ms | 0% | 3.50 |

## Build/test status

- Windows clean CTest: 280/280.
- Linux clean CTest: 222/222.
- Windows ASAN: 223 pass / 20 skip; Linux ASAN: 171 pass / 28 skip.
- Hub surface 4/4 including real model; Hub UI 9/9; Hub core 6/6.
- Python 7/7; TypeScript 6/6 + strict tsc; C++ 3/3; MCP 18/18.
- Developer examples 4/4: Python/TypeScript basic and streaming against a
  temporary stories260K server; no model download.
- TUI ConPTY 4/4; TUI UX PASS; CLI PASS.
- Website 28 pages, links/SEO/HTTP PASS; accessibility rechecked.
- Development installer `dist/NEXUS-1.1.0-phase4-dev-Setup.exe`, SHA256
  `30A2977CBDF0BF9AC7DE39CC55A7A679BC0F5E5B921CB5DFBAFF46A8E6EDBD68`;
  install/uninstall/reinstall/PATH and recovery PASS.
- Installed binaries refreshed after backup
  `%TEMP%\nexus-final-backup-20261205-152529`: CLI `BF1D...D97D`, Hub
  `D29F...912E`, Server `E0CE...8B36`; installed server smoke passed including
  unload → JSON 503.
- Admission-enabled 30-minute Mistral high-load stress: **68,350 requests,
  0 failures, 29,560 expected 503 server_busy, 0 timeouts, 0 unexpected 5xx,
  0 crashes**; p95 32 ms, p99 2,016 ms, working set 4.47 GiB.
- Pre-admission runs had 43/1,565, 1/1,531, and 1/1,086 client timeouts; they
  are retained as historical failures, not as a pass.

## Remaining blockers / not verified

- Real tool quality 14/17; three failures above are not fixed.
- Native tool tokens/streaming/automatic execution, multi-agent MCP, session
  TTL/migration, KV quantization, speculative decoding, and Qwen2/Gemma2/Phi-3
  inference are not implemented.
- Large-to-large zero-downtime model switching, competitor benchmarks, real
  IME/Narrator/DPI/legacy Console, second-machine LAN/TLS, Linux GPU, and OS ACL
  review remain manual/unavailable.

See docs/PHASE4_VERIFICATION.md, docs/PHASE4_REAL_MODEL_TOOL_CALLING.md,
docs/PHASE4_RESEARCH.md, docs/SECURITY_PHASE4.md, and
docs/WEBSITE_ACCESSIBILITY.md for details.
