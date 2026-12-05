# NEXUS Autonomous Development Final Report

Date: 2026-12-05  
Start HEAD: `701c86f2589533dbb761a816525de5909d45e9bf`  
Validated code HEAD: `09747d5d0d9db01cc9b5ae06fc98caedc0328ac8`  
Final report commit: see the latest `development` commit after this report.

## 1. Overall result

**Not Ready** for formal release.

This increment implemented and verified the P0 generation admission/backpressure
control, completed a 30-minute high-load Mistral stress with zero unexpected
failures, added tests and documentation, rebuilt ASAN/Linux and the installer,
and refreshed the installed binaries. Remaining blockers are real-model tool
quality (14/17), missing OpenAPI/API Explorer, and manual clean-VM/LAN/TLS/UI
acceptance.

## 2. Starting Git state

- Branch: `development`
- HEAD: `701c86f2589533dbb761a816525de5909d45e9bf`
- Working tree: clean
- `v1.0.0` tag: absent
- Push/public release: not performed

## 3. Ending Git state

- Branch: `development`
- Validated code HEAD: `09747d5d0d9db01cc9b5ae06fc98caedc0328ac8`
- Final report commit: the latest `development` commit (this file)
- Working tree: clean after the report commit
- Tags at HEAD: none
- Push: none
- RC.7/RC.8/RC.9 tags and artifacts: unchanged

## 4. Implemented features

- Bounded generation admission controller:
  - `--max-generation-inflight` (default 1)
  - `--generation-queue` (default 1)
  - `--generation-queue-timeout-ms` (default 2000)
- `503 server_busy` + `Retry-After` when the generation slot/queue is full.
- `503 server_shutting_down` for shutdown waiters.
- Health/models/node/session metadata do not acquire a generation slot.
- `/v1/node` generation counters: active, waiters, max inflight, queue capacity,
  rejected, timeouts, completed.
- Queue release on completion/error/cancellation; model-unload race returns
  `503 model_not_loaded`.
- Soak harness understands expected `503 server_busy` and reports it separately
  from timeouts/errors.
- `scripts/verify-admission-control.py`: real Mistral concurrent admission test.
- New tests:
  - `GenerationAdmissionRejectsSecondRequestAndRecovers`
  - `SerializesRetryAfterHeader`
  - node admission fields
- Quick Start, API Error Reference, Compatibility, and runnable Python/TypeScript
  examples from the prior increment remain valid.

## 5. Fixed defects

- Pre-admission Soak timeouts from unbounded generation waiting.
- Streamed early responses not sent (unload chat empty reply) — fixed earlier.
- Session byte limit returned 500; now 507 `session_limit_error`.
- Model unload while a request waits in admission now returns 503 instead of a
  generic 400/500.
- Retry-After serialization is covered by a test.

## 6. Runtime performance

Measured on AMD Ryzen 7 5700X + Radeon RX 9060 XT 8 GB.

- CPU Mistral Q4_K_M: 2.76 tok/s, 4.33 GiB working set.
- Full Vulkan 32/32: 18.0–19.7 tok/s, 4.5–4.7 GiB working set.
- Hybrid 8/32: 3.46 tok/s short prompt; 1,218-token prefill 436.5 s.
- Full GPU 977-token prompt: 38.5 s prefill, 17.5 tok/s generation.

## 7. CPU / GPU / Hybrid comparison

| Placement | Generation | TTFT / Prefill | Working set |
|---|---:|---:|---:|
| CPU | 2.76 tok/s | 5.4 s TTFT (short) | 4.33 GiB |
| Full Vulkan | 18–19.7 tok/s | 0.60–0.62 s TTFT (short) | 4.5–4.7 GiB |
| Hybrid 8/32 | 3.46 tok/s | 4.79 s TTFT (short) | 4.76 GiB |
| Full GPU long | 17.5 tok/s | 38.5 s for 977 tokens | 4.5 GiB |
| Hybrid long | 2.36 tok/s | 436.5 s for 1,218 tokens | 4.76 GiB |

## 8. API Server improvements

- Admission/backpressure implemented and documented.
- Health remains 200 while a generation holds the slot.
- `Retry-After` emitted for `server_busy`.
- `/v1/node` exposes queue/generation metrics.
- Existing API shape retained; 503 is an additive overload response.
- No Prometheus `/metrics` endpoint yet; no strict FIFO fairness guarantee; a
  queued client disconnect is not independently detected before slot grant.

## 9. Soak results

### Pre-admission historical failures

| Interval | Requests | Timeouts | p95 |
|---|---:|---:|---:|
| 0.05 s | 1,565 | 43 | 29,188 ms |
| 0.5 s | 1,531 | 1 | 19,125 ms |
| 5.0 s | 1,086 | 1 | 9,625 ms |

No HTTP 5xx or crash; all failures were client 30 s timeouts.

### Admission-enabled final run — PASS

- Duration: 1,801.6 s
- Threads: 4, interval 0.05 s
- Model: Mistral Q4_K_M, Full Vulkan, context 2048
- Requests: **68,350**
- Failures: **0**
- Expected backpressure: **29,560** × 503 `server_busy`
- Expected tool 422: **174**
- Sessions: **7,594**
- HTTP: 38,616 × 200, 29,560 × 503, 174 × 422
- p50 15 ms, p95 32 ms, p99 2,016 ms, max 10,829 ms
- Working set 4.47 GiB, peak 4.55 GiB
- Client timeouts: 0
- Unexpected HTTP 5xx: 0
- Crashes: 0
- Errors list: empty

## 10. Stress results

60-second high-load probe with the final build:

- 2,254 requests, **0 failures**
- 965 expected 503 backpressure
- 6 expected tool 422
- p50 15 ms, p95 32 ms, p99 2,016 ms, max 9,703 ms
- No timeouts/5xx/crash

## 11. Tool calling evaluation

Real Mistral-7B-Instruct Q4_K_M: **14/17**

Failures:

1. General question called `hub_echo` unnecessarily.
2. Missing weather location invented as `city_name`.
3. `"banana"` coerced to `1`.

Passed: clock, echo, weather, numeric arguments, parallel calls, forced choice,
`tool_choice=none`, injection resistance, real-result follow-up, real-error
follow-up, denial, timeout, cancellation.

The 14/17 result remains a blocker; no 17/17 claim.

## 12. SDK verification

- Python: 7/7
- TypeScript: 6/6 + strict `tsc --noEmit`
- C++: 3/3 (Windows/WinHTTP only)
- MCP: 18/18 (6 server + 3 client/agent + 9 external peer)
- Examples: 4/4 Python/TypeScript basic+streaming against stories260K

## 13. OpenAPI / API Explorer

**Not implemented.**

- Hand-written API docs, error reference, Quick Start, compatibility, and
  examples exist.
- No OpenAPI 3.1 document, generated SDK contract check, or interactive API
  Explorer exists yet.
- This is a Developer Platform blocker.

## 14. Website

- 28 pages, EN/JA.
- Build/link/SEO/HTTP verification: PASS.
- axe-core 4.10.2 on 9 EN/JA pages: **0 WCAG A/AA violations**.
- `color-contrast` remains incomplete on gradient backgrounds; manual.
- Quick Start/Errors sections and runnable-example card added.
- Mobile 390 px, keyboard focus, scrollable tables, metadata, OGP verified.
- Placeholder `https://nexus.example` is not a public origin.

## 15. Developer Platform

- `docs/QUICKSTART.md`: verified build/server/SDK/streaming/sessions/tools path.
- `docs/API_ERRORS.md`: status/error/retry reference.
- `docs/COMPATIBILITY.md`: API/session/tool/MCP/SDK compatibility contract.
- `examples/`: Python/TypeScript basic, streaming, tool loop; verifier 4/4.
- Remaining: OpenAPI, API Explorer, SDK version unification, clean-VM E2E.

## 16. Security

- Local security checks: 9/9.
- Auth, key file, no key in log, traversal 404, oversized 413, undeclared tool
  400, unload 503, LAN bind without key refused, LAN IP auth.
- ASAN/UBSAN passed for the changed runtime target.
- Not verified in this increment: real second-machine LAN/TLS, OS ACL review,
  new fuzz/static-analysis/secret-scan runs, malicious-model prompt injection
  beyond the tested injection prompt.

## 17. Installer

- Installer: `dist/NEXUS-1.1.0-phase4-dev-Setup.exe`
- SHA256:
  `30A2977CBDF0BF9AC7DE39CC55A7A679BC0F5E5B921CB5DFBAFF46A8E6EDBD68`
- Install/uninstall/reinstall/PATH/user-data PASS.
- Recovery/repair/interruption/invalid-path/permission PASS.
- Development artifact only; not signed, not publicly released.

## 18. CI/CD

- Existing CI configuration was not changed in this increment.
- Local Windows/Linux clean builds and ASAN were executed.
- No GitHub-hosted CI run, push, or artifact publication.
- OpenAPI validation and coverage jobs are not added.

## 19. Test totals

| Target | Result |
|---|---:|
| Windows clean CTest | 280/280 pass |
| Linux clean CTest | 222/222 pass |
| Windows ASAN/UBSAN | 223 pass / 20 skip |
| Linux ASAN/UBSAN | 171 pass / 28 skip |
| Hub core | 6/6 |
| Hub UI | 9/9 |
| Hub surface | 4/4 |
| MCP | 18/18 |
| Examples | 4/4 |
| TUI ConPTY | 4/4 |
| TUI UX | PASS |
| CLI | PASS |
| Website axe | 0 violations, 9 pages |

## 20. PASS / FAIL / SKIP

- PASS: admission control, 30-min high-load stress, Windows/Linux clean tests,
  ASAN, Hub, SDK, MCP, examples, installer, website links/axe, security local.
- FAIL / incomplete: real tool quality 14/17; OpenAPI/API Explorer; clean-VM
  E2E; manual LAN/TLS/ACL/IME/Narrator/DPI.
- SKIP: hardware-dependent/optional tests (Vulkan-specific tests when model or
  Vulkan unavailable; manual environments).

## 21. Coverage

**Not measured.** No coverage tool/report was run in this increment. Do not
claim a coverage percentage.

## 22. Performance regression

- Mistral prefix-cache numbers are unchanged from the prior measurement.
- Admission adds a bounded wait/reject path; p95 of the admission-enabled
  high-load stress was 32 ms for the mixed workload, with p99 2,016 ms from the
  2 s queue timeout.
- No formal before/after regression suite or baseline gate exists.

## 23. Unimplemented

- Native/grammar-constrained tool tokens
- Tool-call streaming and automatic execution
- MCP multi-agent orchestration
- Session TTL and schema migration
- KV cache quantization
- Speculative decoding
- Qwen2/Gemma2/Phi-3 transformer inference
- Linux GPU/Vulkan
- C++ SDK Linux transport
- OpenAPI/API Explorer
- Prometheus metrics endpoint
- Strict FIFO generation queue fairness
- Queued-client disconnect detection

## 24. Unverified

- Real instruct tool quality beyond 14/17
- Tool timeout/cancel/max-round E2E with a real model
- Large-to-large zero-downtime model switch
- 70B/OOM/GPU OOM
- Competitor benchmark (Ollama/LM Studio/llama.cpp)
- Real second-machine LAN/TLS and OS ACL
- Real IME/Narrator/legacy Console/physical DPI
- Website screen reader, Safari/Firefox, real mobile
- Full clean-VM install-to-inference E2E

## 25. Manual work required

1. Run the clean Windows VM/sandbox E2E.
2. Test a real second machine over LAN with a TLS reverse proxy.
3. Review OS ACLs for the session directory.
4. Run Narrator/NVDA, IME, legacy Console, 100/125/150/200% DPI checks.
5. Perform human visual review of Hub and website.
6. Review real-model tool quality and decide whether a larger model is needed.
7. Approve any publication, tag, push, or domain action.

## 26. Release readiness

**C. Not Ready**

P0 admission/stress is now PASS, but tool quality and Developer Platform gaps,
plus manual clean-environment/security/UX acceptance, prevent a release-ready
judgment.

## 27. Residual risks

- Tool quality 14/17 and possible unsafe/incorrect arguments in new prompts.
- Generation backpressure returns 503 under load; clients must retry correctly.
- Queue fairness is not strict FIFO.
- A queued client disconnect is not actively cancelled before slot grant.
- Large-to-large model switching can exhaust VRAM.
- Manual LAN/TLS/ACL/IME/Narrator/DPI acceptance is incomplete.
- No coverage measurement or OpenAPI contract gate.

## 28. Next work

1. Improve tool selection/arguments toward general 17/17 without hardcoding.
2. Add OpenAPI 3.1 + generated contract checks + API Explorer.
3. Run clean-VM E2E and real LAN/TLS/ACL checks.
4. Add per-request-type latency metrics and Prometheus output.
5. Add strict queue fairness/client-disconnect handling.
6. Add coverage and CI gates; keep long soak separate.
7. Rebuild/re-sign/release only after human approval.

## 29. Changed files (this increment)

- `server/src/http_server.cpp`
- `server/src/http_server.hpp`
- `server/src/main.cpp`
- `tests/test_api_server.cpp`
- `scripts/verify-api-soak.py`
- `scripts/verify-admission-control.py`
- `README.md`
- `docs/API_SERVER.md`
- `docs/API_ERRORS.md`
- `docs/COMPATIBILITY.md`
- `docs/DEVELOPER_PLATFORM.md`
- `docs/FEATURE_PARITY_MATRIX.md`
- `docs/IMPLEMENTATION_STATUS.md`
- `docs/MANUAL_VERIFICATION_QUEUE.md`
- `docs/PHASE4_VERIFICATION.md`
- `docs/UNIFIED_DEVELOPMENT_REPORT.md`
- `website/build.mjs`
- `website/dist/docs/index.html`
- `website/dist/ja/docs/index.html`
- `website/dist/products/api-server/index.html`
- `website/dist/ja/products/api-server/index.html`
- `examples/` and earlier Phase 4 docs/tests from the previous increment

## 30. Commits (this increment)

```text
09747d5 feat(website): document generation admission and error responses
9126107 docs: record admission control and 30-minute high-load stress
9783634 feat(server): add bounded generation admission and 503 backpressure
+       docs: add NEXUS autonomous development final report
```

Previous relevant commits remain:

```text
701c86f feat(website): add developer quick start, errors, and examples
0f1dbfa docs: add Quick Start, API errors, compatibility, and runnable examples
ccc3ce8 docs: add Phase 4 KV, speculative decoding, and architecture research
...
```
