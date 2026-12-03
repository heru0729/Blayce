# Security Audit Report (Phase 18 / development branch)

Date: 2026-12-03
Scope: RC.4 baseline plus development changes (API server, Hub, runtime,
installer, TLS, and verification tooling).

## Sanitizers and memory tools

| Tool | Status |
|---|---|
| ASAN+UBSAN (Windows, Clang64 21.1.8) | **PASS** — 212 runtime tests including Vulkan, Hub core 5/5, Hub UI 8/8, CLI TUI 8/8, plus separate fuzz smoke 1/1; no sanitizer report |
| ASAN leak detection (Windows) | **NOT AVAILABLE** — LeakSanitizer is unsupported on Windows |
| Valgrind (Windows) | **NOT AVAILABLE** |
| ASAN+UBSAN (Linux/WSL, Clang 21) | **PASS** — 164 synthetic tests + real quantized-model inference |
| Valgrind (Linux/WSL) | **PASS** — 0 errors / no definite/indirect leaks on engine, KV, quant, and 15M model suites |
| Compiler warnings | PASS — `-Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Werror` |
| Coverage-guided fuzzing | **PASS (60 s each)** — JSON 3.35M runs, GGUF 449k runs, no crash |
| API TLS/load smoke | **PASS** — Python and Caddy TLS proxies + 24 health/4 generation clients |
| Virtual LAN/auth/TLS | **PASS** — host-only adapter, 27 checks including 429/503, SSE, disconnect/reconnect, trusted/untrusted TLS |
| API stress | **PASS** — 30 min, 14,144 health + 354 generations, 0 errors, RSS 11.5–11.8 MiB |
| Cppcheck (engine/server, warning/performance/portability) | **PASS** — no critical defect; only minor style/performance suggestions |
| MSVC-ABI ASAN/UBSAN | **BLOCKED** — no MSVC CRT/SDK or MSVC sanitizer runtime; see `docs/MSVC_ABI_SANITIZER.md` |
| Clean Windows 11 VM | **NOT RUN** — no Sandbox/Hyper-V management/Windows ISO |
| GitHub Actions | **NOT RUN** — workflow exists but no hosted runner execution |

Windows ASAN/UBSAN was executed with the MSYS2 Clang64 toolchain. The
sanitizer-instrumented binaries cover Win32, Winsock, Hub UI, Server/API, and
Vulkan runtime tests. Windows LeakSanitizer is unsupported; Linux ASAN and
Valgrind remain the leak-detection evidence.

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
- 429/503 error paths half-close and drain unread request bytes before close so
  Windows does not turn the response into a TCP reset; verified by concurrent
  clients and the virtual-LAN test.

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
  onboarding, eight UI automation tests, seven-page layout, UIA tree probes,
  and API key authentication are automated. Narrator, physical per-monitor DPI,
  and Japanese IME remain manual.

## Conclusion

No crash was found in bounded tests, fuzzing, Windows/Linux ASAN/UBSAN, or
Linux Valgrind runs. The API server defaults to loopback, refuses LAN bind
without a key, does not log keys, and supports
`--api-key-file`/`NEXUS_API_KEY` to keep secrets out of shell history. TLS
termination was exercised with a local proxy, a host-only virtual LAN, and
Caddy. A clean-VM install, public CA/production proxy deployment, MSVC-ABI
sanitizers, code signing, and an external audit remain open.
