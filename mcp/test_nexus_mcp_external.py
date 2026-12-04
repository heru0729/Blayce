from __future__ import annotations

import json
import sys
import tempfile
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sdk" / "python"))

from nexus_mcp_client import (  # noqa: E402
    AgentApprovalRequest,
    MCPClientError,
    MCPClientTimeout,
    MCPStdioClient,
    MCPToolError,
    NexusMCPAgent,
)
from nexus_client import NexusClient, ToolApprovalError  # noqa: E402


class StubAPI(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    tool_name = "mcp_ext_echo"
    tool_arguments = {"text": "approved"}
    final_text = "final external answer"

    def log_message(self, format, *args):
        pass

    def _send(self, status: int, payload: object) -> None:
        data = json.dumps(payload).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path == "/health":
            self._send(200, {"status": "ok"})
        elif self.path == "/v1/models":
            self._send(200, {"object": "list", "data": []})
        else:
            self._send(404, {"error": {"message": "not found"}})

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        body = json.loads(self.rfile.read(length) or b"{}")
        if self.path != "/v1/chat/completions":
            self._send(404, {"error": {"message": "not found"}})
            return
        has_tool_result = any(
            message.get("role") == "tool"
            for message in body.get("messages", []))
        if body.get("tools") and not has_tool_result:
            self._send(200, {
                "model": "stub",
                "choices": [{
                    "message": {
                        "role": "assistant", "content": None,
                        "tool_calls": [{
                            "id": "call-external",
                            "type": "function",
                            "function": {
                                "name": self.tool_name,
                                "arguments": json.dumps(self.tool_arguments),
                            },
                        }],
                    },
                    "finish_reason": "tool_calls",
                }],
                "usage": {"prompt_tokens": 4, "completion_tokens": 2},
            })
            return
        self._send(200, {
            "model": "stub",
            "choices": [{
                "message": {"role": "assistant", "content": self.final_text},
                "finish_reason": "stop",
            }],
            "usage": {"prompt_tokens": 6, "completion_tokens": 5},
        })


def client_for(extra: list[str] | None = None,
               timeout: float = 5) -> MCPStdioClient:
    script = Path(__file__).with_name("external_mcp_stub.py")
    return MCPStdioClient(
        [sys.executable, str(script)] + list(extra or []),
        request_timeout=timeout)


class ExternalMCPClientTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.http = HTTPServer(("127.0.0.1", 0), StubAPI)
        cls.thread = threading.Thread(target=cls.http.serve_forever,
                                      daemon=True)
        cls.thread.start()
        cls.api_url = f"http://127.0.0.1:{cls.http.server_port}"
        cls.client = client_for()
        cls.client.start()

    @classmethod
    def tearDownClass(cls):
        cls.client.close()
        cls.http.shutdown()
        cls.http.server_close()

    def setUp(self):
        StubAPI.tool_name = "mcp_ext_echo"
        StubAPI.tool_arguments = {"text": "approved"}
        StubAPI.final_text = "final external answer"

    def test_tools_resources_errors(self):
        self.assertEqual(self.client.protocol_version, "2025-06-18")
        self.assertEqual(
            self.client.server_info.get("name"), "external-test-mcp")
        tools = self.client.list_tools()
        self.assertEqual({tool.name for tool in tools},
                         {"echo", "slow", "large", "fail", "send"})
        self.assertEqual(self.client.call_tool("echo", {"text": "hello"}).text,
                         "hello")
        resources = self.client.list_resources()
        self.assertEqual(resources[0]["uri"], "external://readme")
        templates = self.client.list_resource_templates()
        self.assertEqual(templates[0]["uriTemplate"],
                         "external://items/{id}")
        read = self.client.read_resource("external://readme")
        self.assertIn("independent external MCP resource",
                      read["contents"][0]["text"])
        item = self.client.read_resource("external://items/42")
        self.assertIn("external item 42", item["contents"][0]["text"])

        with self.assertRaises(MCPClientError):
            self.client.call_tool("echo", {})
        with self.assertRaises(MCPClientError):
            self.client.call_tool("echo", {"text": 4})
        with self.assertRaises(MCPToolError):
            self.client.call_tool("fail", {})
        with self.assertRaises(MCPClientError):
            self.client.call_tool("does_not_exist", {})

    def test_large_response(self):
        size = 1_000_000
        result = self.client.call_tool("large", {"bytes": size})
        self.assertEqual(len(result.text), size)

    def test_timeout_then_recovery(self):
        with self.assertRaises(MCPClientTimeout):
            self.client.call_tool("slow", {"delay_ms": 1000}, timeout=0.1)
        self.assertEqual(self.client.call_tool("echo", {"text": "after"}).text,
                         "after")

    def test_reconnect(self):
        self.client.close()
        self.client.start()
        self.assertIn("echo", {tool.name for tool in self.client.list_tools()})
        self.assertEqual(self.client.call_tool("echo", {"text": "again"}).text,
                         "again")

    def test_disconnect_detection(self):
        broken = client_for(["--exit-after-init"])
        broken.start()
        with self.assertRaises(MCPClientError):
            broken.list_tools()
        broken.close()

    def test_retry_after_first_spawn_failure(self):
        marker = Path(tempfile.gettempdir()) / \
            f"nexus-mcp-retry-{id(self)}.flag"
        marker.unlink(missing_ok=True)
        retrying = client_for(["--fail-first-spawn-marker", str(marker)])
        retrying.start(retries=1)
        self.assertEqual(retrying.call_tool("echo", {"text": "retry"}).text,
                         "retry")
        retrying.close()
        marker.unlink(missing_ok=True)

    def test_malformed_response_times_out(self):
        broken = client_for(["--malformed-tools"], timeout=0.3)
        broken.start()
        with self.assertRaises(MCPClientTimeout):
            broken.list_tools()
        broken.close()

    def test_agent_executes_external_tool_after_approval(self):
        api = NexusClient(self.api_url, timeout=5)
        approvals: list[AgentApprovalRequest] = []
        agent = NexusMCPAgent(
            api, {"ext": self.client},
            lambda request: approvals.append(request) or True,
            max_rounds=2, tool_timeout=5)
        result = agent.run([{"role": "user", "content": "echo it"}])
        self.assertEqual(result.chat.content, "final external answer")
        self.assertEqual(len(approvals), 1)
        self.assertEqual(approvals[0].server, "ext")
        self.assertEqual(approvals[0].remote_name, "echo")
        self.assertEqual(result.executions[0].result, "approved")

    def test_agent_denies_external_side_effect(self):
        StubAPI.tool_name = "mcp_ext_send"
        StubAPI.tool_arguments = {"recipient": "alice", "body": "hello"}
        StubAPI.final_text = "should not be reached"
        api = NexusClient(self.api_url, timeout=5)
        agent = NexusMCPAgent(
            api, {"ext": self.client}, lambda request: False,
            max_rounds=2, tool_timeout=5)
        with self.assertRaises(ToolApprovalError):
            agent.run([{"role": "user", "content": "send it"}])


if __name__ == "__main__":
    unittest.main()
