#!/usr/bin/env python3
"""Verify generation admission control with a real local server.

Scenario:
  1. one slow Mistral generation holds the single admitted slot
  2. /health still returns 200 during generation
  3. a second generation gets 503 server_busy + Retry-After
  4. after the first finishes, a new generation succeeds

No model is downloaded. The model path is a local file.
"""

from __future__ import annotations

import json
import os
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
SERVER = REPO / "build-phase4-final" / "server" / "nexus-server.exe"
MODEL = REPO / ".cache" / "models" / "mistral7b" / \
    "Mistral-7B-Instruct-v0.3-Q4_K_M.gguf"
PORT = 8186
KEY = "admission-test"


def request(path: str, body: dict | None = None,
            timeout: float = 60) -> tuple[int, dict | None, dict]:
    data = json.dumps(body).encode() if body is not None else None
    headers = {"Authorization": f"Bearer {KEY}",
               "Accept": "application/json"}
    if body is not None:
        headers["Content-Type"] = "application/json"
    req = urllib.request.Request(
        f"http://127.0.0.1:{PORT}{path}", data=data,
        headers=headers, method="POST" if body is not None else "GET")
    try:
        with urllib.request.urlopen(req, timeout=timeout) as response:
            return response.status, json.loads(response.read() or b"{}"), \
                dict(response.headers)
    except urllib.error.HTTPError as error:
        raw = error.read()
        try:
            payload = json.loads(raw or b"{}")
        except json.JSONDecodeError:
            payload = {"raw": raw.decode("utf-8", errors="replace")}
        return error.code, payload, dict(error.headers)


def wait_health() -> None:
    deadline = time.monotonic() + 120
    while time.monotonic() < deadline:
        try:
            status, _, _ = request("/health", timeout=2)
            if status == 200:
                return
        except OSError:
            pass
        time.sleep(0.2)
    raise RuntimeError("server did not become healthy")


def main() -> int:
    if not SERVER.exists() or not MODEL.exists():
        print("missing server or model", file=sys.stderr)
        return 2
    log = Path(os.environ.get("TEMP", ".")) / "nexus-admission-8186.log"
    handle = log.open("wb")
    server = subprocess.Popen(
        [str(SERVER), "--model", str(MODEL), "--host", "127.0.0.1",
         "--port", str(PORT), "--api-key", KEY, "--context", "2048",
         "--backend", "vulkan", "--threads", "8", "--rate-limit", "0",
         "--max-generation-inflight", "1", "--generation-queue", "0",
         "--generation-queue-timeout-ms", "0"],
        cwd=str(REPO), stdout=handle, stderr=subprocess.STDOUT)
    result: dict = {}
    try:
        wait_health()
        first: dict = {}

        def run_first() -> None:
            started = time.perf_counter()
            status, payload, headers = request(
                "/v1/chat/completions",
                {"messages": [{"role": "user", "content": "Write a detailed "
                               "paragraph about the sea."}],
                 "max_tokens": 64, "temperature": 0},
                timeout=120)
            first.update({"status": status, "payload": payload,
                          "headers": headers,
                          "elapsed_ms": (time.perf_counter() - started) * 1000})

        worker = threading.Thread(target=run_first, daemon=True)
        worker.start()
        time.sleep(0.4)
        health_status, health_body, _ = request("/health", timeout=5)
        second_status, second_body, second_headers = request(
            "/v1/chat/completions",
            {"messages": [{"role": "user", "content": "Say hi."}],
             "max_tokens": 4, "temperature": 0},
            timeout=10)
        worker.join(timeout=120)
        after_status, after_body, _ = request(
            "/v1/chat/completions",
            {"messages": [{"role": "user", "content": "Say hi."}],
             "max_tokens": 4, "temperature": 0},
            timeout=60)
        result = {
            "first": first,
            "health_during_generation": {
                "status": health_status, "body": health_body},
            "second": {
                "status": second_status,
                "body": second_body,
                "retry_after": second_headers.get("Retry-After"),
            },
            "after": {"status": after_status},
        }
        result["passed"] = (
            first.get("status") == 200 and
            health_status == 200 and
            second_status == 503 and
            str(second_body.get("error", {}).get("type", "")) ==
            "server_busy" and
            second_headers.get("Retry-After") not in (None, "") and
            after_status == 200
        )
    except Exception as error:
        result = {"passed": False,
                  "error": f"{type(error).__name__}: {error}"}
    finally:
        server.terminate()
        try:
            server.wait(timeout=20)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait(timeout=10)
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0 if result.get("passed") else 1


if __name__ == "__main__":
    raise SystemExit(main())
