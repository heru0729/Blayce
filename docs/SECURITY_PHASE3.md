# Phase 3 Security Verification

Date: 2026-12-04

## Authentication and LAN

- Server bound to `0.0.0.0` and reached through the host IPv4 address:
  - no `Authorization` header -> **401**
  - `Authorization: Bearer secret` -> **200**
- Server started on `0.0.0.0` without an API key: process exits instead of
  serving (`LanBindRequiresApiKey` test and manual start).
- `--allow-insecure-lan` remains deprecated and does not bypass authentication.
- LAN/internet exposure still requires a TLS-terminating reverse proxy; no TLS
  was added to the server.

## Request and path validation

- Session path traversal attempt
  `/v1/sessions/..%2F..%2Ffoo` returned **404**; no file outside the session
  directory is created.
- Session IDs are validated before use as file names.
- Body/header/request-line limits and malformed HTTP rejection remain covered by
  `ServerHttpTest`.
- `DELETE` is now accepted by the HTTP parser; a loopback socket test exercises
  session deletion rather than only direct handler calls.

## Tool permissions

- Hub tool calling is disabled by default and all per-tool permissions default
  to off.
- The Hub never executes a model-requested tool without a per-call approval.
- Registered Hub tools are safe read-only built-ins: local clock, echo, measured
  system info. No shell, filesystem, browser, or arbitrary network tool exists.
- MCP tools are allowlisted; the agent requires approval per call and bounds
  rounds/timeouts.
- The API Server itself never executes tools; invalid calls return 422 without a
  fabricated result.

## Persistence

- Persistent sessions use a user-selected local directory and an exclusive
  `sessions.lock`; a second server returns 503 rather than writing concurrently.
- Atomic replace, backup, corrupt-file isolation, and capacity limits are
  covered by tests.
- No upload path exists for session data.

## Secrets and logs

- API keys are sent as Bearer tokens and can be read from a file or
  `NEXUS_API_KEY`.
- The API server does not print the key in normal startup output.
- Hub logs are local and debug-gated; no telemetry is sent.

## Dependencies

- Python SDK/MCP: standard library only.
- TypeScript SDK: no runtime dependencies; no npm lockfile exists, so
  `npm audit` is not applicable.
- C++ SDK: WinHTTP and the Windows SDK; self-contained JSON.
- Runtime: existing project dependencies (Vulkan/volk on Windows, GoogleTest
  only for tests).

## Not verified

- Real second-machine LAN, TLS certificate validation, reverse-proxy buffering,
  and internet exposure.
- OS-level file ACL review for the session directory.
- Malicious-model prompt injection against real instruct models.
