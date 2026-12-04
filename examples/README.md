# NEXUS Examples

These examples use the local API Server and the SDKs in this repository. They
never download a model or start a server by themselves.

- `python/basic_chat.py`
- `python/streaming_chat.py`
- `python/tool_call.py` (requires an instruct model that emits a tool call)
- `typescript/basic_chat.mjs`
- `typescript/streaming_chat.mjs`
- `verify_examples.py` (starts a temporary stories260K server and runs the
  basic/streaming examples; no model download)

## Run against a local server

```powershell
.\build\server\nexus-server.exe `
  --model .\.cache\models\stories260K.gguf `
  --host 127.0.0.1 --port 8080 `
  --api-key change-me --context 512 --backend cpu

$env:NEXUS_BASE_URL="http://127.0.0.1:8080"
$env:NEXUS_API_KEY="change-me"

python examples\python\basic_chat.py
python examples\python\streaming_chat.py
node examples\typescript\basic_chat.mjs
node examples\typescript\streaming_chat.mjs
```

`tool_call.py` prompts for approval in the terminal. Use an instruct model
(for example the locally present Mistral Q4_K_M) and a context large enough for
the tool policy. It prints `denied`, `timeout`, or `round limit` rather than
fabricating a result.

## Verify without a manual server

```powershell
python examples\verify_examples.py
```

This verifies Python/TypeScript basic and streaming examples against a temporary
stories260K CPU server. It does not verify model-specific tool quality; that is
covered by `scripts/verify-real-tool-calling.py`.
