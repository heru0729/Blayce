# NEXUS

![NEXUS brand banner](docs/assets/nexus-banner.png)

NEXUS is a local AI platform built around an independent C++20 inference
runtime. Its primary interfaces are a full-screen terminal UI (TUI) and a
scriptable CLI, alongside a local API Server, Python/TypeScript/C++ SDKs, an
MCP server/client, and a bilingual static website.

The former Win32 Hub GUI is legacy: new development has ended, and it is not
built or shipped by default. Its source and tests remain in the repository for
reference and can be built explicitly with `-DNEXUS_BUILD_HUB=ON`.

- **Your AI. Your Hardware. Your Control.**
- Models, prompts, and conversations stay on the local PC by default.
- NEXUS Runtime is an independent implementation; it does not wrap Ollama or
  llama.cpp.
- No telemetry, automatic model download, or cloud dependency for normal use.

## Install (Windows 11 x64)

```powershell
irm https://blayce.f5.si/install.ps1 | iex
```

The installer is admin-free, verifies SHA-256, rejects unsafe ZIP paths, keeps
user data under `%LOCALAPPDATA%\NEXUS`, and runs `nexus doctor` at the end.
`https://blayce.f5.si/install.ps1` is served, but installation becomes usable
only after an approved GitHub Release publishes `NEXUS-windows-x64.zip` and
`checksums.txt`; until then it exits with a clear no-release error.

After installation:

```powershell
nexus
nexus tui
nexus status
nexus doctor
nexus update
nexus uninstall
```

See [docs/INSTALL.md](docs/INSTALL.md) for the portable ZIP layout, update,
uninstall, and local verification.

## Current status

Development build `1.0.0-rc.9` on branch `development`. There is **no public
release, public download, GitHub URL, or production domain** yet. RC.7/RC.8/
RC.9 tags and artifacts are not modified.

| Area | Status |
|---|---|
| NEXUS TUI (primary interface) | Available; chat, streaming, sessions, models, Markdown/code, status bar, narrow-terminal handling |
| NEXUS CLI | Available; non-interactive run/generate, models, status, doctor, server, benchmark, config |
| llama-family CPU inference | Available |
| Qwen2 CPU and AMD Vulkan inference | Available; Qwen2.5-1.5B measured on CPU and Vulkan |
| AMD Vulkan full-GPU / hybrid inference | Available, Mistral-7B/8GB hardware-verified |
| CPU / full-GPU / hybrid prefix cache | Available; Mistral 5-trial CPU/GPU/hybrid measurements |
| Context planning and extractive compression | Available; 416/512 observed with system prompt preserved |
| Legacy Hub GUI | Legacy; source/tests retained, not built or shipped by default |
| API chat/completions/embeddings/sessions/model lifecycle | Available with documented limits |
| Generation admission / backpressure | Available; strict FIFO, 1 active + bounded waiter default; 503 `server_busy` + `Retry-After`; disconnect cleanup |
| Prompt-based tool calling | Experimental; real Mistral measured 17/17 after policy/schema fixes; caller executes |
| Python / TypeScript / cross-platform C++ SDKs | Available (WinHTTP / POSIX) |
| MCP stdio server, client, single-loop agent | Available; 18 tests including 9 external-peer tests |
| Linux CPU build | Available; 242/242 CTest in WSL Ubuntu (incl. C++ SDK) |
| Linux GPU / C++ SDK Linux transport | Linux GPU unavailable; C++ SDK POSIX HTTP transport available |
| OpenAPI 3.1 / API Explorer / Prometheus metrics | Available; `/openapi.json`, `/explorer/`, `/metrics` |
| Gemma2 / Phi-3 transformer inference | Planned; metadata is inspectable, inference is not implemented |
| KV cache quantization / speculative decoding | Planned |
| Mistral-7B measured | CPU/full-GPU/hybrid; competitor comparison not run |

## Interfaces

The TUI is launched with `nexus tui` (or `nexus chat`). It provides a sidebar
(New Chat, Recent Sessions, Models, Agents, Settings, Help), streaming chat,
Markdown/code rendering, a model picker, and a status bar. `Ctrl+O` opens the
model picker, `Ctrl+R` recent sessions, `Ctrl+P` the command palette, and
`Ctrl+B` the sidebar. It adapts to narrow terminals and supports `--plain` and
`--no-color` for automation.

The TUI lists local GGUF files separately from runtime-supported catalog
candidates. Catalog entries are never shown as downloaded or runnable until a
local file exists. On startup it restores the last used model, then falls back
to a recommended local model, or shows catalog import guidance when no model is
available. A concise default system prompt reduces unrequested multi-language
examples while preserving normal model capability.

The CLI provides the same Runtime without an interactive UI:

```powershell
nexus status
nexus doctor
nexus models list
nexus run .\models\stories260K.gguf --prompt "Once upon a time" --max-new-tokens 32
nexus server --model .\models\model.gguf --port 8080
```

The legacy Hub GUI (`-DNEXUS_BUILD_HUB=ON`) is not part of new development and
is not packaged by the installer. See [docs/HUB.md](docs/HUB.md).

## Build (Windows)

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_BUILD_CPP_SDK=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Binaries (default product build; Hub is OFF):

- `build/cli/nexus.exe` (TUI + CLI)
- `build/server/nexus-server.exe`

To build the legacy GUI explicitly, add `-DNEXUS_BUILD_HUB=ON`; it produces
`build/hub/NEXUSHub.exe` but is neither required nor installed.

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
tool**. The CLI/TUI expose tool-call plans and results but do not silently
execute tools; shell, filesystem, browser, and arbitrary network tools are
deliberately not registered.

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

## SDKs and MCP

- Python: `sdk/python` (7 tests, Windows/Linux)
- TypeScript/JavaScript: `sdk/typescript` (6 tests, strict `tsc`, local `npm pack`)
- C++: `sdk/cpp` (WinHTTP on Windows, POSIX sockets on Linux, `NEXUS::CppSdk`, 3 stub-server tests per platform)
- MCP: `mcp/nexus_mcp.py` server, `mcp/nexus_mcp_client.py` client and
  single-loop agent (9 tests)

MCP tools require explicit approval in the agent. Multi-agent orchestration is
not implemented.

## Verification snapshot

- Windows clean product build (Hub OFF): **307/307 CTest**.
- Linux clean CPU build: **251/251 CTest** (including 3 C++ SDK tests).
- Linux ASAN/UBSAN: **251/251 CTest**; C++ SDK 3/3.
- Linux coverage: **64.72% total** (engine 82.44%, shared 79.52%); gate passed.
- TUI suites: 20 unit/integration tests covering render, session round-trip,
  model fallback, catalog guidance, narrow/wide layouts, Unicode, and scripted
  plain-mode commands. Legacy Hub UI/surface suites are available only in the
  explicit legacy build and CI job.
- Real Qwen2.5-1.5B Q4_K_M CPU: `HelloWorld` returned `Hello, World!`; a Python
  Hello World request returned one fenced code block.
- `scripts/verify-cli-tui.ps1`: PASS (streaming, cancellation, Japanese input,
  sessions, history, benchmark, JSON, stdin).
- MCP 18/18 (9 external-peer tests); Python 7/7; TypeScript 6/6 + strict tsc;
  C++ 3/3 on Windows and 3/3 on Linux; examples verifier 4/4.
- Real Mistral prompt-based tool calling: **17/17** measured after policy/schema
  fixes; not native tool tokens.
- FIFO/disconnect E2E: completion order A→B→C, `generation_disconnected` 1,
  waiters returned to 0.
- Security local checks: **9/9 PASS**; LAN/TLS/ACL manual items remain.
- Website: 38 pages, links/SEO/HTTP/OpenAPI PASS; axe-core WCAG A/AA checks on
  all pages; Contact and Explorer included.
- Windows distribution: `NEXUS-windows-x64.zip` + `checksums.txt` built by
  `scripts/package-release.ps1`; portable extract test and PowerShell 5.1/7
  install/update/uninstall verifier PASS. No `NEXUSHub.exe` in the package.
- Legacy NSIS installer: `dist/NEXUS-1.0.0-rc.9-Setup.exe` retained for
  historical compatibility only; isolated-profile E2E 25/25 and installer E2E
  PASS. It is not the release distribution path.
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
- Qwen2 transformer inference is available on CPU and Vulkan. Gemma2/Phi-3
  metadata is inspectable, but transformer inference is not implemented.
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
- [TUI Guide](docs/TUI.md)
- [CLI Reference](docs/CLI_REFERENCE.md)
- [Release Requirements](docs/RELEASE_REQUIREMENTS_1.0.md)
- [Release Checklist](docs/RELEASE_CHECKLIST_1.0.md)
- [Release Blockers](docs/RELEASE_BLOCKERS_1.0.md)
- [Release Plan](docs/RELEASE_PLAN_1.0.md)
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

Work stays on `development`. Do not create `v1.0.0` tags, GitHub Releases, or
modify existing RC tags/artifacts without explicit approval.
