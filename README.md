# NEXUS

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
| AMD Vulkan full-GPU / hybrid inference | Available, hardware-verified on RX 9060 XT |
| CPU / full-GPU / hybrid prefix cache | Available; 5 paired tiny-model trials |
| Context planning and extractive compression | Available |
| Hub Chat / Dashboard / Models / Hardware / Performance / Tools / Logs / About | Available; visual/DPI/IME acceptance manual |
| Hub tool approval and per-tool permissions | Available; default off, per-call approval |
| API chat/completions/embeddings/sessions/model lifecycle | Available with documented limits |
| Prompt-based tool calling | Experimental; caller executes |
| Python / TypeScript / Windows C++ SDKs | Available |
| MCP stdio server, client, single-loop agent | Available |
| Linux CPU build | Available; 222/222 CTest in WSL Ubuntu |
| Linux GPU / C++ SDK Linux transport | Not verified / not implemented |
| Qwen2 / Gemma2 / Phi-3 transformer inference | Planned |
| KV cache quantization / speculative decoding | Planned |
| Mistral-7B and competitor benchmarks | Not measured |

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
  -DNEXUS_BUILD_CPP_SDK=OFF -DNEXUS_ENABLE_VULKAN=OFF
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

## SDKs and MCP

- Python: `sdk/python` (7 tests, Windows/Linux)
- TypeScript/JavaScript: `sdk/typescript` (6 tests, strict `tsc`, local `npm pack`)
- C++: `sdk/cpp` (Windows/WinHTTP, `NEXUS::CppSdk`, 3 stub-server tests)
- MCP: `mcp/nexus_mcp.py` server, `mcp/nexus_mcp_client.py` client and
  single-loop agent (9 tests)

MCP tools require explicit approval in the agent. Multi-agent orchestration is
not implemented.

## Verification snapshot

- Windows clean build: 277/277 CTest.
- Linux clean CPU build: 222/222 CTest.
- Windows ASAN/UBSAN: 220 passed, 20 skipped.
- Linux ASAN/UBSAN: 171 passed, 28 skipped.
- Hub UI 9/9, surface 3/3; TUI ConPTY 4/4; TUI UX PASS; CLI PASS.
- Website: 28 pages, links/SEO/HTTP PASS; axe-core 0 WCAG A/AA violations.
- Installer: `NEXUS-1.1.0-phase3-dev-Setup.exe` install/uninstall/reinstall/
  PATH smoke PASS. It is a development artifact, not a public release.
- 30-minute API soak: **96,553 requests / 0 failures / p95 125 ms / working set
  13.7 MB** on the final clean-build server; a prior run also had 0 failures.

## Limitations

- No instruct GGUF is present locally, so real instruct-model tool-calling
  quality is not verified. No model was downloaded.
- Mistral-7B and competitor comparisons are not measured.
- Tool-definition prompts consume context; a forced clock request used 283
  tokens with the tiny tokenizer. Context 256 returns 422 `context_error`.
- KV quantization, speculative decoding, native tool tokens, tool-call
  streaming, automatic tool execution, session TTL/migration, and multi-agent
  orchestration are not implemented.
- Qwen2/Gemma2/Phi-3 metadata is inspectable, but transformer inference is not
  implemented.
- TLS is provided by a reverse proxy, not built into the server.
- Real IME/Narrator/legacy Console/DPI, second-machine LAN/TLS, Linux GPU, and
  full screen-reader acceptance remain manual or unavailable.

## Documentation

- [API Server](docs/API_SERVER.md)
- [Developer Platform](docs/DEVELOPER_PLATFORM.md)
- [Implementation Status](docs/IMPLEMENTATION_STATUS.md)
- [Phase 3 Verification](docs/PHASE3_VERIFICATION.md)
- [Manual Verification Queue](docs/MANUAL_VERIFICATION_QUEUE.md)
- [Website Accessibility](docs/WEBSITE_ACCESSIBILITY.md)
- [Security Verification](docs/SECURITY_PHASE3.md)
- [Website](website/README.md)
- [MCP](mcp/README.md)

## License

MIT. See [LICENSE](LICENSE).

## Release policy

Work stays on `development`. Do not push, publish, create `v1.0.0`, or modify
RC tags/artifacts without explicit approval.
