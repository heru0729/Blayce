# NEXUS API Error Reference

Date: 2026-12-05

All errors use a JSON object:

```json
{"error": {"message": "human-readable text", "type": "error_type"}}
```

Clients must branch on the HTTP status and, where present, `error.type`; they
must not parse the message text for control flow.

| Status | Typical `error.type` | Meaning |
|---:|---|---|
| 400 | `invalid_request_error` | Malformed JSON, invalid field type, unsupported role, tools on `/v1/completions`, duplicate tools, invalid JSON Schema |
| 401 | `authentication_error` | Missing or invalid Bearer key |
| 404 | `invalid_request_error` | Unknown model/session/resource/route |
| 409 | `model_load_error`, `model_load_in_progress`, `model_load_not_active`, `session_model_mismatch` | Lifecycle conflict or session/model mismatch |
| 413 | `invalid_request_error` | Body or request limits exceeded |
| 422 | `context_error` | Prompt + tools + max_tokens exceed the model context |
| 422 | `tool_call_error` | Model returned an invalid/undeclared/malformed tool call |
| 422 | `structured_output_error` | Output did not satisfy the requested JSON shape |
| 429 | `invalid_request_error` | Global token-bucket rate limit exceeded |
| 500 | `invalid_request_error` or `session_persistence_error` | Unexpected generation failure or session write failure |
| 501 | `not_implemented` | Endpoint requires an owning server or an unavailable feature |
| 503 | `model_not_loaded` | No model is loaded; unload leaves this state until reload |
| 503 | `session_store_unavailable` | Session directory lock is held by another process |
| 503 | `invalid_request_error` | Client queue or worker pool is full |
| 507 | `session_limit_error` | Session count/message/byte limit reached |

## Retry guidance

- `429` and queue-full `503`: retry after a delay with jitter; do not loop
  immediately. A `Retry-After` header is not currently emitted, so use a local
  backoff policy.
- `503 model_not_loaded`: load a model, then retry.
- `503 session_store_unavailable`: stop the other server or use a different
  session directory.
- `409 model_load_in_progress`: wait or call `/v1/models/load/cancel`.
- `422 context_error`: reduce prompt/tools/max_tokens or raise the model context.
- `422 tool_call_error`: do not execute anything; inspect the model output or
  retry with a clearer prompt.
- `400`/`413`: fix the request; retrying unchanged is not useful.
- `507`: delete an existing session or raise the server limit.

## Generation capacity

The Engine serializes generation. Four HTTP workers do not create four
independent generation slots. Under sustained load, clients can wait longer
than their timeout; this was observed in the Phase 4 Mistral soak. Use a lower
request rate, add client backpressure, or run a stability-only workload until a
generation admission policy is implemented.
