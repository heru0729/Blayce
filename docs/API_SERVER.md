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
| GET | `/v1/node` | runtime/model/GPU/RAM descriptor plus worker/rate/timeout settings |
| POST | `/v1/completions` | OpenAI-like text completion |
| POST | `/v1/chat/completions` | one user message plus optional system message |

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
- No TLS, rate limiting, or per-user authentication.

This is a local-first API foundation, not a production internet-facing service.
