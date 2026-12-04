#!/usr/bin/env python3
"""Real Mistral + independent external MCP server integration check.

The external server is mcp/external_mcp_stub.py, not the NEXUS MCP server.
Every MCP tool call must pass an approval callback. The side-effecting send
tool is denied and must not be executed.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO / "sdk" / "python"))
sys.path.insert(0, str(REPO / "mcp"))

from nexus_client import NexusClient, ToolApprovalError  # noqa: E402
from nexus_mcp_client import MCPStdioClient, NexusMCPAgent  # noqa: E402

MODEL = REPO / ".cache" / "models" / "mistral7b" / \
    "Mistral-7B-Instruct-v0.3-Q4_K_M.gguf"
SERVER = REPO / "build-phase3-clean" / "server" / "nexus-server.exe"
STUB = REPO / "mcp" / "external_mcp_stub.py"


def request(base: str, key: str, path: str) -> tuple[int, dict]:
    req = urllib.request.Request(
        base + path, headers={"Authorization": f"Bearer {key}"})
    try:
        with urllib.request.urlopen(req, timeout=5) as response:
            return response.status, json.loads(response.read() or b"{}")
    except urllib.error.HTTPError as error:
        return error.code, {}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8150)
    parser.add_argument("--backend", default="vulkan",
                        choices=["cpu", "vulkan", "auto"])
    parser.add_argument("--context", type=int, default=2048)
    parser.add_argument("--out", default="")
    args = parser.parse_args()
    for path in (MODEL, SERVER, STUB):
        if not path.exists():
            print(f"missing local file: {path}", file=sys.stderr)
            return 2
    key = "phase4-mcp"
    base = f"http://127.0.0.1:{args.port}"
    log_path = Path(__import__("os").environ.get("TEMP", ".")) / \
        f"nexus-phase4-mcp-{args.port}.log"
    log = log_path.open("wb")
    server = subprocess.Popen(
        [str(SERVER), "--model", str(MODEL), "--host", "127.0.0.1",
         "--port", str(args.port), "--api-key", key,
         "--context", str(args.context), "--backend", args.backend,
         "--threads", "8", "--rate-limit", "0"],
        cwd=str(REPO), stdout=log, stderr=subprocess.STDOUT)
    result: dict = {"model": str(MODEL), "backend": args.backend,
                    "context": args.context, "attempts": []}
    echo_client = None
    send_client = None
    try:
        deadline = time.monotonic() + 300
        while time.monotonic() < deadline:
            try:
                status, _ = request(base, key, "/health")
                if status == 200:
                    break
            except OSError:
                pass
            if server.poll() is not None:
                raise RuntimeError(f"server exited: {server.returncode}")
            time.sleep(0.3)
        else:
            raise RuntimeError("server did not become healthy")

        api = NexusClient(base, api_key=key, timeout=300)

        def run_echo(tool_choice: str, label: str) -> dict:
            global echo_client
            echo_client = MCPStdioClient(
                [sys.executable, str(STUB), "--only-tools", "echo"],
                request_timeout=30)
            echo_client.start()
            approvals = []

            def approve(request) -> bool:
                approvals.append({"name": request.call.name,
                                  "remote_name": request.remote_name,
                                  "arguments": dict(request.call.arguments)})
                return request.call.name == "mcp_ext_echo"

            agent = NexusMCPAgent(
                api, {"ext": echo_client}, approve,
                max_rounds=2, tool_timeout=30)
            started = time.perf_counter()
            try:
                response = agent.run(
                    [{"role": "user",
                      "content": "Use the mcp_ext_echo tool to echo the exact "
                                 "text 'mcp-phase4'. Return the tool result."}],
                    max_tokens=96, tool_choice=tool_choice)
                elapsed = (time.perf_counter() - started) * 1000.0
                attempt = {
                    "label": label,
                    "tool_choice": tool_choice,
                    "elapsed_ms": round(elapsed, 3),
                    "approvals": approvals,
                    "executions": [
                        {"name": item.call.name,
                         "result": item.result,
                         "duration_ms": round(item.duration_ms, 3)}
                        for item in response.executions],
                    "final_content": response.chat.content,
                    "finish_reason": response.chat.finish_reason,
                    "passed": bool(response.executions) and
                              any(item.result == "mcp-phase4"
                                  for item in response.executions) and
                              "mcp-phase4" in response.chat.content,
                }
            except Exception as error:
                attempt = {"label": label, "tool_choice": tool_choice,
                           "error": f"{type(error).__name__}: {error}",
                           "approvals": approvals, "passed": False}
            finally:
                echo_client.close()
                echo_client = None
            result["attempts"].append(attempt)
            return attempt

        first = run_echo("auto", "echo-auto")
        if not first["passed"]:
            run_echo("required", "echo-required-fallback")

        send_client = MCPStdioClient(
            [sys.executable, str(STUB), "--only-tools", "send"],
            request_timeout=30)
        send_client.start()
        denied = []
        agent = NexusMCPAgent(
            api, {"ext": send_client},
            lambda request: denied.append(
                {"name": request.call.name,
                 "remote_name": request.remote_name,
                 "arguments": dict(request.call.arguments)}) or False,
            max_rounds=2, tool_timeout=30)
        started = time.perf_counter()
        try:
            agent.run(
                [{"role": "user",
                  "content": "Use the mcp_ext_send tool to send body 'hello' "
                             "to recipient 'alice'."}],
                max_tokens=96, tool_choice="required")
            attempt = {"label": "send-denied", "passed": False,
                       "error": "agent did not raise on denial",
                       "denials": denied}
        except ToolApprovalError as error:
            attempt = {
                "label": "send-denied",
                "passed": True,
                "denials": denied,
                "error": f"ToolApprovalError: {error}",
                "elapsed_ms": round(
                    (time.perf_counter() - started) * 1000.0, 3),
            }
        except Exception as error:
            attempt = {"label": "send-denied", "passed": False,
                       "denials": denied,
                       "error": f"{type(error).__name__}: {error}"}
        finally:
            send_client.close()
            send_client = None
        result["attempts"].append(attempt)
        result["passed"] = all(item["passed"] for item in result["attempts"])
    except Exception as error:
        result["error"] = f"{type(error).__name__}: {error}"
        result["passed"] = False
    finally:
        if echo_client is not None:
            echo_client.close()
        if send_client is not None:
            send_client.close()
        if server.poll() is None:
            server.terminate()
            try:
                server.wait(timeout=20)
            except subprocess.TimeoutExpired:
                server.kill()
        try:
            result["server_log_tail"] = log_path.read_text(
                encoding="utf-8", errors="replace").splitlines()[-20:]
        except OSError:
            pass
    print(json.dumps(result, indent=2, ensure_ascii=False))
    if args.out:
        Path(args.out).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out).write_text(
            json.dumps(result, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8")
    return 0 if result.get("passed") else 1


if __name__ == "__main__":
    raise SystemExit(main())
