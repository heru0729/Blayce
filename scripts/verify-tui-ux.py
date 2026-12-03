"""Automated UX smoke checks for the NEXUS full-screen TUI.

This uses a Windows Pseudo Console (pywinpty) and a terminal emulator (pyte).
It validates the TUI state machine, not a human visual/IME acceptance.

Optional dependencies:
  python -m pip install pywinpty pyte

Exit codes: 0 PASS, 1 FAIL, 2 SKIP (missing pywinpty/pyte).
"""

from __future__ import annotations

import argparse
import pathlib
import re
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


class Session:
    def __init__(self, exe: pathlib.Path, model: pathlib.Path, width: int,
                 height: int, no_color: bool = False,
                 extra_args: list[str] | None = None):
        self.data = pathlib.Path(tempfile.mkdtemp(prefix="nexus-tui-ux-"))
        args = [
            str(exe), "tui", "--data-dir", str(self.data),
            "--models-dir", str(model.parent), "--model", str(model),
            "--backend", "cpu", "--max-tokens", "2",
            "--width", str(width), "--height", str(height),
        ]
        if extra_args:
            args.extend(extra_args)
        if no_color:
            args.append("--no-color")
        self.width = width
        self.height = height
        self.screen = pyte.Screen(width, height)
        self.stream = pyte.Stream(self.screen)
        self.raw: list[str] = []
        self.stop = False
        self.proc = PtyProcess.spawn(args, dimensions=(height, width))
        self.thread = threading.Thread(target=self._read, daemon=True)
        self.thread.start()

    def _read(self) -> None:
        while not self.stop:
            try:
                chunk = self.proc.read()
            except Exception:
                break
            if not chunk:
                time.sleep(0.005)
                continue
            self.raw.append(chunk)
            self.stream.feed(chunk)
            time.sleep(0.005)

    def text(self) -> str:
        return "\n".join(self.screen.display)

    def wait(self, needle: str, timeout: float = 5.0) -> bool:
        deadline = time.time() + timeout
        while time.time() < deadline:
            if needle in self.text():
                return True
            time.sleep(0.05)
        return False

    def wait_not(self, needle: str, timeout: float = 5.0) -> bool:
        deadline = time.time() + timeout
        while time.time() < deadline:
            if needle not in self.text():
                return True
            time.sleep(0.05)
        return False

    def write(self, text: str) -> None:
        self.proc.write(text)

    def raw_text(self) -> str:
        return "".join(self.raw)

    def close(self) -> None:
        self.stop = True
        try:
            self.proc.close()
        except Exception:
            pass
        shutil.rmtree(self.data, ignore_errors=True)


def expect(name: str, condition: bool, session: Session | None = None) -> int:
    if condition:
        print(f"PASS  {name}")
        return 0
    print(f"FAIL  {name}")
    if session is not None:
        print("---- screen ----")
        print(session.text())
        print("---- raw tail ----")
        print("".join(session.raw)[-2000:])
    return 1


def wait_generation(session: Session, tag: str, timeout: float = 60.0) -> bool:
    marker = f"You> {tag}"
    deadline = time.time() + timeout
    while time.time() < deadline:
        text = session.text()
        position = text.rfind(marker)
        if position >= 0 and "finish:" in text[position + len(marker):]:
            return True
        time.sleep(0.1)
    return False


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    parser.add_argument("--model", required=True)
    args = parser.parse_args()
    exe = pathlib.Path(args.exe).resolve()
    model = pathlib.Path(args.model).resolve()
    failures = 0

    # Slash completion, Tab, help, and command palette.
    try:
        session = Session(exe, model, 100, 30)
        try:
            failures += expect("startup header", session.wait("NEXUS TUI", 20),
                               session)
            failures += expect("welcome/model status",
                               session.wait("Model state:", 10), session)
            session.write("/")
            failures += expect("slash opens command panel",
                               session.wait("Commands", 5), session)
            failures += expect("slash lists /model",
                               session.wait("/model", 5), session)
            session.write("\t")
            failures += expect("Tab accepts command", session.wait("> /help", 5),
                               session)
            session.write("\r")
            failures += expect("Enter runs command", session.wait("NEXUS TUI help", 5),
                               session)
            failures += expect("help has input category", "Input:" in session.text(),
                               session)
            session.write("\x10")  # Ctrl+P
            failures += expect("Ctrl+P opens palette",
                               session.wait("Command Palette", 5), session)
            session.write("model")
            failures += expect("palette filters live",
                               session.wait("> model", 5), session)
            session.write("\r")
            failures += expect("palette Enter accepts command",
                               session.wait("> /model", 5), session)
            session.write("\x1b")
            failures += expect("palette/Suggestions Esc closes",
                               session.wait_not("Command Palette", 5) and
                               session.wait_not("Tab/Enter select", 5),
                               session)
        finally:
            session.close()
    except Exception as error:
        print(f"FAIL  session 1 exception: {error}")
        failures += 1

    # Shift+Tab reverse selection, model-picker argument completion, and Esc.
    try:
        session = Session(exe, model, 100, 30)
        try:
            session.wait("NEXUS TUI", 20)
            session.write("/")
            session.wait("Commands", 5)
            session.write("\x1b[B")  # Down -> /model
            session.write("\x1b[Z")  # Shift+Tab -> back to /help
            session.write("\t")
            failures += expect("Shift+Tab reverses selection",
                               session.wait("> /help", 5), session)
            session.write("\x03")  # Ctrl+C clears the input
            session.write("/model ")
            failures += expect("model argument completion",
                               session.wait("Models", 5) and
                               session.wait("stories260K", 5), session)
            failures += expect("model metadata",
                               "GiB" in session.text() or "MiB" in session.text(),
                               session)
            session.write("\x1b")
            failures += expect("Esc closes panel",
                               "Commands" not in session.text(), session)
        finally:
            session.close()
    except Exception as error:
        print(f"FAIL  session 2 exception: {error}")
        failures += 1

    # Model selection and session save/open/delete confirmation.
    try:
        session = Session(exe, model, 100, 30)
        try:
            session.wait("NEXUS TUI", 20)
            session.write("/model ")
            failures += expect("model picker opens",
                               session.wait("Models", 5), session)
            session.write("stories260K")
            failures += expect("model search filters",
                               session.wait("stories260K", 5), session)
            session.write("\r")
            failures += expect("Enter selects model candidate",
                               session.wait("> /model", 5), session)
            session.write("\r")
            failures += expect("selected model loads",
                               session.wait("Model ready.", 20), session)
            session.write("/session save demo\r")
            failures += expect("session saves", session.wait("Saved ", 5),
                               session)
            session.write("/session open ")
            failures += expect("session suggestions open",
                               session.wait("> /session open", 5), session)
            session.write("demo")
            failures += expect("session filter narrows",
                               session.wait("> /session open demo", 5), session)
            session.write("\t")
            failures += expect("session completion fills command",
                               session.wait("> /session open demo", 5), session)
            session.write("\r")
            failures += expect("session opens",
                               session.wait("Opened demo", 5), session)
            session.write("/session delete demo\r")
            failures += expect("delete confirmation",
                               session.wait("Confirm delete", 5), session)
            session.write("n")
            failures += expect("delete cancel",
                               session.wait("Delete cancelled.", 5), session)
            session.write("/session delete demo\r")
            session.wait("Confirm delete", 5)
            session.write("y")
            failures += expect("delete confirm",
                               session.wait("Deleted demo", 5), session)
        finally:
            session.close()
    except Exception as error:
        print(f"FAIL  session 2b exception: {error}")
        failures += 1

    # Backend, session, settings argument candidates, and no-match text.
    try:
        session = Session(exe, model, 100, 30)
        try:
            session.wait("NEXUS TUI", 20)
            session.write("/backend ")
            failures += expect("backend argument completion",
                               session.wait("auto", 5) and
                               session.wait("cpu", 5) and
                               session.wait("vulkan", 5), session)
            session.write("\x1b")
            session.write("\x03")
            session.write("/session ")
            failures += expect("session subcommand completion",
                               session.wait("open", 5) and
                               session.wait("delete", 5), session)
            session.write("\x1b")
            session.write("\x03")
            session.write("/settings backend ")
            failures += expect("settings backend completion",
                               session.wait("auto", 5) and
                               session.wait("vulkan", 5), session)
            session.write("\x1b")
            session.write("\x03")
            session.write("/zz")
            failures += expect("no-match message",
                               session.wait("No matching commands", 5), session)
        finally:
            session.close()
    except Exception as error:
        print(f"FAIL  session 3 exception: {error}")
        failures += 1

    # Small terminal and no-color mode.
    try:
        session = Session(exe, model, 40, 12, no_color=True)
        try:
            failures += expect("small/no-color startup",
                               session.wait("NEXUS TUI", 20), session)
            failures += expect("small/no-color input frame",
                               session.wait("Message", 5), session)
            failures += expect("small/no-color hint",
                               session.wait("Ctrl+P", 5), session)
            raw = "".join(session.raw)
            failures += expect("no-color has no SGR colors",
                               "\x1b[7m" not in raw and
                               "\x1b[36m" not in raw and
                               "\x1b[32m" not in raw, session)
        finally:
            session.close()
    except Exception as error:
        print(f"FAIL  session 4 exception: {error}")
        failures += 1

    # Language, catalog, context meter, and differential redraw.
    try:
        session = Session(exe, model, 100, 30)
        try:
            failures += expect("language/context startup",
                               session.wait("NEXUS TUI", 20) and
                               session.wait("Context:", 10), session)
            time.sleep(1.2)
            before = len(session.raw_text())
            time.sleep(0.7)
            delta = session.raw_text()[before:]
            failures += expect("idle redraw avoids full screen clear",
                               "\x1b[2J" not in delta, session)
            session.write("/lang\r")
            failures += expect("lang shows current preference",
                               session.wait("Preferred answer language", 5),
                               session)
            session.write("/lang ja\r")
            failures += expect("lang saves Japanese preference",
                               session.wait("Saved for NEXUS CLI and Hub", 5),
                               session)
            session.write("/lang list\r")
            failures += expect("lang list marks current",
                               session.wait("(current)", 5), session)
            session.write("/catalog search qwen\r")
            failures += expect("catalog search finds Qwen",
                               session.wait("Qwen2.5-7B-Instruct", 5), session)
            session.write("/catalog info 3\r")
            failures += expect("catalog states qwen2 runtime limit",
                               session.wait("architecture qwen2", 5), session)
            session.write("/catalog recommend\r")
            failures += expect("catalog recommendation is labelled",
                               session.wait("Estimated fits", 5) or
                               session.wait("No catalog entry fits", 5),
                               session)
            session.write("/hardware\r")
            failures += expect("hardware recommendation is labelled estimated",
                               session.wait("Recommendation (estimated)", 5),
                               session)
            session.write("/lang auto\r")
            failures += expect("lang restores auto",
                               session.wait("Preferred answer language: Auto",
                                            5), session)
        finally:
            session.close()
    except Exception as error:
        print(f"FAIL  session 5 exception: {error}")
        failures += 1

    # CPU prefix-cache reuse across turns.
    try:
        session = Session(exe, model, 100, 30, extra_args=["--context", "1024"])
        try:
            failures += expect("prefix-cache session startup",
                               session.wait("NEXUS TUI", 20), session)
            prompt = "The quick brown fox jumps over the lazy dog. " * 8
            for index in range(3):
                tag = f"cache{index}"
                session.write(f"{tag} {prompt}\r")
                failures += expect(
                    f"prefix-cache turn {index + 1} completed",
                    wait_generation(session, tag), session)
            session.write("/stats\r")
            failures += expect("stats reports nonzero prefix reuse",
                               session.wait("Prefix cache:", 5) and
                               re.search(r"reused\s+[1-9][0-9]*",
                                         session.text()) is not None,
                               session)
        finally:
            session.close()
    except Exception as error:
        print(f"FAIL  session 6 exception: {error}")
        failures += 1

    # Context policy and automatic extractive compression.
    try:
        session = Session(exe, model, 100, 30, extra_args=["--context", "320"])
        try:
            failures += expect("context session startup",
                               session.wait("NEXUS TUI", 20), session)
            prompt = "The quick brown fox jumps over the lazy dog. " * 8
            for index in range(4):
                tag = f"context{index}"
                session.write(f"{tag} {prompt}\r")
                failures += expect(
                    f"context turn {index + 1} completed",
                    wait_generation(session, tag), session)
            session.write("/stats\r")
            failures += expect("automatic context policy recorded",
                               session.wait("Context policy:", 5), session)
            failures += expect("compression reports summarized turns",
                               "summarized" in session.text(), session)
        finally:
            session.close()
    except Exception as error:
        print(f"FAIL  session 7 exception: {error}")
        failures += 1

    if failures:
        print(f"TUI UX VERIFICATION FAILED ({failures})")
        return 1
    print("TUI UX VERIFICATION PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
