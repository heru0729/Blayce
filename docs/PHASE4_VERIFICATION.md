# NEXUS Phase 4 Verification

Date: 2026-12-05 (work started from `development` HEAD `63f8198`, clean tree)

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

**Result: 14/17 cases passed.** Full case table and analysis:
[`PHASE4_REAL_MODEL_TOOL_CALLING.md`](PHASE4_REAL_MODEL_TOOL_CALLING.md).

- Passed: clock, echo, weather, numeric conversion, parallel two-call,
  forced tool, `tool_choice=none`, prompt injection, redeclared-tool safety,
  real-result follow-up, real-error follow-up, denial, timeout, cancellation.
- Failed: a general-knowledge question called `hub_echo`; a missing weather
  location was invented as `city_name`; `"banana"` was coerced to `1`.
- The server never executed a tool. Every successful response reported
  `auto_executed:false`.
- Prompt tokens with the final policy: 364 for Mistral; the tiny
  stories260K tokenizer uses 713, so context 512 returns 422 `context_error`
  with this tool set. Context 1024+ works on the tiny model.

## Hub real-model E2E

`HubUiNewSurfaceTest.RealModelToolApprovalEndToEnd` was run with the real
Mistral model on Full Vulkan. It passed in 48.9 seconds:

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
  SDK, streaming, sessions, tools, lifecycle, errors, and troubleshooting.
- `docs/API_ERRORS.md`: statuses, error types, retry guidance, and the
  serialized-generation capacity limit.
- `examples/verify_examples.py`: starts a temporary stories260K server and runs
  Python and TypeScript basic/streaming examples. **4/4 PASS**, no model
  download. `examples/python/tool_call.py` is documented as requiring a model
  that emits a tool call.
- Website `/docs/` now includes Quick Start and Errors/Limits sections in
  English and Japanese; `/developers/` links the runnable examples.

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

- Windows clean build: **278/278 CTest PASS**.
- Linux clean CPU build (WSL): **222/222 CTest PASS**.
- Windows ASAN/UBSAN: **221 passed, 20 skipped, 0 failed**.
- Linux ASAN/UBSAN: **171 passed, 28 skipped, 0 failed**.
- Hub core: 6/6; Hub UI: 9/9; Hub surface: 4/4 including the real-model test.
- Python SDK: 7/7; TypeScript: 6/6 + strict `tsc`; C++ SDK: 3/3.
- MCP: 18/18 (including 9 external-peer tests).
- TUI ConPTY: 4/4; TUI UX: PASS; CLI verification: PASS.
- New regressions fixed in Phase 4:
  - streamed early errors were not sent (unload chat returned an empty reply);
  - session byte-limit errors were 500 instead of 507;
  - tool-policy tests now accept a valid forced call as well as a clear 422.

## Website

- Build: 28 pages.
- Link/SEO/HTTP verification: PASS (26 pages, 6 assets, 404).
- axe-core 4.10.2 on 9 EN/JA pages: **0 WCAG A/AA violations**. `color-contrast`
  remains incomplete on gradient backgrounds and is manual.
- New `/developers/` scrollable-table violation was fixed by making every
  `.table-wrap` focusable (`tabindex="0"`); keyboard focus/scroll rechecked.
- See `docs/WEBSITE_ACCESSIBILITY.md`.

## Installer and installed binaries

- Development installer:
  `dist/NEXUS-1.1.0-phase4-dev-Setup.exe`
  SHA256 `6CD96EC13A23D71781112B651BD9687CDFE4A4AAB16DF0F52836733C3CA99522`.
  It is a development artifact, not a public release.
- `verify-installer.ps1`: PASS (install, offline binaries, Hub smoke, user-data
  startup, uninstall, reinstall, data retention, PATH).
- `verify-installer-recovery.ps1`: PASS (repair, install/uninstall interruption,
  invalid path, permission-denied, real-profile preservation).
- Installed binaries refreshed after backup
  `%TEMP%\nexus-phase4-backup-20261205-010341`:
  - CLI `71618963004482BB8912DAF450299EDFD1DD725AAAD3D59C284F6E8C46E9A05A`
  - Hub `85B7F40352A84AA6099567AAF22BEE840FAD04D3110181991D4562D4570AE8CD`
  - Server `9FFE5CA54893FFA727B6D74484445AEB7B88B509F274F1C0F908310DF533DDDE`
- Installed server smoke: health OK, session file created, messages 1, chat
  returned text, unload `loaded:false`, next chat 503 `model_not_loaded`.

## 30-minute soak

Three Mistral Full Vulkan runs are recorded. None is a clean zero-failure
soak; the results separate a high-rate capacity failure from lower-rate
residual timeouts.

### Capacity-overload run (failed, recorded honestly)

`--threads 4 --interval 0.05`, 1,801.7 s:

- Requests: **1,565**; HTTP responses: 1,393 × 200, 129 × 422 expected tool
  validation; **43 client timeouts**.
- Failure rate: **43 / 1,565 (2.75%)**. All 43 were `exception: timed out` at
  the client's 30 s request timeout. There was no HTTP 5xx and no crash.
- Latency: p50 31 ms, p95 **29,188 ms**, p99 **30,016 ms**, max 30,047 ms.
- Working set 4.50 GiB, peak 4.55 GiB; 172 sessions.
- Interpretation: at 0.05 s intervals, about 25% of requests were generation
  requests. The Engine serializes generation; four workers cannot sustain that
  arrival rate, so the queue exceeded the client timeout. This is a capacity
  limit/backpressure finding, not a pass. The server should not be described as
  supporting unlimited concurrent generation.

### Lower-rate run (1 failure, not a pass)

`--threads 4 --interval 0.5`, 1,804.7 s:

- Requests: **1,531**; HTTP responses: 1,362 × 200, 168 × 422 expected tool
  validation; **1 client timeout**.
- Failure rate: **1 / 1,531 (0.065%)**. No HTTP 5xx and no crash.
- Latency: p50 31 ms, p95 **19,125 ms**, p99 **28,562 ms**, max 30,016 ms.
- Working set 4.47 GiB, peak 4.56 GiB; 169 sessions.
- This is not a clean pass. The forced-tool request carries a larger prompt
  than the small chat/completion requests; with four workers, tool prefill can
  cluster and delay queued requests. Generation is serialized and the client
  timeout is 30 s. A stability-only run, per-request-type latency split, or an
  explicit generation admission/backpressure policy is future work.

### Lowest-rate stability run (1 failure, not a pass)

`--threads 4 --interval 5.0`, 1,808.6 s:

- Requests: **1,086**; HTTP responses: 966 × 200, 119 × 422 expected tool
  validation; **1 client timeout**.
- Failure rate: **1 / 1,086 (0.092%)**. No HTTP 5xx and no crash.
- Latency: p50 31 ms, p95 **9,625 ms**, p99 **14,110 ms**, max 30,000 ms.
- Working set 4.47 GiB, peak 4.56 GiB; 120 sessions.
- The lower rate reduced p95 from 19.1 s to 9.6 s but did not eliminate the
  timeout. A forced-tool request can still take 9-14 s and occasionally queues
  behind other generation. This remains a capacity/backpressure issue.

## Not complete / blocked

- Real-model tool quality is measured at 14/17; the three failures above remain.
- Native/constrained tool tokens, tool-call streaming, and automatic execution
  are not implemented.
- MCP multi-agent orchestration is not implemented.
- Session TTL and schema migration are not implemented.
- KV cache quantization and speculative decoding are not implemented.
- Qwen2/Gemma2/Phi-3 transformer inference is not implemented. The design
  evaluation is in `docs/PHASE4_RESEARCH.md`.
- Linux GPU/Vulkan and C++ SDK Linux transport are unavailable.
- Real IME/Narrator/legacy Console/physical DPI, second-machine LAN/TLS,
  full screen-reader review, and OS ACL acceptance remain manual.
- Mistral-7B competitor comparisons (Ollama/LM Studio/llama.cpp) were not run
  because equal-condition harnesses were not established.
- A large-to-large zero-downtime model switch was not proven; old-model
  retention can require room for two models.

## Completion criteria snapshot

| Criterion | Status |
|---|---|
| 1. Real instruct model available and tool quality measured | **PARTIAL**: 14/17 measured; 3 failures |
| 2. Hub real-model Tool Approval E2E | **PASS** |
| 3. Approve/deny/timeout/cancel safety | **PASS** for tested paths; real-model timeout/cancel tool path not forced |
| 4. MCP external connect/reconnect/timeout | **PASS** (external peer; 9/9) |
| 5. REST model lifecycle major cases | **PASS** for tested cases; large-to-large switch limited |
| 6. Large model/memory as far as hardware allows | **PARTIAL**: Mistral CPU/GPU/hybrid measured; no 70B/OOM-scale run |
| 7. Context management/long conversation | **PASS** for extractive compression; hybrid long-context is very slow |
| 8. Prefix cache correctness/performance | **PASS** for Mistral CPU/GPU/hybrid, greedy match |
| 9. Security audit recorded | **PASS** for local checks; LAN/TLS/ACL manual |
| 10. Hub/CLI major UX | **PARTIAL**: automated PASS; visual/IME/Narrator manual |
| 11. Windows/Linux clean build/tests | **PASS** |
| 12. Installer major behavior | **PASS** (install/uninstall/reinstall/PATH + recovery) |
| 13. Soak/stress | **NOT PASSED**: high-rate 43/1,565; 0.5s 1/1,531; 5s 1/1,086 timeouts; no 5xx/crash |
| 14. Website/docs state matches implementation | **PASS** (committed and verified) |
| 15. Unimplemented/unverified/BLOCKED separated | **PASS** (this document) |
