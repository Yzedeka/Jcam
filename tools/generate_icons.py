#!/usr/bin/env python3
"""Generates the JCam application icon for Windows, macOS, Linux and Qt.

The icon is deliberately plain: a flat grey square with softly rounded corners
and a white camera glyph, with no gradient or gloss.

Outputs:
  resources/icons/jcam.png    (512 px, used at runtime via Qt resources)
  resources/icons/jcam.ico    (Windows executable icon)
  resources/win/jcam.ico      (copy used by the Windows resource script)
  resources/macos/jcam.icns   (macOS bundle icon)
"""

from __future__ import annotations

import io
import shutil
import struct
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
ICONS_DIR = ROOT / "resources" / "icons"
WIN_DIR = ROOT / "resources" / "win"
MACOS_DIR = ROOT / "resources" / "macos"

BACKGROUND = (0x5E, 0x5E, 0x5E)


def render_icon(size: int) -> Image.Image:
    supersample = 4
    s = size * supersample
    canvas = Image.new("RGBA", (s, s), BACKGROUND + (255,))

    # Softly rounded square tile mask; flat fill, no gradient or border.
    tile_mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(tile_mask).rounded_rectangle((0, 0, s - 1, s - 1), radius=round(0.14 * s), fill=255)
    canvas.putalpha(tile_mask)

    # Camera glyph mask: bump + body, then cut out the lens and indicator.
    camera_mask = Image.new("L", (s, s), 0)
    draw = ImageDraw.Draw(camera_mask)
    white = 255
    black = 0

    def ellipse(cx: float, cy: float, rx: float, ry: float, fill: int) -> None:
        draw.ellipse((cx - rx, cy - ry, cx + rx, cy + ry), fill=fill)

    def rounded(x0: float, y0: float, x1: float, y1: float, r: float, fill: int) -> None:
        draw.rounded_rectangle((x0, y0, x1, y1), radius=r, fill=fill)

    rounded(0.285 * s, 0.150 * s, 0.545 * s, 0.390 * s, 0.055 * s, white)  # viewfinder bump
    rounded(0.105 * s, 0.305 * s, 0.895 * s, 0.795 * s, 0.125 * s, white)  # camera body

    lens_x, lens_y = 0.5 * s, 0.555 * s
    ellipse(lens_x, lens_y, 0.155 * s, 0.155 * s, black)  # outer lens cut-out
    ellipse(lens_x, lens_y, 0.072 * s, 0.072 * s, white)  # inner lens dot
    if size >= 24:
        ellipse(0.755 * s, 0.405 * s, 0.030 * s, 0.030 * s, black)  # indicator light

    glyph = Image.new("RGBA", (s, s), (255, 255, 255, 255))
    glyph.putalpha(camera_mask)
    canvas = Image.alpha_composite(canvas, glyph)

    if supersample > 1:
        canvas = canvas.resize((size, size), Image.Resampling.LANCZOS)
    return canvas


def png_bytes(image: Image.Image) -> bytes:
    buffer = io.BytesIO()
    image.save(buffer, format="PNG", optimize=True)
    return buffer.getvalue()


def write_ico(path: Path, images: dict[int, bytes], sizes: list[int]) -> None:
    header = struct.pack("<HHH", 0, 1, len(sizes))
    offset = 6 + 16 * len(sizes)
    entries = []
    payload = []
    for size in sizes:
        data = images[size]
        width = 0 if size >= 256 else size
        height = 0 if size >= 256 else size
        entries.append(struct.pack("<BBBBHHII", width, height, 0, 0, 1, 32, len(data), offset))
        payload.append(data)
        offset += len(data)
    path.write_bytes(header + b"".join(entries) + b"".join(payload))


def write_icns(path: Path, images: dict[int, bytes]) -> None:
    # PNG-backed ICNS chunk types (supported since macOS 10.7).
    chunk_types = [
        (b"icp4", 16),
        (b"icp5", 32),
        (b"icp6", 64),
        (b"ic07", 128),
        (b"ic08", 256),
        (b"ic09", 512),
        (b"ic10", 1024),
        (b"ic11", 32),
        (b"ic12", 64),
        (b"ic13", 256),
        (b"ic14", 512),
    ]
    chunks = []
    for kind, size in chunk_types:
        data = images[size]
        chunks.append(kind + struct.pack(">I", len(data) + 8) + data)
    body = b"".join(chunks)
    path.write_bytes(b"icns" + struct.pack(">I", len(body) + 8) + body)


def main() -> None:
    sizes = [16, 24, 32, 48, 64, 128, 256, 512, 1024]
    rendered = {size: render_icon(size) for size in sizes}
    encoded = {size: png_bytes(rendered[size]) for size in sizes}

    ICONS_DIR.mkdir(parents=True, exist_ok=True)
    WIN_DIR.mkdir(parents=True, exist_ok=True)
    MACOS_DIR.mkdir(parents=True, exist_ok=True)

    (ICONS_DIR / "jcam.png").write_bytes(encoded[512])
    write_ico(ICONS_DIR / "jcam.ico", encoded, [16, 24, 32, 48, 64, 128, 256])
    shutil.copyfile(ICONS_DIR / "jcam.ico", WIN_DIR / "jcam.ico")
    write_icns(MACOS_DIR / "jcam.icns", encoded)

    print("Generated icons in", ICONS_DIR)


if __name__ == "__main__":
    main()
