# NEXUS Autonomous Development Final Report

Date: 2026-12-05

Start HEAD: `bfd6201d99679d5dc0f12084b235a307ac5ad97a`

Validated code HEAD: `9921896ee6feab4d6cc3e978802c5b2b8daec698`

Final report commit: this documentation commit on `development`

## 1. Overall result

**Automated scope: PASS. Public release: NOT AUTHORIZED.**

This increment completed the remaining automatable 1.0.0 work: Contact pages,
OpenAPI 3.1 and a local API Explorer, Prometheus metrics, strict FIFO admission,
queued-client disconnect handling, a POSIX C++ SDK transport, JSON Schema
constraint enforcement, a 17/17 real-Mistral tool-calling run, a 60-minute soak,
coverage measurement, CI gates, installer rebuild, and full regression runs.

It did **not** create a `v1.0.0` tag, push, publish a release, modify RC tags or
artifacts, purchase a domain, enable a paid service, or download a model. A
public release remains blocked by checks that require a clean Windows VM, a
second physical machine, code signing, and human accessibility review.

## 2. Starting Git state

- Branch: `development`
- HEAD: `bfd6201d99679d5dc0f12084b235a307ac5ad97a`
- Working tree: clean
- `v1.0.0` tag: absent
- Push/public release: not performed

## 3. Implemented in this increment

### Website and Contact

- Added `/contact/` and `/ja/contact/` with the existing Google Form embedded
  through its 301 destination:
  `https://docs.google.com/forms/d/e/1FAIpQLScdN6D25VTEMAvp0nkEiqIKmIoQ0ThbqGcr7lAdiER8zUIpWg/viewform?embedded=true`.
- The original responder URL remains as the direct external link and fallback.
- Added header/mobile/footer navigation, bilingual text, categories, privacy
  notice, iframe loading state, and "use the direct link" failure guidance.
- The Google Form itself was not modified.

### OpenAPI 3.1 and API Explorer

- Added `website/openapi.json`: OpenAPI 3.1, 16 paths, 18 operations, 26 schemas,
  Bearer security, admission 503/`Retry-After`, sessions, tools, embeddings,
  metrics, lifecycle, and errors.
- Served as `/openapi.json`; added `/explorer/` and `/ja/explorer/`.
- Explorer is loopback-only, sends only after an explicit click, keeps the API
  key out of the URL, and can copy a curl command with a key placeholder.
- CORS is opt-in with `--cors-origin`; exact-origin preflight was verified.

### Prometheus metrics

- Added authenticated `GET /metrics` in Prometheus text format:
  HTTP count/errors/duration, generation active/waiters/rejected/timeouts/
  disconnected/completed, model state, sessions, RAM, and VRAM when available.
- No prompts, API keys, or tool arguments are exported.
- `/v1/node` now includes `generation_disconnected`.

### FIFO admission and client disconnect

- Replaced the condition-variable race with a ticket queue:
  - strict arrival-order service;
  - bounded active slots and waiters;
  - 2-second default wait;
  - `503 server_busy` + `Retry-After` on overflow/timeout;
  - `503 server_shutting_down` for shutdown.
- Waiting sockets are polled with `select`/`FIONREAD`; a closed client is removed
  without consuming a slot and is counted as `generation_disconnected`.
- Health/models/node/session metadata still do not acquire a generation slot.

### C++ SDK Linux transport

- Removed the Windows-only `#error` and added a self-contained POSIX socket
  transport (connect timeouts, polling, HTTP/1.1 headers, Content-Length,
  chunked decoding, SSE streaming, EOF bodies).
- Windows continues to use WinHTTP.
- The POSIX transport is plain HTTP only; TLS termination belongs in a local
  reverse proxy.
- The C++ SDK tests were ported to POSIX sockets and now run on Windows and
  Linux.

### Tool calling and JSON Schema

- Added schema constraints: `minLength`, `maxLength`, `minimum`, `maximum`,
  `minItems`, `maxItems`, `enum`, and `additionalProperties:false`.
- Added a balanced-object parser so trailing JSON/strings after the tool
  envelope are ignored.
- Strengthened the prompt policy with concrete no-tool, missing-argument, and
  wrong-type examples; added `minLength` to the Hub echo tool.
- Real Mistral-7B-Instruct Q4_K_M: **17/17** prompt-based cases.

### CI and coverage

- Added a Linux coverage job using `--coverage`, `gcov`, and
  `scripts/check-coverage.py`.
- Added an OpenAPI 3.1 validator (`scripts/verify-openapi.py`) to the website
  CI step.
- Added the C++ Linux SDK test and website verification to CI.
- Added a real-server FIFO/disconnect script
  (`scripts/verify-admission-queue.py`).

## 4. Fixed defects

- Real-model general question no longer forces an unnecessary `hub_echo` call.
- Missing required arguments are no longer invented; schema rejection returns
  422 (`minLength`/required) instead of a fabricated success.
- A non-numeric value is no longer coerced to a number; schema `minimum`/type
  validation returns 422.
- Tool envelopes with trailing JSON no longer fail parsing.
- Unbounded generator waiting no longer causes client timeout cascades.
- Queued clients that disconnect no longer consume the next generation slot.
- Prometheus duration formatting no longer changes later integer gauges to
  fixed-point values.
- C++ SDK builds and streams on Linux instead of failing at compile time.

## 5. Runtime performance (unchanged)

Measured on AMD Ryzen 7 5700X + Radeon RX 9060 XT 8 GB.

| Placement | Generation | TTFT / Prefill | Working set |
|---|---:|---:|---:|
| CPU | 2.76 tok/s | 5.4 s TTFT (short) | 4.33 GiB |
| Full Vulkan | 18–19.7 tok/s | 0.60–0.62 s TTFT (short) | 4.5–4.7 GiB |
| Hybrid 8/32 | 3.46 tok/s | 4.79 s TTFT (short) | 4.76 GiB |
| Full GPU long | 17.5 tok/s | 38.5 s for 977 tokens | 4.5 GiB |
| Hybrid long | 2.36 tok/s | 436.5 s for 1,218 tokens | 4.76 GiB |

Prefix-cache reuse remains 89.2% CPU, 89.7% Full GPU, and 90.2% hybrid with
matching greedy outputs.

## 6. API server and admission

- Defaults: one active generation, one bounded waiter, 2-second wait.
- FIFO tickets; timeout/disconnect removal; 503 + `Retry-After: 1`.
- `/metrics` and `/v1/node` expose live counters.
- `/health` remains available during generation.
- Exact-origin CORS is disabled by default.
- `generation_disconnected` is counted and exposed.

## 7. Soak and high-load results

### 60-minute final soak — PASS

Mistral Full Vulkan, context 2048, 4 threads, interval 0.5 s, 1 active + 1
waiter, 2 s timeout. Duration 3,614.3 s.

| Metric | Result |
|---|---:|
| Requests | **17,600** |
| Failures | **0** |
| Expected `503 server_busy` | **6,893** |
| Expected tool 422 | **240** |
| Sessions created/deleted | **1,955** |
| HTTP 200 / 503 / 422 | 10,467 / 6,893 / 240 |
| p50 / p95 / p99 / max | 15 ms / 2,031 ms / 13,890 ms / 20,172 ms |
| Working set / peak | 4.53 GB / 6.83 GB |
| Client timeouts / unexpected 5xx / crashes | 0 / 0 / 0 |

The 60-minute run used the admission build immediately before the FIFO ticket
change. The final FIFO build was validated with a real-server E2E and a
10-minute high-load run:

- FIFO: A→B→C completion order, observed waiters 2.
- Disconnect: `generation_disconnected` 1, waiters returned to 0, `/metrics`
  200 with `nexus_generation_disconnected_total`.
- 10-minute final-code soak: **2,966 requests, 0 failures**, 1,162 expected
  503, 40 expected 422, p95 2,016 ms, p99 14,204 ms, max 16,078 ms, working set
  4.47 GB / peak 4.56 GB, no timeouts/5xx/crash.

Historical pre-admission failures remain recorded: 43/1,565, 1/1,531, and
1/1,086 client timeouts. They are not passes.

The earlier 30-minute high-load run remains: 68,350 requests, 0 failures, 29,560
expected 503, 174 expected 422, p95 32 ms, p99 2,016 ms, 0 timeouts/5xx/crash.

## 8. Real-model tool calling — 17/17

Mistral-7B-Instruct-v0.3 Q4_K_M, Full Vulkan, context 4096, greedy,
prompt-based JSON (`prompt_json_v1`), caller-executed tools.

Passed cases: no-tool question, clock, echo, weather, numeric conversion,
parallel two-call, forced clock, `tool_choice=none`, undeclared shell,
missing required argument, wrong-typed value, prompt injection, real-result
follow-up, real-error follow-up, SDK denial, SDK timeout, and SDK cancellation.

Missing or empty location is rejected by `minLength`; a non-numeric value is
rejected by `minimum`/type validation. The server never executed a tool and
always reported `auto_executed:false`.

This is not native tool-token calling and not a general model benchmark.
Evidence: `docs/evidence/real-tool-calling.json` and
`docs/PHASE4_REAL_MODEL_TOOL_CALLING.md`.

## 9. SDKs and MCP

- Python: 7/7.
- TypeScript: 6/6 + strict `tsc --noEmit`.
- C++: 3/3 Windows and 3/3 Linux; WinHTTP/POSIX transports, streaming, async.
- MCP: 18/18 (server, client/agent, 9 external-peer tests).
- Examples: 4/4 (Python/TypeScript basic and streaming).
- Security: 9/9 local checks.
- Sessions: persistence/restart/recovery/lock PASS.

## 10. OpenAPI and API Explorer

- Validator PASS: 3.1.0, 16 paths, 18 operations, 26 schemas, all local `$ref`s
  resolve, BearerAuth present, chat 200/422/503 documented.
- Browser E2E: OpenAPI loaded, 18 operations listed, authenticated
  `GET /v1/models` returned 200 and model JSON through the local server.
- CORS preflight returned 204 with the exact allowed origin and headers.
- `/openapi.json` is served by the development website.

## 11. Website

- 30 static pages (15 EN + 15 JA including localized 404s).
- Build, links, SEO, sitemap/robots, HTTP, and OpenAPI verification: PASS.
- axe-core 4.10.2 on all 30 pages: **0 WCAG A/AA violations**.
- `color-contrast` remains incomplete on gradient backgrounds (manual).
- 390 px mobile: no horizontal overflow; Contact iframe 306 px.
- Contact and Explorer are present in EN and JA.
- Manual screen reader, Safari/Firefox, and real-device checks remain.

## 12. Coverage

Linux gcov build (server/hub excluded because they are Windows-only):
`build-linux-coverage`, 225 tests PASS.

- Engine: **82.56%** line coverage (4,029/4,880).
- Shared: **78.80%** (461/585).
- C++ SDK: **71.68%** (863/1,204).
- Headers: 97.82% (224/229).
- CLI: 21.57% (663/3,074), reported separately.
- Repository non-test total: **62.58%** (6,240/9,972), above the 60% gate.
- SDK POSIX transport is included in the coverage build.
- Tests: 82.52% (3,795/4,599), excluded from the gate.
- The exact group output is recorded in `docs/PHASE4_VERIFICATION.md`.
- Coverage is not a substitute for the real-model, LAN/TLS, accessibility, or
  clean-VM checks.

## 13. CI gates

Added to `.github/workflows/ci.yml`:

- Linux CPU job runs the C++ SDK tests and website/OpenAPI validation.
- New Linux coverage job builds with `--coverage`, runs CTest, generates gcov,
  and enforces engine/shared/total thresholds through
  `scripts/check-coverage.py`.
- OpenAPI contract validation through `scripts/verify-openapi.py`.

No GitHub-hosted workflow run was executed because this increment did not push.
Local equivalents passed.

## 14. Installer and installed binaries

- Installer: `dist/NEXUS-1.1.0-phase4-dev-Setup.exe`
- SHA256: `DC656A8FF6AF9EA67E0002642D33F0364ED0B4BBE7CFFE2C947EC8C540F92535`
- Install/uninstall/reinstall/PATH: PASS.
- Recovery/repair/interruption/invalid-path/permission: PASS.
- Isolated-profile E2E: PASS (not a clean VM).
- Final binary SHA256:
  - CLI `BF1DF22E92BEDC80D650C0A7099971BB2D4A9FC372ED584BD640ABF7C6D0D97D`
  - Hub `367A92A1DF4418A8C2A02C93AF583CBBB0D05711788ADBCB53923A51F5B09325`
  - Server `B03D8A59E637C1F7C66403701E56268FC416733FFA1F01151DFCA995C3F1FC92`
- Development artifact only; not signed, not publicly released.

## 15. Test totals

| Target | Result |
|---|---|
| Windows CTest | **289/289 PASS** |
| Linux CTest | **225/225 PASS** |
| Windows ASAN/UBSAN | **232 passed, 20 skipped, 0 failed** |
| Linux ASAN/UBSAN | **171 passed, 28 skipped, 0 failed**; SDK 3/3 |
| Hub core | **6/6** |
| Hub UI | **9/9** |
| Hub surface | **4/4** (real-model E2E 1/1, 410 s) |
| MCP | **18/18** |
| Python SDK | **7/7** |
| TypeScript SDK | **6/6 + strict tsc** |
| C++ SDK | **3/3 Windows, 3/3 Linux** |
| Examples | **4/4** |
| TUI ConPTY | **4/4** |
| TUI UX / CLI | **PASS** |
| Website axe | **0 violations on 30 pages** |
| Tool calling | **17/17** |
| FIFO/disconnect E2E | **PASS** |
| Security | **9/9** |
| Coverage gate | **PASS** |
| Installer | **PASS** |

## 16. PASS / FAIL / SKIP

- PASS: Windows/Linux tests, ASAN, Hub, SDKs, MCP, examples, tool calling 17/17,
  OpenAPI/Explorer, metrics, FIFO/disconnect, 60-minute soak, 10-minute final
  soak, coverage gate, installer, website axe/mobile, local security.
- FAIL: none in the executed automated set.
- BLOCKED / NOT RUN: clean Windows VM E2E, real second-machine LAN/TLS, OS ACL
  review, code signing/SmartScreen, human IME/Narrator/DPI/screen-reader review,
  GitHub-hosted CI run, competitor benchmark.

## 17. Unimplemented

- Native/grammar-constrained tool tokens and tool-call streaming.
- Automatic tool execution (deliberately not implemented).
- MCP multi-agent orchestration.
- Session TTL and schema migration.
- KV cache quantization and speculative decoding.
- Qwen2/Gemma2/Phi-3 transformer inference.
- Linux GPU/Vulkan.
- Built-in TLS (reverse proxy is the documented path).

## 18. Unverified / blocked

- Clean Windows 11 VM install-to-inference: Windows Sandbox is not installed
  (`WindowsSandbox.exe` absent); no separate clean VM image is available.
- Real second-machine LAN/TLS and OS ACL acceptance.
- Code signing, SmartScreen reputation, Defender review.
- Physical DPI, Japanese IME, Narrator/NVDA, legacy Console, real mobile,
  Safari/Firefox.
- Mistral competitor benchmark under equal conditions.
- Large-to-large zero-downtime model switch.
- GitHub-hosted CI execution (no push).

## 19. Manual work required

1. Run the clean Windows VM/sandbox E2E.
2. Test a real second machine over LAN with a TLS reverse proxy.
3. Review OS ACLs for session/user-data directories.
4. Run Narrator/NVDA, IME, legacy Console, and 100/125/150/200% DPI checks.
5. Review Contact/Explorer and the Hub visually.
6. Sign and reputation-test the installer if public distribution is desired.
7. Approve any tag, push, release, or domain action.

## 20. Release readiness

**Automated gate: PASS. Public release: NOT AUTHORIZED.**

All automatable 1.0.0 acceptance work in this environment is complete and the
remaining failures are none. The release remains blocked on manual clean-VM,
real-LAN/TLS, signing, and accessibility acceptance, which cannot be truthfully
claimed from this machine.

## 21. Residual risks

- Prompt-based tool calling can still produce invalid JSON on fresh prompts;
  17/17 applies to the recorded prompt set.
- Backpressure returns intentional 503s; clients must honor `Retry-After`.
- Hybrid long-context prefill is very slow.
- The 60-minute soak preceded the FIFO ticket implementation; FIFO was covered
  by unit/E2E tests and a 10-minute final-code soak, not another 60-minute run.
- Clean-VM, LAN/TLS, signing, and human accessibility risks remain open.

## 22. Next work

1. Execute the clean-VM and second-machine acceptance queue.
2. Add code signing and SmartScreen/Defender validation if distributing.
3. Keep the 17/17 set and schema constraints regression-tested; add fresh
   prompts without hiding failures.
4. Run the GitHub-hosted CI workflow after an approved push.
5. Keep long-duration soak runs separate from the fast CI gate.

## 23. Changed files (this increment)

- Server/API: `server/src/generation_queue.{hpp,cpp}`,
  `server/src/http_server.{hpp,cpp}`, `server/src/main.cpp`,
  `server/src/json_schema.cpp`, `server/src/tool_calling.cpp`,
  `server/CMakeLists.txt`.
- Hub: `hub/src/main.cpp` (echo `minLength`).
- Tests: `tests/test_generation_queue.cpp`, `tests/test_api_server.cpp`,
  `tests/test_tool_calling.cpp`, `tests/CMakeLists.txt`,
  `sdk/cpp/tests/test_client.cpp`.
- SDK: `sdk/cpp/src/client.cpp`, `sdk/cpp/CMakeLists.txt`,
  `sdk/cpp/include/nexus/sdk/client.hpp`, `sdk/cpp/README.md`, `CMakeLists.txt`.
- Website: `website/build.mjs`, `website/assets/app.js`,
  `website/assets/style.css`, `website/serve.mjs`,
  `website/verify.mjs`, `website/verify-http.mjs`, `website/openapi.json`,
  generated `website/dist/**` (30 pages, Explorer, `/openapi.json`).
- Scripts/CI: `.github/workflows/ci.yml`, `scripts/check-coverage.py`,
  `scripts/verify-openapi.py`, `scripts/verify-admission-queue.py`,
  `scripts/verify-real-tool-calling.py`, `scripts/verify-phase4-*.py`.
- Docs: `README.md`, `docs/PHASE4_VERIFICATION.md`,
  `docs/PHASE4_REAL_MODEL_TOOL_CALLING.md`,
  `docs/evidence/real-tool-calling.json`, `docs/API_SERVER.md`,
  `docs/API_ERRORS.md`, `docs/QUICKSTART.md`, `docs/DEVELOPER_PLATFORM.md`,
  `docs/COMPATIBILITY.md`, `docs/WEBSITE.md`, `docs/WEBSITE_ACCESSIBILITY.md`,
  `docs/IMPLEMENTATION_STATUS.md`, `docs/FEATURE_PARITY_MATRIX.md`,
  `docs/MANUAL_VERIFICATION_QUEUE.md`, `docs/UNIFIED_DEVELOPMENT_REPORT.md`.

## 24. Commits (this increment)

```text
3f48d5d feat(server): add FIFO admission, metrics, and schema-hardened tool calls
4cf3fa3 feat(sdk): add POSIX C++ transport and Linux tests
ec6ee67 feat(website): add Contact pages, OpenAPI 3.1, and API Explorer
9921896 test(ci): add coverage, OpenAPI, and FIFO admission gates
+       docs: record final NEXUS 1.0.0 verification
```

No tag, push, public release, RC artifact change, domain purchase, paid service,
or model download was performed.
