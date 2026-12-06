from __future__ import annotations

import json
import subprocess
import sys
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

from nexus_mcp_client import (
    AgentApprovalRequest,
    MCPClientError,
    MCPStdioClient,
    NexusMCPAgent,
    main,
)
from nexus_client import NexusClient, ToolApprovalError


class StubAPI(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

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
                        "role": "assistant",
                        "content": None,
                        "tool_calls": [{
                            "id": "call-health",
                            "type": "function",
                            "function": {
                                "name": "mcp_local_nexus_health",
                                "arguments": "{}",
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
                "message": {
                    "role": "assistant",
                    "content": "final answer from real MCP tool result",
                },
                "finish_reason": "stop",
            }],
            "usage": {"prompt_tokens": 6, "completion_tokens": 5},
        })


class MCPClientTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.http = HTTPServer(("127.0.0.1", 0), StubAPI)
        cls.thread = threading.Thread(target=cls.http.serve_forever,
                                      daemon=True)
        cls.thread.start()
        cls.base_url = f"http://127.0.0.1:{cls.http.server_port}"
        cls.script = Path(__file__).with_name("nexus_mcp.py")
        cls.client = MCPStdioClient(
            [sys.executable, str(cls.script),
             "--base-url", cls.base_url],
            request_timeout=5)
        cls.client.start()

    @classmethod
    def tearDownClass(cls):
        cls.client.close()
        cls.http.shutdown()
        cls.http.server_close()

    def test_handshake_tools_and_resources(self):
        self.assertTrue(self.client.protocol_version)
        tools = self.client.list_tools()
        self.assertIn("nexus_health", {tool.name for tool in tools})
        result = self.client.call_tool("nexus_health", {})
        self.assertIn('"status": "ok"', result.text)
        resources = self.client.list_resources()
        self.assertIn("nexus://health",
                      {item["uri"] for item in resources})
        read = self.client.read_resource("nexus://health")
        self.assertIn("contents", read)
        with self.assertRaises(MCPClientError):
            self.client.request("prompts/list")

    def test_agent_single_loop_executes_real_mcp_tool(self):
        api = NexusClient(self.base_url, timeout=5)
        approvals: list[AgentApprovalRequest] = []

        def approve(request: AgentApprovalRequest) -> bool:
            approvals.append(request)
            return True

        agent = NexusMCPAgent(
            api, {"local": self.client}, approve,
            max_rounds=3, tool_timeout=5)
        result = agent.run(
            [{"role": "user", "content": "health?"}], max_tokens=16)
        self.assertEqual(result.chat.content,
                         "final answer from real MCP tool result")
        self.assertEqual(len(approvals), 1)
        self.assertEqual(approvals[0].server, "local")
        self.assertEqual(approvals[0].remote_name, "nexus_health")
        self.assertEqual(len(result.executions), 1)
        self.assertEqual(result.executions[0].call.name,
                         "mcp_local_nexus_health")
        self.assertTrue(any(message["role"] == "tool"
                            for message in result.messages))

    def test_agent_denies_without_approval(self):
        api = NexusClient(self.base_url, timeout=5)
        agent = NexusMCPAgent(
            api, {"local": self.client}, approve=None,
            max_rounds=2, tool_timeout=5)
        with self.assertRaises(ToolApprovalError):
            agent.run([{"role": "user", "content": "health?"}],
                      max_tokens=16)

    def test_plan_cli_runs_orchestrator_with_shared_results(self):
        import contextlib
        import io
        import tempfile

        plan = {
            "tasks": [
                {"id": "first", "prompt": "check health"},
                {"id": "second", "prompt": "summarize",
                 "depends_on": ["first"]},
            ]
        }
        with tempfile.TemporaryDirectory() as directory:
            plan_path = Path(directory) / "plan.json"
            log_path = Path(directory) / "run.json"
            plan_path.write_text(json.dumps(plan), encoding="utf-8")
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                code = main([
                    "--api-url", self.base_url,
                    "--mcp-base-url", self.base_url,
                    "--plan", str(plan_path),
                    "--allow-remote-tools",
                    "--run-log", str(log_path),
                ])
            self.assertEqual(code, 0)
            run = json.loads(log_path.read_text(encoding="utf-8"))
            self.assertEqual([t["id"] for t in run["tasks"]],
                             ["first", "second"])
            self.assertTrue(all(t["status"] == "ok" for t in run["tasks"]))
            self.assertEqual(run["tasks"][1]["text"],
                             "final answer from real MCP tool result")


if __name__ == "__main__":
    unittest.main()
