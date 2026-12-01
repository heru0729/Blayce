# Distributed Inference Report (Phase 20)

Date: 2026-12-02
Status: **FOUNDATION ONLY — no peer discovery, distributed scheduler, or
multi-node execution is implemented.**

## Implemented

- `nexus-server` provides a local HTTP API:
  - `GET /health`
  - `GET /v1/models`
  - `GET /v1/node` — node/runtime/model/GPU/memory descriptor
  - `POST /v1/completions`
  - `POST /v1/chat/completions` (single user message)
- Default bind is loopback. LAN bind requires an API key or explicit
  `--allow-insecure-lan`.
- The node descriptor exposes runtime version, backend, model, context, KV
  bytes, RAM, and Vulkan devices without exposing absolute model paths.
- API key authentication, request limits, timeouts, and error handling are
  implemented and tested.

## Not implemented

- LAN/mDNS/UDP peer discovery.
- Node registration/authentication between peers.
- Distributed scheduler, node selection, health/retry/failover.
- Layer/tensor/pipeline execution across PCs.
- Inter-node encrypted transport, replay protection, node authorization.
- NAT traversal/relay; no central server is used, but no direct P2P transport
  exists either.
- Model availability negotiation or partial model transfer.

## Design constraints for the next step

- Do not trust unknown peers; require explicit pairing or pre-shared keys.
- Bind localhost by default; LAN requires an explicit user action.
- Encrypt and authenticate peer transport (TLS 1.3 or a vetted secure channel);
  a bare shared API key is not sufficient for a distributed trust boundary.
- Keep local inference as the fallback whenever network/memory conditions are
  worse than local execution.
- Never log prompts or model contents by default.

## Validation

- Local API server tested over real loopback sockets and through unit tests.
- No multi-PC hardware was available; distributed execution was neither
  implemented nor simulated as if it were real.

## Next steps

1. Define a signed node descriptor and pairing flow.
2. Implement LAN discovery in a separate `distributed` module with unit tests.
3. Implement a scheduler that can choose local vs remote completion; this is
   request-level distribution, not layer parallelism.
4. Only after that consider layer/tensor partitioning with explicit transfer
   accounting.
