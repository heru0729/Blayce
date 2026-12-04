#!/usr/bin/env python3
"""Approval-gated tool-loop example.

This requires an instruction model that actually emits a tool call. If the
model returns no call, the example prints the ordinary answer. It never
executes an unapproved tool and never fabricates a tool result.
"""

from __future__ import annotations

import argparse
import datetime as dt
import os
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "sdk" / "python"))

from nexus_client import (  # noqa: E402
    NexusAPIError,
    NexusClient,
    ToolApprovalError,
    ToolLoopLimitError,
    ToolTimeoutError,
)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url",
                        default=os.environ.get("NEXUS_BASE_URL",
                                               "http://127.0.0.1:8080"))
    parser.add_argument("--api-key",
                        default=os.environ.get("NEXUS_API_KEY", "change-me"))
    parser.add_argument("--prompt",
                        default="What time is it? Use the clock tool.")
    args = parser.parse_args()
    client = NexusClient(args.base_url, api_key=args.api_key)
    tools = [{
        "type": "function",
        "function": {
            "name": "clock",
            "description": "Read the current local time.",
            "parameters": {"type": "object", "properties": {}},
        },
    }]

    def approve(call) -> bool:
        print(f"approve {call.name} {dict(call.arguments)}? [y/N] ", end="")
        return input().strip().lower() in {"y", "yes"}

    def execute(call):
        if call.name != "clock":
            raise RuntimeError(f"unexpected tool: {call.name}")
        return {"time": dt.datetime.now().astimezone().isoformat(
            timespec="seconds")}

    try:
        result = client.run_tool_loop(
            [{"role": "user", "content": args.prompt}],
            tools,
            execute,
            approve=approve,
            max_rounds=3,
            tool_timeout=10,
        )
        print("executions:", len(result.executions))
        print("final:", result.chat.content)
    except ToolApprovalError as error:
        print(f"denied: {error.call.name}")
    except ToolTimeoutError as error:
        print(f"timeout: {error.call.name}")
    except ToolLoopLimitError as error:
        print(f"round limit: {error.rounds}")
    except NexusAPIError as error:
        print(f"NEXUS API error {error.status} ({error.error_type}): "
              f"{error}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
