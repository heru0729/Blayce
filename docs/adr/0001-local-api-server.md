# ADR 0001 — Local HTTP API Server

Status: Accepted (development branch)

## Context

Phase 20/21 require a local API without a central server. The Runtime is a
static library and the CLI links it directly; a separate process is needed for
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
- A bounded worker pool serves clients; generation is serialized by the Engine.
- SSE streaming is close-delimited, with `[DONE]` and send-failure cancellation.
- No built-in TLS; loopback or a TLS reverse proxy is required. Rate limiting,
  API keys, request limits, and HTTP 503/429 backpressure are implemented.
- Can be extended to peer transport later without changing Runtime.
