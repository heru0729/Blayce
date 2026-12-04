from __future__ import annotations

import json
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer

from nexus_client import NexusAPIError, NexusClient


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

    def test_error_preserves_type_and_status(self):
        with self.assertRaises(NexusAPIError) as captured:
            self.client._request("POST", "/error", {})
        self.assertEqual(captured.exception.status, 422)
        self.assertEqual(captured.exception.error_type,
                         "structured_output_error")


if __name__ == "__main__":
    unittest.main()
