"""Minimal dependency-free NEXUS API client.

This SDK intentionally exposes only server features that exist in this build:

- chat/completions (streaming and non-streaming)
- multi-turn tool-call requests and tool result messages (caller executes)
- embeddings (server must be started with --embeddings pooled)
- stateful sessions
- model information/status
- health

Tool execution is caller-controlled. ``run_tool_loop`` requires an explicit
approval callback and never executes a model-requested tool by itself.
"""

from __future__ import annotations

import json
import queue
import threading
import time
import urllib.error
import urllib.request
from dataclasses import dataclass, field
from typing import Any, Callable, Iterable, Iterator, Mapping, Sequence


class NexusAPIError(RuntimeError):
    def __init__(self, status: int, message: str, error_type: str = "",
                 body: Any = None):
        super().__init__(message)
        self.status = status
        self.error_type = error_type
        self.body = body


class ToolError(RuntimeError):
    """Base class for approval-gated tool execution failures."""


class ToolApprovalError(ToolError):
    def __init__(self, call: "ToolCall"):
        super().__init__(f"tool call was not approved: {call.name}")
        self.call = call


class ToolExecutionError(ToolError):
    def __init__(self, call: "ToolCall", message: str):
        super().__init__(f"tool execution failed for {call.name}: {message}")
        self.call = call


class ToolTimeoutError(ToolError):
    def __init__(self, call: "ToolCall", timeout: float):
        super().__init__(f"tool execution timed out after {timeout:.1f}s: "
                         f"{call.name}")
        self.call = call
        self.timeout = timeout


class ToolCancelledError(ToolError):
    pass


class ToolLoopLimitError(ToolError):
    def __init__(self, rounds: int, last: "ChatResult | None" = None):
        super().__init__(f"tool loop exceeded {rounds} rounds")
        self.rounds = rounds
        self.last = last


@dataclass(frozen=True)
class ToolCall:
    id: str
    name: str
    arguments: Mapping[str, Any]
    raw_arguments: str = ""

    @classmethod
    def from_message(cls, value: Mapping[str, Any]) -> "ToolCall":
        function = value.get("function")
        if not isinstance(function, Mapping):
            function = {}
        name = str(function.get("name", value.get("name", "")))
        raw_arguments = function.get("arguments", value.get("arguments", "{}"))
        if isinstance(raw_arguments, str):
            try:
                parsed = json.loads(raw_arguments or "{}")
            except json.JSONDecodeError:
                parsed = {}
            raw = raw_arguments
        elif isinstance(raw_arguments, Mapping):
            parsed = dict(raw_arguments)
            raw = json.dumps(parsed, ensure_ascii=False)
        else:
            parsed = {}
            raw = "{}"
        if not isinstance(parsed, Mapping):
            parsed = {}
            raw = "{}"
        return cls(
            id=str(value.get("id", "")),
            name=name,
            arguments=dict(parsed),
            raw_arguments=raw,
        )


@dataclass
class ChatResult:
    content: str
    finish_reason: str
    model: str
    prompt_tokens: int
    completion_tokens: int
    raw: Mapping[str, Any]
    message: Mapping[str, Any] = field(default_factory=dict)
    tool_calls: tuple[ToolCall, ...] = ()


@dataclass(frozen=True)
class ToolExecution:
    call: ToolCall
    result: Any
    duration_ms: float
    error: str = ""


@dataclass
class ToolLoopResult:
    chat: ChatResult
    messages: list[dict[str, Any]]
    executions: list[ToolExecution] = field(default_factory=list)


def assistant_tool_message(result: ChatResult) -> dict[str, Any]:
    """Build the assistant message required for a tool-result follow-up."""
    message = {
        "role": "assistant",
        "content": result.content if result.content else None,
        "tool_calls": result.message.get("tool_calls", []),
    }
    return message


def tool_result_message(call: ToolCall | str, content: Any,
                        name: str | None = None) -> dict[str, Any]:
    """Build a safe tool result message without executing anything."""
    call_id = call.id if isinstance(call, ToolCall) else str(call)
    if not call_id:
        raise ValueError("tool_call_id must not be empty")
    if not isinstance(content, str):
        content = json.dumps(content, ensure_ascii=False)
    message: dict[str, Any] = {
        "role": "tool",
        "tool_call_id": call_id,
        "content": content,
    }
    tool_name = name or (call.name if isinstance(call, ToolCall) else None)
    if tool_name:
        message["name"] = tool_name
    return message


def _execute_with_timeout(
    executor: Callable[[ToolCall], Any],
    call: ToolCall,
    timeout: float,
    cancel_event: threading.Event | None,
) -> Any:
    if timeout <= 0:
        raise ValueError("tool timeout must be positive")
    if cancel_event is not None and cancel_event.is_set():
        raise ToolCancelledError("tool execution was cancelled")
    result_queue: queue.Queue[tuple[bool, Any]] = queue.Queue(maxsize=1)

    def run() -> None:
        try:
            result_queue.put((True, executor(call)))
        except BaseException as error:  # forwarded to the caller
            result_queue.put((False, error))

    worker = threading.Thread(target=run, name="nexus-tool",
                              daemon=True)
    worker.start()
    try:
        ok, value = result_queue.get(timeout=timeout)
    except queue.Empty:
        raise ToolTimeoutError(call, timeout) from None
    if cancel_event is not None and cancel_event.is_set():
        raise ToolCancelledError("tool execution was cancelled")
    if not ok:
        raise ToolExecutionError(call, str(value)) from value
    return value


class NexusClient:
    def __init__(self, base_url: str = "http://127.0.0.1:8080",
                 api_key: str | None = None,
                 timeout: float = 120.0):
        self.base_url = base_url.rstrip("/")
        self.api_key = api_key
        self.timeout = timeout

    # ------------------------------------------------------------------ HTTP
    def _headers(self, json_body: bool) -> dict[str, str]:
        headers = {"Accept": "application/json"}
        if json_body:
            headers["Content-Type"] = "application/json"
        if self.api_key:
            headers["Authorization"] = f"Bearer {self.api_key}"
        return headers

    def _request(self, method: str, path: str,
                 body: Mapping[str, Any] | None = None) -> Any:
        data = None
        if body is not None:
            data = json.dumps(body).encode("utf-8")
        request = urllib.request.Request(
            self.base_url + path, data=data, method=method,
            headers=self._headers(body is not None))
        try:
            with urllib.request.urlopen(request,
                                        timeout=self.timeout) as response:
                payload = response.read()
                if not payload:
                    return None
                return json.loads(payload.decode("utf-8"))
        except urllib.error.HTTPError as error:
            payload = error.read()
            try:
                parsed = json.loads(payload.decode("utf-8"))
            except Exception:
                parsed = payload.decode("utf-8", errors="replace")
            message = str(parsed)
            error_type = ""
            if isinstance(parsed, dict):
                detail = parsed.get("error", parsed)
                if isinstance(detail, dict):
                    message = str(detail.get("message", detail))
                    error_type = str(detail.get("type", ""))
            raise NexusAPIError(error.code, message, error_type,
                                parsed) from None

    # --------------------------------------------------------------- health
    def health(self) -> Mapping[str, Any]:
        return self._request("GET", "/health")

    # --------------------------------------------------------------- models
    def models(self) -> Mapping[str, Any]:
        return self._request("GET", "/v1/models")

    def model(self, model_id: str) -> Mapping[str, Any]:
        return self._request("GET", f"/v1/models/{model_id}")

    def model_status(self, model_id: str) -> Mapping[str, Any]:
        return self._request("GET", f"/v1/models/{model_id}/status")

    def load_model(self, path: str) -> Mapping[str, Any]:
        return self._request("POST", "/v1/models/load", {"path": path})

    def unload_model(self) -> Mapping[str, Any]:
        return self._request("POST", "/v1/models/unload", {})

    def cancel_model_load(self) -> Mapping[str, Any]:
        return self._request("POST", "/v1/models/load/cancel", {})

    # ----------------------------------------------------------- completions
    def chat(self, messages: Sequence[Mapping[str, Any]],
             model: str | None = None,
             tools: Sequence[Mapping[str, Any]] | None = None,
             **options: Any) -> ChatResult:
        body: dict[str, Any] = {"messages": list(messages), **options}
        if model is not None:
            body["model"] = model
        if tools is not None:
            body["tools"] = list(tools)
        raw = self._request("POST", "/v1/chat/completions", body)
        choice = raw["choices"][0]
        message = choice.get("message", {}) or {}
        usage = raw.get("usage", {}) or {}
        calls = tuple(
            ToolCall.from_message(value)
            for value in (message.get("tool_calls") or [])
            if isinstance(value, Mapping))
        return ChatResult(
            content=str(message.get("content") or ""),
            finish_reason=str(choice.get("finish_reason", "")),
            model=str(raw.get("model", "")),
            prompt_tokens=int(usage.get("prompt_tokens", 0)),
            completion_tokens=int(usage.get("completion_tokens", 0)),
            raw=raw,
            message=message,
            tool_calls=calls,
        )

    def run_tool_loop(
        self,
        messages: Sequence[Mapping[str, Any]],
        tools: Sequence[Mapping[str, Any]],
        executor: Callable[[ToolCall], Any],
        approve: Callable[[ToolCall], bool] | None = None,
        *,
        model: str | None = None,
        max_rounds: int = 4,
        tool_timeout: float = 30.0,
        cancel_event: threading.Event | None = None,
        **options: Any,
    ) -> ToolLoopResult:
        """Run a caller-approved tool loop with bounded rounds and timeouts.

        ``approve`` is required for every call. With no callback, execution is
        denied. The executor result is converted to text/JSON and sent back as
        a ``tool`` message; the model never receives fabricated results.
        """
        if not callable(executor):
            raise TypeError("executor must be callable")
        if max_rounds < 1 or max_rounds > 20:
            raise ValueError("max_rounds must be between 1 and 20")
        conversation: list[dict[str, Any]] = [dict(message)
                                               for message in messages]
        executions: list[ToolExecution] = []
        last: ChatResult | None = None
        for _ in range(max_rounds):
            if cancel_event is not None and cancel_event.is_set():
                raise ToolCancelledError("tool loop was cancelled")
            last = self.chat(conversation, model=model, tools=tools,
                             **options)
            if not last.tool_calls:
                return ToolLoopResult(last, conversation, executions)
            if approve is None:
                raise ToolApprovalError(last.tool_calls[0])
            for call in last.tool_calls:
                if not approve(call):
                    raise ToolApprovalError(call)
            conversation.append(assistant_tool_message(last))
            for call in last.tool_calls:
                started = time.perf_counter()
                try:
                    value = _execute_with_timeout(
                        executor, call, tool_timeout, cancel_event)
                except ToolError as error:
                    executions.append(ToolExecution(
                        call, None, (time.perf_counter() - started) * 1000.0,
                        str(error)))
                    raise
                duration = (time.perf_counter() - started) * 1000.0
                executions.append(ToolExecution(call, value, duration))
                conversation.append(tool_result_message(call, value))
        raise ToolLoopLimitError(max_rounds, last)

    def chat_stream(self, messages: Sequence[Mapping[str, Any]],
                    model: str | None = None,
                    **options: Any) -> Iterator[str]:
        body = {"messages": list(messages), "stream": True, **options}
        if model is not None:
            body["model"] = model
        request = urllib.request.Request(
            self.base_url + "/v1/chat/completions",
            data=json.dumps(body).encode("utf-8"),
            method="POST", headers=self._headers(True))
        try:
            response = urllib.request.urlopen(request, timeout=self.timeout)
        except urllib.error.HTTPError as error:
            payload = error.read().decode("utf-8", errors="replace")
            raise NexusAPIError(error.code, payload) from None
        with response:
            for raw_line in response:
                line = raw_line.decode("utf-8", errors="replace").strip()
                if not line.startswith("data:"):
                    continue
                data = line[5:].strip()
                if data == "[DONE]":
                    break
                try:
                    event = json.loads(data)
                except json.JSONDecodeError:
                    continue
                choice = (event.get("choices") or [{}])[0]
                delta = choice.get("delta") or {}
                text = delta.get("content")
                if text:
                    yield str(text)

    # ------------------------------------------------------------ embeddings
    def embeddings(self, input: str | Sequence[str],
                   model: str | None = None) -> Mapping[str, Any]:
        body: dict[str, Any] = {"input": input}
        if model is not None:
            body["model"] = model
        return self._request("POST", "/v1/embeddings", body)

    # --------------------------------------------------------------- sessions
    def create_session(self, model: str | None = None,
                       system_prompt: str | None = None) -> Mapping[str, Any]:
        body: dict[str, Any] = {}
        if model is not None:
            body["model"] = model
        if system_prompt is not None:
            body["system_prompt"] = system_prompt
        return self._request("POST", "/v1/sessions", body)

    def sessions(self) -> Mapping[str, Any]:
        return self._request("GET", "/v1/sessions")

    def session(self, session_id: str) -> Mapping[str, Any]:
        return self._request("GET", f"/v1/sessions/{session_id}")

    def add_message(self, session_id: str, role: str,
                    content: str) -> Mapping[str, Any]:
        return self._request(
            "POST", f"/v1/sessions/{session_id}/messages",
            {"role": role, "content": content})

    def session_chat(self, session_id: str, prompt: str,
                     max_tokens: int = 128) -> Mapping[str, Any]:
        return self._request(
            "POST", f"/v1/sessions/{session_id}/completions",
            {"prompt": prompt, "max_tokens": max_tokens})

    def delete_session(self, session_id: str) -> Mapping[str, Any]:
        return self._request("DELETE", f"/v1/sessions/{session_id}")
