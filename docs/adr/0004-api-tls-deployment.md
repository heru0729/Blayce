# ADR 0004 — API TLS Deployment Model

Status: Accepted for 1.0.0

## Context

NEXUS API Server is a local-first HTTP service with an in-tree HTTP/1.1 parser.
Adding an in-process TLS stack would introduce a large dependency or require a
Windows SChannel implementation and certificate lifecycle/error paths that have
not been validated. The API already supports API keys, LAN refusal without a
key, bounded workers, rate limiting, timeouts, and SSE.

## Decision

- 1.0.0 ships **plain HTTP bound to loopback by default**.
- LAN/remote use requires an API key and a TLS-terminating reverse proxy
  (Caddy/nginx or equivalent) on the same host or network boundary.
- Built-in TLS is deferred; the proxy is responsible for certificate
  validation, private-key storage, and TLS policy.
- Document the proxy requirements (`Authorization`, SSE buffering disabled,
  long read timeout, no caching) in `docs/API_SERVER_SECURITY.md`.
- Refuse LAN binds without a key. `--allow-insecure-lan` is deprecated and
  cannot bypass authentication.

## Verification

- `scripts/verify-tls.ps1` uses a dependency-free local TLS-terminating
  reverse proxy and checks health, API-key rejection, generation, SSE, and
  client disconnect recovery.
- `scripts/verify-caddy.ps1` runs the same checks with a real Caddy 2.11.9
  binary and `flush_interval -1`. Both passed locally. Public CA issuance,
  certificate renewal, and a second-machine LAN test remain manual.
- The Hub API Server page can launch `nexus-server.exe` with a generated key
  and a loopback or LAN bind; LAN binds require the key.

## Consequences

- No new TLS dependency in the Runtime/Server; smaller attack surface.
- Users who need remote access must deploy and validate a proxy; this is a
  documented manual verification item.
- The API must not be exposed directly to untrusted networks over HTTP.
- A future release can add built-in TLS without changing the HTTP API surface.
