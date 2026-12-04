#!/usr/bin/env python3
"""Phase 4 local security checks against real server processes.

Only loopback/host-adapter traffic is used. This does not replace a real
second-machine TLS/reverse-proxy review; those remain manual.
"""

from __future__ import annotations

import json
import os
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path
from typing import Any

REPO = Path(__file__).resolve().parents[1]
SERVER = REPO / "build-phase3-clean" / "server" / "nexus-server.exe"
MODEL = REPO / ".cache" / "models" / "stories260K.gguf"


def request(base: str, path: str, key: str = "",
            method: str = "GET",
            body: dict | None = None) -> tuple[int, Any]:
    data = None
    headers = {"Accept": "application/json"}
    if body is not None:
        data = json.dumps(body).encode()
        headers["Content-Type"] = "application/json"
    if key:
        headers["Authorization"] = f"Bearer {key}"
    req = urllib.request.Request(
        base + path, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=10) as response:
            raw = response.read()
            return response.status, json.loads(raw) if raw else None
    except urllib.error.HTTPError as error:
        raw = error.read()
        try:
            return error.code, json.loads(raw) if raw else None
        except json.JSONDecodeError:
            return error.code, raw.decode("utf-8", errors="replace")


def wait_health(base: str, timeout: float = 30) -> bool:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            status, _ = request(base, "/health")
            if status == 200:
                return True
        except OSError:
            pass
        time.sleep(0.1)
    return False


def start(host: str, port: int, key: str | None,
          key_file: Path | None = None,
          session_dir: Path | None = None) -> subprocess.Popen[bytes]:
    command = [str(SERVER), "--model", str(MODEL), "--host", host,
               "--port", str(port), "--context", "256", "--backend", "cpu",
               "--threads", "2", "--rate-limit", "0"]
    if key_file is not None:
        command += ["--api-key-file", str(key_file)]
    elif key is not None:
        command += ["--api-key", key]
    if session_dir is not None:
        command += ["--session-dir", str(session_dir)]
    log = Path(tempfile.gettempdir()) / f"nexus-security-{port}.log"
    handle = log.open("wb")
    process = subprocess.Popen(
        command, cwd=str(REPO), stdout=handle, stderr=subprocess.STDOUT)
    process._nexus_log = str(log)  # type: ignore[attr-defined]
    return process


def stop(process: subprocess.Popen[bytes]) -> None:
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=20)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=10)


def lan_ip() -> str:
    try:
        for address in socket.gethostbyname_ex(socket.gethostname())[2]:
            if address and not address.startswith("127."):
                return address
    except OSError:
        pass
    return ""


def main() -> int:
    if not SERVER.exists() or not MODEL.exists():
        print("missing server or model", file=sys.stderr)
        return 2
    checks: list[dict[str, Any]] = []

    def add(name: str, ok: bool, detail: Any) -> None:
        checks.append({"name": name, "passed": bool(ok), "detail": detail})

    # Loopback auth and API-key-file handling.
    key = "phase4-secret-never-log"
    key_file = Path(tempfile.gettempdir()) / "nexus-phase4-api-key.txt"
    key_file.write_text(key + "\n", encoding="utf-8")
    session_dir = Path(tempfile.mkdtemp(prefix="nexus-security-sessions-"))
    server = start("127.0.0.1", 8170, None, key_file=key_file,
                   session_dir=session_dir)
    try:
        assert wait_health("http://127.0.0.1:8170")
        base = "http://127.0.0.1:8170"
        status_no_key, _ = request(base, "/v1/models")
        status_with_key, _ = request(base, "/v1/models", key)
        status_health, _ = request(base, "/health")
        add("auth_required", status_no_key == 401,
            {"without_key": status_no_key, "with_key": status_with_key,
             "health": status_health})
        add("api_key_file", status_with_key == 200,
            {"status": status_with_key})
        log_text = Path(server._nexus_log).read_text(  # type: ignore[attr-defined]
            encoding="utf-8", errors="replace")
        add("key_not_in_log", key not in log_text,
            {"log_contains_key": key in log_text})

        traversal, traversal_body = request(
            base, "/v1/sessions/..%2F..%2Ffoo", key)
        outside = Path(tempfile.gettempdir()) / "foo.json"
        add("path_traversal", traversal == 404 and not outside.exists(),
            {"status": traversal, "body": traversal_body,
             "outside_created": outside.exists()})

        # Oversized request body over a raw socket.
        raw = socket.create_connection(("127.0.0.1", 8170), timeout=10)
        body = b"x" * (1024 * 1024 + 1024)
        header = (b"POST /v1/completions HTTP/1.1\r\nHost: localhost\r\n"
                  b"Authorization: Bearer " + key.encode() +
                  b"\r\nContent-Type: application/json\r\n"
                  b"Content-Length: " + str(len(body)).encode() +
                  b"\r\n\r\n")
        raw.sendall(header + body)
        raw.settimeout(10)
        try:
            response = raw.recv(4096).decode("latin-1", errors="replace")
        except OSError:
            response = ""
        raw.close()
        add("oversized_body", "413" in response or "400" in response,
            {"status_line": response.splitlines()[0] if response else ""})

        # Invalid tool request is rejected, not executed.
        status, body = request(
            base, "/v1/chat/completions", key, "POST", {
                "messages": [{"role": "user", "content": "a"}],
                "tools": [{"type": "function", "function": {
                    "name": "clock", "parameters": {
                        "type": "object", "properties": {}}}}],
                "tool_choice": {"type": "function",
                                "function": {"name": "missing"}},
            })
        add("undeclared_tool_rejected", status == 400,
            {"status": status, "body": body})

        # Unload over the real socket must return JSON 503, not an empty reply.
        status, _ = request(base, "/v1/models/unload", key, "POST", {})
        chat_status, chat_body = request(
            base, "/v1/chat/completions", key, "POST",
            {"messages": [{"role": "user", "content": "a"}],
             "max_tokens": 1})
        add("unload_then_chat_503", status == 200 and chat_status == 503,
            {"unload": status, "chat": chat_status, "body": chat_body})
    finally:
        stop(server)
        key_file.unlink(missing_ok=True)

    # LAN bind without a key must refuse to start.
    no_key = start("0.0.0.0", 8171, None)
    time.sleep(3)
    exited = no_key.poll() is not None
    add("lan_without_key_refuses", exited,
        {"exit_code": no_key.returncode})
    stop(no_key)

    # LAN bind with a key: real host IPv4 authentication.
    address = lan_ip()
    lan_server = start("0.0.0.0", 8172, "lan-secret")
    try:
        if address and wait_health(f"http://{address}:8172"):
            lan_base = f"http://{address}:8172"
            no_key_status, _ = request(lan_base, "/v1/models")
            yes_key_status, _ = request(lan_base, "/v1/models", "lan-secret")
            add("lan_ip_auth", no_key_status == 401 and yes_key_status == 200,
                {"address": address, "without_key": no_key_status,
                 "with_key": yes_key_status})
        else:
            add("lan_ip_auth", False,
                {"address": address, "note": "no non-loopback IPv4 or health "
                 "failed"})
    finally:
        stop(lan_server)

    payload = {"checks": checks,
               "passed": all(item["passed"] for item in checks)}
    print(json.dumps(payload, indent=2, ensure_ascii=False))
    out = Path(tempfile.gettempdir()) / "nexus-phase4-security.json"
    out.write_text(json.dumps(payload, indent=2, ensure_ascii=False) + "\n",
                   encoding="utf-8")
    return 0 if payload["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
