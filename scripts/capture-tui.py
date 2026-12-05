#!/usr/bin/env python3
"""Capture the NEXUS TUI screen buffer and render it to PNG.

Requires pywinpty + pyte. The PNG is a faithful text/colour rendering of the
actual terminal buffer, not a mock-up.
"""

from __future__ import annotations

import argparse
import html
import pathlib
import shutil
import subprocess
import time

import pyte
from winpty import PtyProcess

ROOT = pathlib.Path(__file__).resolve().parents[1]
DEFAULT_EXE = ROOT / "build-phase4-final" / "cli" / "nexus.exe"
DEFAULT_MODEL = ROOT / ".cache" / "models" / "stories260K.gguf"
DEFAULT_OUT = ROOT / "docs" / "ui-redesign" / "v2" / "current"

COLORS = {
    "default": (230, 234, 242),
    "black": (22, 24, 31),
    "red": (226, 108, 124),
    "green": (110, 215, 150),
    "brown": (214, 174, 90),
    "blue": (124, 156, 255),
    "magenta": (177, 140, 255),
    "cyan": (86, 225, 233),
    "white": (230, 234, 242),
}
BACKGROUND = (7, 10, 18)


def rgb(name: str, default: tuple[int, int, int]) -> tuple[int, int, int]:
    name = name or "default"
    if name == "default":
        return default
    bright = name.startswith("bright")
    base = name[6:] if bright else name
    value = COLORS.get(base, default)
    if bright:
        value = tuple(min(255, int(channel * 1.2 + 25)) for channel in value)
    return value


def render_screen(screen: pyte.Screen, target: pathlib.Path,
                  title: str) -> None:
    cell_w, cell_h = 9, 18
    width = screen.columns * cell_w
    height = screen.lines * cell_h
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" '
        f'height="{height}" viewBox="0 0 {width} {height}">',
        f'<rect width="{width}" height="{height}" fill="#070A12"/>',
    ]
    for row in range(screen.lines):
        line = screen.buffer[row]
        for column in range(screen.columns):
            cell = line[column]
            x = column * cell_w
            y = row * cell_h
            bg = rgb(cell.bg, BACKGROUND)
            if bg != BACKGROUND:
                parts.append(
                    f'<rect x="{x}" y="{y}" width="{cell_w}" '
                    f'height="{cell_h}" fill="rgb({bg[0]},{bg[1]},{bg[2]})"/>')
            if not cell.data or cell.data == " ":
                continue
            fg = rgb(cell.fg, COLORS["default"])
            weight = "bold" if cell.bold else "normal"
            style = "italic" if cell.italics else "normal"
            parts.append(
                f'<text x="{x}" y="{y + 14}" '
                f'fill="rgb({fg[0]},{fg[1]},{fg[2]})" '
                f'font-family="Consolas, monospace" font-size="15" '
                f'font-weight="{weight}" font-style="{style}">'
                f'{html.escape(cell.data)}</text>')
    parts.append("</svg>")
    svg = target.with_suffix(".svg")
    svg.write_text("\n".join(parts), encoding="utf-8")
    subprocess.run(["rsvg-convert", "-w", str(width), "-h", str(height),
                    "-o", str(target), str(svg)], check=True)
    target.with_suffix(".txt").write_text("\n".join(screen.display),
                                          encoding="utf-8")


class TuiSession:
    def __init__(self, exe: pathlib.Path, model: pathlib.Path,
                 width: int, height: int, language: str = "en"):
        self.width = width
        self.height = height
        self.data = pathlib.Path.cwd() / ".tmp-tui-capture"
        shutil.rmtree(self.data, ignore_errors=True)
        self.data.mkdir(parents=True)
        self.screen = pyte.Screen(width, height)
        self.stream = pyte.Stream(self.screen)
        import os
        if language != "en":
            os.environ["NEXUS_TUI_LANG"] = "ja"
        else:
            os.environ.pop("NEXUS_TUI_LANG", None)
        self.proc = PtyProcess.spawn(
            [str(exe), "tui", "--data-dir", str(self.data),
             "--models-dir", str(model.parent), "--model", str(model),
             "--backend", "cpu", "--max-tokens", "4",
             "--width", str(width), "--height", str(height)],
            dimensions=(height, width),
        )
        self.stop = False
        import threading
        self.thread = threading.Thread(target=self._read, daemon=True)
        self.thread.start()

    def _read(self) -> None:
        while not self.stop:
            try:
                chunk = self.proc.read()
            except Exception:
                break
            if chunk:
                self.stream.feed(chunk)
            time.sleep(0.005)

    def text(self) -> str:
        return "\n".join(self.screen.display)

    def wait(self, needle: str, timeout: float = 10.0) -> bool:
        deadline = time.time() + timeout
        while time.time() < deadline:
            if needle in self.text():
                return True
            time.sleep(0.05)
        return False

    def write(self, text: str) -> None:
        self.proc.write(text)

    def close(self) -> None:
        self.stop = True
        try:
            self.proc.close()
        except Exception:
            pass


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=pathlib.Path, default=DEFAULT_EXE)
    parser.add_argument("--model", type=pathlib.Path, default=DEFAULT_MODEL)
    parser.add_argument("--out", type=pathlib.Path, default=DEFAULT_OUT)
    parser.add_argument("--width", type=int, default=100)
    parser.add_argument("--height", type=int, default=30)
    parser.add_argument("--language", default="en")
    parser.add_argument("--states", default="start,palette,help,chat")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    session = TuiSession(args.exe.resolve(), args.model.resolve(),
                         args.width, args.height, args.language)
    try:
        if not session.wait("NEXUS", 30):
            print("FAIL: TUI did not start")
            print(session.text())
            return 1
        session.wait("model:", 10)
        time.sleep(0.5)
        states = [state.strip() for state in args.states.split(",")]
        for state in states:
            if state == "palette":
                session.write("\x10")
                session.wait("Command Palette", 5)
                time.sleep(0.3)
            elif state == "help":
                session.write("/help\r")
                session.wait("/benchmark", 5)
                time.sleep(0.3)
            elif state == "chat":
                session.write("Hello NEXUS\r")
                session.wait("Hello NEXUS", 5)
                session.wait("finish:", 45)
                time.sleep(0.5)
            name = f"tui-{args.width}x{args.height}-{args.language}-{state}.png"
            render_screen(session.screen, args.out / name,
                          f"NEXUS TUI {args.width}x{args.height} / {state}")
            print(f"captured {args.out / name}")
            if state in ("palette", "help"):
                session.write("\x1b")
                time.sleep(0.3)
    finally:
        session.close()
        shutil.rmtree(session.data, ignore_errors=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
