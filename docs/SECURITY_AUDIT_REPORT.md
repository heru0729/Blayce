# Security Audit Report (Phase 18 / development branch)

Date: 2026-12-02
Scope: RC.4 baseline plus development changes (API server, multi-GPU planner,
memory diagnostics, Hub theme/sidebar).

## Sanitizers and memory tools

| Tool | Status |
|---|---|
| ASAN | **NOT AVAILABLE** — MinGW-w64 GCC has no `libasan`; CMake link fails with `cannot find -lasan` |
| UBSAN | **NOT AVAILABLE** — no `libubsan` |
| Valgrind | **NOT AVAILABLE** — Windows environment |
| Compiler warnings | PASS — `-Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Werror` |
| ASAN alternative | Clang 21 installed, but MinGW compiler-rt has no ASAN runtime; CI adds an Ubuntu ASAN/UBSAN job (not executed locally) |

No memory-safety guarantee is made. The new server/planner code has unit tests
but has not been run under a local sanitizer. The CI workflow defines an Ubuntu
ASAN/UBSAN job for future execution.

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
- `ServerApiTest` covers health, API-key enforcement, invalid JSON, stream
  rejection, completion, and chat endpoints.
- `ServerSocketTest` performs a real loopback HTTP request.

## Validated downloader behavior (RC.4, standalone harness)

- `file://`, `ftp://`, missing-host HTTP, and `javascript:` URLs rejected.
- HTTP 404 returns an explicit error.
- Correct SHA-256 retains the file; mismatched SHA removes the partial file.
- Filename sanitization replaces path separators and control characters.
- HTTPS local test failed TLS as expected; no certificate pinning.

## Input fuzzing

- New `GgufFuzzSmokeTest` writes truncations and 20 random mutations of a real
  GGUF and inspects them; rejection is allowed, crashes are not. It runs in the
  normal test suite when `NEXUS_TEST_MODEL` is available.
- Previous verification ran 38 malformed files through `models info`/`verify`
  with no crash. This is not coverage-guided fuzzing.

## Known security limitations

- API server has no TLS; LAN use should be limited to trusted networks.
- API key is a pre-shared secret, not per-user authentication.
- No rate limiting; a bounded worker pool and client queue provide
  concurrency/backpressure, and generation is serialized by the Engine.
- No CORS policy (local desktop use only).
- No external audit, code signing, or Windows Defender/AppLocker validation.
- Unicode CLI and server model paths are handled through wide argv/UTF-8 path
  conversion; Japanese/space path smoke tests passed.
- Hub UI file-dialog import/delete paths are not automated.

## Conclusion

No crash was found in the bounded tests. The API server defaults to loopback and
requires an explicit opt-in for insecure LAN use. ASAN/UBSAN/Valgrind and
coverage-guided fuzzing remain **not performed**, so memory safety is unproven.
