# NEXUS API Server

The development branch adds `nexus-server`, a local HTTP API process that links
the NEXUS Runtime directly. It does not use a central service and does not wrap
an external inference engine.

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
- LAN bind is refused without `--api-key` unless `--allow-insecure-lan` is
  explicitly passed. That flag is intended only for trusted test networks.
- The server loads one model at startup. There is no model hot-swap yet.

## Endpoints

| Method | Path | Notes |
|---|---|---|
| GET | `/health` | open even when an API key is configured |
| GET | `/v1/models` | one loaded model |
| GET | `/v1/node` | runtime/model/GPU/RAM descriptor |
| POST | `/v1/completions` | OpenAI-like text completion |
| POST | `/v1/chat/completions` | one user message plus optional system message |

All endpoints except `/health` require `Authorization: Bearer <key>` when a key
is configured. Streaming is not implemented: `stream=true` returns HTTP 501.
Multi-turn assistant messages are not implemented for the chat endpoint.

Example:

```powershell
$headers = @{ Authorization = 'Bearer change-me' }
Invoke-RestMethod http://127.0.0.1:8080/v1/completions `
  -Method Post -Headers $headers -ContentType 'application/json' `
  -Body '{"prompt":"Once upon a time","max_tokens":16,"temperature":0}'
```

## Limits

- 1 MiB request body by default (configurable in `ApiServer::Config`).
- 64 KiB headers, 8 KiB request line.
- `Transfer-Encoding` is rejected.
- Single connection/generation at a time; Engine serializes generation.
- No TLS, rate limiting, or per-user authentication.

This is a local-first API foundation, not a production internet-facing service.
