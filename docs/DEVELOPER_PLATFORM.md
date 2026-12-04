# Developer Platform Design

Date: 2026-12-04
Scope: implemented status plus design for not-yet-built features. No feature is
claimed complete merely because it appears here.

## Implemented in this slice

- `POST /v1/embeddings` with explicit `--embeddings pooled` opt-in. It is a
  real mean-token-embedding computation, but not a dedicated embedding model.
- `response_format` JSON object/JSON Schema validation (post-generation; not
  constrained decoding).
- In-memory stateful sessions with shared Context Manager planning.
- `GET /v1/models/{id}/status`; load/unload return explicit 501.
- Dependency-free Python SDK with chat, streaming, embeddings, sessions, model
  status, typed errors, and contract tests.
- Website status mirrors these capabilities; unimplemented items are Planned.

## Current API

Implemented and tested:

- `GET /health`
- `GET /v1/models`
- `GET /v1/models/{id}` (context, architecture, backend, KV metadata)
- `GET /v1/models/{id}/status`
- `POST /v1/completions`
- `POST /v1/chat/completions`
- SSE streaming
- `POST /v1/embeddings` (experimental; only with `--embeddings pooled`)
- `response_format` JSON object/schema validation (post-generation)
- `/v1/sessions` in-memory sessions
- Bearer API key, LAN key requirement, loopback default
- `/v1/node` runtime/GPU/memory descriptor
- Dependency-free Python SDK

Not implemented: tool calling, MCP, agents, constrained decoding, persistent
sessions, REST model hot load/unload (explicit 501), TypeScript/C++ SDK.

## 1. Embeddings

| Item | Assessment |
|---|---|
| Status | **Experimental, implemented** (opt-in `--embeddings pooled`) |
| Difficulty | Medium |
| Runtime change | Implemented as a pooled mean of model token-embedding rows (`Engine::embed`). Not a dedicated embedding encoder; a true embedding model remains future work. |
| API | `POST /v1/embeddings` with `model`, `input` string/array. `encoding_format` is not implemented. |
| Data | Return `data[{object,index,embedding}]`, `usage.prompt_tokens`, `model` |
| Tests | Known-vector cosine check, batching, empty input, context overflow, auth, deterministic output |
| Dependencies | Supported embedding GGUF architecture and tokenizer; do not fake embeddings from logits |
| Priority | P1 |

Do not register an embedding model as chat-capable.

## 2. Tool Calling

| Item | Assessment |
|---|---|
| Status | **Not implemented** |
| Difficulty | Medium-High |
| Runtime change | Prompt/template tool schema injection; parse model tool-call output; no Runtime tool execution |
| API | OpenAI-style `tools`, `tool_choice`, `tool_calls` in chat responses |
| Security | Tool execution belongs to the client. If Hub offers local tools, require per-tool permission and explicit approval. |
| Tests | Schema rendering, parse valid/invalid calls, streaming deltas, no-tool fallback, auth |
| Dependencies | Reliable chat templates for the model family; structured output helps |
| Priority | P1 (after embeddings and structured output) |

Never execute shell/file tools automatically from model output.

## 3. Structured Outputs / JSON Schema

| Item | Assessment |
|---|---|
| Status | **Experimental, implemented** (validated retry; no constrained decoding) |
| Difficulty | High for constrained decoding; Medium for validate-and-retry |
| Runtime change | Optional token mask/grammar hook in the sampler, or a client-side retry loop with validation |
| API | `response_format: json_schema` |
| Tests | Schema definition rejection, invalid JSON 422, required/type mismatch 422, streaming 400. Constrained decoding is not tested because it is not implemented. |
| Dependencies | Tokenizer vocabulary mapping for masks; otherwise clearly label as validated retry, not constrained decoding |
| Priority | P1 |

Do not call retry-based output "constrained decoding".

## 4. Stateful Sessions

| Item | Assessment |
|---|---|
| Status | **Experimental, in-memory implemented** |
| Difficulty | Medium |
| Runtime change | Reuse the existing Context Manager; keep per-session tokenizer counts and prefix cache policy |
| API | `POST /v1/sessions`, `GET /v1/sessions`, `GET /v1/sessions/{id}`, `POST /v1/sessions/{id}/messages`, `POST /v1/sessions/{id}/completions`, `DELETE /v1/sessions/{id}` |
| Storage | In-memory only; sessions are lost on restart. No TTL or size eviction yet. |
| Security | Sessions are process-local; LAN clients still need the API key |
| Tests | Create/list/get/delete, message append, per-session isolation, shared Context planning, model mismatch. TTL, cancellation, model-switch invalidation, and concurrent-limit tests are not implemented. |
| Dependencies | Context Manager (done), prefix-cache keying (engine-local) |
| Priority | P1 |

## 5. SDK

| Item | Assessment |
|---|---|
| Status | **Python implemented**; TypeScript/C++ planned |
| Difficulty | Low-Medium per language |
| Runtime change | None |
| API | Hand-written Python client for implemented endpoints; OpenAPI generation is planned |
| Languages | Python first, then JavaScript/TypeScript |
| Tests | Contract tests against the local server, streaming iterator, auth errors, timeout/cancel |
| Dependencies | Stable API surface and request IDs |
| Priority | P1 |

## 6. MCP

| Item | Assessment |
|---|---|
| Status | **Not implemented** |
| Difficulty | High |
| Runtime change | None for the inference core; MCP is a client/orchestration layer |
| API | Hub/agent-side MCP client; not inside the Runtime |
| Security | Server allowlist, per-tool permission, timeout, no automatic filesystem/network access |
| Tests | Connect/handshake, tool listing, permission denial, timeout, disconnect recovery |
| Dependencies | Tool Calling + Agent permission model |
| Priority | P2 |

## 7. Agent Framework

| Item | Assessment |
|---|---|
| Status | **Not implemented** |
| Difficulty | High |
| Scope | Single agent + tool registry first; multi-agent later |
| State | Explicit task state, execution history, cancellation, timeout, recovery |
| Security | Per-tool grants, no hidden background processes |
| Tests | Tool loop, max steps, cancellation, failure recovery, no cross-session leakage |
| Dependencies | Tool Calling, structured output, MCP optional |
| Priority | P1 foundation after tools |

## Dependency order

```text
Context Manager (done)
  -> Stateful Sessions
  -> Embeddings (independent runtime path)
  -> Structured Outputs (validated retry first)
  -> Tool Calling
  -> Agent single-loop
  -> MCP client
  -> SDK stabilization
```

## Non-goals for 1.0

- Automatic tool execution.
- Distributed agents.
- Hidden network services.
- Weakening the existing API key/TLS guidance.
