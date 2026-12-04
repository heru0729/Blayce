#!/usr/bin/env python3
"""Basic NEXUS chat example using the Python SDK.

Requires a running NEXUS API Server. It never starts a server or downloads a
model.

  python examples/python/basic_chat.py --prompt "Once upon a time"
"""

from __future__ import annotations

import argparse
import os
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "sdk" / "python"))

from nexus_client import NexusAPIError, NexusClient  # noqa: E402


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url",
                        default=os.environ.get("NEXUS_BASE_URL",
                                               "http://127.0.0.1:8080"))
    parser.add_argument("--api-key",
                        default=os.environ.get("NEXUS_API_KEY", "change-me"))
    parser.add_argument("--prompt", default="Once upon a time")
    parser.add_argument("--max-tokens", type=int, default=16)
    args = parser.parse_args()
    client = NexusClient(args.base_url, api_key=args.api_key)
    try:
        health = client.health()
        print("health:", health.get("status"))
        result = client.chat(
            [{"role": "user", "content": args.prompt}],
            max_tokens=args.max_tokens,
            temperature=0,
        )
        print("finish:", result.finish_reason)
        print("text:", result.content)
    except NexusAPIError as error:
        print(f"NEXUS API error {error.status} ({error.error_type}): "
              f"{error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
