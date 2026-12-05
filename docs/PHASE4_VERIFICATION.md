# NEXUS Phase 4 Verification

Date: 2026-12-05 (final increment started from `development` HEAD `bfd6201`, clean tree)

This report records what was actually executed on this machine. It does not
treat a running test as a pass, does not infer unmeasured model quality, and
does not publish or push anything.

## Environment

- Windows: MinGW-w64 GCC 15.2.0, CMake 4.3.3, Ninja.
- Linux: WSL Ubuntu, GCC 15.2.0, CMake 4.2.3.
- CPU: AMD Ryzen 7 5700X, 8 cores / 16 threads, 31.93 GiB RAM.
- GPU: AMD Radeon RX 9060 XT, 7.95 GiB device-local VRAM, Vulkan compute.
- Local GGUF discovery:
  - `D:\NEXUS\.cache\models\mistral7b\Mistral-7B-Instruct-v0.3-Q4_K_M.gguf`
    (4,372,812,000 bytes, SHA256
    `1270d22c0fbb3d092fb725d4d96c457b7b687a5f5a715abe1e818da303e562b6`,
    llama, context 32768, Q4_K_M/Q6_K, 32 layers, 4096 embedding).
  - `D:\NEXUS\.cache\models\tinyllama\tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf`
    (llama, context 2048, chat/instruct).
  - `D:\NEXUS\.cache\models\qwen15b\qwen2.5-1.5b-instruct-q4_k_m.gguf`
    (qwen2, metadata inspectable, transformer inference not implemented).
  - `stories15M.gguf`, `stories260K.gguf`, and quantized test variants.
- No model was downloaded, moved, or deleted. Qwen2.5 remains unsupported for
  inference because the `qwen2` graph is not implemented.

## Real-modelled tool calling

Measured with `scripts/verify-real-tool-calling.py` on
Mistral-7B-Instruct-v0.3 Q4_K_M, Full Vulkan, context 4096, greedy.

**Result: 17/17 prompt-based cases passed.** Full case table and analysis:
[`PHASE4_REAL_MODEL_TOOL_CALLING.md`](PHASE4_REAL_MODEL_TOOL_CALLING.md).

- Passed: no-tool question, clock, echo, weather, numeric conversion, parallel
  two-call, forced tool, `tool_choice=none`, prompt injection, redeclared-tool
  safety, missing required argument, wrong-typed value, real-result follow-up,
  real-error follow-up, denial, timeout, and cancellation.
- The missing-location case is now rejected or answered without a fabricated
  success; the wrong-typed value is rejected by JSON Schema (`422`) instead of
  being coerced.
- The server never executed a tool. Every successful response reported
  `auto_executed:false`.
- This is prompt-based JSON tool calling, not native model-specific function
  tokens. The pass rate is limited to this model, quantization, prompt set,
  context, and backend.
- Prompt tokens with the final policy: 364 for Mistral; the tiny
  stories260K tokenizer uses 713, so context 512 returns 422 `context_error`
  with this tool set. Context 1024+ works on the tiny model.

## Hub real-model E2E

`HubUiNewSurfaceTest.RealModelToolApprovalEndToEnd` was run with the real
Mistral model on Full Vulkan. The final rerun passed in 410 seconds (an earlier
run took 48.9 seconds; the difference is machine load, not a behavior change):

1. The model requested `hub_clock`; the Hub displayed the name and `{}`.
2. The result was not visible before approval.
3. Approve executed the safe clock tool and the result was sent back; the model
   produced a final answer.
4. A second request was denied; `Denied by user. No tool was executed.` was
   shown and no clock result appeared.
5. A two-tool request presented both `hub_clock` and `hub_echo`; one approval
   executed both and the final answer arrived.

The Hub surface suite passed **4/4** with this real-model test enabled.

## Runtime, memory, and GPU

Script: `scripts/verify-phase4-runtime.py` (real Mistral only).

### CPU, context 2048

- Working set: 4.33 GiB after model load; 4.34 GiB after concurrent requests.
- Basic chat: 2.76 tok/s, 5.4 s TTFT.
- 32-token generation: 15.8 s, 2.74 tok/s.
- Four concurrent chats: all 200; latencies 5.1-20.7 s (engine serializes
  generation).
- Invalid model load: 400 `invalid_request_error`; old model still served 200.
- Load + cancel: 202 + 202; phases `cancelling` → `cancelled`; old model still
  served 200.
- Unload: 200; next chat: 503 `model_not_loaded` after the socket-response fix.
- Reload: 202 → loaded; chat 200.

### Full Vulkan, context 2048/4096

- Working set: 4.5-4.7 GiB; GPU dedicated usage 6.84-6.92 GiB including the
  desktop baseline (about 4.45 GiB attributable to the model).
- Basic chat: 18.0-19.7 tok/s, 0.60-0.62 s TTFT.
- 977-token prompt at context 4096: prefill 38.5 s, TTFT 38.6 s, generation
  17.5 tok/s.
- Four concurrent chats: all 200; 0.65-2.49 s.
- Switch to TinyLlama-Chat and back to Mistral: both loaded; both chats 200.
- A switch to stories15M failed because that model's context is 128 while the
  server was started with context 2048; the old Mistral stayed serving. This is
  the documented explicit-context rule, not a silent success.
- Loading a second large model while the old large model remains resident is
  limited by VRAM. The tiny/TinyLlama switch fit; a large-to-large
  zero-downtime switch was not proven.

### Hybrid Vulkan, 8/32 layers, context 8192

- Startup working set 1.21 GiB; after generation 4.76 GiB; GPU dedicated
  3.5 GiB total including desktop.
- Basic chat 3.46 tok/s, 4.79 s TTFT.
- 1,218-token prompt: prefill **436.5 s**, TTFT 436.7 s, generation 2.36 tok/s.
- 32-token generation: 12.8 s, 3.52 tok/s.
- This is a real performance limitation for long-prompt hybrid work; it is not
  suitable for interactive long-context use in this configuration.

## Context management and persistent sessions

Script: `scripts/verify-phase4-sessions.py`, stories260K, context 512.

- Five sessions created; sixth: 507 `session_limit_error`.
- Message limit: 507 `session_limit_error`.
- Byte limit: 507 `session_limit_error` (previously 500
  `session_persistence_error`; fixed).
- Context planning: **used 416/512, action `rebuild`, 9 messages removed**;
  system prompt `System rule 0` preserved; latest assistant retained.
- Files: 5 JSON, 2 `.bak`, 0 `.tmp`, `sessions.lock` present, schema 1.
- Second server on the same directory: 503 `session_store_unavailable`.
- Corrupt primary + valid backup: restart restored 10 messages and the system
  prompt.
- Corrupt primary + corrupt backup: session isolated (404), at least one
  `.corrupt-*` file, health still 200.
- Normal restart: 4 sessions restored (one intentionally isolated).

## MCP external integration

The NEXUS client was tested against an independent external MCP server
(`mcp/external_mcp_stub.py`), not only the NEXUS server.

- `mcp/test_nexus_mcp_external.py`: **9/9 PASS**:
  initialize/protocol, tools/list, tools/call, resources/list/templates/read,
  missing/wrong arguments, tool error, 1,000,000-byte response, timeout then
  recovery, clean reconnect, disconnect detection, first-spawn retry, malformed
  response timeout, approved agent execution, denied side-effect execution.
- Combined MCP suite: **18/18 PASS** (6 server + 3 client/agent + 9 external).
- Real Mistral external-agent run:
  - auto-selected `mcp_ext_echo` with `{"text":"mcp-phase4"}`;
  - approval executed the external tool; result `mcp-phase4` returned;
  - final answer contained `mcp-phase4`;
  - `mcp_ext_send` was denied; `ToolApprovalError`; external executor never ran.
  - Elapsed: 23.3 s (echo) and 14.0 s (denial) on Full Vulkan.

## Security audit

Script: `scripts/verify-phase4-security.py`. **9/9 PASS.**

- No key → 401; with key → 200; `/health` remains open.
- `--api-key-file` works; the key did not appear in the startup log.
- Session traversal attempt → 404; no outside file created.
- Oversized body → 413.
- Undeclared `tool_choice` → 400; no execution.
- Unload then chat → JSON 503, not an empty reply.
- LAN bind without a key → process exits (exit 1).
- LAN host IPv4 with a key: no key 401, key 200.
- TLS reverse proxy, real second-machine LAN, OS file ACL review, and
  malicious-model prompt injection remain manual/unverified.

## Developer Platform

- `docs/QUICKSTART.md`: build, API Server, API-key file, Python/TypeScript/C++
  SDK (Windows and Linux), streaming, sessions, tools, lifecycle, errors,
  metrics/OpenAPI, and troubleshooting.
- `docs/API_ERRORS.md`: statuses, error types, retry guidance, FIFO admission,
  and the serialized-generation capacity limit.
- `examples/verify_examples.py`: starts a temporary stories260K server and runs
  Python and TypeScript basic/streaming examples. **4/4 PASS**, no model
  download. `examples/python/tool_call.py` is documented as requiring a model
  that emits a tool call.
- Website `/docs/`, `/developers/`, `/explorer/`, and their Japanese
  counterparts include Quick Start, Errors/Limits, tool calling, SDKs, OpenAPI,
  and Explorer guidance.
- OpenAPI 3.1: `website/openapi.json` (16 paths, 18 operations, 26 schemas),
  validated by `scripts/verify-openapi.py`; served as `/openapi.json`.
- API Explorer browser E2E: loaded OpenAPI, selected `GET /v1/models`, sent an
  authenticated loopback request, and rendered `200` with the model JSON.
  Requests are loopback-only and sent only after an explicit click; the API key
  is kept out of the URL.
- Exact-origin CORS (`--cors-origin`) and preflight were verified with a real
  server (`204` preflight, `Access-Control-Allow-Origin`, authenticated GET).
- Prometheus `/metrics`: HTTP count/errors/duration, generation
  active/waiters/rejected/timeouts/disconnected/completed, model state,
  sessions, RAM, and VRAM. No prompts or keys are included.

## Generation admission, FIFO, and disconnect handling

- Added `--max-generation-inflight` (default 1),
  `--generation-queue` (default 1), and
  `--generation-queue-timeout-ms` (default 2000).
- Generation admission is independent of the HTTP worker pool. Excess
  generation receives **503 `server_busy`** with **`Retry-After: 1`** instead of
  occupying an unbounded queue. Health/models/node/session metadata do not
  acquire a generation slot.
- Waiters are ordered by ticket and served **strict FIFO**. A timed-out waiter
  or a waiter whose TCP client disconnected is removed without consuming a slot.
  Unit tests cover arrival order, timeout, queue-full rejection, shutdown, and
  disconnect.
- `/v1/node` reports active/waiting/rejected/timeout/disconnected/completed
  generation counters.
- `scripts/verify-admission-control.py` on real Mistral Full Vulkan:
  - first 64-token generation: 200 in 3.0 s
  - `/health` during generation: 200
  - second generation: 503 `server_busy`, `Retry-After: 1`
  - after the first completed: 200
- 60-second high-load probe with 1 active + 1 waiter:
  - 2,245 requests, **0 failures**
  - 972 expected 503 rejections
  - 7 expected tool 422
  - p50 15 ms, p95 32 ms, p99 2,016 ms, max 10,672 ms
  - no client timeout, no HTTP 5xx, no crash
- New tests: `GenerationQueueTest.*` (6),
  `GenerationAdmissionRejectsSecondRequestAndRecovers`,
  `SerializesRetryAfterHeader`, `SerializesCorsPreflightHeaders`,
  `PrometheusMetricsExposeRuntimeAndAdmission`, and node admission fields.
- A final-code FIFO/disconnect E2E script (`scripts/verify-admission-queue.py`)
  is included; its result is recorded below with the 60-minute soak.

## Prefix-cache performance (real Mistral)

`scripts/measure-prefix-cache.py`, context 2048, 5 trials, identical prompts
for cache ON/OFF, greedy. All Greedy outputs matched.

| Placement | Cache | TTFT mean ± SD | Median | Reuse | Gen tok/s |
|---|---|---:|---:|---:|---:|
| CPU | ON | 1,353.4 ± 4.6 ms | 1,350.8 ms | 89.19% | 2.80 |
| CPU | OFF | 12,219.5 ± 115.7 ms | 12,156.7 ms | 0% | 2.81 |
| Full GPU | ON | 166.4 ± 6.4 ms | 164.5 ms | 89.74% | 20.68 |
| Full GPU | OFF | 1,516.4 ± 9.1 ms | 1,512.4 ms | 0% | 21.45 |
| Hybrid 8/32 | ON | 1,131.6 ± 8.4 ms | 1,129.5 ms | 90.24% | 3.53 |
| Hybrid 8/32 | OFF | 11,536.6 ± 78.8 ms | 11,513.4 ms | 0% | 3.50 |

This measures prompt reuse on one machine and one model/quantization. It is not
a competitor comparison and is not extrapolated to other models.

## Build and automated tests

- Windows clean build: **289/289 CTest PASS**.
- Linux clean CPU build (WSL): **225/225 CTest PASS** (222 runtime/CLI/shared
  plus 3 C++ SDK transport tests).
- Windows ASAN/UBSAN: **232 passed, 20 skipped, 0 failed** (252 total).
- Linux ASAN/UBSAN: **171 passed, 28 skipped, 0 failed**; C++ SDK **3/3** under
  ASAN/UBSAN.
- Hub core: 6/6; Hub UI: 9/9; Hub surface: 4/4 including the real-model test.
- Python SDK: 7/7; TypeScript: 6/6 + strict `tsc`; C++ SDK: 3/3 on Windows and
  3/3 on Linux.
- MCP: 18/18 (including 9 external-peer tests).
- TUI ConPTY: 4/4; TUI UX: PASS; CLI verification: PASS.
- Coverage (Linux gcov, repository sources, 225 tests): engine **82.56%**,
  shared **78.80%**, C++ SDK **71.68%**, headers 97.82%, CLI 21.57%;
  non-test total **62.58%** (6,240/9,972) against a 60% gate. Tests are
  excluded from the gate.
- New regressions fixed in Phase 4:
  - streamed early errors were not sent (unload chat returned an empty reply);
  - session byte-limit errors were 500 instead of 507;
  - tool-policy tests now accept a valid forced call as well as a clear 422;
  - tool envelopes with trailing JSON are parsed by the first balanced object;
  - schema `minLength`/`minimum`/`enum`/`additionalProperties` violations return
    422 instead of accepting coerced values.

## Website

- Build: 30 pages (15 EN + 15 JA including localized 404s).
- Link/SEO/HTTP verification: PASS (28 routed pages, 6 assets, 404).
- OpenAPI served at `/openapi.json`; validator PASS (16 paths, 18 operations).
- Contact `/contact/` and `/ja/contact/` embed the existing Google Form, keep
  the direct external link and failure fallback, and do not modify the form.
- Brand mark/favicon/OG/header/footer use the same node-N asset as the Hub,
  EXE, and installer.
- API Explorer `/explorer/` and `/ja/explorer/`: browser E2E loaded OpenAPI,
  selected `GET /v1/models`, and received 200 from a local authenticated API.
- axe-core 4.10.2 on all 30 pages: **0 WCAG A/AA violations**. `color-contrast`
  remains incomplete on gradient backgrounds and is manual.
- New `/developers/` scrollable-table violation was fixed by making every
  `.table-wrap` focusable (`tabindex="0"`); keyboard focus/scroll rechecked.
- Mobile 390 px: no horizontal overflow on `/`, `/contact/`, `/explorer/`,
  `/developers/`, `/docs/`; Contact iframe width 306 px.
- See `docs/WEBSITE_ACCESSIBILITY.md`.

## Installer and installed binaries

- Development installer:
  `dist/NEXUS-1.1.0-phase4-dev-Setup.exe`
  SHA256 `DC656A8FF6AF9EA67E0002642D33F0364ED0B4BBE7CFFE2C947EC8C540F92535`.
  It is a development artifact, not a public release.
- `verify-installer.ps1`: PASS (install/uninstall/reinstall/PATH, Hub smoke,
  user-data retention).
- `verify-installer-recovery.ps1`: PASS (repair, interruption resume,
  invalid path, permission denial, baseline cleanup, real profile unchanged).
- `verify-isolated-profile.ps1`: PASS (temporary profile install, Hub recovery,
  API auth/generation, uninstall/reinstall, real profile unchanged). This is an
  isolated profile, not a clean Windows VM.
- Installed binaries refreshed after backup
  `%TEMP%\nexus-ui-final-backup-20261205-221018` (final UI build):
  - CLI `BF1DF22E92BEDC80D650C0A7099971BB2D4A9FC372ED584BD640ABF7C6D0D97D`
  - Hub `367A92A1DF4418A8C2A02C93AF583CBBB0D05711788ADBCB53923A51F5B09325`
  - Server `B03D8A59E637C1F7C66403701E56268FC416733FFA1F01151DFCA995C3F1FC92`

## Soak and high-load stress

### 60-minute final soak (PASS)

`--threads 4 --interval 0.5`, 3,614.3 seconds, one active generation plus one
bounded waiter, 2-second queue limit, Mistral Full Vulkan, context 2048:

- Requests: **17,600**
- Failures: **0**
- Expected backpressure: **6,893** HTTP 503 `server_busy`
- Expected tool validation: **240** HTTP 422
- Sessions created/deleted: **1,955**
- HTTP status: 10,467 × 200, 6,893 × 503, 240 × 422
- Latency: p50 **15 ms**, p95 **2,031 ms**, p99 **13,890 ms**, max **20,172 ms**
- Working set 4.53 GB, peak 6.83 GB
- Client timeouts: **0**; unexpected HTTP 5xx: **0**; crashes: **0**;
  errors list: empty

This run used the admission-enabled build immediately before the FIFO ticket
implementation. The final-code FIFO build was then validated separately:

- FIFO/disconnect E2E: A→B→C completion order, observed waiters 2, disconnect
  counter 1, waiters returned to 0, `/metrics` 200.
- 10-minute final-code soak: **2,966 requests, 0 failures**, 1,162 expected
  503, 40 expected 422, p95 2,016 ms, p99 14,204 ms, max 16,078 ms, working
  set 4.47 GB, peak 4.56 GB, no timeouts/5xx/crash.

### Pre-admission failures (historical)

Three Mistral Full Vulkan runs before generation admission was implemented:

| Run | Requests | Timeouts | p95 | p99 |
|---|---:|---:|---:|---:|
| 0.05s interval | 1,565 | 43 | 29,188ms | 30,016ms |
| 0.5s interval | 1,531 | 1 | 19,125ms | 28,562ms |
| 5.0s interval | 1,086 | 1 | 9,625ms | 14,110ms |

There were no HTTP 5xx responses and no crashes. The failures were client
30-second timeouts caused by the serialized Engine being fed faster than it
could generate, especially forced-tool prompts. These pre-admission runs are
not passes.

### Admission-enabled high-load stress (PASS)

`--threads 4 --interval 0.05`, 1,801.6 seconds, one active generation plus one
bounded waiter, 2-second queue limit:

- Requests: **68,350**
- Failures: **0**
- Expected backpressure: **29,560** HTTP 503 `server_busy`
- Expected tool validation: **174** HTTP 422
- Sessions created/deleted: **7,594**
- HTTP status: 38,616 × 200, 29,560 × 503, 174 × 422
- Latency: p50 **15ms**, p95 **32ms**, p99 **2,016ms**, max **10,829ms**
- Working set 4.47GiB, peak 4.55GiB
- Client timeouts: **0**; HTTP 5xx other than the designed 503: **0**;
  crashes: **0**; errors list: empty

The intentional 503 is the backpressure policy, not an unhandled failure. The
server remained healthy, the queue recovered to 200 after generation completed,
and `/health` was independently verified as 200 while a generation held the
slot. This run used the admission-enabled clean build; the final clean build
also passed 280/280 CTest with the unload-race check added.

## Not complete / blocked

- Native/constrained tool tokens, tool-call streaming, and automatic execution
  are not implemented. Tool calling is prompt-based JSON with 17/17 measured on
  the current Mistral set.
- MCP multi-agent orchestration is not implemented.
- Session TTL and schema migration are not implemented.
- KV cache quantization and speculative decoding are not implemented.
- Qwen2/Gemma2/Phi-3 transformer inference is not implemented. The design
  evaluation is in `docs/PHASE4_RESEARCH.md`.
- Linux GPU/Vulkan is unavailable. The C++ SDK POSIX transport is implemented
  and tested on Linux for plain HTTP; HTTPS needs a local reverse proxy.
- Real IME/Narrator/legacy Console/physical DPI, second-machine LAN/TLS,
  full screen-reader review, and OS ACL acceptance remain manual.
- Mistral-7B competitor comparisons (Ollama/LM Studio/llama.cpp) were not run
  because equal-condition harnesses were not established.
- A large-to-large zero-downtime model switch was not proven; old-model
  retention can require room for two models.
- A clean Windows VM/sandbox was not available. `WindowsSandbox.exe` is absent;
  installer recovery and isolated-profile E2E were run instead.

## Completion criteria snapshot

| Criterion | Status |
|---|---|
| 1. Real instruct model available and tool quality measured | **PASS**: 17/17 prompt-based cases |
| 2. Hub real-model Tool Approval E2E | **PASS** |
| 3. Approve/deny/timeout/cancel safety | **PASS** for tested paths; real-model timeout/cancel tool path not forced |
| 4. MCP external connect/reconnect/timeout | **PASS** (external peer; 9/9) |
| 5. REST model lifecycle major cases | **PASS** for tested cases; large-to-large switch limited |
| 6. Large model/memory as far as hardware allows | **PARTIAL**: Mistral CPU/GPU/hybrid measured; no 70B/OOM-scale run |
| 7. Context management/long conversation | **PASS** for extractive compression; hybrid long-context is very slow |
| 8. Prefix cache correctness/performance | **PASS** for Mistral CPU/GPU/hybrid, greedy match |
| 9. Security audit recorded | **PASS** for local checks; LAN/TLS/ACL manual |
| 10. Hub/CLI major UX | **PARTIAL**: automated PASS; visual/IME/Narrator manual |
| 11. Windows/Linux clean build/tests | **PASS** (final counts in the report) |
| 12. Installer major behavior | **PASS** (install/uninstall/reinstall/PATH + recovery + isolated profile) |
| 13. Soak/stress | **PASS**: 60-minute final soak plus 30-minute high-load admission run |
| 14. Website/docs state matches implementation | **PASS** (30 pages, Contact, Explorer, final numbers) |
| 15. Unimplemented/unverified/BLOCKED separated | **PASS** (this document) |
| 16. OpenAPI 3.1 / API Explorer / Prometheus metrics | **PASS** |
| 17. FIFO fairness / queued client disconnect | **PASS** (unit + E2E) |
| 18. C++ SDK Linux transport | **PASS** (POSIX HTTP, tests on Linux) |
| 19. Coverage measurement and CI gates | **PASS locally**: gcov + thresholds; GitHub-hosted run not executed |
| 20. Clean Windows VM E2E | **BLOCKED**: Windows Sandbox absent; isolated-profile E2E used |

## UI redesign v2 verification (2026-12-06)

The Chat surface was rebuilt around a left/right conversation bubble view and a
single fixed composer. Verification after the rebuild:

- Windows CTest: **289/289, 0 failed** (54 skipped by environment).
- Hub UI tests with a real model: **9/9 PASS**.
- Hub surface tests: **3/3 PASS**; real Mistral Tool Approval E2E **PASS**
  (411 s).
- Linux ASAN CTest: **225/225, 0 failed**.
- TUI unit tests: **13/13 PASS**; TUI UX script **PASS**.
- Hub DPI simulation: 100/125/150/200% page bounds PASS.
- Screenshots: `docs/ui-redesign/v2/final/`; before comparison:
  `docs/ui-redesign/v2/current/`.
- Sizes reviewed: 1100x720, 1280x720, 1366x768, 1920x1080, 2560x1440.
- Themes reviewed: dark and light; languages: EN and JA; rail expanded and
  collapsed.

Known gaps in this pass: file attachment exists but the file-dialog selection
was not captured cleanly; image attachment, rendered tables/typeset math,
per-code-block horizontal scrolling, full syntax grammar, Narrator, physical
IME, mixed-monitor DPI, and clean-VM review remain unverified or unimplemented.
