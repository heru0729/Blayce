from __future__ import annotations

import json
import threading
import time
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer

from nexus_client import (
    ChatResult,
    NexusAPIError,
    NexusClient,
    ToolApprovalError,
    ToolCall,
    ToolLoopLimitError,
    ToolTimeoutError,
    assistant_tool_message,
    tool_result_message,
)


class StubHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, format, *args):
        pass

    def _send(self, status, payload, content_type="application/json"):
        data = payload.encode("utf-8") if isinstance(payload, str) else payload
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path == "/health":
            self._send(200, json.dumps({"status": "ok"}))
        elif self.path == "/v1/models":
            self._send(200, json.dumps({"object": "list", "data": []}))
        elif self.path.startswith("/v1/models/") and self.path.endswith(
                "/status"):
            self._send(200, json.dumps({"loaded": True}))
        elif self.path.startswith("/v1/sessions/"):
            self._send(200, json.dumps({"id": self.path.rsplit("/", 1)[-1]}))
        else:
            self._send(404, json.dumps({"error": {"message": "not found"}}))

    def do_DELETE(self):
        self._send(200, json.dumps({"deleted": True}))

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        body = json.loads(self.rfile.read(length) or b"{}")
        if self.path == "/v1/chat/completions":
            if body.get("stream"):
                self.send_response(200)
                self.send_header("Content-Type", "text/event-stream")
                self.send_header("Connection", "close")
                self.end_headers()
                events = [
                    {"choices": [{"delta": {"content": "hel"}}]},
                    {"choices": [{"delta": {"content": "lo"}}]},
                ]
                for event in events:
                    self.wfile.write(
                        ("data: " + json.dumps(event) + "\n\n").encode())
                self.wfile.write(b"data: [DONE]\n\n")
                self.wfile.flush()
                return
            has_tool_result = any(
                message.get("role") == "tool"
                for message in body.get("messages", []))
            if body.get("tools") and not has_tool_result:
                self._send(200, json.dumps({
                    "model": "test.gguf",
                    "choices": [{
                        "message": {
                            "role": "assistant",
                            "content": None,
                            "tool_calls": [{
                                "id": "call-1",
                                "type": "function",
                                "function": {
                                    "name": "clock",
                                    "arguments": "{\"zone\":\"UTC\"}",
                                },
                            }],
                        },
                        "finish_reason": "tool_calls",
                    }],
                    "usage": {"prompt_tokens": 3, "completion_tokens": 4},
                }))
                return
            self._send(200, json.dumps({
                "model": "test.gguf",
                "choices": [{
                    "message": {"role": "assistant", "content": "hello"},
                    "finish_reason": "stop",
                }],
                "usage": {"prompt_tokens": 2, "completion_tokens": 1},
            }))
        elif self.path == "/v1/embeddings":
            self._send(200, json.dumps({
                "object": "list",
                "data": [{"embedding": [0.1, 0.2]}],
            }))
        elif self.path == "/v1/models/load":
            self._send(202, json.dumps({"state": "loading"}))
        elif self.path == "/v1/models/unload":
            self._send(200, json.dumps({"loaded": False}))
        elif self.path == "/v1/models/load/cancel":
            self._send(202, json.dumps({"state": "cancelling"}))
        elif self.path == "/v1/sessions":
            self._send(200, json.dumps({"id": "sess-1"}))
        elif self.path.endswith("/messages"):
            self._send(200, json.dumps({"id": "sess-1", "message_count": 1}))
        elif self.path.endswith("/completions"):
            self._send(200, json.dumps({"session_id": "sess-1"}))
        elif self.path == "/error":
            self._send(422, json.dumps({
                "error": {
                    "message": "bad schema",
                    "type": "structured_output_error",
                }
            }))
        else:
            self._send(404, json.dumps({"error": {"message": "not found"}}))


class AlwaysToolClient(NexusClient):
    def chat(self, messages, model=None, tools=None, **options):
        message = {
            "role": "assistant",
            "content": None,
            "tool_calls": [{
                "id": "call-loop",
                "type": "function",
                "function": {"name": "clock", "arguments": "{}"},
            }],
        }
        return ChatResult(
            content="",
            finish_reason="tool_calls",
            model="stub.gguf",
            prompt_tokens=1,
            completion_tokens=1,
            raw={},
            message=message,
            tool_calls=(ToolCall("call-loop", "clock", {}),),
        )


class NexusClientTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = HTTPServer(("127.0.0.1", 0), StubHandler)
        cls.thread = threading.Thread(target=cls.server.serve_forever,
                                      daemon=True)
        cls.thread.start()
        cls.client = NexusClient(
            f"http://127.0.0.1:{cls.server.server_port}",
            api_key="secret", timeout=5)

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()

    def test_health_and_models(self):
        self.assertEqual(self.client.health()["status"], "ok")
        self.assertEqual(self.client.models()["object"], "list")
        self.assertTrue(self.client.model_status("test.gguf")["loaded"])
        self.assertEqual(self.client.load_model("test.gguf")["state"],
                         "loading")
        self.assertEqual(self.client.cancel_model_load()["state"],
                         "cancelling")
        self.assertFalse(self.client.unload_model()["loaded"])

    def test_chat_and_stream(self):
        result = self.client.chat(
            [{"role": "user", "content": "hi"}], max_tokens=4)
        self.assertEqual(result.content, "hello")
        self.assertEqual(result.prompt_tokens, 2)
        self.assertEqual("".join(self.client.chat_stream(
            [{"role": "user", "content": "hi"}])), "hello")

    def test_embeddings_and_sessions(self):
        self.assertEqual(
            self.client.embeddings("hello")["data"][0]["embedding"],
            [0.1, 0.2])
        session = self.client.create_session()
        self.assertEqual(session["id"], "sess-1")
        self.assertEqual(
            self.client.add_message("sess-1", "user", "hi")["id"],
            "sess-1")
        self.assertEqual(
            self.client.session_chat("sess-1", "hi")["session_id"],
            "sess-1")
        self.assertTrue(self.client.delete_session("sess-1")["deleted"])

    def test_tool_calls_and_approved_loop(self):
        tools = [{
            "type": "function",
            "function": {
                "name": "clock",
                "description": "Read the clock",
                "parameters": {
                    "type": "object",
                    "properties": {"zone": {"type": "string"}},
                },
            },
        }]
        result = self.client.chat(
            [{"role": "user", "content": "time?"}], tools=tools)
        self.assertEqual(result.finish_reason, "tool_calls")
        self.assertEqual(result.content, "")
        self.assertEqual(len(result.tool_calls), 1)
        call = result.tool_calls[0]
        self.assertEqual(call.id, "call-1")
        self.assertEqual(call.name, "clock")
        self.assertEqual(call.arguments["zone"], "UTC")

        assistant = assistant_tool_message(result)
        self.assertIsNone(assistant["content"])
        self.assertEqual(assistant["tool_calls"][0]["id"], "call-1")
        tool_message = tool_result_message(call, {"clock": "12:00"})
        self.assertEqual(tool_message["role"], "tool")
        self.assertEqual(tool_message["tool_call_id"], "call-1")
        self.assertEqual(json.loads(tool_message["content"])["clock"],
                         "12:00")

        loop = self.client.run_tool_loop(
            [{"role": "user", "content": "time?"}],
            tools,
            executor=lambda value: {"clock": "12:00"},
            approve=lambda value: True,
        )
        self.assertEqual(loop.chat.content, "hello")
        self.assertEqual(loop.executions[0].call.name, "clock")
        self.assertTrue(any(message["role"] == "tool"
                            for message in loop.messages))

    def test_tool_loop_requires_approval_and_timeout(self):
        tools = [{"type": "function", "function": {"name": "clock"}}]
        with self.assertRaises(ToolApprovalError):
            self.client.run_tool_loop(
                [{"role": "user", "content": "time?"}],
                tools,
                executor=lambda value: "should not run",
                approve=lambda value: False,
            )
        with self.assertRaises(ToolTimeoutError):
            self.client.run_tool_loop(
                [{"role": "user", "content": "time?"}],
                tools,
                executor=lambda value: time.sleep(0.5),
                approve=lambda value: True,
                tool_timeout=0.01,
            )

    def test_tool_loop_limit(self):
        tools = [{"type": "function", "function": {"name": "clock"}}]
        client = AlwaysToolClient(timeout=1)
        with self.assertRaises(ToolLoopLimitError):
            client.run_tool_loop(
                [{"role": "user", "content": "time?"}],
                tools,
                executor=lambda value: "never",
                approve=lambda value: True,
                max_rounds=2,
            )

    def test_error_preserves_type_and_status(self):
        with self.assertRaises(NexusAPIError) as captured:
            self.client._request("POST", "/error", {})
        self.assertEqual(captured.exception.status, 422)
        self.assertEqual(captured.exception.error_type,
                         "structured_output_error")


if __name__ == "__main__":
    unittest.main()
