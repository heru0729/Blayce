# Security Audit Report (Phase 18 / development branch)

Date: 2026-12-02
Scope: RC.4 baseline plus development changes (API server, multi-GPU planner,
memory diagnostics, Hub theme/sidebar).

## Sanitizers and memory tools

| Tool | Status |
|---|---|
| ASAN (Windows/MinGW) | **NOT AVAILABLE** — compiler-rt has no ASAN runtime |
| UBSAN (Windows/MinGW) | **NOT AVAILABLE** — no UBSAN runtime |
| Valgrind (Windows) | **NOT AVAILABLE** |
| ASAN+UBSAN (Linux/WSL, Clang 21) | **PASS** — 164 synthetic tests + real quantized-model inference |
| Valgrind (Linux/WSL) | **PASS** — 0 errors / no definite/indirect leaks on engine, KV, quant, and 15M model suites |
| Compiler warnings | PASS — `-Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Werror` |
| Coverage-guided fuzzing | **PASS (60 s each)** — JSON 3.35M runs, GGUF 449k runs, no crash |
| API TLS/load smoke | **PASS** — Python and Caddy TLS proxies + 24 health/4 generation clients |
| Cppcheck (engine/server, warning/performance/portability) | **PASS** — no critical defect; only minor style/performance suggestions |
| GitHub Actions | **NOT RUN** — workflow exists but no runner is configured |

Windows sanitizer builds remain unavailable. Use WSL/Linux for memory-safety
runs. No leak was reported in the Linux runs, but this is not a proof for every
Windows-specific path.

## API server security design

Implemented in `server/src/http_server.cpp`:

- Default bind: `127.0.0.1` (loopback only).
- `--host` LAN bind is refused unless `--api-key` is set or the explicit
  `--allow-insecure-lan` flag is passed.
- Optional `Authorization: Bearer <key>`; constant-time byte comparison.
- `/health` is open; all other routes require the key when configured.
- Request limits: 64 KiB headers, 8 KiB request line, 1 MiB body default.
- `Transfer-Encoding` is rejected (request-smuggling reduction).
- `Content-Length` is parsed with overflow checks; malformed values rejected.
- Receive/send timeouts (120 s default).
- No request body/prompt logging. No telemetry.
- Error responses do not echo stack traces or file paths.
- `Connection: close` per request; no keep-alive state confusion.

Tests:
- `ServerHttpTest` covers valid GET/POST, oversized body, malformed request,
  `Transfer-Encoding`, and method rejection.
- `ServerApiTest` covers health, API-key enforcement, invalid JSON, SSE
  streaming, completion, and chat endpoints.
- `ServerSocketTest` performs real loopback requests, SSE streaming, and
  concurrent health clients through the bounded worker pool.

## Validated downloader behavior (RC.4, standalone harness)

- `file://`, `ftp://`, missing-host HTTP, and `javascript:` URLs rejected.
- HTTP 404 returns an explicit error.
- Correct SHA-256 retains the file; mismatched SHA removes the partial file.
- Filename sanitization replaces path separators and control characters.
- HTTPS local test failed TLS as expected; no certificate pinning.

## Input fuzzing

- `GgufFuzzSmokeTest` writes truncations and 20 random mutations of a real
  GGUF and inspects them; rejection is allowed, crashes are not.
- `NEXUS_BUILD_FUZZERS=ON` builds Clang/libFuzzer harnesses for the strict JSON
  parser and GGUF inspection under ASAN/UBSAN.
- Measured 60-second runs: JSON 3,348,308 executions; GGUF 449,046 executions;
  no crash or sanitizer report. Seeds and generated corpus files are local and
  not committed.

## Known security limitations

- API server has no built-in TLS; LAN use requires a TLS-terminating reverse
  proxy (ADR 0004). Python-proxy and Caddy 2.11.9 smoke tests passed locally.
- API key is a pre-shared secret, not per-user authentication.
- Global rate limiting, a bounded worker pool, and a client queue provide
  concurrency/backpressure; generation is serialized by the Engine.
- No CORS policy (local desktop use only).
- No external audit or code signing. A Defender custom scan of `release/rc9`
  completed without a reported threat; SmartScreen reputation is untested.
- Unicode CLI and server model paths are handled through wide argv/UTF-8 path
  conversion; Japanese/space path smoke tests passed. Hub data paths use the
  Unicode environment API.
- Hub file-dialog import is not automated; model delete, Hub inference,
  onboarding, seven-page layout, and API key authentication are automated.

## Conclusion

No crash was found in bounded tests, fuzzing, or Linux ASAN/Valgrind runs. The
API server defaults to loopback, refuses LAN bind without a key, does not log
keys, and supports `--api-key-file`/`NEXUS_API_KEY` to keep secrets out of shell
history. TLS termination was exercised with a local proxy and Caddy. Windows
sanitizer coverage, a clean-VM install, public CA/production proxy deployment,
code signing, and an external audit remain open.
