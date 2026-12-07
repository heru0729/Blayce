# NEXUS

![NEXUS brand banner](docs/assets/nexus-banner.png)

NEXUS is a local AI platform built around an independent C++20 inference
runtime. It provides a native Windows Hub, a full-screen CLI/TUI, a local API
Server, Python/TypeScript/C++ SDKs, an MCP server/client, and a bilingual
static website.

- **Your AI. Your Hardware. Your Control.**
- Models, prompts, and conversations stay on the local PC by default.
- NEXUS Runtime is an independent implementation; it does not wrap Ollama or
  llama.cpp.
- No telemetry, automatic model download, or cloud dependency for normal use.

## Current status

Development build `1.0.0-rc.9` on branch `development`. There is **no public
release, public download, GitHub URL, or production domain** yet. RC.7/RC.8/
RC.9 tags and artifacts are not modified.

| Area | Status |
|---|---|
| llama-family CPU inference | Available |
| AMD Vulkan full-GPU / hybrid inference | Available, Mistral-7B/8GB hardware-verified |
| CPU / full-GPU / hybrid prefix cache | Available; Mistral 5-trial CPU/GPU/hybrid measurements |
| Context planning and extractive compression | Available; 416/512 observed with system prompt preserved |
| Hub Chat / Dashboard / Models / Hardware / Performance / Tools / Logs / About | Available; conversation-first redesign with unified brand; visual/DPI/IME acceptance manual |
| Hub tool approval and per-tool permissions | Available; real Mistral approve/deny/parallel E2E passed |
| API chat/completions/embeddings/sessions/model lifecycle | Available with documented limits |
| Generation admission / backpressure | Available; strict FIFO, 1 active + bounded waiter default; 503 `server_busy` + `Retry-After`; disconnect cleanup |
| Prompt-based tool calling | Experimental; real Mistral measured 17/17 after policy/schema fixes; caller executes |
| Python / TypeScript / cross-platform C++ SDKs | Available (WinHTTP / POSIX) |
| MCP stdio server, client, single-loop agent | Available; 18 tests including 9 external-peer tests |
| Linux CPU build | Available; 225/225 CTest in WSL Ubuntu (incl. C++ SDK) |
| Linux GPU / C++ SDK Linux transport | Linux GPU unavailable; C++ SDK POSIX HTTP transport available |
| OpenAPI 3.1 / API Explorer / Prometheus metrics | Available; `/openapi.json`, `/explorer/`, `/metrics` |
| Qwen2 / Gemma2 / Phi-3 transformer inference | Planned; Qwen2.5 GGUF is inspectable only |
| KV cache quantization / speculative decoding | Planned |
| Mistral-7B measured | CPU/full-GPU/hybrid; competitor comparison not run |

## Hub redesign

NEXUS Hub now uses a conversation-first interface: a slim navigation rail with
new chat and search, a branded empty state, one integrated composer, a
collapsible generation drawer, and contextual transcript actions. The app,
installer, website, favicon, and README share one node-N mark and aurora palette.

![NEXUS Hub chat](docs/ui-redesign/final/hub-chat.png)

- Design system: `docs/ui-redesign/DESIGN_SYSTEM.md`
- Audit and rationale: `docs/ui-redesign/PHASE0_AUDIT.md`
- Final UI report: `docs/ui-redesign/FINAL_REPORT.md`
- Reference-study material is no longer tracked in the public repository
  (third-party references are not shipped; the cleanup backup retains them).

Control IDs, RTL/Japanese localization, light/dark themes, the 1100x720 minimum,
model/session storage, Runtime, API, SDK, and MCP behavior are unchanged. The
Hub UI and surface test suites pass (10/10 and 3/3 plus the real-model test).

## Build (Windows)

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_BUILD_CPP_SDK=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Binaries:

- `build/cli/nexus.exe`
- `build/hub/NEXUSHub.exe`
- `build/server/nexus-server.exe`

Linux CPU build:

```bash
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNEXUS_BUILD_SERVER=OFF -DNEXUS_BUILD_HUB=OFF \
  -DNEXUS_BUILD_CPP_SDK=ON -DNEXUS_ENABLE_VULKAN=OFF
cmake --build build-linux -j
ctest --test-dir build-linux --output-on-failure
```

## Run

```powershell
# TUI
.\build\cli\nexus.exe tui --model .\models\stories260K.gguf

# local API
.\build\server\nexus-server.exe --model .\models\stories260K.gguf `
  --host 127.0.0.1 --port 8080 --api-key change-me
```

API example:

```powershell
curl.exe http://127.0.0.1:8080/v1/chat/completions `
  -H "Authorization: Bearer change-me" `
  -H "Content-Type: application/json" `
  -d '{"messages":[{"role":"user","content":"Hello"}],"max_tokens":32}'
```

Session persistence is opt-in:

```powershell
.\build\server\nexus-server.exe --model model.gguf `
  --session-dir "$env:LOCALAPPDATA\NEXUS\sessions"
```

A server holds an exclusive lock on the session directory; a second server
returns HTTP 503 rather than writing concurrently.

## Tool calling safety

The API accepts `tools`, `tool_choice`, `parallel_tool_calls`, and
`max_tool_calls`. Model output is parsed into OpenAI-shaped `tool_calls` with
JSON Schema argument validation. The API Server **never executes a requested
tool**. The Hub adds a per-call approval panel and per-tool permissions; all
permissions default to off. Shell, filesystem, browser, and arbitrary network
tools are deliberately not registered.

The protocol is prompt-based JSON (`prompt_json_v1`), not native tool tokens.
Tool-call streaming and constrained tool decoding are not implemented.

Real Mistral-7B-Instruct-v0.3 Q4_K_M measured **17/17** prompt-based
tool-calling cases on Full Vulkan after prompt-policy and JSON Schema fixes.
The set includes clock/echo/weather/numeric arguments, parallel calls, forced
choice, `tool_choice=none`, result/error follow-up, prompt injection resistance,
missing-argument rejection, wrong-type rejection, denial, timeout, and
cancellation. See
[`docs/PHASE4_REAL_MODEL_TOOL_CALLING.md`](docs/PHASE4_REAL_MODEL_TOOL_CALLING.md).
This is not a general model benchmark or a native tool-calling claim.

The Hub was also driven by the real model end to end: approve executed only
after the button click, deny executed nothing, and a two-tool request presented
both calls before one approval executed both.

## SDKs and MCP

- Python: `sdk/python` (7 tests, Windows/Linux)
- TypeScript/JavaScript: `sdk/typescript` (6 tests, strict `tsc`, local `npm pack`)
- C++: `sdk/cpp` (WinHTTP on Windows, POSIX sockets on Linux, `NEXUS::CppSdk`, 3 stub-server tests per platform)
- MCP: `mcp/nexus_mcp.py` server, `mcp/nexus_mcp_client.py` client and
  single-loop agent (9 tests)

MCP tools require explicit approval in the agent. Multi-agent orchestration is
not implemented.

## Verification snapshot

- Windows clean build: **289/289 CTest**.
- Linux clean CPU build: **225/225 CTest** (including 3 C++ SDK tests).
- Windows ASAN/UBSAN: **232 passed, 20 skipped** (252 total).
- Linux ASAN/UBSAN: **171 passed, 28 skipped**; C++ SDK 3/3.
- Hub UI 9/9, Hub surface 4/4 including a real-Mistral approve/deny/parallel
  E2E; TUI ConPTY 4/4; TUI UX PASS; CLI PASS.
- MCP 18/18 (9 external-peer tests); Python 7/7; TypeScript 6/6 + strict tsc;
  C++ 3/3 on Windows and 3/3 on Linux; examples verifier 4/4.
- Real Mistral prompt-based tool calling: **17/17** measured after policy/schema
  fixes; not native tool tokens.
- FIFO/disconnect E2E: completion order A→B→C, `generation_disconnected` 1,
  waiters returned to 0.
- Security local checks: **9/9 PASS**; LAN/TLS/ACL manual items remain.
- Website: 30 pages, links/SEO/HTTP/OpenAPI PASS; axe-core 0 WCAG A/AA
  violations on all 30 pages; Contact and Explorer included.
- Installer: `dist/NEXUS-1.1.0-phase4-dev-Setup.exe`; final SHA256 is recorded
  in `docs/PHASE4_VERIFICATION.md`; install/uninstall/reinstall/PATH and
  recovery PASS. Development artifact only.
- 60-minute final soak: **17,600 requests / 0 failures / 6,893 expected
  `503 server_busy` / 240 expected 422 / 0 timeouts / 0 unexpected 5xx / 0
  crashes**; p95 2,031 ms, p99 13,890 ms. A 10-minute final-code FIFO run
  added 2,966 requests with 0 failures. The 30-minute high-load run remains
  68,350 requests / 0 failures / 29,560 expected 503. See
  `docs/PHASE4_VERIFICATION.md`. Pre-admission timeout runs are retained as
  historical failures.

## Limitations

- No instruct GGUF was downloaded. The locally present Mistral-7B-Instruct
  Q4_K_M was used only after confirming it exists; it is not redistributed.
- Prompt-based tool quality is 17/17 on the current Mistral set, but this is not
  a native tool-token or general model-quality claim; fresh prompts can still
  produce invalid JSON.
- Tool-definition prompts consume context: 713 tiny-tokenizer tokens for a
  forced clock request and 364 Mistral tokens with the final policy. Context
  512 returns 422 `context_error` on the tiny model.
- KV quantization, speculative decoding, native tool tokens, tool-call
  streaming, automatic tool execution, session TTL/migration, and multi-agent
  orchestration are not implemented.
- Qwen2/Gemma2/Phi-3 metadata is inspectable, but transformer inference is not
  implemented.
- TLS is provided by a reverse proxy, not built into the server.
- Real IME/Narrator/legacy Console/DPI, second-machine LAN/TLS, Linux GPU, and
  full screen-reader acceptance remain manual or unavailable.
- Hybrid 8/32 layers with context 8192 took 436.5 s to prefill 1,218 tokens;
  long-context hybrid is not interactive.
- The pre-admission Mistral soak overloaded the serialized generation path
  (43/1,565 timeouts at 0.05 s and 1/1,531 and 1/1,086 at lower rates). The
  admission-enabled 30-minute run returned **29,560 intentional 503
  `server_busy`** and had **0 timeouts, 0 unexpected 5xx, 0 crashes**. The
  intentional 503 is the documented backpressure response, not silent loss.- A large-to-large zero-downtime model switch was not proven; VRAM can require
  unloading the old model first.

## Documentation

- [API Server](docs/API_SERVER.md)
- [Quick Start](docs/QUICKSTART.md)
- [API Error Reference](docs/API_ERRORS.md)
- [Compatibility and Versioning](docs/COMPATIBILITY.md)
- [Developer Platform](docs/DEVELOPER_PLATFORM.md)
- [Implementation Status](docs/IMPLEMENTATION_STATUS.md)
- [Phase 4 Verification](docs/PHASE4_VERIFICATION.md)
- [Autonomous Development Final Report](docs/AUTONOMOUS_DEVELOPMENT_FINAL_REPORT.md)
- [Real-Model Tool Calling](docs/PHASE4_REAL_MODEL_TOOL_CALLING.md)
- [Phase 4 Research](docs/PHASE4_RESEARCH.md)
- [Phase 3 Verification](docs/PHASE3_VERIFICATION.md)
- [Manual Verification Queue](docs/MANUAL_VERIFICATION_QUEUE.md)
- [Website Accessibility](docs/WEBSITE_ACCESSIBILITY.md)
- [Security Verification (Phase 3)](docs/SECURITY_PHASE3.md)
- [Security Verification (Phase 4)](docs/SECURITY_PHASE4.md)
- [Website](website/README.md)
- [MCP](mcp/README.md)
- [Runnable Examples](examples/README.md)

## License

MIT. See [LICENSE](LICENSE).

## Release policy

Work stays on `development`. Do not push, publish, create `v1.0.0`, or modify
RC tags/artifacts without explicit approval.
