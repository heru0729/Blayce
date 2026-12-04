"""Minimal dependency-free NEXUS API client.

This SDK intentionally exposes only server features that exist in this build:

- chat/completions (streaming and non-streaming)
- embeddings (server must be started with --embeddings pooled)
- in-memory stateful sessions
- model information/status
- health

It is not a tool-calling, MCP, or structured-output constrained-decoding SDK.
"""

from __future__ import annotations

import json
import urllib.error
import urllib.request
from dataclasses import dataclass
from typing import Any, Iterable, Iterator, Mapping, Sequence


class NexusAPIError(RuntimeError):
    def __init__(self, status: int, message: str, error_type: str = "",
                 body: Any = None):
        super().__init__(message)
        self.status = status
        self.error_type = error_type
        self.body = body


@dataclass
class ChatResult:
    content: str
    finish_reason: str
    model: str
    prompt_tokens: int
    completion_tokens: int
    raw: Mapping[str, Any]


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

    # ----------------------------------------------------------- completions
    def chat(self, messages: Sequence[Mapping[str, str]],
             model: str | None = None, **options: Any) -> ChatResult:
        body = {"messages": list(messages), **options}
        if model is not None:
            body["model"] = model
        raw = self._request("POST", "/v1/chat/completions", body)
        choice = raw["choices"][0]
        message = choice.get("message", {})
        usage = raw.get("usage", {})
        return ChatResult(
            content=str(message.get("content", "")),
            finish_reason=str(choice.get("finish_reason", "")),
            model=str(raw.get("model", "")),
            prompt_tokens=int(usage.get("prompt_tokens", 0)),
            completion_tokens=int(usage.get("completion_tokens", 0)),
            raw=raw,
        )

    def chat_stream(self, messages: Sequence[Mapping[str, str]],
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
