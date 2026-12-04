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

## Tool calling

The server returns model-requested calls; it never executes them. Inspect and
approve calls, run them in your application, then send real results back:

```python
tools = [{
    "type": "function",
    "function": {
        "name": "clock",
        "description": "Read the clock",
        "parameters": {
            "type": "object",
            "properties": {"zone": {"type": "string"}},
            "required": ["zone"],
        },
    },
}]
result = client.chat([{"role": "user", "content": "Time in UTC?"}],
                     tools=tools)
for call in result.tool_calls:
    print(call.id, call.name, call.arguments)
```

`run_tool_loop` is available for bounded, approval-gated execution:

```python
loop = client.run_tool_loop(
    [{"role": "user", "content": "Time in UTC?"}],
    tools,
    executor=lambda call: {"zone": call.arguments["zone"], "time": "12:00"},
    approve=lambda call: confirm(call),
    max_rounds=4,
    tool_timeout=30.0,
)
print(loop.chat.content)
```

Without an `approve` callback, execution is denied. A tool timeout raises
`ToolTimeoutError`; max rounds raises `ToolLoopLimitError`.

## Feature status

| Feature | Status |
|---|---|
| Health/models/model status | Available |
| Chat completions (stream/non-stream) | Available |
| Multi-turn chat and tool result messages | Available |
| Tool calls | Prompt-based JSON protocol; caller executes |
| Approval-gated `run_tool_loop` | Available; timeouts and bounded rounds |
| Embeddings | Available only when the server is started with `--embeddings pooled` |
| Stateful sessions | In-memory by default; server `--session-dir` enables JSON persistence |
| Structured output | Request supported; validated after generation, not constrained decoding |
| MCP | Implemented as a separate stdio server in `mcp/`; not inside this client |
| REST model load/unload | Available with the owning CLI server |
| SDK languages | Python, TypeScript/JavaScript, and Windows C++ |

The client raises `NexusAPIError` with `status`, `error_type`, and the parsed
body. It never starts a server or downloads a model.

## Test

```powershell
python -m unittest discover -s sdk/python -p "test_*.py"
```

The contract test uses a local stub HTTP server; it does not need a model.
