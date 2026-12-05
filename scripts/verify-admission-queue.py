#!/usr/bin/env python3
"""Verify FIFO generation admission and waiting-client disconnect handling.

Uses the locally installed Mistral GGUF. No model download. The script starts
its own server on a test port and terminates it afterwards.
"""

from __future__ import annotations

import json
import os
import socket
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
PORT = 8189
KEY = "fifo-admission-test"


def request(path: str, body: dict | None = None,
            timeout: float = 120) -> tuple[int, dict, dict]:
    data = json.dumps(body).encode() if body is not None else None
    headers = {"Authorization": f"Bearer {KEY}",
               "Accept": "application/json"}
    if body is not None:
        headers["Content-Type"] = "application/json"
    req = urllib.request.Request(
        f"http://127.0.0.1:{PORT}{path}", data=data, headers=headers,
        method="POST" if body is not None else "GET")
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


def node() -> dict:
    status, payload, _ = request("/v1/node", timeout=5)
    if status != 200:
        raise RuntimeError(f"/v1/node returned {status}: {payload}")
    return payload


def wait_for(predicate, timeout: float, description: str) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.05)
    raise RuntimeError(f"timed out waiting for {description}")


def chat(prompt: str, max_tokens: int, result: dict, label: str) -> None:
    started = time.perf_counter()
    status, payload, headers = request(
        "/v1/chat/completions",
        {"messages": [{"role": "user", "content": prompt}],
         "max_tokens": max_tokens, "temperature": 0},
        timeout=180)
    result[label] = {
        "status": status,
        "finish_reason": (
            payload.get("choices", [{}])[0].get("finish_reason")
            if status == 200 else None),
        "elapsed_ms": (time.perf_counter() - started) * 1000,
        "retry_after": headers.get("Retry-After"),
        "body": payload if status != 200 else None,
    }


def main() -> int:
    if not SERVER.exists() or not MODEL.exists():
        print("missing server or model", file=sys.stderr)
        return 2
    log = Path(os.environ.get("TEMP", ".")) / "nexus-fifo-8189.log"
    handle = log.open("wb")
    server = subprocess.Popen(
        [str(SERVER), "--model", str(MODEL), "--host", "127.0.0.1",
         "--port", str(PORT), "--api-key", KEY, "--context", "2048",
         "--backend", "vulkan", "--threads", "8", "--rate-limit", "0",
         "--workers", "8", "--max-queue", "32",
         "--max-generation-inflight", "1", "--generation-queue", "2",
         "--generation-queue-timeout-ms", "10000"],
        cwd=str(REPO), stdout=handle, stderr=subprocess.STDOUT)
    result: dict = {"fifo": {}, "disconnect": {}, "metrics": {}}
    try:
        wait_health()
        baseline = node()
        result["baseline"] = {
            key: baseline.get(key) for key in (
                "generation_active", "generation_waiters",
                "generation_rejected", "generation_timeouts",
                "generation_disconnected", "generation_completed")
        }

        # A holds the slot; B and C must be served in arrival order.
        order: list[str] = []
        completed: dict = {}
        lock = threading.Lock()

        def run(prompt: str, max_tokens: int, label: str) -> None:
            local: dict = {}
            chat(prompt, max_tokens, local, label)
            with lock:
                completed.update(local)
                order.append(label)

        first = threading.Thread(
            target=run,
            args=("Write a detailed paragraph about the sea.", 48, "A"),
            daemon=True)
        first.start()
        wait_for(lambda: node().get("generation_active") == 1, 30,
                 "first generation active")
        second = threading.Thread(
            target=run, args=("Say hello.", 4, "B"), daemon=True)
        second.start()
        wait_for(lambda: node().get("generation_waiters") >= 1, 10,
                 "B queued")
        third = threading.Thread(
            target=run, args=("Say goodbye.", 4, "C"), daemon=True)
        third.start()
        wait_for(lambda: node().get("generation_waiters") >= 2, 10,
                 "C queued")
        observed = node()
        result["fifo"]["observed_waiters"] = observed.get(
            "generation_waiters")
        first.join(timeout=180)
        second.join(timeout=180)
        third.join(timeout=180)
        result["fifo"]["completion_order"] = order
        result["fifo"]["responses"] = completed
        result["fifo"]["passed"] = (
            order == ["A", "B", "C"] and
            all(completed.get(label, {}).get("status") == 200
                for label in ("A", "B", "C")) and
            observed.get("generation_waiters") == 2
        )

        # Hold the slot, queue a raw HTTP client, then close its socket.
        before = node()
        holder = threading.Thread(
            target=run,
            args=("Write a long paragraph about mountains.", 48, "D"),
            daemon=True)
        holder.start()
        wait_for(lambda: node().get("generation_active") == 1, 30,
                 "holder generation active")
        raw = socket.create_connection(("127.0.0.1", PORT), timeout=10)
        body = json.dumps({
            "messages": [{"role": "user", "content": "Say hi."}],
            "max_tokens": 8, "temperature": 0,
        }).encode()
        head = (
            "POST /v1/chat/completions HTTP/1.1\r\n"
            f"Host: 127.0.0.1:{PORT}\r\n"
            f"Authorization: Bearer {KEY}\r\n"
            "Content-Type: application/json\r\n"
            f"Content-Length: {len(body)}\r\n"
            "Connection: close\r\n\r\n"
        ).encode()
        raw.sendall(head + body)
        wait_for(lambda: node().get("generation_waiters") >= 1, 10,
                 "raw client queued")
        raw.close()
        wait_for(
            lambda: node().get("generation_disconnected", 0) >=
            before.get("generation_disconnected", 0) + 1,
            10, "disconnect counted")
        disconnected_state = node()
        holder.join(timeout=180)
        result["disconnect"]["state"] = {
            key: disconnected_state.get(key) for key in (
                "generation_active", "generation_waiters",
                "generation_disconnected", "generation_completed")
        }
        result["disconnect"]["passed"] = (
            disconnected_state.get("generation_waiters") == 0 and
            disconnected_state.get("generation_disconnected", 0) >=
            before.get("generation_disconnected", 0) + 1 and
            completed.get("D", {}).get("status") == 200
        )

        req = urllib.request.Request(
            f"http://127.0.0.1:{PORT}/metrics",
            headers={"Authorization": f"Bearer {KEY}"})
        with urllib.request.urlopen(req, timeout=5) as response:
            status = response.status
            text = response.read().decode("utf-8", errors="replace")
        result["metrics"]["status"] = status
        result["metrics"]["has_disconnected_counter"] = (
            "nexus_generation_disconnected_total" in text)
        result["metrics"]["has_queue_capacity"] = (
            "nexus_generation_queue_capacity 2" in text)
        result["metrics"]["passed"] = (
            status == 200 and
            result["metrics"]["has_disconnected_counter"] and
            result["metrics"]["has_queue_capacity"])
    except Exception as error:
        result["error"] = f"{type(error).__name__}: {error}"
    finally:
        server.terminate()
        try:
            server.wait(timeout=20)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait(timeout=10)
        handle.close()

    result["passed"] = bool(
        result.get("fifo", {}).get("passed") and
        result.get("disconnect", {}).get("passed") and
        result.get("metrics", {}).get("passed") and
        "error" not in result)
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
