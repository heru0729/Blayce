"""Dependency-free NEXUS MCP server (stdio JSON-RPC).

Implemented MCP surface:
- initialize / ping
- tools/list, tools/call
- resources/list, resources/templates/list, resources/read

Not implemented: prompts, sampling, completions, subscriptions, logging
control, or server-initiated requests. Unsupported methods return JSON-RPC
method-not-found rather than a fake success.

Transport: one UTF-8 JSON-RPC object per line on stdin/stdout. Diagnostics go
to stderr. The server only contacts the configured NEXUS API base URL.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import dataclass
from typing import Any, Callable, Mapping

SUPPORTED_PROTOCOL_VERSIONS = (
    "2025-06-18",
    "2025-03-26",
    "2024-11-05",
)
DEFAULT_BASE_URL = "http://127.0.0.1:8080"
DEFAULT_TOOLS = (
    "nexus_health",
    "nexus_models",
    "nexus_model_status",
    "nexus_stats",
)


def _json_text(value: Any) -> str:
    return json.dumps(value, ensure_ascii=False, indent=2)


def _error(request_id: Any, code: int, message: str,
           data: Any = None) -> dict[str, Any]:
    error: dict[str, Any] = {"code": code, "message": message}
    if data is not None:
        error["data"] = data
    return {"jsonrpc": "2.0", "id": request_id, "error": error}


def _result(request_id: Any, result: Any) -> dict[str, Any]:
    return {"jsonrpc": "2.0", "id": request_id, "result": result}


class MCPError(RuntimeError):
    def __init__(self, code: int, message: str, data: Any = None):
        super().__init__(message)
        self.code = code
        self.data = data


@dataclass
class ToolSpec:
    name: str
    description: str
    schema: dict[str, Any]
    handler: Callable[[Mapping[str, Any]], Any]


class NexusHTTP:
    def __init__(self, base_url: str, api_key: str | None,
                 timeout: float):
        self.base_url = base_url.rstrip("/")
        self.api_key = api_key
        self.timeout = timeout

    def request(self, method: str, path: str,
                body: Mapping[str, Any] | None = None) -> Any:
        data = None
        headers = {"Accept": "application/json"}
        if body is not None:
            data = json.dumps(body).encode("utf-8")
            headers["Content-Type"] = "application/json"
        if self.api_key:
            headers["Authorization"] = f"Bearer {self.api_key}"
        request = urllib.request.Request(
            self.base_url + path, data=data, method=method, headers=headers)
        try:
            with urllib.request.urlopen(request,
                                        timeout=self.timeout) as response:
                raw = response.read()
                return json.loads(raw.decode("utf-8")) if raw else None
        except urllib.error.HTTPError as error:
            raw = error.read().decode("utf-8", errors="replace")
            try:
                parsed = json.loads(raw)
                detail = parsed.get("error", parsed)
                message = (detail.get("message", raw)
                           if isinstance(detail, dict) else str(detail))
            except json.JSONDecodeError:
                message = raw
            raise MCPError(-32603, f"NEXUS API HTTP {error.code}: {message}",
                           {"status": error.code}) from None
        except urllib.error.URLError as error:
            raise MCPError(-32603, f"NEXUS API unavailable: {error.reason}") \
                from None


class NexusMCPServer:
    def __init__(self, http: NexusHTTP, allowed_tools: set[str]):
        self.http = http
        self.allowed_tools = allowed_tools
        self.initialized = False
        self.protocol_version = SUPPORTED_PROTOCOL_VERSIONS[0]
        self.tools: dict[str, ToolSpec] = {}
        self._register_tools()

    def _register_tools(self) -> None:
        self.tools = {
            "nexus_health": ToolSpec(
                name="nexus_health",
                description="Read NEXUS API health. Read-only.",
                schema={"type": "object", "properties": {}},
                handler=lambda args: self.http.request("GET", "/health"),
            ),
            "nexus_models": ToolSpec(
                name="nexus_models",
                description="List the model loaded by the local NEXUS server.",
                schema={"type": "object", "properties": {}},
                handler=lambda args: self.http.request("GET", "/v1/models"),
            ),
            "nexus_model_status": ToolSpec(
                name="nexus_model_status",
                description="Read loaded/loading state for one NEXUS model.",
                schema={
                    "type": "object",
                    "properties": {
                        "model_id": {"type": "string"},
                    },
                    "required": ["model_id"],
                },
                handler=lambda args: self.http.request(
                    "GET",
                    "/v1/models/"
                    + urllib.parse.quote(str(args["model_id"]), safe="")
                    + "/status"),
            ),
            "nexus_stats": ToolSpec(
                name="nexus_stats",
                description=(
                    "Read generation usage statistics (tokens and "
                    "requests per model). Read-only."
                ),
                schema={"type": "object", "properties": {}},
                handler=lambda args: self.http.request("GET", "/v1/stats"),
            ),
            "nexus_chat": ToolSpec(
                name="nexus_chat",
                description=(
                    "Send one user prompt to the loaded local NEXUS model. "
                    "Requires NEXUS_MCP_ALLOW_TOOLS to include nexus_chat. "
                    "No tool execution is performed."
                ),
                schema={
                    "type": "object",
                    "properties": {
                        "prompt": {"type": "string"},
                        "max_tokens": {
                            "type": "integer",
                            "minimum": 1,
                            "maximum": 4096,
                        },
                    },
                    "required": ["prompt"],
                },
                handler=self._chat,
            ),
        }

    def _chat(self, args: Mapping[str, Any]) -> Any:
        prompt = args.get("prompt")
        if not isinstance(prompt, str) or not prompt:
            raise MCPError(-32602, "prompt must be a non-empty string")
        max_tokens = args.get("max_tokens", 128)
        if not isinstance(max_tokens, int) or isinstance(max_tokens, bool):
            raise MCPError(-32602, "max_tokens must be an integer")
        if max_tokens < 1 or max_tokens > 4096:
            raise MCPError(-32602, "max_tokens must be 1-4096")
        return self.http.request("POST", "/v1/chat/completions", {
            "messages": [{"role": "user", "content": prompt}],
            "max_tokens": max_tokens,
        })

    def _allowed_tool_specs(self) -> list[dict[str, Any]]:
        return [{
            "name": spec.name,
            "description": spec.description,
            "inputSchema": spec.schema,
        } for name, spec in self.tools.items()
            if name in self.allowed_tools]

    def _resource_list(self) -> list[dict[str, Any]]:
        return [
            {
                "uri": "nexus://health",
                "name": "NEXUS health",
                "description": "API health and model-loaded flag.",
                "mimeType": "application/json",
            },
            {
                "uri": "nexus://models",
                "name": "NEXUS models",
                "description": "Models known to the local API server.",
                "mimeType": "application/json",
            },
        ]

    def _read_resource(self, uri: str) -> dict[str, Any]:
        if uri == "nexus://health":
            payload = self.http.request("GET", "/health")
        elif uri == "nexus://models":
            payload = self.http.request("GET", "/v1/models")
        elif uri.startswith("nexus://models/") and uri.endswith("/status"):
            model_id = uri[len("nexus://models/"):-len("/status")]
            if not model_id or "/" in model_id:
                raise MCPError(-32602, "invalid model resource URI")
            payload = self.http.request(
                "GET", f"/v1/models/{model_id}/status")
        else:
            raise MCPError(-32002, "resource not found", {"uri": uri})
        return {
            "contents": [{
                "uri": uri,
                "mimeType": "application/json",
                "text": _json_text(payload),
            }]
        }

    def _validate_arguments(self, schema: Mapping[str, Any],
                            args: Any) -> None:
        if not isinstance(args, Mapping):
            raise MCPError(-32602, "arguments must be an object")
        properties = schema.get("properties", {})
        required = schema.get("required", [])
        for name in required:
            if name not in args:
                raise MCPError(-32602, f"missing required argument: {name}")
        for name, value in args.items():
            spec = properties.get(name)
            if spec is None:
                continue
            expected = spec.get("type")
            if expected == "string" and not isinstance(value, str):
                raise MCPError(-32602, f"{name} must be a string")
            if expected == "integer" and (
                    not isinstance(value, int) or isinstance(value, bool)):
                raise MCPError(-32602, f"{name} must be an integer")

    def handle(self, message: Any) -> dict[str, Any] | None:
        if not isinstance(message, dict):
            return _error(None, -32600, "invalid request")
        request_id = message.get("id")
        method = message.get("method")
        if message.get("jsonrpc") != "2.0" or not isinstance(method, str):
            return _error(request_id, -32600, "invalid request")
        if method.startswith("notifications/"):
            return None
        if method == "initialize":
            params = message.get("params") or {}
            requested = params.get("protocolVersion")
            if requested in SUPPORTED_PROTOCOL_VERSIONS:
                self.protocol_version = requested
            else:
                self.protocol_version = SUPPORTED_PROTOCOL_VERSIONS[0]
            self.initialized = True
            return _result(request_id, {
                "protocolVersion": self.protocol_version,
                "capabilities": {
                    "tools": {"listChanged": False},
                    "resources": {
                        "subscribe": False,
                        "listChanged": False,
                    },
                },
                "serverInfo": {
                    "name": "nexus-mcp",
                    "version": "0.1.0",
                },
                "instructions": (
                    "NEXUS local tools are read-only unless nexus_chat is "
                    "explicitly allowlisted. Tool results are real NEXUS API "
                    "responses. No filesystem or arbitrary shell tools are "
                    "exposed."
                ),
            })
        if method == "ping":
            return _result(request_id, {})
        if not self.initialized:
            return _error(request_id, -32002, "server is not initialized")
        try:
            if method == "tools/list":
                return _result(request_id,
                               {"tools": self._allowed_tool_specs()})
            if method == "tools/call":
                params = message.get("params") or {}
                name = params.get("name")
                if not isinstance(name, str):
                    raise MCPError(-32602, "tool name must be a string")
                if name not in self.allowed_tools:
                    raise MCPError(
                        -32602,
                        "tool is not allowlisted",
                        {"tool": name,
                         "allowlist": sorted(self.allowed_tools)})
                spec = self.tools.get(name)
                if spec is None:
                    raise MCPError(-32602, "unknown tool", {"tool": name})
                args = params.get("arguments") or {}
                self._validate_arguments(spec.schema, args)
                try:
                    value = spec.handler(args)
                    return _result(request_id, {
                        "content": [{"type": "text",
                                     "text": _json_text(value)}],
                        "isError": False,
                    })
                except MCPError as error:
                    return _result(request_id, {
                        "content": [{"type": "text",
                                     "text": error.args[0]}],
                        "isError": True,
                    })
            if method == "resources/list":
                return _result(request_id,
                               {"resources": self._resource_list()})
            if method == "resources/templates/list":
                return _result(request_id, {
                    "resourceTemplates": [{
                        "uriTemplate": "nexus://models/{model_id}/status",
                        "name": "NEXUS model status",
                        "description": "Status for one loaded/loading model.",
                        "mimeType": "application/json",
                    }]
                })
            if method == "resources/read":
                params = message.get("params") or {}
                uri = params.get("uri")
                if not isinstance(uri, str):
                    raise MCPError(-32602, "uri must be a string")
                return _result(request_id, self._read_resource(uri))
            return _error(request_id, -32601,
                          f"method not found: {method}")
        except MCPError as error:
            return _error(request_id, error.code, str(error), error.data)
        except Exception as error:  # keep the protocol response valid
            return _error(request_id, -32603, f"internal error: {error}")


def _parse_allowlist(value: str | None) -> set[str]:
    if value is None or not value.strip():
        return set(DEFAULT_TOOLS)
    return {item.strip() for item in value.split(",") if item.strip()}


def preferences_path() -> str:
    """Same preferences.ini the server/GUI use.

    NEXUS_SHARED_PREFERENCES wins, then NEXUS_HUB_DATA_DIR, then
    %LOCALAPPDATA%\\NEXUS on Windows. Returns "" when no location is
    known (non-Windows without overrides), meaning defaults apply.
    """
    explicit = os.environ.get("NEXUS_SHARED_PREFERENCES")
    if explicit:
        return explicit
    data_dir = os.environ.get("NEXUS_HUB_DATA_DIR")
    if data_dir:
        return os.path.join(data_dir, "preferences.ini")
    local_app_data = os.environ.get("LOCALAPPDATA")
    if local_app_data:
        return os.path.join(local_app_data, "NEXUS", "preferences.ini")
    return ""


def load_mcp_preferences(path: str | None = None) -> dict[str, bool]:
    """Reads mcp_enabled / mcp_allow_chat from preferences.ini.

    Defaults match the server: enabled, chat not allowed. A missing or
    unreadable file yields the defaults; the GUI writes these keys via
    POST /v1/mcp/config.
    """
    preferences = {"enabled": True, "allow_chat": False}
    target = preferences_path() if path is None else path
    if not target:
        return preferences
    try:
        with open(target, encoding="utf-8", errors="replace") as handle:
            lines = handle.readlines()
    except OSError:
        return preferences
    for line in lines:
        stripped = line.strip()
        if not stripped or stripped[0] in "#;":
            continue
        key, separator, value = stripped.partition("=")
        if not separator:
            continue
        key = key.strip()
        enabled = value.strip().lower() in ("1", "true", "yes", "on")
        if key == "mcp_enabled":
            preferences["enabled"] = enabled
        elif key == "mcp_allow_chat":
            preferences["allow_chat"] = enabled
    return preferences


def resolve_allowlist(env_value: str | None,
                      preferences: Mapping[str, bool]) -> set[str]:
    """Tool allowlist precedence.

    An explicit NEXUS_MCP_ALLOW_TOOLS / --allow-tools wins. Otherwise
    the GUI-managed preferences apply: disabled exposes no tools, and
    allow_chat adds nexus_chat to the read-only defaults.
    """
    if env_value is not None and env_value.strip():
        return _parse_allowlist(env_value)
    if not preferences.get("enabled", True):
        return set()
    allowed = set(DEFAULT_TOOLS)
    if preferences.get("allow_chat", False):
        allowed.add("nexus_chat")
    return allowed


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="NEXUS MCP stdio server")
    parser.add_argument(
        "--base-url",
        default=os.environ.get("NEXUS_BASE_URL", DEFAULT_BASE_URL))
    parser.add_argument(
        "--api-key", default=os.environ.get("NEXUS_API_KEY"))
    parser.add_argument(
        "--timeout",
        type=float,
        default=float(os.environ.get("NEXUS_MCP_TIMEOUT", "30")))
    parser.add_argument(
        "--allow-tools",
        default=os.environ.get("NEXUS_MCP_ALLOW_TOOLS"))
    args = parser.parse_args(argv)
    http = NexusHTTP(args.base_url, args.api_key, args.timeout)
    preferences = load_mcp_preferences()
    allowed = resolve_allowlist(args.allow_tools, preferences)
    if not allowed:
        print("nexus-mcp: disabled in NEXUS settings "
              "(mcp_enabled=0); no tools are exposed",
              file=sys.stderr, flush=True)
    server = NexusMCPServer(http, allowed)
    print("nexus-mcp: stdio ready", file=sys.stderr, flush=True)
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            message = json.loads(line)
        except json.JSONDecodeError as error:
            response = _error(None, -32700, f"parse error: {error}")
        else:
            response = server.handle(message)
        if response is not None:
            sys.stdout.write(json.dumps(response, ensure_ascii=False) + "\n")
            sys.stdout.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
