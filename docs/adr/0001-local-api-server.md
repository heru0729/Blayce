# ADR 0001 — Local HTTP API Server

Status: Accepted (development branch)

## Context

Phase 20/21 require a local API without a central server. The Runtime is a
static library and Hub links it directly; a separate process is needed for
external clients and future peer communication.

## Decision

- Add a separate `nexus-server` executable linking the public Runtime library.
- Default bind to `127.0.0.1`.
- Use a small in-tree JSON parser and HTTP/1.1 request parser instead of adding
  an external framework.
- Require an API key for non-health routes when configured; refuse insecure LAN
  bind unless explicitly allowed.
- Start with non-streaming OpenAI-like completions only.
- Post-decision update: SSE streaming (`stream=true`) was added over the HTTP
  socket. Direct `handle_request()` calls remain non-streaming.

## Consequences

- No new dependencies; small attack surface.
- API server is single-threaded; one generation blocks other clients.
- SSE streaming has no multi-client queue or explicit backpressure; a failed
  send cancels the generation. No TLS or rate limiting yet.
- Can be extended to peer transport later without changing Runtime.
