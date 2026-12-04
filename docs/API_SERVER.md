# NEXUS API Server

`nexus-server` is a local HTTP API process that links the NEXUS Runtime
directly. It does not use a central service and does not wrap an external
inference engine.

## Build

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_ENABLE_VULKAN=ON
cmake --build build --target nexus-server
```

The executable is `build/server/nexus-server.exe`.

## Run

```powershell
.\build\server\nexus-server.exe `
  --model .\models\tinyllama.gguf `
  --host 127.0.0.1 --port 8080 `
  --api-key change-me `
  --context 4096 --threads 8 --backend auto
```

- Default host is `127.0.0.1`.
- Prefer `--api-key-file PATH` or `NEXUS_API_KEY` over `--api-key` so the secret
  does not appear in shell history or process listings.
- LAN bind always requires an API key; `--allow-insecure-lan` is deprecated
  and does not bypass authentication.
- The server loads one model at startup. There is no model hot-swap yet.

## Endpoints

| Method | Path | Notes |
|---|---|---|
| GET | `/health` | open even when an API key is configured |
| GET | `/v1/models` | one loaded model |
| GET | `/v1/models/{id}` | loaded model metadata (context, architecture, backend, KV) |
| GET | `/v1/models/{id}/status` | loaded state, backend, context, GPU layers, KV |
| POST | `/v1/models/load`, `/v1/models/unload` | explicit 501 in this single-model build |
| GET | `/v1/node` | runtime/model/GPU/RAM descriptor plus worker/rate/timeout settings |
| POST | `/v1/completions` | OpenAI-like text completion |
| POST | `/v1/chat/completions` | one user message plus optional system message |
| POST | `/v1/embeddings` | experimental pooled token embeddings; requires explicit opt-in |
| POST | `/v1/sessions` | create an in-memory session |
| GET | `/v1/sessions` | list in-memory sessions |
| GET | `/v1/sessions/{id}` | session metadata and messages |
| POST | `/v1/sessions/{id}/messages` | append a user/assistant/system message |
| POST | `/v1/sessions/{id}/completions` | continue generation with shared context planning |
| DELETE | `/v1/sessions/{id}` | delete an in-memory session |

All endpoints except `/health` require `Authorization: Bearer <key>` when a key
is configured. `stream=true` on either completion endpoint returns
`text/event-stream` over the HTTP socket with OpenAI-like chunk objects and a
final `data: [DONE]` frame. A client disconnect cancels generation. Direct
`handle_request()` unit calls still return HTTP 501 for `stream=true` because
they have no streaming sink. Multi-turn assistant messages are not implemented
for the chat endpoint.

Example (non-streaming):

```powershell
$headers = @{ Authorization = 'Bearer change-me' }
Invoke-RestMethod http://127.0.0.1:8080/v1/completions `
  -Method Post -Headers $headers -ContentType 'application/json' `
  -Body '{"prompt":"Once upon a time","max_tokens":16,"temperature":0}'
```

Streaming with curl:

```powershell
curl.exe -N http://127.0.0.1:8080/v1/completions `
  -H "Authorization: Bearer change-me" `
  -H "Content-Type: application/json" `
  -d '{"prompt":"Once upon a time","max_tokens":16,"stream":true}'
```

## Embeddings

Embeddings are **disabled by default**. Start the server explicitly:

```powershell
.\build\server\nexus-server.exe --model model.gguf --embeddings pooled
```

`POST /v1/embeddings` follows the OpenAI response shape (`object`, `data[]`,
`model`, `usage`) and accepts a string or a string array (1-64 entries). The
vector is a normalized mean of the model's token-embedding rows. This is a real
deterministic computation on model weights, but it is **not a dedicated
embedding model** and may be weaker for semantic search. The response includes
`nexus.method="mean_token_embedding"` and an explicit note. Without
`--embeddings pooled`, the endpoint returns 501.

## Structured Outputs

`response_format` accepts:

- `{"type":"json_object"}`
- `{"type":"json_schema","json_schema":{"schema":{...}}}`

The schema subset supports `object`, `array`, `string`, `number`, `integer`,
`boolean`, `null`, `properties`, `required`, and `items`. Unsupported
composition keywords (`oneOf`, `anyOf`, `allOf`, `$ref`, `not`) are rejected
with 400. The model is instructed to emit JSON, then the output is parsed and
validated. Invalid output returns HTTP 422 with
`type="structured_output_error"`.

This is **post-generation validation, not grammar-constrained decoding**.
Structured output with `stream=true` is rejected in this build.

## Stateful Sessions

Sessions are **in-memory only** and are lost when the server exits. Each
session stores its model id, system prompt, message history, last context use,
and compression state. Completions use the shared Context Manager with a reserve
for the current message and `max_tokens`.

```powershell
$session = Invoke-RestMethod http://127.0.0.1:8080/v1/sessions `
  -Method Post -Headers $headers -ContentType 'application/json' -Body '{}'
Invoke-RestMethod "http://127.0.0.1:8080/v1/sessions/$($session.id)/completions" `
  -Method Post -Headers $headers -ContentType 'application/json' `
  -Body '{"prompt":"Hello","max_tokens":32}'
Invoke-RestMethod "http://127.0.0.1:8080/v1/sessions/$($session.id)" `
  -Headers $headers
Invoke-RestMethod "http://127.0.0.1:8080/v1/sessions/$($session.id)" `
  -Method Delete -Headers $headers
```

Same-session requests are serialized; different sessions still share the single
Engine and its generation serialization. The model must match the server's
loaded model.

## Model lifecycle

`GET /v1/models/{id}/status` reports the loaded model's state. `POST
/v1/models/load` and `/unload` return 501 in this build because the server owns
one startup model; hot-swap/unload requires a restart. This is explicit, not a
silent no-op.

## Limits

- 1 MiB request body by default (configurable in `ApiServer::Config`).
- 64 KiB headers, 8 KiB request line.
- `Transfer-Encoding` is rejected.
- Bounded worker pool: 4 workers and 16 queued clients per worker by default
  (`--workers`, `--max-queue`). Excess connections receive HTTP 503.
- Global token-bucket rate limit: 100 requests/second by default
  (`--rate-limit N`, 0 disables). Excess requests receive HTTP 429.
- Socket read/write timeout: 120000 ms by default (`--request-timeout-ms N`).
- Generation is serialized by the Engine; health/models/node requests can be
  served concurrently. No multi-generation parallelism or built-in TLS.

Security guidance, API-key file usage, and TLS reverse-proxy examples are in
[`docs/API_SERVER_SECURITY.md`](API_SERVER_SECURITY.md).

This is a local-first API foundation, not a production internet-facing service.
