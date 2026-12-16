# NEXUS MCP Server

Dependency-free Model Context Protocol server for the local NEXUS API.

## Status

| Area | Status |
|---|---|
| stdio JSON-RPC transport | Implemented |
| `initialize` / `ping` | Implemented |
| Protocol versions | `2025-06-18`, `2025-03-26`, `2024-11-05` |
| `tools/list`, `tools/call` | Implemented |
| `resources/list`, `resources/templates/list`, `resources/read` | Implemented |
| Prompts, sampling, subscriptions, logging control | Not implemented |
| Arbitrary shell/filesystem tools | Deliberately not exposed |

The server only calls the configured NEXUS API base URL. It does not send
session data anywhere else.

## Run

```powershell
$env:NEXUS_BASE_URL = "http://127.0.0.1:8080"
$env:NEXUS_API_KEY = "change-me"
python mcp/nexus_mcp.py
```

The process speaks one JSON-RPC object per line on stdin/stdout. Diagnostics
are written to stderr.

## Tools

Default allowlist:

- `nexus_health` — read `/health`
- `nexus_models` — read `/v1/models`
- `nexus_model_status` — read `/v1/models/{id}/status`
- `nexus_stats` — read `/v1/stats` (usage statistics)

The GUI-managed settings (`GET /v1/mcp/status`, `POST /v1/mcp/config`)
are stored as `mcp_enabled` / `mcp_allow_chat` in `preferences.ini`
(`%LOCALAPPDATA%\NEXUS\preferences.ini`, or `NEXUS_SHARED_PREFERENCES`
/ `NEXUS_HUB_DATA_DIR` when set) and read at launch: `mcp_enabled=0`
exposes no tools, and `mcp_allow_chat=1` adds `nexus_chat`.
`NEXUS_MCP_ALLOW_TOOLS` / `--allow-tools` still overrides the
allowlist when set.

`nexus_chat` is implemented but **not allowlisted by default** because it
invokes the loaded model. Enable it in the GUI settings or explicitly:

```powershell
$env:NEXUS_MCP_ALLOW_TOOLS = "nexus_health,nexus_models,nexus_model_status,nexus_chat"
```

`nexus_chat` performs one prompt completion and does not execute tools. Tool
execution remains caller-controlled through the NEXUS tool-call API.

## Resources

- `nexus://health`
- `nexus://models`
- `nexus://models/{model_id}/status` (resource template)

## Configuration

| Environment | Default | Meaning |
|---|---|---|
| `NEXUS_BASE_URL` | `http://127.0.0.1:8080` | Local API endpoint |
| `NEXUS_API_KEY` | empty | Bearer token |
| `NEXUS_MCP_TIMEOUT` | `30` | HTTP timeout in seconds |
| `NEXUS_MCP_ALLOW_TOOLS` | GUI settings / read-only tools | Comma-separated allowlist override |

CLI equivalents: `--base-url`, `--api-key`, `--timeout`, `--allow-tools`.

## Security

- Only allowlisted tools can be called; a denied call returns a JSON-RPC error.
- No shell, filesystem, browser, or arbitrary network tool is registered.
- Tool failures are returned as MCP `isError: true` results with the real error.
- Do not expose the NEXUS API to untrusted networks without a TLS reverse proxy
  and an API key.

## MCP client and agent

`mcp/nexus_mcp_client.py` connects to this server over stdio:

```python
from nexus_mcp_client import MCPStdioClient

client = MCPStdioClient(["python", "mcp/nexus_mcp.py"])
client.start()
print(client.list_tools())
print(client.call_tool("nexus_health", {}).text)
client.close()
```

`NexusMCPAgent` maps MCP tools into NEXUS tool definitions, calls the model
through `NexusClient.run_tool_loop`, requires approval for every MCP tool, and
bounds rounds/timeouts.

`nexus_agent_orchestrator.py` adds an explicit, bounded multi-agent task graph
on top of that single loop: dependency ordering, cycle detection, task limits,
shared dependency results, cancellation between tasks, stop-on-error, and a
JSON run log for resume. It is sequential because the NEXUS Runtime serializes
generation. It does not invent automatic task splitting; the caller provides
the tasks.

```powershell
python mcp/nexus_mcp_client.py --prompt "Check NEXUS health" --allow-remote-tools
python mcp/nexus_mcp_client.py --plan mcp/agent_plan.example.json --allow-remote-tools --run-log run.json
```

The `--allow-remote-tools` flag is an explicit non-interactive approval for that
run; without it the CLI prompts per tool. `--plan` runs the bounded task graph;
each dependent task receives the text of its prerequisite tasks. `--run-log`
writes the JSON run log. Ctrl+C requests cancellation between tasks/tools.
`--continue-on-error` keeps independent tasks running after a failure, and
`--max-tasks` (1-64) bounds the plan. The CLI has no task-graph UI yet.

## Test

```powershell
cd mcp
python -m unittest -q test_nexus_mcp.py test_nexus_mcp_client.py test_nexus_mcp_external.py test_nexus_agent_orchestrator.py
```

Tests use a local stub HTTP server, a real NEXUS MCP server subprocess, and an
independent external MCP server (`mcp/external_mcp_stub.py`) for reconnect,
timeout, malformed response, 1 MB response, schemas, and denial checks. No model
is required for these 27 tests (including 8 orchestrator and 1 plan-CLI
integration test).

Real Mistral + external MCP approval-gated agent:

```powershell
python scripts/verify-real-mcp-agent.py --backend vulkan --context 2048
```

This starts a local Mistral API server and the external MCP stub. It approves
and executes the echo tool, then denies the side-effecting send tool. It
requires the local Mistral GGUF and never downloads a model.

## Unsupported protocol features

The server advertises only tools and resources. It does not implement prompts,
sampling, resource subscriptions, log-level control, or server-initiated
requests. Unknown methods return JSON-RPC `-32601` rather than a fake success.
