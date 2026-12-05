# Developer Platform Design

Date: 2026-12-05
Scope: implemented status plus design for not-yet-built features. No feature is
claimed complete merely because it appears here.

## Implemented in this slice

- Prompt-based tool calling with strict JSON Schema validation, multi-turn tool
  result messages, bounded call counts, and no automatic execution.
- Real Mistral-7B-Instruct Q4_K_M tool-quality measurement (17/17 prompt-based
  after policy/schema fixes) and a real-model Hub approve/deny/parallel E2E
  test.
- `POST /v1/embeddings` with explicit `--embeddings pooled` opt-in. It is a
  real mean-token-embedding computation, but not a dedicated embedding model.
- `response_format` JSON object/JSON Schema validation (post-generation; not
  constrained decoding).
- Generation admission: one active generation and one bounded waiter by
  default, 2 s wait limit. Excess generation gets `503 server_busy` with
  `Retry-After`; Health/Models stay independent. Verified with
  `scripts/verify-admission-control.py` (Health 200 during a long generation,
  second generation 503, recovery 200).
- Stateful sessions with shared Context Manager planning. In-memory by default;
  optional JSON-file persistence with atomic writes, backup, corruption
  recovery, capacity limits, schema versioning, and 507 limit errors.
- REST model load/unload/status/cancel with cooperative load progress. The CLI
  server owns the initial Engine; non-owning test servers return explicit 501.
- Dependency-free Python, TypeScript/JavaScript, and Windows C++ SDKs.
- MCP stdio server with allowlisted read-only tools and resources.
- MCP stdio client and approval-gated single-loop agent; 9 independent
  external-peer tests cover reconnect, timeout, malformed response, large
  response, schemas, and denial.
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
- `/v1/sessions` sessions; optional file persistence with `--session-dir`
- Prompt-based tool calling with JSON Schema argument validation
- Multi-turn assistant/tool message history
- REST model load/unload/status/cancel; coarse load progress
- Bearer API key, LAN key requirement, loopback default
- `/v1/node` runtime/GPU/memory descriptor
- `/metrics` Prometheus text metrics
- OpenAPI 3.1 (`website/openapi.json`) and browser API Explorer (`/explorer/`)
- Python, TypeScript, and C++ SDKs
- MCP stdio server (tools/resources)

Not implemented: native/grammar-constrained tool tokens, automatic tool
execution, constrained decoding, multi-agent frameworks, Linux C++ SDK
transport.

## Developer onboarding

- `docs/QUICKSTART.md` is the end-to-end build, server, SDK, streaming,
  session, and tool-call path. It was executed against stories260K.
- `docs/API_ERRORS.md` documents statuses, error types, retry guidance, and the
  serialized-generation capacity limit.
- `docs/COMPATIBILITY.md` records API/session/tool/MCP/SDK versioning and the
  backward-compatibility contract.
- `examples/` contains runnable Python and TypeScript basic/streaming clients
  plus an approval-gated tool loop. `examples/verify_examples.py` starts a
  temporary stories260K server and verifies the basic/streaming samples without
  downloading a model.
- `sdk/python`, `sdk/typescript`, and `sdk/cpp` READMEs contain language-level
  installation, streaming, tool, session, and error examples.

## OpenAPI, Explorer, and metrics

- `website/openapi.json` is an OpenAPI 3.1 document for health, metrics, node,
  models, lifecycle, completions, chat/tools, embeddings, sessions, errors, and
  admission 503/Retry-After.
- The website serves `/openapi.json` and `/explorer/`; the Explorer is
  loopback-only, sends only after a click, keeps the API key out of the URL, and
  can copy a curl command with a key placeholder.
- CORS is opt-in with `--cors-origin`; the API Explorer needs an exact origin.
- `/metrics` is Prometheus text and contains counters/gauges but no prompts or
  secrets.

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
| Status | **Implemented, prompt-based and caller-executed** |
| Difficulty | Medium-High |
| Runtime change | No Runtime execution hook. The server injects a JSON tool protocol into the system prompt and validates the model envelope. |
| API | `tools`, `tool_choice`, `parallel_tool_calls`, `max_tool_calls`; response `tool_calls`; tool results via `role:"tool"` |
| Security | Tool execution belongs to the client. Server never executes; SDK loops require explicit approval. |
| Tests | Definition/schema rejection, valid/invalid calls, count limits, forced choice, malformed envelopes, multi-turn history, API validation; real Mistral 17/17 prompt-based after policy/schema fixes |
| Limits | 32 tools, 8 calls, streaming rejected, no native/constrained tool tokens; 713 tiny / 364 Mistral prompt tokens with the final policy |
| Dependencies | Chat templates; JSON schema subset; client executor |

Never execute shell/file tools automatically from model output. The protocol is
`prompt_json_v1`, not native function-call tokens.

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
| Status | **Implemented; in-memory default, optional file persistence** |
| Difficulty | Medium |
| Runtime change | Shared Context Manager with per-session tokenizer counts and model identity |
| API | `POST /v1/sessions`, `GET /v1/sessions`, `GET /v1/sessions/{id}`, `POST /v1/sessions/{id}/messages`, `POST /v1/sessions/{id}/completions`, `DELETE /v1/sessions/{id}` |
| Storage | In-memory by default; `--session-dir` writes schema-1 JSON per session with atomic replacement, `.bak`, corruption recovery, and capacity limits |
| Security | Files stay in the user-selected local directory. LAN clients still need the API key. No upload path exists. |
| Tests | Create/list/get/delete, message append, isolation, shared Context planning, restart restore, corruption recovery, capacity limits, model mismatch |
| Limits | No TTL eviction, no cross-process concurrent writers, migration beyond schema 1 is not implemented |
| Priority | P1 (implemented) |

## 5. SDK

| Item | Assessment |
|---|---|
| Status | **Python, TypeScript/JavaScript, and cross-platform C++ implemented** |
| Difficulty | Low-Medium per language |
| Runtime change | None |
| API | Hand-written clients for implemented endpoints; OpenAPI 3.1 document and browser Explorer are provided |
| Languages | Python (`sdk/python`), TypeScript/JS (`sdk/typescript`), C++ (`sdk/cpp`) |
| Tests | Python 7, TypeScript 6, C++ 3 on Windows and 3 on Linux; stub servers; streaming, tool loops, typed errors, retries in TS |
| Packaging | Python source module; local `npm pack`; CMake `NEXUS::CppSdk` |
| Limits | POSIX C++ transport supports plain HTTP only (terminate TLS in a local reverse proxy); no automatic POST retries |
| Priority | P1 (implemented; maintain) |

## 6. MCP

| Item | Assessment |
|---|---|
| Status | **Stdio server, client, and single-loop agent implemented; multi-agent not implemented** |
| Difficulty | High for a full multi-agent client |
| Runtime change | None; MCP is an API/client layer |
| API | `mcp/nexus_mcp.py` server; `mcp/nexus_mcp_client.py` client/agent |
| Tests | 18 total: server handshake/tools/resources/errors/stdio; client handshake/tools/resources; agent approval/denial; 9 external-peer tests (reconnect, timeout, large/malformed, schemas) |
| Security | Tool allowlist, no shell/filesystem tools, explicit `nexus_chat` opt-in, local API only; every external tool requires approval |
| Limits | Prompts, sampling, subscriptions, logging control, and server-initiated requests are not implemented |
| Priority | P2 (server implemented) |

## 7. Agent Framework

| Item | Assessment |
|---|---|
| Status | **Single-loop MCP agent implemented; multi-agent not implemented** |
| Difficulty | High |
| Scope | One model loop with MCP tools, approval, timeout, bounded rounds; multi-agent later |
| State | NEXUS tool history, MCP tool results, approval state, timeout and round errors |
| Tests | Approved MCP tool execution, denial without approval, real stdio subprocess, external peer, reconnect, timeout, large/malformed response |
| Dependencies | Tool Calling, SDK tool loop, MCP client |
| Priority | P1 (single-loop implemented) |

## Dependency order

```text
Context Manager (done)
  -> Stateful Sessions (implemented, optional file persistence)
  -> Embeddings (implemented as experimental pooled path)
  -> Structured Outputs (implemented as validated output)
  -> Tool Calling (implemented, caller-executed)
  -> SDKs (Python/TypeScript/C++ implemented)
  -> MCP server (implemented)
  -> MCP client and single-loop agent (implemented)
  -> Multi-agent orchestration (not implemented)
```

## Non-goals for 1.0

- Automatic tool execution.
- Distributed agents.
- Hidden network services.
- Weakening the existing API key/TLS guidance.
