# Phase 3 Verification Record

Date: 2026-12-04
Baseline: `c0cfb41` on `development`.

## Hub tool approval

- Hub Chat now parses the NEXUS prompt-based tool protocol, displays every
  requested tool name and formatted JSON arguments, and requires explicit
  Approve or Deny before execution.
- Tools default to disabled and all per-tool permissions default to off.
- Tools page: clock, echo, and system-info. No shell or filesystem tool exists.
- Approval executes only the approved calls, records history, checks the
  configured tool timeout, and bounds rounds. Denial sends no tool result.
- Automated UI test:
  - synthetic tool request appears in the approval panel;
  - Approve executes `hub_clock` and displays the real `GetLocalTime` result;
  - Deny displays "Denied by user" and never executes;
  - panel closes after both paths.
- The synthetic request is gated by `NEXUS_HUB_TEST_TOOL=1` and is only used by
  the UI test.

## Real model tool-calling validation

No instruct GGUF is present locally. Available models:

- `stories260K.gguf` (tiny text model, 2,048 context)
- `stories15M.gguf` (tiny text model, 128 context)

No model was downloaded. Results with `stories260K.gguf` and a forced clock
tool request:

| Context | Result |
|---|---|
| 256 | HTTP 422 `context_error`: 283 prompt tokens + 1 exceed 256 |
| 512 | HTTP 422 `tool_call_error`: model did not return a tool call |
| 1,024 | HTTP 422 `tool_call_error`: model did not return a tool call |
| 2,048 | HTTP 422 `tool_call_error`: model did not return a tool call |
| 4,096 | Model load rejected: local model context is 2,048 |

This verifies the failure path and context accounting, not instruct-model tool
quality. A real instruct model is required for the latter.

## MCP client and agent

- `mcp/nexus_mcp_client.py` implements stdio JSON-RPC, initialize, tools/list,
  tools/call, resources/list, resources/templates/list, resources/read,
  connection retry, request timeout, and clean shutdown.
- Agent single loop uses `NexusClient.run_tool_loop`; every MCP tool requires
  approval, rounds are bounded, and the MCP client enforces its own timeout.
- Tests: 9 total in `mcp/` (6 server, 3 client/agent). The agent test uses a
  real MCP server subprocess and a stub NEXUS API. Denial without approval
  raises `ToolApprovalError`.

## REST model lifecycle

Automated:

- Repeated load/unload/switch cycles.
- Failed load leaves the old model serving.
- Concurrent status reads during load.
- Unload drops the server owner reference; new generation returns 503.
- Non-owning server returns explicit 501.

Manual hardware checks:

- `stories15M` loaded over REST on CPU: context 128, chat succeeded, unloaded.
- `stories15M` loaded over REST on full Vulkan GPU: 6/6 layers, chat succeeded,
  unloaded.
- Reloaded `stories260K` (2,048 context) after both.
- Startup `--context 0` is required when switching to a model with a smaller
  context than an explicitly configured startup context.

Cancellation remains cooperative at load phase boundaries; it is not immediate.

## Persistent sessions

- Existing JSON schema-1 store retains atomic replacement, `.bak`, corrupt-file
  quarantine, backup recovery, capacity limits, and delete.
- Added an exclusive `sessions.lock` held for the server lifetime. A second
  server on the same directory returns HTTP 503 instead of writing concurrently.
- Added concurrent server tests: 6 parallel session writers, restart restore,
  message counts intact.
- TTL eviction and schema migration are not implemented. Migration is planned
  only when a second persisted schema exists; v1 is accepted and unknown
  versions are rejected.

## Context budget with tools

- Tool instructions were compacted; the forced-clock prompt overhead dropped
  from 435 to 283 tokens with the tiny tokenizer.
- Out-of-range generation now returns HTTP 422 `context_error` with guidance to
  reduce prompt/tools/max_tokens or raise context.
- Tested contexts 256, 512, 1,024, 2,048; 4,096 is beyond the local model.

## Performance (5 paired trials, context 512)

Tiny model `stories260K.gguf`, 67-76-token prompts, one development machine:

| Placement | Cache | TTFT mean ± SD | Median | Reuse |
|---|---|---:|---:|---:|
| CPU | ON | 2.31 ± 0.52 ms | 2.08 ms | 94.03% |
| CPU | OFF | 12.29 ± 0.69 ms | 12.16 ms | 0% |
| Full GPU Vulkan | ON | 2.86 ± 1.14 ms | 3.39 ms | 94.37% |
| Full GPU Vulkan | OFF | 5.10 ± 0.63 ms | 4.97 ms | 0% |
| Hybrid Vulkan 1/5 | ON | 3.94 ± 0.87 ms | 3.72 ms | 94.74% |
| Hybrid Vulkan 1/5 | OFF | 42.80 ± 2.58 ms | 43.94 ms | 0% |

Greedy token IDs matched the no-cache baseline in the hybrid test. These are
tiny-model measurements, not Mistral-7B or competitor results.

## Security

- LAN bind to `0.0.0.0` over the local IPv4 address: without an API key returns
  401; with the key returns 200.
- LAN start without an API key exits instead of starting.
- Session path traversal attempt returned 404.
- Hub tools are safe built-ins only; no shell/file tools exist.
- MCP tools are allowlisted; arbitrary methods return `-32601`.
- Runtime dependencies: Python stdlib, Node no dependencies, C++ WinHTTP.
- TLS reverse proxy and a real second-machine LAN test remain blocked/manual.

## Build and tests

- Windows clean build: 277/277 CTest.
- Linux clean CPU build (WSL Ubuntu): 222/222 CTest.
- Windows ASAN/UBSAN: 220 passed, 20 skipped, 0 failed.
- Linux ASAN/UBSAN: 171 passed, 28 skipped, 0 failed.
- Fixed an oversized-allocation abort found by Linux ASAN in `MemoryPool`.
- Python SDK: 7/7 on Windows and Linux.
- TypeScript: 6/6 plus strict `tsc --noEmit`.
- C++ SDK: 3/3.
- MCP: 9/9.
- Hub UI: 9/9; Hub surface: 3/3 (including tool approval/denial).
- TUI ConPTY: 4/4; TUI UX: PASS.
- CLI verification: PASS.

## Website accessibility

See `docs/WEBSITE_ACCESSIBILITY.md`.

## Installed binaries

- Backup of the previous installed binaries:
  `%TEMP%\nexus-phase3-backup-20261204-225655`.
- `nexus.exe` SHA256 `71618963004482BB8912DAF450299EDFD1DD725AAAD3D59C284F6E8C46E9A05A`.
- `NEXUSHub.exe` SHA256 `675D413415FEAEEF672A5DCA2193F4E80E2FA37F5CDF5A0085FAC7821197EEA3`.
- `nexus-server.exe` SHA256 `F3EA6ED304FE6EA23BA7D6036646812933B30B27DFD4F748B896E460E9446714`.
- Development installer:
  `dist/NEXUS-1.1.0-phase3-dev-Setup.exe`
  SHA256 `E393BF7ACD196694E7EF05B831154DC1CB319B29CE9128952DA4F422828CE966`.

## 30-minute API soak

Final clean-build server binary, 4 threads, port 8117, 1,800.73 seconds:

- Requests: **96,553**
- Failures: **0**
- Expected tool-call 422: **10,727**
- Sessions created/deleted: **10,728**
- Latency: p50 **0.0 ms** (sub-millisecond requests rounded), p95 **125 ms**,
  max **375 ms**
- Working set: **13.7 MB**, peak **13.7 MB**
- A prior 30-minute run also completed with 96,523 requests / 0 failures.

## Not complete

- Real instruct-model tool selection/arguments/final answer quality.
- Tool-call streaming and native tool tokens.
- MCP multi-agent orchestration.
- Session TTL/migration.
- KV quantization and speculative decoding.
- Qwen2/Gemma2/Phi-3 transformer inference.
- Real IME/Narrator/DPI/legacy Console and second-machine LAN/TLS acceptance.
- Full screen-reader review of the website.

