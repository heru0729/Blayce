from __future__ import annotations

import json
import os
import subprocess
import sys
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from typing import Any, Mapping

from nexus_mcp import (
    DEFAULT_TOOLS,
    NexusHTTP,
    NexusMCPServer,
    SUPPORTED_PROTOCOL_VERSIONS,
    _parse_allowlist,
    load_mcp_preferences,
    resolve_allowlist,
)


class FakeHTTP:
    def __init__(self):
        self.calls: list[tuple[str, str, Mapping[str, Any] | None]] = []

    def request(self, method: str, path: str,
                body: Mapping[str, Any] | None = None) -> Any:
        self.calls.append((method, path, body))
        if path == "/health":
            return {"status": "ok", "model_loaded": True}
        if path == "/v1/models":
            return {"object": "list", "data": [{"id": "test.gguf"}]}
        if path.endswith("/status"):
            return {"id": "test.gguf", "loaded": True, "state": "loaded"}
        if path == "/v1/chat/completions":
            return {"choices": [{"message": {"content": "local answer"}}]}
        return {}


class MCPServerTest(unittest.TestCase):
    def setUp(self):
        self.http = FakeHTTP()
        self.server = NexusMCPServer(self.http, set(DEFAULT_TOOLS))

    def initialize(self):
        response = self.server.handle({
            "jsonrpc": "2.0", "id": 1, "method": "initialize",
            "params": {"protocolVersion": "2025-03-26"},
        })
        self.assertEqual(response["result"]["protocolVersion"],
                         "2025-03-26")
        return response

    def test_initialize_and_tools(self):
        initialized = self.initialize()
        self.assertEqual(initialized["result"]["serverInfo"]["name"],
                         "nexus-mcp")
        self.assertIn("tools", initialized["result"]["capabilities"])
        tools = self.server.handle({
            "jsonrpc": "2.0", "id": 2, "method": "tools/list",
        })["result"]["tools"]
        names = {tool["name"] for tool in tools}
        self.assertEqual(names, set(DEFAULT_TOOLS))
        self.assertNotIn("nexus_chat", names)

    def test_tool_call_and_permission(self):
        self.initialize()
        result = self.server.handle({
            "jsonrpc": "2.0", "id": 3, "method": "tools/call",
            "params": {"name": "nexus_health", "arguments": {}},
        })
        self.assertFalse(result["result"]["isError"])
        payload = json.loads(result["result"]["content"][0]["text"])
        self.assertEqual(payload["status"], "ok")

        denied = self.server.handle({
            "jsonrpc": "2.0", "id": 4, "method": "tools/call",
            "params": {"name": "nexus_chat",
                       "arguments": {"prompt": "hello"}},
        })
        self.assertEqual(denied["error"]["code"], -32602)
        self.assertIn("not allowlisted", denied["error"]["message"])

        allowed = NexusMCPServer(FakeHTTP(), set(DEFAULT_TOOLS) |
                                 {"nexus_chat"})
        allowed.handle({
            "jsonrpc": "2.0", "id": 5, "method": "initialize",
            "params": {"protocolVersion": SUPPORTED_PROTOCOL_VERSIONS[0]},
        })
        result = allowed.handle({
            "jsonrpc": "2.0", "id": 6, "method": "tools/call",
            "params": {"name": "nexus_chat",
                       "arguments": {"prompt": "hello", "max_tokens": 8}},
        })
        self.assertFalse(result["result"]["isError"])
        self.assertIn("local answer", result["result"]["content"][0]["text"])

    def test_resources(self):
        self.initialize()
        resources = self.server.handle({
            "jsonrpc": "2.0", "id": 7, "method": "resources/list",
        })["result"]["resources"]
        self.assertEqual({item["uri"] for item in resources},
                         {"nexus://health", "nexus://models"})
        templates = self.server.handle({
            "jsonrpc": "2.0", "id": 8,
            "method": "resources/templates/list",
        })["result"]["resourceTemplates"]
        self.assertIn("nexus://models/{model_id}/status",
                      templates[0]["uriTemplate"])
        read = self.server.handle({
            "jsonrpc": "2.0", "id": 9, "method": "resources/read",
            "params": {"uri": "nexus://models/test.gguf/status"},
        })
        payload = json.loads(read["result"]["contents"][0]["text"])
        self.assertEqual(payload["state"], "loaded")

    def test_protocol_errors_and_notifications(self):
        self.assertIsNone(self.server.handle({
            "jsonrpc": "2.0", "method": "notifications/initialized",
        }))
        missing = self.server.handle({
            "jsonrpc": "2.0", "id": 10, "method": "tools/list",
        })
        self.assertEqual(missing["error"]["code"], -32002)
        self.initialize()
        unknown = self.server.handle({
            "jsonrpc": "2.0", "id": 11, "method": "prompts/list",
        })
        self.assertEqual(unknown["error"]["code"], -32601)
        invalid = self.server.handle({"jsonrpc": "2.0", "id": 12})
        self.assertEqual(invalid["error"]["code"], -32600)

    def test_allowlist_parsing(self):
        self.assertEqual(_parse_allowlist(None), set(DEFAULT_TOOLS))
        self.assertEqual(_parse_allowlist("nexus_health,nexus_chat"),
                         {"nexus_health", "nexus_chat"})

    def test_preferences_from_ini(self):
        import tempfile
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "preferences.ini"
            path.write_text(
                "response_language=ja\n"
                "mcp_enabled=0\n"
                "mcp_allow_chat=1\n",
                encoding="utf-8")
            preferences = load_mcp_preferences(str(path))
            self.assertEqual(preferences,
                             {"enabled": False, "allow_chat": True})
            # Disabled in settings: no tools without an explicit override.
            self.assertEqual(resolve_allowlist(None, preferences), set())
            self.assertEqual(
                resolve_allowlist("nexus_health", preferences),
                {"nexus_health"})
            path.write_text("mcp_allow_chat=1\n", encoding="utf-8")
            preferences = load_mcp_preferences(str(path))
            self.assertEqual(preferences,
                             {"enabled": True, "allow_chat": True})
            self.assertEqual(resolve_allowlist(None, preferences),
                             set(DEFAULT_TOOLS) | {"nexus_chat"})
        missing = load_mcp_preferences("/nonexistent/preferences.ini")
        self.assertEqual(missing, {"enabled": True, "allow_chat": False})
        self.assertEqual(resolve_allowlist(None, missing),
                         set(DEFAULT_TOOLS))


class _StubHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass

    def do_GET(self):
        if self.path == "/health":
            body = {"status": "ok"}
        elif self.path == "/v1/models":
            body = {"object": "list", "data": []}
        else:
            body = {"state": "loaded"}
        data = json.dumps(body).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        self.rfile.read(length)
        data = json.dumps({"content": "stub"}).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


class MCPStdioTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.http = HTTPServer(("127.0.0.1", 0), _StubHandler)
        cls.thread = threading.Thread(target=cls.http.serve_forever,
                                      daemon=True)
        cls.thread.start()

    @classmethod
    def tearDownClass(cls):
        cls.http.shutdown()
        cls.http.server_close()

    def test_stdio_round_trip(self):
        script = Path(__file__).with_name("nexus_mcp.py")
        process = subprocess.Popen(
            [sys.executable, str(script),
             "--base-url", f"http://127.0.0.1:{self.http.server_port}"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            env={**os.environ, "PYTHONIOENCODING": "utf-8"},
        )
        try:
            def send(message):
                assert process.stdin is not None
                process.stdin.write(json.dumps(message) + "\n")
                process.stdin.flush()
                assert process.stdout is not None
                return json.loads(process.stdout.readline())

            response = send({
                "jsonrpc": "2.0", "id": 1, "method": "initialize",
                "params": {"protocolVersion": "2025-06-18"},
            })
            self.assertEqual(response["result"]["protocolVersion"],
                             "2025-06-18")
            response = send({
                "jsonrpc": "2.0", "id": 2, "method": "tools/call",
                "params": {"name": "nexus_health", "arguments": {}},
            })
            self.assertFalse(response["result"]["isError"])
        finally:
            process.terminate()
            process.wait(timeout=5)
            for stream in (process.stdin, process.stdout, process.stderr):
                if stream is not None:
                    stream.close()


if __name__ == "__main__":
    unittest.main()
