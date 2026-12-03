# Virtual LAN Verification

Date: 2026-12-03
Server: current development build (`build-verify-vk/server/nexus-server.exe`)
and the Clang64 ASAN/UBSAN build.
Model: `stories260K.gguf`, CPU backend.
Work script: `scripts/verify-virtual-lan.ps1`.

## Scope

This test uses a host-only virtual adapter, not a real LAN. The selected
address was `192.168.177.1` (VMware VMnet8); the VirtualBox host-only adapter
was also present. All clients ran on the same Windows host, so this is not a
second-machine test and is not evidence for a public CA or production proxy.

## Results

| Check | Result |
|---|---|
| Health over the host-only address | PASS |
| No-key `/v1/models` returns 401 | PASS |
| Key-authenticated `/v1/models` returns 200 | PASS |
| Completion returns 200 | PASS |
| SSE `data:` and `[DONE]` | PASS |
| 16 concurrent health clients | PASS |
| 4 concurrent generation clients | PASS |
| 4 separate client processes | PASS |
| Client disconnect leaves server healthy | PASS |
| Client reconnect succeeds | PASS |
| Rate limit returns 429 | PASS |
| Rate limit refills after one second | PASS |
| Queue backpressure returns 503 | PASS |
| Server recovers after backpressure | PASS |
| Socket timeout closes a partial request | PASS |
| Server survives request timeout | PASS |
| TLS self-signed certificate created | PASS |
| TLS verified health 200 | PASS |
| TLS no-key 401 | PASS |
| TLS key 200 | PASS |
| TLS SSE `data:` / `[DONE]` | PASS |
| Untrusted certificate rejected | PASS |
| Wrong hostname rejected | PASS |
| TLS client disconnect leaves proxy healthy | PASS |
| TLS proxy forwarded generation | PASS |

The same 27 checks passed against the Windows Clang64 ASAN/UBSAN server build.

## Defect found and fixed

The first run exposed a real error-path problem: the server checked the rate
limit before reading the request, then called `closesocket()` while request
bytes were still unread. Windows could turn that into a TCP reset, so clients
saw connection resets instead of the intended HTTP 429. The same risk applied to
the accept-loop 503 path.

`server/src/http_server.cpp` now half-closes the socket and briefly drains
unread request bytes before closing for both 429 and 503. After the fix,
`curl --parallel` received one 200 and nine 429 responses; the queue test
received 503, and both paths pass under ASAN/UBSAN.

## TLS validation

The certificate was self-signed with:

- `CN=nexus-vlan.test`
- `subjectAltName=IP:192.168.177.1,DNS:nexus-vlan.test`

The Python TLS reverse proxy was bound to the host-only address. Verification
covered a trusted certificate, an untrusted certificate, and a wrong hostname.
This validates certificate checking and the proxy path; it does not validate a
public CA or a real DNS/network deployment.

Existing loopback evidence remains:

- `scripts/verify-tls.ps1`: PASS (13 checks).
- `scripts/verify-caddy.ps1` with Caddy 2.11.9: PASS (11 checks).
- `scripts/verify-api-load.ps1`: PASS after sizing the worker pool for the
  requested 24-client load (8 workers + 24 queue).

## Not tested

- Real LAN / second physical host.
- Public CA, public DNS, and production Caddy/nginx configuration.
- Windows Firewall traversal from WSL or a separate machine; inbound access to
  the host-only adapter from WSL was blocked in this environment, so WSL was
  used for Linux builds, not as the virtual-LAN client.
