"""ConPTY/winpty smoke test for the NEXUS interactive TUI.

Requirements (not bundled with NEXUS):
  python -m pip install pywinpty pyte

Run:
  python scripts/verify-tui-conpty.py --exe build/cli/nexus.exe \
      --model C:/models/stories260K.gguf

Exit codes: 0 PASS, 1 FAIL, 2 SKIP (missing pywinpty/pyte).
"""

from __future__ import annotations

import argparse
import pathlib
import shutil
import sys
import tempfile
import threading
import time

try:
    import pyte
    from winpty import PtyProcess
except Exception as error:  # pragma: no cover - environment dependent
    print(f"SKIP  pywinpty/pyte unavailable: {error}")
    raise SystemExit(2)


def screen_text(screen: pyte.Screen) -> str:
    return "\n".join(screen.display)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    parser.add_argument("--model", required=True)
    parser.add_argument("--width", type=int, default=100)
    parser.add_argument("--height", type=int, default=30)
    args = parser.parse_args()

    data = pathlib.Path(tempfile.mkdtemp(prefix="nexus-tui-conpty-"))
    screen = pyte.Screen(args.width, args.height)
    stream = pyte.Stream(screen)
    proc = PtyProcess.spawn(
        [str(pathlib.Path(args.exe).resolve()), "tui",
         "--data-dir", str(data), "--model", str(pathlib.Path(args.model).resolve()),
         "--max-tokens", "2", "--backend", "cpu",
         "--width", str(args.width), "--height", str(args.height)],
        dimensions=(args.height, args.width),
    )
    print(f"INFO  pid={proc.pid} data={data}")

    stop = False
    raw: list[str] = []

    def reader() -> None:
        while not stop:
            try:
                chunk = proc.read()
            except EOFError:
                break
            if chunk:
                raw.append(chunk)
                stream.feed(chunk)
            time.sleep(0.005)

    thread = threading.Thread(target=reader, daemon=True)
    thread.start()

    def wait_for(needle: str, timeout: float) -> bool:
        deadline = time.time() + timeout
        while time.time() < deadline:
            if needle in screen_text(screen):
                return True
            time.sleep(0.05)
        return False

    failures = 0
    try:
        if not wait_for("NEXUS", 20) or not wait_for("model: stories", 20):
            print("FAIL  full-screen header/model did not appear")
            failures += 1
        else:
            print("PASS  full-screen TUI startup")

        proc.write("/help\r")
        if wait_for("/benchmark", 5):
            print("PASS  keyboard command input and Enter")
        else:
            print("FAIL  /help did not render after Enter")
            failures += 1

        proc.write("Once upon a time\r")
        if wait_for("NEXUS>", 30) and wait_for("finish:", 30):
            print("PASS  prompt submission and streaming completion")
        else:
            print("FAIL  prompt generation did not complete")
            failures += 1

        proc.write("/exit\r")
        deadline = time.time() + 10
        while time.time() < deadline and proc.isalive():
            time.sleep(0.05)
        if proc.isalive():
            print("FAIL  /exit did not terminate the TUI")
            failures += 1
        else:
            print("PASS  /exit terminates the TUI")
    finally:
        stop = True
        try:
            proc.close()
        except Exception:
            pass
        shutil.rmtree(data, ignore_errors=True)
        if failures:
            print("---- screen ----")
            print(screen_text(screen))
            print("---- raw tail ----")
            print("".join(raw)[-2000:])

    if failures:
        print(f"TUI CONPTY VERIFICATION FAILED ({failures})")
        return 1
    print("TUI CONPTY VERIFICATION PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
