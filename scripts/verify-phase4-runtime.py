#!/usr/bin/env python3
"""Phase 4 real-model runtime, memory, context, and lifecycle checks.

Uses only local GGUF files. It never downloads a model and never deletes user
files. The script starts isolated local servers, records measured values, and
stops them. A scenario that cannot run is recorded as skipped/blocked rather
than passed.
"""

from __future__ import annotations

import argparse
import ctypes
import ctypes.wintypes
import json
import os
import statistics
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import Any

REPO = Path(__file__).resolve().parents[1]
MISTRAL = REPO / ".cache" / "models" / "mistral7b" / \
    "Mistral-7B-Instruct-v0.3-Q4_K_M.gguf"
STORIES15M = REPO / ".cache" / "models" / "stories15M.gguf"
STORIES260K = REPO / ".cache" / "models" / "stories260K.gguf"
TINYLLAMA = REPO / ".cache" / "models" / "tinyllama" / \
    "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf"
SERVER = REPO / "build-phase4-final" / "server" / "nexus-server.exe"


class PROCESS_MEMORY_COUNTERS(ctypes.Structure):
    _fields_ = [
        ("cb", ctypes.wintypes.DWORD),
        ("PageFaultCount", ctypes.wintypes.DWORD),
        ("PeakWorkingSetSize", ctypes.c_size_t),
        ("WorkingSetSize", ctypes.c_size_t),
        ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
        ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
        ("PagefileUsage", ctypes.c_size_t),
        ("PeakPagefileUsage", ctypes.c_size_t),
    ]


def process_memory(pid: int) -> tuple[int, int]:
    if os.name != "nt":
        return 0, 0
    access = 0x0400 | 0x0010
    handle = ctypes.windll.kernel32.OpenProcess(access, False, pid)
    if not handle:
        return 0, 0
    try:
        counters = PROCESS_MEMORY_COUNTERS()
        counters.cb = ctypes.sizeof(counters)
        if not ctypes.windll.psapi.GetProcessMemoryInfo(
                handle, ctypes.byref(counters), counters.cb):
            return 0, 0
        return int(counters.WorkingSetSize), int(counters.PeakWorkingSetSize)
    finally:
        ctypes.windll.kernel32.CloseHandle(handle)


def gpu_dedicated_bytes() -> int:
    if os.name != "nt":
        return 0
    command = ("Get-CimInstance "
               "Win32_PerfFormattedData_GPUPerformanceCounters_"
               "GPUAdapterMemory | Sort-Object DedicatedUsage -Descending | "
               "Select-Object -First 1 -ExpandProperty DedicatedUsage")
    try:
        output = subprocess.check_output(
            ["powershell", "-NoProfile", "-Command", command],
            text=True, timeout=20, stderr=subprocess.DEVNULL).strip()
        return int(output) if output else 0
    except (OSError, subprocess.SubprocessError, ValueError):
        return 0


class Client:
    def __init__(self, base: str, api_key: str, timeout: float = 300):
        self.base = base
        self.api_key = api_key
        self.timeout = timeout

    def request(self, method: str, path: str,
                body: dict | None = None) -> tuple[int, Any]:
        data = None
        headers = {"Accept": "application/json"}
        if body is not None:
            data = json.dumps(body).encode()
            headers["Content-Type"] = "application/json"
        if self.api_key:
            headers["Authorization"] = f"Bearer {self.api_key}"
        request = urllib.request.Request(
            self.base + path, data=data, method=method, headers=headers)
        try:
            with urllib.request.urlopen(request,
                                        timeout=self.timeout) as response:
                raw = response.read()
                return response.status, json.loads(raw) if raw else None
        except urllib.error.HTTPError as error:
            raw = error.read()
            try:
                return error.code, json.loads(raw) if raw else None
            except json.JSONDecodeError:
                return error.code, raw.decode("utf-8", errors="replace")


def model_id(client: Client) -> str:
    status, payload = client.request("GET", "/v1/models")
    if status == 200 and isinstance(payload, dict) and payload.get("data"):
        return str(payload["data"][0].get("id", ""))
    return ""


def chat(client: Client, prompt: str, max_tokens: int = 8,
         tools: list[dict[str, Any]] | None = None,
         tool_choice: Any = None) -> dict[str, Any]:
    body: dict[str, Any] = {
        "messages": [{"role": "user", "content": prompt}],
        "max_tokens": max_tokens,
        "temperature": 0,
        "top_p": 1,
    }
    if tools is not None:
        body["tools"] = tools
        body["tool_choice"] = tool_choice or "auto"
    started = time.perf_counter()
    status, payload = client.request("POST", "/v1/chat/completions", body)
    elapsed = (time.perf_counter() - started) * 1000.0
    text = ""
    finish = None
    meta: dict[str, Any] = {}
    if isinstance(payload, dict):
        try:
            text = str(payload["choices"][0]["message"].get("content") or "")
            finish = payload["choices"][0].get("finish_reason")
        except (KeyError, IndexError, TypeError):
            pass
        meta = payload.get("nexus") or {}
    return {"status": status, "elapsed_ms": round(elapsed, 3), "text": text,
            "finish": finish, "meta": meta, "body": payload}


class Server:
    def __init__(self, model: Path, backend: str, context: int,
                 port: int, threads: int = 8, gpu_layers: int = 0,
                 api_key: str = "phase4-runtime",
                 client_timeout: float = 300) -> None:
        self.model = model
        self.backend = backend
        self.context = context
        self.port = port
        self.threads = threads
        self.gpu_layers = gpu_layers
        self.api_key = api_key
        self.base = f"http://127.0.0.1:{port}"
        self.client = Client(self.base, api_key, timeout=client_timeout)
        self.process: subprocess.Popen[bytes] | None = None
        self.log_path = Path(os.environ.get("TEMP", ".")) / \
            f"nexus-phase4-runtime-{port}.log"

    def start(self) -> None:
        command = [
            str(SERVER), "--model", str(self.model),
            "--host", "127.0.0.1", "--port", str(self.port),
            "--api-key", self.api_key, "--context", str(self.context),
            "--backend", self.backend, "--threads", str(self.threads),
            "--rate-limit", "0",
        ]
        if self.gpu_layers:
            command += ["--gpu-layers", str(self.gpu_layers)]
        log = self.log_path.open("wb")
        self.process = subprocess.Popen(
            command, cwd=str(REPO), stdout=log, stderr=subprocess.STDOUT)
        deadline = time.monotonic() + 300
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                raise RuntimeError(
                    f"server exited with {self.process.returncode}; "
                    f"log={self.log_path}")
            try:
                status, _ = self.client.request("GET", "/health")
                if status == 200:
                    return
            except OSError:
                pass
            time.sleep(0.2)
        raise RuntimeError("server did not become healthy")

    def stop(self) -> None:
        if self.process is None:
            return
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=30)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait(timeout=10)
        self.process = None

    def memory(self) -> tuple[int, int]:
        if self.process is None:
            return 0, 0
        return process_memory(self.process.pid)


def wait_for_load(client: Client, model: str, timeout: float = 300) -> dict:
    deadline = time.monotonic() + timeout
    observed = []
    while time.monotonic() < deadline:
        status, payload = client.request(
            "GET", f"/v1/models/{model}/status")
        if status == 200 and isinstance(payload, dict):
            phase = str(payload.get("progress") or payload.get("state") or "")
            if phase and (not observed or observed[-1] != phase):
                observed.append(phase)
            if payload.get("state") in {"loaded", "error", "cancelled",
                                         "unloaded"}:
                payload["observed_phases"] = observed
                return payload
        time.sleep(0.05)
    return {"state": "timeout", "observed_phases": observed}


def summarize_chat(result: dict) -> dict[str, Any]:
    meta = result.get("meta") or {}
    return {
        "status": result["status"],
        "finish": result["finish"],
        "elapsed_ms": result["elapsed_ms"],
        "text": result["text"][:200],
        "prompt_tokens": meta.get("prompt_tokens"),
        "generated_tokens": meta.get("generated_tokens"),
        "ttft_ms": meta.get("ttft_ms"),
        "prefill_ms": meta.get("prefill_ms"),
        "decode_ms": meta.get("decode_ms"),
        "cached_prompt_tokens": meta.get("cached_prompt_tokens"),
        "prefill_tokens": meta.get("prefill_tokens"),
        "generation_tokens_per_second":
            meta.get("generation_tokens_per_second"),
    }


def scenario_cpu(args: argparse.Namespace) -> dict[str, Any]:
    server = Server(MISTRAL, "cpu", 2048, args.port, threads=8)
    result: dict[str, Any] = {"name": "mistral-cpu", "checks": []}
    gpu_before = gpu_dedicated_bytes()
    try:
        server.start()
        ws_start, peak_start = server.memory()
        mid = model_id(server.client)
        basic = chat(server.client, "What is 2+2? Answer briefly.", 16)
        ws_after_chat, peak_after_chat = server.memory()
        long = chat(server.client, "Write one short paragraph about the sea.",
                    32)
        ws_after_long, peak_after_long = server.memory()
        with ThreadPoolExecutor(max_workers=4) as pool:
            concurrent = list(pool.map(
                lambda index: chat(server.client, f"Request {index}: say hi.",
                                   4),
                range(4)))
        ws_after_concurrent, peak_after_concurrent = server.memory()
        node_status, node = server.client.request("GET", "/v1/node")
        failed_status, failed = server.client.request(
            "POST", "/v1/models/load",
            {"path": str(REPO / ".cache" / "models" / "missing-model.gguf")})
        after_failure = chat(server.client,
                             "After the failed load, are you still working?",
                             4)
        cancel_load_status, cancel_load = server.client.request(
            "POST", "/v1/models/load", {"path": str(MISTRAL)})
        cancel_status, cancel = server.client.request(
            "POST", "/v1/models/load/cancel")
        cancel_result = wait_for_load(server.client, mid, timeout=60)
        after_cancel = chat(server.client,
                            "After the cancel attempt, are you still working?",
                            4)
        unload_status, unload = server.client.request(
            "POST", "/v1/models/unload", {})
        after_unload = chat(server.client, "Are you still loaded?", 4)
        reload_status, reload = server.client.request(
            "POST", "/v1/models/load", {"path": str(MISTRAL)})
        reload_result = wait_for_load(server.client, mid, timeout=120)
        after_reload = chat(server.client, "After reload, what is 3+3?", 24)
        server.client.request("POST", "/v1/models/unload", {})
        result["gpu_dedicated_before"] = gpu_before
        result["gpu_dedicated_after"] = gpu_dedicated_bytes()
        result["node"] = node if node_status == 200 else None
        result["checks"] = [
            {"name": "startup_memory", "working_set": ws_start,
             "peak": peak_start},
            {"name": "basic_chat", **summarize_chat(basic),
             "working_set": ws_after_chat,
             "text_ok": "4" in basic["text"] or "four" in
                        basic["text"].lower()},
            {"name": "long_generation", **summarize_chat(long),
             "working_set": ws_after_long},
            {"name": "concurrent_4x", "statuses": [x["status"]
                                                    for x in concurrent],
             "latencies_ms": [x["elapsed_ms"] for x in concurrent],
             "all_200": all(x["status"] == 200 for x in concurrent),
             "working_set": ws_after_concurrent},
            {"name": "invalid_load_keeps_old_model",
             "load_status": failed_status,
             "load_error": failed,
             "chat_status": after_failure["status"],
             "chat_text": after_failure["text"][:120]},
            {"name": "cancel_loading_keeps_old_model",
             "load_status": cancel_load_status,
             "cancel_status": cancel_status,
             "cancel_body": cancel,
             "result_state": cancel_result.get("state"),
             "phases": cancel_result.get("observed_phases"),
             "chat_status": after_cancel["status"]},
            {"name": "unload_returns_503",
             "unload_status": unload_status,
             "chat_status": after_unload["status"],
             "chat_error": after_unload["body"]},
            {"name": "reload_and_chat",
             "load_status": reload_status,
             "result_state": reload_result.get("state"),
             "chat_status": after_reload["status"],
             "text_ok": "6" in after_reload["text"] or "six" in
                        after_reload["text"].lower(),
             "chat": summarize_chat(after_reload)},
        ]
        return result
    except Exception as error:
        result["error"] = f"{type(error).__name__}: {error}"
        result["server_log_tail"] = server.log_path.read_text(
            encoding="utf-8", errors="replace").splitlines()[-20:] \
            if server.log_path.exists() else []
        return result
    finally:
        server.stop()


def scenario_vulkan(args: argparse.Namespace) -> dict[str, Any]:
    server = Server(MISTRAL, "vulkan", 2048, args.port + 1, threads=8)
    result: dict[str, Any] = {"name": "mistral-vulkan", "checks": []}
    gpu_before = gpu_dedicated_bytes()
    try:
        server.start()
        ws_start, peak_start = server.memory()
        gpu_loaded = gpu_dedicated_bytes()
        mid = model_id(server.client)
        basic = chat(server.client, "What is 2+2? Answer briefly.", 16)
        ws_after_chat, peak_after_chat = server.memory()
        gpu_after_chat = gpu_dedicated_bytes()
        long_prompt = "The quick brown fox jumps over the lazy dog. " * 80
        long_context = chat(server.client,
                            long_prompt + "\nSummarize the repeated text in "
                                          "one sentence.", 16)
        ws_after_long, peak_after_long = server.memory()
        gpu_after_long = gpu_dedicated_bytes()
        with ThreadPoolExecutor(max_workers=4) as pool:
            concurrent = list(pool.map(
                lambda index: chat(server.client, f"Request {index}: say hi.",
                                   4),
                range(4)))
        ws_after_concurrent, peak_after_concurrent = server.memory()
        gpu_after_concurrent = gpu_dedicated_bytes()
        switch_status, switch = server.client.request(
            "POST", "/v1/models/load", {"path": str(TINYLLAMA)})
        switch_result = wait_for_load(
            server.client, "tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf",
            timeout=180)
        tiny_chat = chat(server.client, "Once upon a time", 4)
        back_status, back = server.client.request(
            "POST", "/v1/models/load", {"path": str(MISTRAL)})
        back_result = wait_for_load(server.client, mid, timeout=180)
        back_retry = None
        if back_result.get("state") != "loaded":
            server.client.request("POST", "/v1/models/unload", {})
            retry_status, retry = server.client.request(
                "POST", "/v1/models/load", {"path": str(MISTRAL)})
            retry_result = wait_for_load(server.client, mid, timeout=180)
            back_retry = {
                "unload_before_retry": True,
                "load_status": retry_status,
                "state": retry_result.get("state"),
                "error": retry_result.get("error"),
                "phases": retry_result.get("observed_phases"),
            }
        back_chat = chat(server.client, "After switching back, what is 5+5?",
                         16)
        ws_after_switch, peak_after_switch = server.memory()
        gpu_after_switch = gpu_dedicated_bytes()
        server.client.request("POST", "/v1/models/unload", {})
        result["gpu_dedicated_before"] = gpu_before
        result["gpu_dedicated_loaded"] = gpu_loaded
        result["checks"] = [
            {"name": "startup_memory", "working_set": ws_start,
             "peak": peak_start, "gpu_dedicated": gpu_loaded},
            {"name": "basic_chat", **summarize_chat(basic),
             "working_set": ws_after_chat,
             "gpu_dedicated": gpu_after_chat,
             "text_ok": "4" in basic["text"] or "four" in
                        basic["text"].lower()},
            {"name": "long_context_2048", **summarize_chat(long_context),
             "working_set": ws_after_long,
             "gpu_dedicated": gpu_after_long},
            {"name": "concurrent_4x", "statuses": [x["status"]
                                                    for x in concurrent],
             "latencies_ms": [x["elapsed_ms"] for x in concurrent],
             "all_200": all(x["status"] == 200 for x in concurrent),
             "working_set": ws_after_concurrent,
             "gpu_dedicated": gpu_after_concurrent},
            {"name": "switch_to_tinyllama",
             "load_status": switch_status,
             "result": switch_result.get("state"),
             "error": switch_result.get("error"),
             "phases": switch_result.get("observed_phases"),
             "chat_status": tiny_chat["status"]},
            {"name": "switch_back_to_mistral",
             "load_status": back_status,
             "result": back_result.get("state"),
             "error": back_result.get("error"),
             "phases": back_result.get("observed_phases"),
             "retry_after_unload": back_retry,
             "chat_status": back_chat["status"],
             "text_ok": "10" in back_chat["text"] or "ten" in
                        back_chat["text"].lower(),
             "working_set": ws_after_switch,
             "gpu_dedicated": gpu_after_switch},
        ]
        return result
    except Exception as error:
        result["error"] = f"{type(error).__name__}: {error}"
        result["server_log_tail"] = server.log_path.read_text(
            encoding="utf-8", errors="replace").splitlines()[-20:] \
            if server.log_path.exists() else []
        return result
    finally:
        server.stop()


def scenario_hybrid(args: argparse.Namespace) -> dict[str, Any]:
    server = Server(MISTRAL, "vulkan", 8192, args.port + 2, threads=8,
                    gpu_layers=8, client_timeout=900)
    result: dict[str, Any] = {"name": "mistral-hybrid-8of32", "checks": []}
    gpu_before = gpu_dedicated_bytes()
    try:
        server.start()
        ws_start, peak_start = server.memory()
        gpu_loaded = gpu_dedicated_bytes()
        mid = model_id(server.client)
        basic = chat(server.client, "What is 2+2? Answer briefly.", 16)
        ws_after_chat, peak_after_chat = server.memory()
        gpu_after_chat = gpu_dedicated_bytes()
        long_prompt = "The quick brown fox jumps over the lazy dog. " * 100
        long_context = chat(
            server.client,
            long_prompt + "\nAnswer with the first word of the repeated text.",
            8)
        ws_after_long, peak_after_long = server.memory()
        gpu_after_long = gpu_dedicated_bytes()
        long_generation = chat(server.client, "Count from 1 to 20.", 32)
        server.client.request("POST", "/v1/models/unload", {})
        result["gpu_dedicated_before"] = gpu_before
        result["gpu_dedicated_loaded"] = gpu_loaded
        result["checks"] = [
            {"name": "startup_memory", "working_set": ws_start,
             "peak": peak_start, "gpu_dedicated": gpu_loaded},
            {"name": "basic_chat", **summarize_chat(basic),
             "working_set": ws_after_chat,
             "gpu_dedicated": gpu_after_chat,
             "text_ok": "4" in basic["text"] or "four" in
                        basic["text"].lower()},
            {"name": "long_context_8192", **summarize_chat(long_context),
             "working_set": ws_after_long,
             "gpu_dedicated": gpu_after_long},
            {"name": "long_generation_32", **summarize_chat(long_generation)},
        ]
        return result
    except Exception as error:
        result["error"] = f"{type(error).__name__}: {error}"
        result["server_log_tail"] = server.log_path.read_text(
            encoding="utf-8", errors="replace").splitlines()[-20:] \
            if server.log_path.exists() else []
        return result
    finally:
        server.stop()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8140)
    parser.add_argument("--scenario", default="all",
                        choices=["all", "cpu", "vulkan", "hybrid"])
    parser.add_argument("--out", default="")
    args = parser.parse_args()
    for path in (SERVER, MISTRAL, TINYLLAMA):
        if not path.exists():
            print(f"missing required local file: {path}", file=sys.stderr)
            return 2
    scenarios = []
    if args.scenario in ("all", "cpu"):
        scenarios.append(("cpu", scenario_cpu))
    if args.scenario in ("all", "vulkan"):
        scenarios.append(("vulkan", scenario_vulkan))
    if args.scenario in ("all", "hybrid"):
        scenarios.append(("hybrid", scenario_hybrid))
    results = []
    for name, function in scenarios:
        print(f"running {name}...", file=sys.stderr, flush=True)
        result = function(args)
        results.append(result)
        print(json.dumps(result, indent=2, ensure_ascii=False))
    summary = {
        "date": time.strftime("%Y-%m-%dT%H:%M:%S%z"),
        "models": {
            "mistral": str(MISTRAL),
            "stories15M": str(STORIES15M),
        },
        "scenarios": results,
    }
    if args.out:
        Path(args.out).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out).write_text(
            json.dumps(summary, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8")
    return 0 if all("error" not in item for item in results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
