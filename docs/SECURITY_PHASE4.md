# Phase 4 Security Audit

Date: 2026-12-05

This is a local-machine audit. It does not replace a real second-machine TLS
reverse-proxy review or an OS-level ACL review. No authentication bypass,
plaintext LAN exception, or automatic tool execution was added.

## Executed checks

Script: `scripts/verify-phase4-security.py`. **9/9 PASS.**

| Check | Result |
|---|---|
| `/health` open; `/v1/models` without key | 401 |
| `/v1/models` with key | 200 |
| `--api-key-file` | 200; key not printed in startup log |
| Session path traversal `..%2F..%2Ffoo` | 404; no outside file created |
| 1 MiB + oversize body | 413 Payload Too Large |
| Undeclared `tool_choice` | 400; nothing executed |
| Unload then chat over a real socket | 503 `model_not_loaded` JSON |
| LAN bind `0.0.0.0` without a key | process exits (exit 1) |
| LAN host IPv4 with a key | no key 401; key 200 |

The unload 503 check found and fixed a real defect: streamed early responses were
marked as "streamed" but never written to the socket, so the client saw an empty
reply. `serve_client` now sends an early response when no stream bytes were
written. `ServerSocketTest.ChatAfterUnloadReturns503OverLoopback` is the
regression test.

## Tool and MCP permissions

- Hub tool permissions default off; every call still requires Approve or Deny.
- Registered Hub tools are read-only built-ins: `hub_clock`, `hub_echo`,
  `hub_system_info`. No shell, filesystem, browser, or arbitrary network tool.
- Real Mistral Hub E2E: approve executed the clock only after approval; deny
  executed nothing; a two-tool request presented both names before one approval.
- MCP tools are mapped and allowlisted; the agent calls an approval callback for
  every tool. A real Mistral external-agent test approved `mcp_ext_echo`,
  received `mcp-phase4`, and denied `mcp_ext_send`; the side-effecting executor
  was not called.
- The API Server never executes a tool. Invalid/undeclared/malformed calls are
  422/400 and never produce a fabricated result.

## Input and session handling

- Request line, header, body, message count, tool count, and tool-call count are
  bounded.
- Sessions use validated IDs, a user-selected directory, atomic replace, a
  `.bak` snapshot, corrupt-file isolation, and a process lock. A second server on
  the same directory returns 503.
- Session count/message/byte limits now return 507 `session_limit_error` rather
  than a generic 500 persistence error.
- A corrupt primary with a valid backup restored 10 messages and the system
  prompt; corrupting both isolated the session and kept the server healthy.

## Secrets and information disclosure

- Bearer keys work from `--api-key`, `--api-key-file`, or `NEXUS_API_KEY`.
- The key was not present in the startup log in the executed check.
- Error responses use typed JSON errors; no stack trace or key was observed.
- Hub logs are local and no telemetry is sent.
- The development installer is per-user; Phase 3 installer recovery checks
  covered repair, interruption, invalid paths, and permission denial.
  A clean-OS ACL review remains manual.

## Dependencies

- Python SDK/MCP: standard library only.
- TypeScript SDK: no runtime dependencies; no npm lockfile, so `npm audit` is
  not applicable.
- C++ SDK: WinHTTP/Windows SDK and self-contained JSON.
- Runtime: Vulkan/volk on Windows; GoogleTest only for tests.
- No new third-party package was added for Phase 4.

## Not verified

- Real second-machine LAN, public CA, TLS certificate validation, reverse-proxy
  buffering, and internet exposure.
- OS-level ACLs for a user-selected session directory.
- Malicious-model prompt injection against a real instruct model beyond the
  tested shell-injection prompt; the model's read-only echo fallback was safe,
  but broader prompt-injection coverage is manual.
- The local LAN IP test used the host adapter/VPN address, not a separate
  physical machine.
