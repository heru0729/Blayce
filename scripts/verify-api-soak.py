"""Dependency-free NEXUS API soak test.

Starts the local API Server, drives concurrent health/models/status/chat/
completion/session/tool-error requests, records latency and process memory,
then stops the server. Intended for manual release validation.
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
from pathlib import Path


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
    access = 0x0400 | 0x0010  # PROCESS_QUERY_INFORMATION | PROCESS_VM_READ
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


class Client:
    def __init__(self, base: str, api_key: str, timeout: float):
        self.base = base
        self.api_key = api_key
        self.timeout = timeout

    def request(self, method: str, path: str,
                body: dict | None = None) -> tuple[int, dict | list | None]:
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
                return error.code, None


def run(args) -> int:
    server = Path(args.server).resolve()
    model = Path(args.model).resolve()
    if not server.exists():
        print(f"server not found: {server}", file=sys.stderr)
        return 2
    if not model.exists():
        print(f"model not found: {model}", file=sys.stderr)
        return 2
    port = args.port
    process = subprocess.Popen(
        [str(server), "--model", str(model),
         "--host", "127.0.0.1", "--port", str(port),
         "--api-key", args.api_key, "--context", str(args.context),
         "--workers", "4", "--backend", args.backend,
         "--max-generation-inflight", str(args.max_generation_inflight),
         "--generation-queue", str(args.generation_queue),
         "--generation-queue-timeout-ms",
         str(args.generation_queue_timeout_ms)],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    base = f"http://127.0.0.1:{port}"
    client = Client(base, args.api_key, args.request_timeout)
    try:
        for _ in range(100):
            try:
                status, _ = client.request("GET", "/health")
                if status == 200:
                    break
            except Exception:
                pass
            if process.poll() is not None:
                print("server exited during startup", file=sys.stderr)
                return 2
            time.sleep(0.1)
        else:
            print("server did not become healthy", file=sys.stderr)
            return 2

        _, models = client.request("GET", "/v1/models")
        model_id = "stories260K.gguf"
        if isinstance(models, dict) and models.get("data"):
            model_id = models["data"][0].get("id", model_id)

        counters = {
            "requests": 0,
            "failures": 0,
            "expected_tool_errors": 0,
            "expected_backpressure": 0,
            "valid_tool_calls": 0,
            "sessions_created": 0,
            "latencies": [],
            "status_counts": {},
            "errors": [],
        }
        lock = threading.Lock()
        deadline = time.monotonic() + args.duration

        def is_backpressure(payload, status: int) -> bool:
            if status != 503 or not isinstance(payload, dict):
                return False
            error = payload.get("error")
            return isinstance(error, dict) and \
                error.get("type") == "server_busy"

        def record(ok: bool, elapsed: float, detail: str,
                   status: int | None = None) -> None:
            with lock:
                counters["requests"] += 1
                counters["latencies"].append(elapsed)
                if status is not None:
                    key = str(status)
                    counters["status_counts"][key] = \
                        counters["status_counts"].get(key, 0) + 1
                if not ok:
                    counters["failures"] += 1
                    if len(counters["errors"]) < 20:
                        counters["errors"].append(detail)

        def worker(worker_index: int) -> None:
            local = 0
            while time.monotonic() < deadline:
                local += 1
                mode = local % 8
                started = time.monotonic()
                try:
                    if mode == 0:
                        status, _ = client.request("GET", "/health")
                        record(status == 200, time.monotonic() - started,
                               f"health:{status}", status)
                    elif mode == 1:
                        status, _ = client.request("GET", "/v1/models")
                        record(status == 200, time.monotonic() - started,
                               f"models:{status}", status)
                    elif mode == 2:
                        status, _ = client.request(
                            "GET", f"/v1/models/{model_id}/status")
                        record(status == 200, time.monotonic() - started,
                               f"status:{status}", status)
                    elif mode in (3, 4):
                        status, payload = client.request(
                            "POST", "/v1/completions",
                            {"prompt": "Once upon a time", "max_tokens": 2,
                             "temperature": 0})
                        if is_backpressure(payload, status):
                            with lock:
                                counters["expected_backpressure"] += 1
                            record(True, time.monotonic() - started,
                                   "completion:503-backpressure", status)
                        else:
                            record(status == 200, time.monotonic() - started,
                                   f"completion:{status}", status)
                    elif mode == 5:
                        status, payload = client.request(
                            "POST", "/v1/chat/completions",
                            {"messages": [{"role": "user", "content": "a"}],
                             "max_tokens": 2, "temperature": 0})
                        if is_backpressure(payload, status):
                            with lock:
                                counters["expected_backpressure"] += 1
                            record(True, time.monotonic() - started,
                                   "chat:503-backpressure", status)
                        else:
                            record(status == 200, time.monotonic() - started,
                                   f"chat:{status}", status)
                    elif mode == 6:
                        status, created = client.request(
                            "POST", "/v1/sessions", {})
                        if status != 200 or not isinstance(created, dict):
                            record(False, time.monotonic() - started,
                                   f"session-create:{status}", status)
                            continue
                        session_id = created["id"]
                        with lock:
                            counters["sessions_created"] += 1
                        status, _ = client.request(
                            "POST", f"/v1/sessions/{session_id}/messages",
                            {"role": "user", "content": "a"})
                        record(status == 200, time.monotonic() - started,
                               f"session-message:{status}", status)
                        status, _ = client.request(
                            "DELETE", f"/v1/sessions/{session_id}")
                        record(status == 200, time.monotonic() - started,
                               f"session-delete:{status}", status)
                    else:
                        status, payload = client.request(
                            "POST", "/v1/chat/completions",
                            {"messages": [{"role": "user", "content": "a"}],
                             "max_tokens": 1,
                             "tools": [{"type": "function", "function": {
                                 "name": "clock",
                                 "parameters": {"type": "object",
                                                "properties": {}}}}],
                             "tool_choice": "required"})
                        if status == 422:
                            with lock:
                                counters["expected_tool_errors"] += 1
                            record(True, time.monotonic() - started,
                                   "tool:422", status)
                        elif is_backpressure(payload, status):
                            with lock:
                                counters["expected_backpressure"] += 1
                            record(True, time.monotonic() - started,
                                   "tool:503-backpressure", status)
                        elif status == 200 and isinstance(payload, dict) and \
                                payload.get("nexus", {}).get(
                                    "tool_calling", {}).get(
                                        "auto_executed") is False and \
                                payload["choices"][0].get(
                                    "finish_reason") == "tool_calls":
                            with lock:
                                counters["valid_tool_calls"] += 1
                            record(True, time.monotonic() - started,
                                   "tool:200-validated", status)
                        else:
                            record(False, time.monotonic() - started,
                                   f"tool:{status}", status)
                except Exception as error:
                    record(False, time.monotonic() - started,
                           f"exception:{error}")
                time.sleep(args.interval)

        threads = [threading.Thread(target=worker, args=(index,),
                                    name=f"soak-{index}")
                   for index in range(args.threads)]
        started = time.monotonic()
        for thread in threads:
            thread.start()
        peak_working_set = 0
        while any(thread.is_alive() for thread in threads):
            _, peak = process_memory(process.pid)
            peak_working_set = max(peak_working_set, peak)
            time.sleep(1)
        for thread in threads:
            thread.join()
        elapsed = time.monotonic() - started
        working_set, reported_peak = process_memory(process.pid)
        latencies = sorted(counters["latencies"])
        summary = {
            "duration_seconds": round(elapsed, 2),
            "threads": args.threads,
            "backend": args.backend,
            "context": args.context,
            "model": model.name,
            "requests": counters["requests"],
            "failures": counters["failures"],
            "expected_tool_errors": counters["expected_tool_errors"],
            "expected_backpressure": counters["expected_backpressure"],
            "valid_tool_calls": counters["valid_tool_calls"],
            "sessions_created": counters["sessions_created"],
            "status_counts": counters["status_counts"],
            "latency_ms_p50": round(
                statistics.median(latencies) * 1000, 3) if latencies else 0,
            "latency_ms_p95": round(
                latencies[int(len(latencies) * 0.95)] * 1000, 3)
            if latencies else 0,
            "latency_ms_p99": round(
                latencies[min(len(latencies) - 1,
                              int(len(latencies) * 0.99))] * 1000, 3)
            if latencies else 0,
            "latency_ms_max": round(latencies[-1] * 1000, 3)
            if latencies else 0,
            "working_set_bytes": working_set,
            "peak_working_set_bytes": max(peak_working_set, reported_peak),
            "errors": counters["errors"],
        }
        print(json.dumps(summary, indent=2))
        return 0 if counters["failures"] == 0 else 1
    finally:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)


def main() -> int:
    parser = argparse.ArgumentParser(description="NEXUS API soak test")
    parser.add_argument("--server", default="build-verify-vk/server/nexus-server.exe")
    parser.add_argument("--model", default=str(
        Path(__file__).resolve().parents[1] /
        ".cache" / "models" / "stories260K.gguf"))
    parser.add_argument("--port", type=int, default=8110)
    parser.add_argument("--api-key", default="soak-secret")
    parser.add_argument("--context", type=int, default=512)
    parser.add_argument("--backend", default="cpu",
                        choices=["cpu", "vulkan", "auto"])
    parser.add_argument("--duration", type=float, default=1800)
    parser.add_argument("--threads", type=int, default=4)
    parser.add_argument("--interval", type=float, default=0.05)
    parser.add_argument("--request-timeout", type=float, default=30)
    parser.add_argument("--max-generation-inflight", type=int, default=1)
    parser.add_argument("--generation-queue", type=int, default=1)
    parser.add_argument("--generation-queue-timeout-ms", type=int,
                        default=2000)
    return run(parser.parse_args())


if __name__ == "__main__":
    raise SystemExit(main())
