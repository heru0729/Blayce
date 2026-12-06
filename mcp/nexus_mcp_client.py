"""Dependency-free MCP stdio client and NEXUS Agent single loop.

The client speaks newline-delimited JSON-RPC to an MCP server process. It
implements the core methods used by the NEXUS MCP server: initialize,
tools/list, tools/call, resources/list, and resources/read.

Tool execution is always caller-approved. The agent loop uses the NEXUS
prompt-based tool-call protocol through NexusClient.run_tool_loop, which bounds
rounds and requires an approval callback.
"""

from __future__ import annotations

import argparse
import json
import os
import queue
import re
import signal
import subprocess
import sys
import threading
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Callable, Mapping, Sequence

sys.path.insert(0, str(Path(__file__).resolve().parent.parent /
                       "sdk" / "python"))

from nexus_client import ChatResult, NexusClient, ToolCall

sys.path.insert(0, str(Path(__file__).resolve().parent))
from nexus_agent_orchestrator import (  # noqa: E402
    AgentOrchestrator,
    AgentPlanError,
    AgentTask,
    tasks_from_plan,
)


class MCPClientError(RuntimeError):
    pass


class MCPClientTimeout(MCPClientError):
    pass


class MCPToolError(MCPClientError):
    def __init__(self, message: str, raw: Any = None):
        super().__init__(message)
        self.raw = raw


@dataclass(frozen=True)
class MCPToolSpec:
    name: str
    description: str
    input_schema: Mapping[str, Any]


@dataclass(frozen=True)
class MCPToolResult:
    text: str
    is_error: bool
    raw: Mapping[str, Any]


class MCPStdioClient:
    """One MCP server subprocess with bounded request timeouts."""

    def __init__(self, command: Sequence[str], *, cwd: str | None = None,
                 env: Mapping[str, str] | None = None,
                 request_timeout: float = 30.0):
        self.command = list(command)
        self.cwd = cwd
        self.env = dict(env or os.environ)
        self.request_timeout = request_timeout
        self.process: subprocess.Popen[str] | None = None
        self.server_info: Mapping[str, Any] = {}
        self.protocol_version = ""
        self._next_id = 0
        self._write_lock = threading.Lock()
        self._messages: queue.Queue[Any] = queue.Queue()
        self._reader: threading.Thread | None = None
        self._closed = False
        self._tools: list[MCPToolSpec] | None = None

    # -------------------------------------------------------------- lifecycle
    def start(self, *, retries: int = 1, timeout: float | None = None) -> None:
        last: Exception | None = None
        for attempt in range(max(0, retries) + 1):
            try:
                self._spawn()
                response = self.request(
                    "initialize",
                    {
                        "protocolVersion": "2025-06-18",
                        "capabilities": {},
                        "clientInfo": {"name": "nexus-mcp-client",
                                       "version": "0.1.0"},
                    },
                    timeout=timeout or self.request_timeout,
                )
                if "error" in response:
                    raise MCPClientError(str(response["error"]))
                result = response.get("result") or {}
                self.protocol_version = str(
                    result.get("protocolVersion", ""))
                self.server_info = result.get("serverInfo") or {}
                self._send_notification("notifications/initialized")
                self._tools = None
                return
            except Exception as error:
                last = error
                self.close()
                if attempt < retries:
                    time.sleep(0.2 * (attempt + 1))
        raise MCPClientError(f"cannot connect to MCP server: {last}")

    def _spawn(self) -> None:
        self._closed = False
        self._messages = queue.Queue()
        self.process = subprocess.Popen(
            self.command,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            bufsize=1,
            cwd=self.cwd,
            env=self.env,
        )
        self._reader = threading.Thread(
            target=self._read_loop, name="nexus-mcp-reader", daemon=True)
        self._reader.start()
        self._drain = threading.Thread(
            target=self._drain_stderr, name="nexus-mcp-stderr", daemon=True)
        self._drain.start()

    def _read_loop(self) -> None:
        process = self.process
        if process is None or process.stdout is None:
            return
        try:
            for line in process.stdout:
                line = line.strip()
                if not line:
                    continue
                try:
                    self._messages.put(json.loads(line))
                except json.JSONDecodeError:
                    continue
        finally:
            self._messages.put(MCPClientError("MCP server closed stdout"))

    def _drain_stderr(self) -> None:
        process = self.process
        if process is None or process.stderr is None:
            return
        for _ in process.stderr:
            pass

    def close(self) -> None:
        self._closed = True
        process = self.process
        self.process = None
        if process is None:
            return
        try:
            if process.stdin is not None:
                process.stdin.close()
        except Exception:
            pass
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=3)
        for stream in (process.stdout, process.stderr):
            try:
                if stream is not None:
                    stream.close()
            except Exception:
                pass

    # ------------------------------------------------------------------- RPC
    def _send(self, message: Mapping[str, Any]) -> None:
        process = self.process
        if process is None or process.stdin is None or self._closed:
            raise MCPClientError("MCP server is not running")
        with self._write_lock:
            process.stdin.write(
                json.dumps(message, ensure_ascii=False) + "\n")
            process.stdin.flush()

    def _send_notification(self, method: str,
                           params: Mapping[str, Any] | None = None) -> None:
        message: dict[str, Any] = {
            "jsonrpc": "2.0",
            "method": method,
        }
        if params is not None:
            message["params"] = dict(params)
        self._send(message)

    def request(self, method: str, params: Mapping[str, Any] | None = None,
                *, timeout: float | None = None) -> Mapping[str, Any]:
        if self.process is None and method != "initialize":
            raise MCPClientError("MCP server is not running")
        with self._write_lock:
            self._next_id += 1
            request_id = self._next_id
        message: dict[str, Any] = {
            "jsonrpc": "2.0",
            "id": request_id,
            "method": method,
        }
        if params is not None:
            message["params"] = dict(params)
        self._send(message)
        deadline = time.monotonic() + (timeout or self.request_timeout)
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise MCPClientTimeout(
                    f"MCP request timed out: {method}")
            try:
                response = self._messages.get(timeout=remaining)
            except queue.Empty:
                raise MCPClientTimeout(
                    f"MCP request timed out: {method}") from None
            if isinstance(response, Exception):
                raise response
            if not isinstance(response, Mapping):
                continue
            if response.get("id") != request_id:
                continue
            if "error" in response:
                raise MCPClientError(str(response["error"]))
            return dict(response)

    # ------------------------------------------------------------------ tools
    def list_tools(self, *, refresh: bool = False) -> list[MCPToolSpec]:
        if self._tools is not None and not refresh:
            return list(self._tools)
        response = self.request("tools/list")
        result = response.get("result") or {}
        tools = []
        for entry in result.get("tools", []):
            if not isinstance(entry, Mapping):
                continue
            name = entry.get("name")
            if not isinstance(name, str) or not name:
                continue
            tools.append(MCPToolSpec(
                name=name,
                description=str(entry.get("description", "")),
                input_schema=entry.get("inputSchema") or {
                    "type": "object", "properties": {}},
            ))
        self._tools = tools
        return list(tools)

    def call_tool(self, name: str, arguments: Mapping[str, Any] | None = None,
                  *, timeout: float | None = None) -> MCPToolResult:
        response = self.request(
            "tools/call",
            {"name": name, "arguments": dict(arguments or {})},
            timeout=timeout,
        )
        if "error" in response:
            raise MCPToolError(str(response["error"]), response["error"])
        result = response.get("result") or {}
        contents = result.get("content") or []
        texts = [str(item.get("text", ""))
                 for item in contents
                 if isinstance(item, Mapping) and item.get("type") == "text"]
        text = "\n".join(texts)
        is_error = bool(result.get("isError", False))
        if is_error:
            raise MCPToolError(text or "MCP tool failed", result)
        return MCPToolResult(text=text, is_error=False, raw=result)

    # -------------------------------------------------------------- resources
    def list_resources(self) -> list[Mapping[str, Any]]:
        response = self.request("resources/list")
        result = response.get("result") or {}
        return [item for item in result.get("resources", [])
                if isinstance(item, Mapping)]

    def list_resource_templates(self) -> list[Mapping[str, Any]]:
        response = self.request("resources/templates/list")
        result = response.get("result") or {}
        return [item for item in result.get("resourceTemplates", [])
                if isinstance(item, Mapping)]

    def read_resource(self, uri: str) -> Mapping[str, Any]:
        response = self.request("resources/read", {"uri": uri})
        if "error" in response:
            raise MCPClientError(str(response["error"]))
        return response.get("result") or {}

    def __enter__(self) -> "MCPStdioClient":
        self.start()
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()


# ---------------------------------------------------------------------------
# Agent single loop


@dataclass(frozen=True)
class AgentToolTarget:
    server: str
    remote_name: str
    mapped_name: str
    description: str
    input_schema: Mapping[str, Any]


@dataclass(frozen=True)
class AgentApprovalRequest:
    call: ToolCall
    server: str
    remote_name: str
    description: str


@dataclass
class AgentResult:
    chat: ChatResult
    messages: list[dict[str, Any]]
    executions: list[Any]
    tools: list[AgentToolTarget] = field(default_factory=list)


def _safe_tool_name(server: str, name: str) -> str:
    raw = f"mcp_{server}_{name}"
    return re.sub(r"[^A-Za-z0-9_-]", "_", raw)[:64]


class NexusMCPAgent:
    """Single NEXUS model -> MCP tools -> NEXUS final answer loop."""

    def __init__(
        self,
        api: NexusClient,
        servers: Mapping[str, MCPStdioClient],
        approve: Callable[[AgentApprovalRequest], bool] | None,
        *,
        max_rounds: int = 4,
        tool_timeout: float = 30.0,
    ):
        self.api = api
        self.servers = dict(servers)
        self.approve = approve
        self.max_rounds = max_rounds
        self.tool_timeout = tool_timeout
        self.targets: dict[str, AgentToolTarget] = {}
        self.tool_definitions: list[dict[str, Any]] = []
        self._refresh_tools()

    def _refresh_tools(self) -> None:
        self.targets.clear()
        self.tool_definitions.clear()
        for server_name, client in self.servers.items():
            for spec in client.list_tools():
                mapped = _safe_tool_name(server_name, spec.name)
                if mapped in self.targets:
                    raise MCPClientError(
                        f"duplicate mapped MCP tool name: {mapped}")
                target = AgentToolTarget(
                    server=server_name,
                    remote_name=spec.name,
                    mapped_name=mapped,
                    description=spec.description,
                    input_schema=spec.input_schema,
                )
                self.targets[mapped] = target
                self.tool_definitions.append({
                    "type": "function",
                    "function": {
                        "name": mapped,
                        "description": spec.description,
                        "parameters": spec.input_schema,
                    },
                })

    def _approval(self, call: ToolCall) -> bool:
        target = self.targets.get(call.name)
        if target is None:
            return False
        if self.approve is None:
            return False
        request = AgentApprovalRequest(
            call=call,
            server=target.server,
            remote_name=target.remote_name,
            description=target.description,
        )
        return bool(self.approve(request))

    def _execute(self, call: ToolCall) -> str:
        target = self.targets.get(call.name)
        if target is None:
            raise MCPToolError(f"unknown mapped tool: {call.name}")
        result = self.servers[target.server].call_tool(
            target.remote_name, call.arguments,
            timeout=self.tool_timeout)
        return result.text

    def run(
        self,
        messages: Sequence[Mapping[str, Any]],
        *,
        model: str | None = None,
        max_tokens: int = 256,
        cancel_event: threading.Event | None = None,
        **options: Any,
    ) -> AgentResult:
        if not self.tool_definitions:
            raise MCPClientError("no MCP tools are available")
        loop = self.api.run_tool_loop(
            messages,
            self.tool_definitions,
            self._execute,
            approve=self._approval,
            model=model,
            max_rounds=self.max_rounds,
            tool_timeout=self.tool_timeout,
            cancel_event=cancel_event,
            max_tokens=max_tokens,
            **options,
        )
        return AgentResult(
            chat=loop.chat,
            messages=loop.messages,
            executions=loop.executions,
            tools=list(self.targets.values()),
        )


def _default_server_command() -> list[str]:
    return [sys.executable, str(Path(__file__).with_name("nexus_mcp.py"))]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="NEXUS MCP client and single-loop agent")
    parser.add_argument("--api-url", default="http://127.0.0.1:8080")
    parser.add_argument("--api-key", default=os.environ.get("NEXUS_API_KEY"))
    parser.add_argument("--mcp-base-url",
                        default=os.environ.get(
                            "NEXUS_BASE_URL", "http://127.0.0.1:8080"))
    parser.add_argument("--max-rounds", type=int, default=4)
    parser.add_argument("--tool-timeout", type=float, default=30.0)
    parser.add_argument("--prompt", help="non-interactive prompt")
    parser.add_argument(
        "--plan", metavar="FILE",
        help="multi-agent JSON task plan (runs AgentOrchestrator)")
    parser.add_argument("--max-tasks", type=int, default=8)
    parser.add_argument("--run-log", metavar="FILE",
                        help="write the multi-agent run log JSON here")
    parser.add_argument(
        "--continue-on-error", action="store_true",
        help="keep running independent tasks after a task fails")
    parser.add_argument(
        "--allow-remote-tools", action="store_true",
        help="approve all MCP tools for this non-interactive run")
    args = parser.parse_args(argv)
    if args.max_rounds < 1 or args.max_rounds > 20:
        parser.error("--max-rounds must be 1-20")
    if args.max_tasks < 1 or args.max_tasks > 64:
        parser.error("--max-tasks must be 1-64")
    if args.plan is not None and args.prompt is not None:
        parser.error("--plan and --prompt are mutually exclusive")
    if (args.prompt is not None or args.plan is not None) and \
            not args.allow_remote_tools:
        parser.error("non-interactive runs require --allow-remote-tools")

    cancel_event = threading.Event()

    def _request_cancel(signum, frame):
        cancel_event.set()
        print("\nCancellation requested after the current task/tool.", flush=True)

    try:
        signal.signal(signal.SIGINT, _request_cancel)
    except ValueError:
        pass  # Not running on the main thread (for example, under a host).

    mcp_env = dict(os.environ)
    mcp_env["NEXUS_BASE_URL"] = args.mcp_base_url
    if args.api_key:
        mcp_env["NEXUS_API_KEY"] = args.api_key
    client = MCPStdioClient(_default_server_command(), env=mcp_env)
    client.start()
    api = NexusClient(args.api_url, args.api_key, timeout=args.tool_timeout)
    try:
        def approve(request: AgentApprovalRequest) -> bool:
            if args.allow_remote_tools:
                return True
            print(f"\nTool: {request.server}/{request.remote_name}")
            print(json.dumps(dict(request.call.arguments),
                             ensure_ascii=False, indent=2))
            answer = input("Approve? [y/N] ").strip().lower()
            return answer in {"y", "yes"}

        agent = NexusMCPAgent(
            api, {"local": client}, approve,
            max_rounds=args.max_rounds,
            tool_timeout=args.tool_timeout)
        if args.plan is not None:
            try:
                payload = json.loads(
                    Path(args.plan).read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError) as error:
                raise MCPClientError(f"cannot read plan: {error}") from error
            tasks = tasks_from_plan(payload)

            def runner(task: AgentTask, completed):
                prompt = task.prompt
                if task.depends_on:
                    shared = []
                    for dependency in task.depends_on:
                        result = completed.get(dependency)
                        if result is not None and result.text:
                            shared.append(f"[{dependency}]\n{result.text}")
                    if shared:
                        prompt = (
                            "Shared results from prerequisite tasks:\n\n"
                            + "\n\n".join(shared)
                            + "\n\nTask:\n" + prompt)
                messages: list[dict[str, Any]] = []
                if task.role and task.role != "worker":
                    messages.append({
                        "role": "system",
                        "content": f"You are the {task.role} agent in a "
                                   "bounded multi-agent run.",
                    })
                messages.append({"role": "user", "content": prompt})
                return agent.run(
                    messages,
                    model=task.model,
                    max_tokens=task.max_tokens,
                    cancel_event=cancel_event)

            print(f"Running {len(tasks)} task(s); max_tasks={args.max_tasks}",
                  flush=True)
            orchestrator = AgentOrchestrator(
                runner,
                max_tasks=args.max_tasks,
                stop_on_error=not args.continue_on_error,
                cancel_event=cancel_event)
            run = orchestrator.run(tasks)
            for task in run.tasks:
                print(f"[{task.status}] {task.id} "
                      f"({task.elapsed_seconds:.2f}s)", flush=True)
                if task.status != "ok" and task.error:
                    print(f"    error: {task.error}", flush=True)
            if args.run_log:
                Path(args.run_log).write_text(run.to_json(), encoding="utf-8")
            print(run.to_json())
            failed = any(task.status != "ok" for task in run.tasks)
            return 1 if failed or run.cancelled else 0
        if args.prompt is None:
            print("NEXUS MCP agent. Type /quit to exit.")
            while True:
                try:
                    prompt = input("> ").strip()
                except EOFError:
                    break
                if not prompt or prompt == "/quit":
                    break
                result = agent.run(
                    [{"role": "user", "content": prompt}])
                print(result.chat.content)
        else:
            result = agent.run(
                [{"role": "user", "content": args.prompt}])
            print(result.chat.content)
    finally:
        client.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
