#!/usr/bin/env python3
"""Build NEXUS brand raster assets from the SVG masters.

Requires rsvg-convert on PATH. The ICO writer stores PNG-compressed frames,
which Windows Vista and later support.
"""

from __future__ import annotations

import struct
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BRAND = ROOT / "branding"
PNG = BRAND / "png"
PNG.mkdir(parents=True, exist_ok=True)
SIZES = (16, 20, 24, 32, 40, 48, 64, 96, 128, 256, 512)

# Inno Setup wizard images. The installer stretches each image to its
# display area, so the masters are drawn at the area's aspect ratio
# (WizardSmallImageFile ~55x58, WizardImageFile 164x314) and rendered at
# 100%-400% so high-DPI displays stay sharp. installer/NEXUS.iss lists
# every variant; keep the two in sync.
INSTALLER_SCALES = (100, 150, 200, 250, 300, 400)
INSTALLER_IMAGES = {
    "installer-header": (55, 58),
    "installer-welcome": (164, 314),
}


def installer_variant_name(stem: str, scale: int) -> str:
    return f"{stem}-{scale}.png"


def render_installer_images() -> None:
    for stem, (width, height) in INSTALLER_IMAGES.items():
        for scale in INSTALLER_SCALES:
            target = BRAND / installer_variant_name(stem, scale)
            subprocess.run(
                ["rsvg-convert",
                 "-w", str(round(width * scale / 100)),
                 "-h", str(round(height * scale / 100)),
                 "-o", str(target), str(BRAND / f"{stem}.svg")],
                check=True,
            )


def render(svg: Path, size: int) -> Path:
    target = PNG / f"nexus-mark-{size}.png"
    subprocess.run(
        ["rsvg-convert", "-w", str(size), "-h", str(size),
         "-o", str(target), str(svg)],
        check=True,
    )
    return target


def write_ico(frames: list[Path], target: Path) -> None:
    payloads = [frame.read_bytes() for frame in frames]
    header = struct.pack("<HHH", 0, 1, len(frames))
    offset = 6 + 16 * len(frames)
    entries = []
    for frame, payload in zip(frames, payloads):
        size = int(frame.stem.rsplit("-", 1)[1])
        dimension = 0 if size >= 256 else size
        entries.append(
            struct.pack("<BBBBHHII", dimension, dimension, 0, 0, 1, 32,
                        len(payload), offset)
        )
        offset += len(payload)
    target.write_bytes(header + b"".join(entries) + b"".join(payloads))


def main() -> None:
    for size in SIZES:
        render(BRAND / "nexus-mark.svg", size)
    render(BRAND / "nexus-mark-light.svg", 256)
    subprocess.run(
        ["rsvg-convert", "-w", "1200", "-h", "630",
         "-o", str(BRAND / "nexus-banner.png"),
         str(BRAND / "nexus-banner.svg")],
        check=True,
    )
    ico_frames = [PNG / f"nexus-mark-{size}.png"
                  for size in (16, 20, 24, 32, 40, 48, 64, 128, 256)]
    write_ico(ico_frames, ROOT / "assets" / "nexus.ico")
    write_ico(ico_frames, ROOT / "website" / "assets" / "nexus.ico")
    (ROOT / "website" / "assets" / "nexus-mark.png").write_bytes(
        (PNG / "nexus-mark-256.png").read_bytes())
    (ROOT / "website" / "assets" / "nexus-mark.svg").write_bytes(
        (BRAND / "nexus-mark.svg").read_bytes())
    docs_assets = ROOT / "docs" / "assets"
    docs_assets.mkdir(parents=True, exist_ok=True)
    (docs_assets / "nexus-mark.png").write_bytes(
        (PNG / "nexus-mark-256.png").read_bytes())
    (docs_assets / "nexus-banner.png").write_bytes(
        (BRAND / "nexus-banner.png").read_bytes())
    render_installer_images()
    print("brand assets written")


if __name__ == "__main__":
    main()
