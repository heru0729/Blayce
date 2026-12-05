# NEXUS Compatibility and Versioning

Date: 2026-12-05

This document describes the compatibility contract of the current development
line. It is not a public release policy.

## Versions

| Component | Current value | Notes |
|---|---|---|
| NEXUS Runtime/CLI/Server | `1.0.0-rc.9` | Development build |
| HTTP API prefix | `/v1` | OpenAI-shaped local API |
| Persistent session schema | `1` | JSON, one file per session |
| Tool protocol | `prompt_json_v1` | Prompt-based JSON, caller-executed |
| MCP stdio protocol | `2025-06-18`, `2025-03-26`, `2024-11-05` | Negotiated on initialize |
| Python SDK | source module | No separate package version yet |
| TypeScript SDK | `0.1.0` | `@nexus/local-client` |
| C++ SDK | repository build | WinHTTP on Windows; POSIX HTTP on Linux |

The runtime version is intentionally still `1.0.0-rc.9`; Phase 4 changes are on
`development` and no release tag has been created.

## HTTP API compatibility

- `/v1` endpoints are additive where possible; existing fields are not removed
  or repurposed in a patch-level change.
- New optional request fields must have safe defaults. New response fields may
  be added; clients must ignore unknown fields.
- Generation admission may return `503 server_busy` with `Retry-After`; this is
  an additive overload response, not an API-shape break. Clients must honor it.
- Existing error statuses and `error.type` values are part of the contract;
  see `docs/API_ERRORS.md`.
- Streaming remains SSE with `data: [DONE]`. Tool calling remains
  non-streaming in this build (400 for `stream=true` with tools).
- A breaking change requires a new API prefix or an explicit migration note.

## Session schema

- Schema `1` stores `schema`, `id`, `model`, `system_prompt`, `messages`,
  `context_used`, `context_max`, `last_action`, and
  `last_removed_messages`.
- Unknown schema versions are ignored rather than migrated. No schema-2
  migration exists.
- Files use atomic replace and `.bak`; clients should not edit them while a
  server owns the directory.
- TTL eviction is not implemented; limits return 507.

## SDK compatibility

- Python, TypeScript, and C++ clients expose the same operations for health,
  models, chat, streaming, embeddings (opt-in), sessions, tool history, and
  model lifecycle where the transport supports them.
- Python and TypeScript provide approval-gated bounded tool loops; C++ exposes
  manual history helpers and never executes a tool.
- The C++ SDK uses WinHTTP on Windows and a self-contained POSIX socket
  transport on Linux. The POSIX transport is plain HTTP only; terminate TLS in
  a local reverse proxy.
- SDKs do not download models or start servers.

## MCP compatibility

- The server implements initialize/ping, tools/list, tools/call,
  resources/list, resources/templates/list, and resources/read.
- Prompts, sampling, subscriptions, logging control, and server-initiated
  requests are not implemented; unsupported methods return method-not-found.
- The client maps external tool names into NEXUS tool names and requires an
  approval callback for every call.
- Multi-agent orchestration is not implemented.

## Deprecation policy

- A deprecated field or behavior must be documented here and in the API docs
  before removal.
- The current development line has no announced removals.
- RC tags and RC artifacts are immutable and are not reused for new builds.
