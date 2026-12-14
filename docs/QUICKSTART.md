# NEXUS Quick Start (Development Build)

Date: 2026-12-05
Version: `1.0.0-rc.9` (development build; no public download)

This Quick Start was executed against the local `stories260K.gguf` model on
Windows. Mistral-7B-Instruct Q4_K_M is also supported on CPU/full Vulkan/
hybrid; it is larger and slower.

## 1. Build

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_BUILD_SERVER=ON `
  -DNEXUS_BUILD_CPP_SDK=ON -DNEXUS_ENABLE_VULKAN=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```


- `build/cli/nexus.exe` (CLI + CLI)
- `build/server/nexus-server.exe`

required or installed. The build downloads no model; the installer can
fetch catalog models only when selected, and the GUI catalog can
download them later.

## 2. Open the CLI or run a prompt

```powershell
.\build\cli\nexus.exe status
.\build\cli\nexus.exe doctor
.\build\cli\nexus.exe --model .\.cache\models\stories260K.gguf
.\build\cli\nexus.exe run .\.cache\models\stories260K.gguf `
  --prompt "Once upon a time" --max-new-tokens 32 --backend cpu
```

`nexus chat` is an alias for `nexus`. On wide terminals the CLI shows a
sidebar (New Chat, recent sessions, Models, Agents, Settings, Help); press
`Ctrl+B` to focus it.

## 3. Start the API Server

For the GUI, no model argument is needed (unverified on a real machine
for this revision; see `docs/API_SERVER.md`):

```powershell
.\build\cli\nexus.exe server --open
```

Without `--model`, the last successfully loaded model is reopened when
remembered, otherwise the GUI starts unloaded and guides you to the
catalog download / installed list. Prefer a key file over a
command-line secret for normal use:

```powershell
"change-me" | Set-Content -NoNewline "$env:TEMP\nexus-key.txt"
.\build\server\nexus-server.exe `
  --model .\.cache\models\stories260K.gguf `
  --host 127.0.0.1 --port 8080 `
  --api-key-file "$env:TEMP\nexus-key.txt" `
  --context 512 --backend cpu
```

Health is open; all other endpoints require the key:

```powershell
Invoke-RestMethod http://127.0.0.1:8080/health
Invoke-RestMethod http://127.0.0.1:8080/v1/models `
  -Headers @{ Authorization = "Bearer change-me" }
```

## 4. Python SDK

```powershell
cd sdk\python
python -m unittest -q test_client.py
```

```python
from nexus_client import NexusClient

client = NexusClient("http://127.0.0.1:8080", api_key="change-me")
print(client.health())
result = client.chat(
    [{"role": "user", "content": "Once upon a time"}],
    max_tokens=16,
)
print(result.content)
for delta in client.chat_stream(
    [{"role": "user", "content": "Once upon a time"}],
    max_tokens=8,
):
    print(delta, end="", flush=True)
```

The Python SDK is dependency-free (standard library). It does not start the
server or download a model.

## 5. TypeScript / JavaScript SDK

```powershell
cd sdk\typescript
npm test
```

```js
import { NexusClient } from "@nexus/local-client";

const client = new NexusClient({
  baseUrl: "http://127.0.0.1:8080",
  apiKey: "change-me",
  timeoutMs: 120000,
});
const result = await client.chat(
  [{ role: "user", content: "Once upon a time" }],
  { max_tokens: 16 },
);
console.log(result.content);
```

For a local source run without npm install, import
`../../sdk/typescript/src/index.js` directly (see `examples/typescript/`).

## 6. C++ SDK (Windows and Linux)

Windows:

```powershell
cmake --build build --target nexus_sdk_cpp nexus_sdk_cpp_example
.\build\sdk\cpp\nexus_sdk_cpp_example.exe
```

Linux:

```bash
cmake --build build --target nexus_sdk_cpp nexus_sdk_cpp_example
./build/sdk/cpp/nexus_sdk_cpp_example
```

CMake target: `NEXUS::CppSdk`. Public header:
`#include "nexus/sdk/client.hpp"`. The POSIX transport is plain HTTP; use a
local TLS-terminating reverse proxy when encryption is required.

## 7. Streaming

`stream=true` on `/v1/completions` or `/v1/chat/completions` returns SSE:

```powershell
curl.exe -N http://127.0.0.1:8080/v1/chat/completions `
  -H "Authorization: Bearer change-me" `
  -H "Content-Type: application/json" `
  -d '{"messages":[{"role":"user","content":"Once upon a time"}],"max_tokens":8,"stream":true}'
```

The stream ends with `data: [DONE]`. Direct in-process `handle_request()` tests
return 501 for streaming because they have no socket sink; the real server uses
the socket path.

## 8. Sessions

```python
session = client.create_session(system_prompt="Be concise.")
reply = client.session_chat(session["id"], "Hello", max_tokens=32)
print(reply)
client.delete_session(session["id"])
```

Set `--session-dir` to persist JSON schema 1 sessions. A directory has an
exclusive process lock; a second server gets 503. The limits return 507.

## 9. Tools

The server never executes a tool. Define tools, inspect the returned calls,
approve them in the application, execute, and send a `role:"tool"` result back:

```python
tools = [{
    "type": "function",
    "function": {
        "name": "clock",
        "description": "Read the local clock",
        "parameters": {"type": "object", "properties": {}},
    },
}]
result = client.chat(
    [{"role": "user", "content": "What time is it?"}],
    tools=tools,
)
for call in result.tool_calls:
    print(call.id, call.name, call.arguments)
```

For a bounded approval-gated loop, use `client.run_tool_loop(...)`; without an
`approve` callback it denies execution. Real Mistral prompt-based tool quality
measured 17/17 after policy/schema fixes; see
`docs/PHASE4_REAL_MODEL_TOOL_CALLING.md`.

## 10. Model lifecycle

```python
print(client.load_model(r"D:\models\stories15M.gguf"))
print(client.model_status("stories15M.gguf"))
client.unload_model()
```

The owning server loads in the background. A failed load leaves the old model
serving. With an explicit startup context, a target model with a smaller
context fails explicitly. Unload then generation returns 503.

## 11. Errors and limits

See `docs/API_ERRORS.md` for status codes and retry guidance. Do not retry 400
or 422 unchanged. The Engine serializes generation and the default admission is
one active generation plus one bounded waiter; excess generation returns 503
`server_busy` with `Retry-After`. Use client backpressure.

## 12. Metrics, OpenAPI, and API Explorer

```powershell
curl.exe http://127.0.0.1:8080/metrics `
  -H "Authorization: Bearer change-me"
```

The `/metrics` response is Prometheus text: HTTP count/errors/duration,
generation active/waiters/rejected/timeouts/completed, model state, sessions,
RAM, and device-local VRAM when available. It never includes prompts or API
keys.

OpenAPI 3.1 is `website/openapi.json`. The website serves it as
`/openapi.json` and provides `/explorer/` (and `/ja/explorer/`). The Explorer
restricts requests to loopback and sends only after an explicit click. For
browser requests, start the server with an exact origin:

```powershell
.\build\server\nexus-server.exe ... --cors-origin http://127.0.0.1:4174
```

CORS is off by default.

## 13. Runnable examples

- `examples/python/basic_chat.py`
- `examples/python/streaming_chat.py`
- `examples/python/tool_call.py` (requires an instruct model that emits tools)
- `examples/typescript/basic_chat.mjs`
- `examples/typescript/streaming_chat.mjs`
- `examples/verify_examples.py`

```powershell
python examples\verify_examples.py
```

The verifier starts a temporary stories260K server and runs the Python and
TypeScript basic/streaming examples. It never downloads a model.

## 14. Troubleshooting

- `401`: use the same key in the server and client; check the key file has no
  unexpected newline.
- `503 model_not_loaded`: load a model first.
- `422 context_error`: reduce prompt/tools/max_tokens or raise `--context`.
- `503 session_store_unavailable`: another server owns the session directory.
- Vulkan unavailable: use `--backend cpu`.
- Model fails to load: inspect `/v1/models/{id}/status` for the exact error.
