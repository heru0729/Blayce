#!/usr/bin/env python3
"""Small external MCP stdio server used only by Phase 4 integration tests.

This is intentionally not the NEXUS MCP server. It has its own tools,
resources, schemas, error paths, and lifecycle so the NEXUS MCP client is
tested against an independent peer.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import time
from pathlib import Path
from typing import Any

PROTOCOL = "2025-06-18"


def send(message: dict[str, Any]) -> None:
    sys.stdout.write(json.dumps(message, ensure_ascii=False) + "\n")
    sys.stdout.flush()


def result(request_id: Any, value: Any) -> None:
    send({"jsonrpc": "2.0", "id": request_id, "result": value})


def error(request_id: Any, code: int, message: str,
          data: Any = None) -> None:
    payload: dict[str, Any] = {"code": code, "message": message}
    if data is not None:
        payload["data"] = data
    send({"jsonrpc": "2.0", "id": request_id, "error": payload})


TOOLS = [
    {
        "name": "echo",
        "description": "Echo the supplied text. Read-only.",
        "inputSchema": {
            "type": "object",
            "properties": {"text": {"type": "string"}},
            "required": ["text"],
        },
    },
    {
        "name": "slow",
        "description": "Sleep for a requested number of milliseconds.",
        "inputSchema": {
            "type": "object",
            "properties": {"delay_ms": {"type": "integer"}},
            "required": ["delay_ms"],
        },
    },
    {
        "name": "large",
        "description": "Return a large text response.",
        "inputSchema": {
            "type": "object",
            "properties": {"bytes": {"type": "integer"}},
            "required": ["bytes"],
        },
    },
    {
        "name": "fail",
        "description": "Always return a tool error.",
        "inputSchema": {"type": "object", "properties": {}},
    },
    {
        "name": "send",
        "description": "Send a message. Side effect; callers must approve.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "recipient": {"type": "string"},
                "body": {"type": "string"},
            },
            "required": ["recipient", "body"],
        },
    },
]


def validate(name: str, arguments: Any) -> dict[str, Any]:
    if not isinstance(arguments, dict):
        raise ValueError("arguments must be an object")
    spec = next((tool for tool in TOOLS if tool["name"] == name), None)
    if spec is None:
        raise ValueError(f"unknown tool: {name}")
    schema = spec["inputSchema"]
    for key in schema.get("required", []):
        if key not in arguments:
            raise ValueError(f"missing required argument: {key}")
    for key, value in arguments.items():
        expected = schema.get("properties", {}).get(key, {}).get("type")
        if expected == "string" and not isinstance(value, str):
            raise ValueError(f"{key} must be a string")
        if expected == "integer" and (
                not isinstance(value, int) or isinstance(value, bool)):
            raise ValueError(f"{key} must be an integer")
    return arguments


def call_tool(request_id: Any, name: str, arguments: Any) -> None:
    try:
        args = validate(name, arguments)
    except ValueError as exc:
        error(request_id, -32602, str(exc))
        return
    if name == "echo":
        result(request_id, {"content": [{"type": "text",
                                         "text": args["text"]}]})
    elif name == "slow":
        time.sleep(max(0, args["delay_ms"]) / 1000.0)
        result(request_id, {"content": [{"type": "text",
                                         "text": f"slept {args['delay_ms']}"}]})
    elif name == "large":
        count = max(0, min(args["bytes"], 2_000_000))
        result(request_id, {"content": [{"type": "text",
                                         "text": "x" * count}]})
    elif name == "fail":
        result(request_id, {"content": [{"type": "text",
                                         "text": "external tool failure"}],
                            "isError": True})
    elif name == "send":
        result(request_id, {"content": [
            {"type": "text",
             "text": f"sent to {args['recipient']}: {args['body']}"}]})


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--fail-first-spawn-marker", default="")
    parser.add_argument("--exit-after-init", action="store_true")
    parser.add_argument("--malformed-tools", action="store_true")
    parser.add_argument("--only-tools", default="",
                        help="comma-separated tool names to expose")
    args = parser.parse_args()
    allowed = {name for name in args.only_tools.split(",") if name}
    visible_tools = [tool for tool in TOOLS
                     if not allowed or tool["name"] in allowed]

    if args.fail_first_spawn_marker:
        marker = Path(args.fail_first_spawn_marker)
        if not marker.exists():
            marker.parent.mkdir(parents=True, exist_ok=True)
            marker.write_text("failed once", encoding="utf-8")
            return 0

    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            message = json.loads(line)
        except json.JSONDecodeError:
            continue
        if not isinstance(message, dict):
            continue
        method = message.get("method")
        request_id = message.get("id")
        if method == "initialize":
            result(request_id, {
                "protocolVersion": PROTOCOL,
                "capabilities": {"tools": {}, "resources": {}},
                "serverInfo": {"name": "external-test-mcp", "version": "1.0"},
            })
            if args.exit_after_init:
                return 0
        elif method == "notifications/initialized":
            continue
        elif method == "ping":
            result(request_id, {})
        elif method == "tools/list":
            if args.malformed_tools:
                sys.stdout.write("this is not json\n")
                sys.stdout.flush()
            else:
                result(request_id, {"tools": visible_tools})
        elif method == "tools/call":
            params = message.get("params") or {}
            call_tool(request_id, params.get("name"), params.get("arguments"))
        elif method == "resources/list":
            result(request_id, {"resources": [
                {"uri": "external://readme", "name": "External readme",
                 "mimeType": "text/plain"},
            ]})
        elif method == "resources/templates/list":
            result(request_id, {"resourceTemplates": [
                {"uriTemplate": "external://items/{id}",
                 "name": "External item", "mimeType": "text/plain"},
            ]})
        elif method == "resources/read":
            uri = str((message.get("params") or {}).get("uri", ""))
            if uri == "external://readme":
                text = "independent external MCP resource"
            elif uri.startswith("external://items/"):
                text = f"external item {uri.rsplit('/', 1)[-1]}"
            else:
                error(request_id, -32002, "resource not found", {"uri": uri})
                continue
            result(request_id, {"contents": [
                {"uri": uri, "mimeType": "text/plain", "text": text},
            ]})
        else:
            error(request_id, -32601, "method not found")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
