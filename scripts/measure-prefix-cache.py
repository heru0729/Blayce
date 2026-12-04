"""Repeatable tiny-model prefix-cache measurement for CPU/GPU/hybrid."""

from __future__ import annotations

import argparse
import json
import statistics
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path


def request(base: str, key: str, path: str, body=None):
    data = None
    headers = {"Accept": "application/json"}
    if body is not None:
        data = json.dumps(body).encode()
        headers["Content-Type"] = "application/json"
    if key:
        headers["Authorization"] = f"Bearer {key}"
    req = urllib.request.Request(base + path, data=data, headers=headers)
    with urllib.request.urlopen(req, timeout=60) as response:
        return json.loads(response.read())


def wait_health(base: str) -> None:
    for _ in range(100):
        try:
            if request(base, "", "/health").get("status") == "ok":
                return
        except Exception:
            pass
        time.sleep(0.1)
    raise RuntimeError("server did not become healthy")


def measure(args, mode: str, extra: list[str], cache: bool) -> dict:
    port = args.port
    command = [
        str(Path(args.server).resolve()),
        "--model", str(Path(args.model).resolve()),
        "--host", "127.0.0.1", "--port", str(port),
        "--api-key", args.api_key, "--context", str(args.context),
        "--backend", extra[0], "--workers", "2",
    ]
    command.extend(extra[1:])
    if not cache:
        command.append("--no-prefix-cache")
    process = subprocess.Popen(command, stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL)
    base = f"http://127.0.0.1:{port}"
    try:
        wait_health(base)
        ttfts = []
        cached = []
        prefills = []
        prompt_tokens = []
        for trial in range(args.trials):
            prefix = (
                f"Measurement {mode} cache={cache} trial={trial}. "
                "Once upon a time, there was a little girl named Lily. "
                "She lived near a small park and liked to read.")
            followup = prefix + " Once upon a time"
            request(base, args.api_key, "/v1/completions", {
                "prompt": prefix, "max_tokens": 4, "temperature": 0,
            })
            result = request(base, args.api_key, "/v1/completions", {
                "prompt": followup, "max_tokens": 4, "temperature": 0,
            })
            stats = result.get("nexus", {})
            ttfts.append(float(stats.get("ttft_ms", 0)))
            cached.append(int(stats.get("cached_prompt_tokens", 0)))
            prefills.append(int(stats.get("prefill_tokens", 0)))
            prompt_tokens.append(int(stats.get("prompt_tokens", 0)))
        total = sum(prompt_tokens)
        reused = sum(cached)
        return {
            "mode": mode,
            "cache": cache,
            "trials": args.trials,
            "ttft_ms_mean": round(statistics.mean(ttfts), 3),
            "ttft_ms_median": round(statistics.median(ttfts), 3),
            "ttft_ms_stdev": round(
                statistics.stdev(ttfts), 3) if len(ttfts) > 1 else 0.0,
            "cached_tokens_mean": round(statistics.mean(cached), 2),
            "prefill_tokens_mean": round(statistics.mean(prefills), 2),
            "prompt_tokens_mean": round(statistics.mean(prompt_tokens), 2),
            "reuse_percent": round(100.0 * reused / total, 2) if total else 0,
            "ttft_ms": [round(value, 3) for value in ttfts],
        }
    finally:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--server",
                        default="build-verify-vk/server/nexus-server.exe")
    parser.add_argument("--model",
                        default=".cache/models/stories260K.gguf")
    parser.add_argument("--port", type=int, default=8116)
    parser.add_argument("--api-key", default="perf-secret")
    parser.add_argument("--context", type=int, default=512)
    parser.add_argument("--trials", type=int, default=5)
    parser.add_argument("--output")
    args = parser.parse_args()
    modes = [
        ("cpu", ["cpu"]),
        ("full_gpu", ["vulkan", "--gpu-layers", "0"]),
        ("hybrid_1_of_5", ["vulkan", "--gpu-layers", "1"]),
    ]
    results = []
    for mode, extra in modes:
        for cache in (True, False):
            try:
                result = measure(args, mode, extra, cache)
                results.append(result)
                print(json.dumps(result), flush=True)
            except Exception as error:
                results.append({"mode": mode, "cache": cache,
                                "error": str(error)})
                print(json.dumps(results[-1]), flush=True)
    if args.output:
        Path(args.output).write_text(
            json.dumps(results, indent=2), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
