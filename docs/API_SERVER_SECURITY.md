# NEXUS API Server Security Guide

NEXUS API Server is a local-first HTTP service. It is **not** a hardened
internet-facing gateway. Keep the default loopback bind unless you have added a
TLS reverse proxy and a network access policy.

## Defaults

- Bind address: `127.0.0.1`. LAN binding (`0.0.0.0`) is opt-in via the
  GUI settings (`POST /v1/lan`, stored as `lan_enabled` in
  `preferences.ini`) and applies on the next start; it is never enabled
  by default or by a network request from another device.
- Port: `8080`.
- With LAN enabled and no `--api-key`, non-loopback clients must present
  the generated LAN API key (`lan_api_key` in `preferences.ini`, shown
  only to loopback callers by `GET /v1/lan`) on every `/v1` route.
  Loopback clients keep working without a key. The static GUI files
  and `/health` are reachable without a key so a browser can load the
  page; no model or settings API is. Rotate the key with
  `POST /v1/lan {"enabled":true,"regenerate_key":true}` if it leaks.
- `/health` is open; all other routes require a bearer key when configured.
- LAN bind without a key is always refused. `--allow-insecure-lan` is
  deprecated and does not bypass authentication.
- Request body limit: 1 MiB. Header limit: 64 KiB.
- Bounded client worker pool (`--workers`, `--max-queue`), HTTP 503 when full,
  and a global token-bucket rate limit (`--rate-limit`, HTTP 429). Error
  responses half-close and drain unread request bytes before close so Windows
  does not turn 429/503 into a TCP reset.
- Socket read/write timeout (`--request-timeout-ms`, default 120000 ms).
- Generation is serialized by the Engine. SSE clients can disconnect; a failed
  send cancels the active generation.

## API key

Prefer a key file or the environment to putting the secret in shell history:

```powershell
# Key file: one line, no quotes
Set-Content -Path "$env:LOCALAPPDATA\NEXUS\api-key.txt" -Value "change-me"
nexus-server --model .\model.gguf --api-key-file "$env:LOCALAPPDATA\NEXUS\api-key.txt"
```

`--api-key TOKEN` is supported but appears in process listings and shell
history. The server does not log the key or the Authorization header. Use a
long random value. Rotate it if it is copied into logs, screenshots, or chat.

```powershell
$headers = @{ Authorization = "Bearer $env:NEXUS_API_KEY" }
Invoke-RestMethod http://127.0.0.1:8080/health
```

## TLS

Built-in TLS is **not implemented** (ADR 0004). Plain HTTP is only acceptable
on loopback. For LAN or remote access, place NEXUS behind a TLS-terminating
reverse proxy on the same machine and bind NEXUS to `127.0.0.1`.

Local automated smoke: `scripts/verify-tls.ps1` starts a self-signed
TLS-terminating reverse proxy and verifies HTTPS health, API key rejection,
generation, SSE `data:`/`[DONE]`, and client disconnect recovery. It does not
validate a public CA or a production certificate lifecycle.

`scripts/verify-caddy.ps1` runs the same checks with a real Caddy binary when
one is supplied:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-caddy.ps1 `
  -Server build\server\nexus-server.exe `
  -Model C:\models\tinyllama.gguf `
  -Caddy C:\tools\caddy.exe
```

The verification used Caddy 2.11.9 locally and passed health, 401/200 key
checks, generation, SSE, and disconnect recovery. The Caddy process is a test
aid; it is not bundled or installed by NEXUS.

Example Caddy configuration with SSE flushing and a response marker:

```caddyfile
{
    admin off
    auto_https off
}
https://nexus.example.internal {
    tls /etc/ssl/nexus/fullchain.pem /etc/ssl/nexus/privkey.pem
    reverse_proxy 127.0.0.1:8080 {
        flush_interval -1
    }
    header X-NEXUS-TLS-Proxy 1
}
```

Example nginx fragment:

```nginx
server {
    listen 443 ssl;
    server_name nexus.example.internal;
    ssl_certificate     /etc/ssl/nexus/fullchain.pem;
    ssl_certificate_key /etc/ssl/nexus/privkey.pem;
    location / {
        proxy_pass http://127.0.0.1:8080;
        proxy_read_timeout 300s;
        proxy_buffering off;   # required for SSE
    }
}
```

Validate the certificate chain, keep the private key outside the repository,
and do not disable verification in clients. The reverse proxy must preserve
`Authorization` and must not cache `/v1/*` responses.

## LAN exposure

```powershell
# Only on a trusted network, with a key.
nexus-server --model .\model.gguf --host 0.0.0.0 --api-key-file .\api-key.txt
```

The server prints a plaintext-HTTP warning when bound beyond loopback. That
warning means the API key is visible to anyone who can observe the network.
RC.9 rechecked the refusal path: `--host 0.0.0.0` without a key exited 1 with
“refusing LAN bind without an API key”. A key is mandatory for LAN binding.

## Known gaps

- No built-in TLS, per-user accounts, or CORS policy. Global request rate
  limiting, bounded worker queues, API keys, and timeouts are implemented.
- API key is a pre-shared secret.
- No external security audit or code signing.
- Windows ASAN/UBSAN (Clang64) and Linux CPU ASAN/UBSAN/Valgrind runs are
  recorded in `docs/RELEASE_READINESS_REPORT.md`. Windows LeakSanitizer is
  unavailable; Linux ASAN/Valgrind cover leak detection. MSVC-ABI sanitizers
  are BLOCKED by the missing MSVC CRT/SDK/runtime.
- Host-only virtual-LAN/TLS tests (27 checks) pass, including 429/503,
  disconnect/reconnect, and untrusted certificate rejection. A real second
  host, public CA, and production reverse-proxy policy remain manual.
