# NEXUS Python SDK (development)

Dependency-free Python 3.10+ client for the local NEXUS API Server.

```python
from nexus_client import NexusClient, NexusAPIError

client = NexusClient("http://127.0.0.1:8080", api_key="secret")
print(client.health())

result = client.chat(
    [{"role": "user", "content": "Hello"}],
    max_tokens=64,
)
print(result.content)

for delta in client.chat_stream(
    [{"role": "user", "content": "Hello"}], max_tokens=64
):
    print(delta, end="")

session = client.create_session(system_prompt="Be concise.")
print(client.session_chat(session["id"], "Hello", max_tokens=32))
client.delete_session(session["id"])
```

## Feature status

| Feature | Status |
|---|---|
| Health/models/model status | Available |
| Chat completions (stream/non-stream) | Available |
| Embeddings | Available only when the server is started with `--embeddings pooled` |
| Stateful sessions | In-memory only; lost on server restart |
| Structured output | Request supported; validated after generation, not constrained decoding |
| Tool calling / MCP | Not implemented |
| REST model load/unload | Returns 501 in this build |
| SDK languages | Python only in this tree; TypeScript/C++ planned |

The client raises `NexusAPIError` with `status`, `error_type`, and the parsed
body. It never starts a server or downloads a model.

## Test

```powershell
python -m unittest discover -s sdk/python -p "test_*.py"
```

The contract test uses a local stub HTTP server; it does not need a model.
