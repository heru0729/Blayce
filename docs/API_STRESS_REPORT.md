# API Server Stress Verification

Date: 2026-12-03
Server: current development build (`build-verify-vk/server/nexus-server.exe`)
Model: `stories260K.gguf`, CPU backend, 4 engine threads.
Script: `scripts/verify-api-stress.ps1`.
Command: `-Minutes 30 -Clients 4 -IntervalMs 500`.

## Workload

- Four concurrent `/health` clients every 500 ms.
- One completion request (`max_tokens=2`) every 10 iterations (about every
  5 seconds).
- Server: 8 workers, 24-client queue, rate limit disabled, 60 s request timeout.
- RSS and private bytes sampled every 10 seconds into `stress.csv`.

## Results

| Item | Result |
|---|---|
| Elapsed | 1800.2 s (30 min) |
| Health requests | 14,144 |
| Health failures | 0 |
| Generation requests | 354 |
| Generation failures | 0 |
| Final health | 200 |
| RSS range | 11.5–11.8 MiB (12,058,624–12,365,824 bytes) |

## Interpretation

This run exercises the post-RC.9 server error-path changes and sustained
client/worker behavior. The server stayed alive, every health and generation
request succeeded, and RSS stayed within an 11.5–11.8 MiB band. It is separate
from the existing 2-hour TinyLlama/Mistral model-switch soak and 1-hour
CPU/Vulkan/low-VRAM stress, which remain the GPU/KV/model-switch memory
evidence.

## Not measured

- CPU/GPU temperature and package power (no supported sensor in this
  environment).
- GPU reservation/allocation and KV-cache growth; this run is CPU-only.
- Multi-hour thermal/fragmentation behavior.
