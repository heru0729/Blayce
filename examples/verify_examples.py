#!/usr/bin/env python3
"""Run the Python and TypeScript examples against a temporary local server.

The verifier starts stories260K on CPU, runs the basic and streaming examples,
and stops the server. It never downloads a model.
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
SERVER = REPO / "build-phase3-clean" / "server" / "nexus-server.exe"
MODEL = REPO / ".cache" / "models" / "stories260K.gguf"
PORT = 8185
KEY = "examples-key"


def wait_health() -> None:
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline:
        try:
            req = urllib.request.Request(
                f"http://127.0.0.1:{PORT}/health",
                headers={"Authorization": f"Bearer {KEY}"})
            with urllib.request.urlopen(req, timeout=2) as response:
                if response.status == 200:
                    return
        except OSError:
            pass
        time.sleep(0.2)
    raise RuntimeError("server did not become healthy")


def run(command: list[str]) -> dict:
    env = dict(os.environ)
    env["NEXUS_BASE_URL"] = f"http://127.0.0.1:{PORT}"
    env["NEXUS_API_KEY"] = KEY
    process = subprocess.run(
        command, cwd=str(REPO), env=env, capture_output=True, text=True,
        timeout=120)
    return {
        "command": command,
        "exit": process.returncode,
        "stdout": process.stdout[-2000:],
        "stderr": process.stderr[-1000:],
    }


def main() -> int:
    if not SERVER.exists() or not MODEL.exists():
        print("missing server or model", file=sys.stderr)
        return 2
    log = Path(tempfile.gettempdir()) / "nexus-examples-8185.log"
    handle = log.open("wb")
    server = subprocess.Popen(
        [str(SERVER), "--model", str(MODEL), "--host", "127.0.0.1",
         "--port", str(PORT), "--api-key", KEY, "--context", "512",
         "--backend", "cpu", "--threads", "2", "--rate-limit", "0"],
        cwd=str(REPO), stdout=handle, stderr=subprocess.STDOUT)
    results = []
    try:
        wait_health()
        python = sys.executable
        node = shutil.which("node")
        commands = [
            ("python-basic", [python, "examples/python/basic_chat.py",
                              "--max-tokens", "8"]),
            ("python-stream", [python, "examples/python/streaming_chat.py",
                               "--max-tokens", "4"]),
        ]
        if node:
            commands += [
                ("typescript-basic", [node,
                                      "examples/typescript/basic_chat.mjs"]),
                ("typescript-stream", [node,
                                       "examples/typescript/streaming_chat.mjs"]),
            ]
        for name, command in commands:
            result = run(command)
            result["name"] = name
            output = result["stdout"] + result["stderr"]
            if name.startswith("python-basic") or name == "typescript-basic":
                result["passed"] = result["exit"] == 0 and \
                    "health:" in output and "text:" in output
            else:
                result["passed"] = result["exit"] == 0 and \
                    "delta:" in output
            results.append(result)
    except Exception as error:
        results.append({"name": "harness", "passed": False,
                        "error": f"{type(error).__name__}: {error}"})
    finally:
        server.terminate()
        try:
            server.wait(timeout=20)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait(timeout=10)
    payload = {"results": results,
               "passed": all(item.get("passed") for item in results)}
    print(json.dumps(payload, indent=2, ensure_ascii=False))
    return 0 if payload["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
