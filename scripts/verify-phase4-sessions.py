#!/usr/bin/env python3
"""Phase 4 persistent-session and context-management checks.

Uses the tiny local stories260K model so the checks are fast; the same session
and context code is used by the Mistral server. The script never touches a real
user session directory: everything is under a fresh temporary directory.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path
from typing import Any

REPO = Path(__file__).resolve().parents[1]
MODEL = REPO / ".cache" / "models" / "stories260K.gguf"
SERVER = REPO / "build-phase3-clean" / "server" / "nexus-server.exe"


class Client:
    def __init__(self, base: str, key: str):
        self.base = base
        self.key = key

    def request(self, method: str, path: str,
                body: dict | None = None) -> tuple[int, Any]:
        data = None
        headers = {"Accept": "application/json"}
        if body is not None:
            data = json.dumps(body).encode()
            headers["Content-Type"] = "application/json"
        if self.key:
            headers["Authorization"] = f"Bearer {self.key}"
        request = urllib.request.Request(
            self.base + path, data=data, method=method, headers=headers)
        try:
            with urllib.request.urlopen(request, timeout=120) as response:
                raw = response.read()
                return response.status, json.loads(raw) if raw else None
        except urllib.error.HTTPError as error:
            raw = error.read()
            try:
                return error.code, json.loads(raw) if raw else None
            except json.JSONDecodeError:
                return error.code, raw.decode("utf-8", errors="replace")


class Server:
    def __init__(self, port: int, session_dir: Path, *, max_count: int = 5,
                 max_messages: int = 30, max_bytes: int = 20000):
        self.port = port
        self.session_dir = session_dir
        self.key = "phase4-session"
        self.base = f"http://127.0.0.1:{port}"
        self.client = Client(self.base, self.key)
        self.log_path = Path(os.environ.get("TEMP", ".")) / \
            f"nexus-phase4-session-{port}.log"
        self.process: subprocess.Popen[bytes] | None = None
        self.command = [
            str(SERVER), "--model", str(MODEL), "--host", "127.0.0.1",
            "--port", str(port), "--api-key", self.key, "--context", "512",
            "--backend", "cpu", "--threads", "2", "--rate-limit", "0",
            "--session-dir", str(session_dir),
            "--session-max-count", str(max_count),
            "--session-max-messages", str(max_messages),
            "--session-max-bytes", str(max_bytes),
        ]

    def start(self) -> None:
        self.session_dir.mkdir(parents=True, exist_ok=True)
        log = self.log_path.open("wb")
        self.process = subprocess.Popen(
            self.command, cwd=str(REPO), stdout=log,
            stderr=subprocess.STDOUT)
        deadline = time.monotonic() + 120
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                raise RuntimeError(
                    f"server exited {self.process.returncode}; "
                    f"log={self.log_path}")
            try:
                status, _ = self.client.request("GET", "/health")
                if status == 200:
                    return
            except OSError:
                pass
            time.sleep(0.1)
        raise RuntimeError("server did not become healthy")

    def stop(self) -> None:
        if self.process is None:
            return
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=20)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait(timeout=10)
        self.process = None

    def tail(self) -> list[str]:
        try:
            return self.log_path.read_text(
                encoding="utf-8", errors="replace").splitlines()[-20:]
        except OSError:
            return []


def create_session(client: Client, system: str = "") -> tuple[int, Any]:
    return client.request("POST", "/v1/sessions",
                          {"system_prompt": system} if system else {})


def append_message(client: Client, session_id: str, role: str,
                   content: str) -> tuple[int, Any]:
    return client.request("POST", f"/v1/sessions/{session_id}/messages",
                          {"role": role, "content": content})


def complete(client: Client, session_id: str, prompt: str,
             max_tokens: int = 8) -> tuple[int, Any]:
    return client.request(
        "POST", f"/v1/sessions/{session_id}/completions",
        {"prompt": prompt, "max_tokens": max_tokens})


def run(args: argparse.Namespace) -> int:
    root = Path(tempfile.mkdtemp(prefix="nexus-phase4-sessions-"))
    sessions = root / "sessions"
    result: dict[str, Any] = {"root": str(root), "checks": []}

    def check(name: str, data: Any) -> None:
        result["checks"].append({"name": name, **data})

    server = Server(args.port, sessions)
    try:
        server.start()
        ids = []
        for index in range(5):
            status, payload = create_session(server.client,
                                             f"System rule {index}")
            check(f"create_session_{index}", {
                "status": status,
                "id_ok": isinstance(payload, dict) and bool(payload.get("id")),
            })
            if isinstance(payload, dict) and payload.get("id"):
                ids.append(payload["id"])
        status, payload = create_session(server.client, "overflow")
        check("max_session_count", {"status": status, "body": payload})

        target = ids[0]
        count_target = ids[1]
        status, payload = append_message(server.client, target, "user",
                                         "early message " * 50)
        check("append_long_message", {"status": status,
                                      "messages": payload.get("message_count")
                                      if isinstance(payload, dict) else None})
        for index in range(9):
            status, payload = append_message(
                server.client, target, "user" if index % 2 == 0 else
                "assistant", f"history turn {index}: " + "detail " * 80)
            if status != 200:
                check(f"append_history_{index}", {"status": status,
                                                  "body": payload})
                break
        for index in range(30):
            status, payload = append_message(server.client, count_target,
                                             "user", f"m{index}")
            if status != 200:
                check(f"append_count_{index}", {"status": status,
                                                "body": payload})
                break
        status, payload = append_message(server.client, count_target, "user",
                                         "message over the count limit")
        check("max_message_count", {"status": status, "body": payload})

        status, payload = complete(
            server.client, target,
            "Summarize the important earlier instruction in one sentence.",
            16)
        check("completion_with_context_planning", {
            "status": status,
            "context": payload.get("context") if isinstance(payload, dict)
            else None,
            "compression": payload.get("compression")
            if isinstance(payload, dict) else None,
            "assistant": payload.get("choices", [{}])[0].get("message", {})
            .get("content", "")[:160] if isinstance(payload, dict) else "",
        })
        status, session = server.client.request(
            "GET", f"/v1/sessions/{target}")
        check("session_after_completion", {
            "status": status,
            "system_prompt": session.get("system_prompt")
            if isinstance(session, dict) else None,
            "message_count": session.get("message_count")
            if isinstance(session, dict) else None,
            "context": session.get("context") if isinstance(session, dict)
            else None,
            "compression": session.get("compression")
            if isinstance(session, dict) else None,
            "last_message_role": session.get("messages", [{}])[-1].get("role")
            if isinstance(session, dict) and session.get("messages") else None,
        })

        # Byte limit: a single oversized message must be rejected.
        status, payload = append_message(server.client, target, "user",
                                         "x" * 30000)
        check("max_session_bytes", {"status": status, "body": payload})

        # Process lock: a second server on the same directory must not write.
        second = Server(args.port + 1, sessions)
        second.start()
        status, payload = second.client.request("GET", "/v1/sessions")
        check("second_server_lock", {"status": status, "body": payload})
        second.stop()

        files = sorted(sessions.glob("*.json"))
        backups = sorted(sessions.glob("*.bak"))
        temps = sorted(sessions.glob("*.tmp"))
        check("files_on_disk", {
            "json": len(files), "bak": len(backups), "tmp": len(temps),
            "lock_exists": (sessions / "sessions.lock").exists(),
        })
        main_file = sessions / f"{target}.json"
        backup_file = sessions / f"{target}.json.bak"
        schema = None
        if main_file.exists():
            try:
                schema = json.loads(main_file.read_text(
                    encoding="utf-8")).get("schema")
            except (OSError, json.JSONDecodeError):
                schema = "unreadable"
        check("json_schema", {"schema_version": schema,
                              "backup_exists": backup_file.exists()})
        server.stop()

        # Corrupt primary: the valid .bak must be restored on restart.
        if main_file.exists():
            main_file.write_text("{ this is corrupt", encoding="utf-8")
        server = Server(args.port, sessions)
        server.start()
        status, restored = server.client.request(
            "GET", f"/v1/sessions/{target}")
        check("corrupt_primary_restored_from_bak", {
            "status": status,
            "message_count": restored.get("message_count")
            if isinstance(restored, dict) else None,
            "system_prompt": restored.get("system_prompt")
            if isinstance(restored, dict) else None,
        })
        server.stop()

        # Corrupt both primary and backup: isolate, keep serving, no crash.
        if main_file.exists():
            main_file.write_text("{ corrupt primary", encoding="utf-8")
        if backup_file.exists():
            backup_file.write_text("{ corrupt backup", encoding="utf-8")
        server = Server(args.port, sessions)
        server.start()
        status, payload = server.client.request(
            "GET", f"/v1/sessions/{target}")
        health_status, _ = server.client.request("GET", "/health")
        corrupt = sorted(sessions.glob("*.corrupt-*"))
        check("corrupt_primary_and_bak_isolated", {
            "status": status,
            "health_status": health_status,
            "corrupt_files": len(corrupt),
        })
        server.stop()

        # Normal restart restoration.
        server = Server(args.port, sessions)
        server.start()
        status, listing = server.client.request("GET", "/v1/sessions")
        check("restart_restores_sessions", {
            "status": status,
            "count": len(listing.get("data", []))
            if isinstance(listing, dict) else None,
        })
        server.stop()
        by_name = {item["name"]: item for item in result["checks"]}

        def status_is(name: str, expected: int) -> bool:
            return by_name.get(name, {}).get("status") == expected

        files = by_name.get("files_on_disk", {})
        schema = by_name.get("json_schema", {})
        corrupt_both = by_name.get("corrupt_primary_and_bak_isolated", {})
        restart = by_name.get("restart_restores_sessions", {})
        result["passed"] = all([
            status_is("max_session_count", 507),
            status_is("max_message_count", 507),
            status_is("max_session_bytes", 507),
            status_is("completion_with_context_planning", 200),
            status_is("session_after_completion", 200),
            status_is("second_server_lock", 503),
            status_is("corrupt_primary_restored_from_bak", 200),
            status_is("corrupt_primary_and_bak_isolated", 404),
            files.get("json") == 5,
            files.get("tmp") == 0,
            files.get("lock_exists") is True,
            schema.get("schema_version") == 1,
            schema.get("backup_exists") is True,
            corrupt_both.get("health_status") == 200,
            corrupt_both.get("corrupt_files", 0) >= 1,
            restart.get("count") == 4,
        ])
    except Exception as error:
        result["error"] = f"{type(error).__name__}: {error}"
        result["server_log_tail"] = server.tail()
        result["passed"] = False
    finally:
        server.stop()
    result["server_log_tail"] = server.tail()
    print(json.dumps(result, indent=2, ensure_ascii=False))
    if args.out:
        Path(args.out).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out).write_text(
            json.dumps(result, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8")
    # Only the isolated temporary tree is removed.
    shutil.rmtree(root, ignore_errors=True)
    return 0 if result.get("passed") else 1


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8160)
    parser.add_argument("--out", default="")
    args = parser.parse_args()
    for path in (SERVER, MODEL):
        if not path.exists():
            print(f"missing local file: {path}", file=sys.stderr)
            return 2
    return run(args)


if __name__ == "__main__":
    raise SystemExit(main())
