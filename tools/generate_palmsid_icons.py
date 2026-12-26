#!/usr/bin/env python3
"""Generate the 1-bit PalmSid Launcher icon bitmaps.

Writes the icon bitmaps that src/app.rcp embeds as the application icon
family, in both a standard 1bpp BMP and the netpbm PBM that PilRC reads:

  resources/icons/icon_lg_1bpp.bmp   22x22   tAIB ID 1000 (large icon)
  resources/icons/icon_sm_1bpp.bmp   15x9    tAIB ID 1001 (small icon)
  resources/icons/icon_lg_1bpp.pbm   22x22   same pixels, fed to PilRC
  resources/icons/icon_sm_1bpp.pbm   15x9    same pixels, fed to PilRC

Why PBM as well as BMP: the pinned toolchain image ships PilRC v3.2 built
for x86_64, whose BMP loader mis-reads the BITMAPINFOHEADER (it declares
biWidth/biHeight as `long`, 8 bytes on LP64) and fails every BMP with
"Bitmap not monochrome, 16, 256, 16bit, 24bit or 32bit color". That is
upstream bug 33a01e6076e5 (MacPorts palm/pilrc files/64bit.diff). PilRC's
PBM reader parses text and is unaffected, so src/app.rcp references the
.pbm files. The .bmp files are kept as the human-facing artwork and a test
pins that both encodings carry the same pixels.

Sizes and resource IDs come from the Palm OS Programmer's Companion,
Volume I (2004), "Application Launcher": a large icon of type tAIB with
ID 1000 (22x22 pixels; 22x32 only for Palm OS 2.0 compatibility) and a
small icon of type tAIB with ID 1001 at 15x9 pixels. The Launcher shows
the large icon in the application list and the small icon in list mode.

Encoding: standard Windows 1-bit BMP, palette entry 0 = black, entry 1 =
white, so '.' in the ASCII grids below is white (background) and '#' is
black (foreground). Rows are written bottom-up, which is BMP order. In the
PBM, netpbm flips the convention: 1 = black, 0 = white, and rows are
written top-down.

Usage: python3 tools/generate_palmsid_icons.py
"""

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "resources" / "icons"


def write_pbm(filename, grid):
    """Write an ASCII netpbm bitmap (P1): 1 = black, 0 = white."""
    h = len(grid)
    w = len(grid[0])
    assert all(len(row) == w for row in grid), f"Row width mismatch in {filename}"
    lines = ["P1", f"{w} {h}"]
    lines += [" ".join("0" if ch == "." else "1" for ch in row) for row in grid]
    with open(filename, "w", encoding="ascii") as f:
        f.write("\n".join(lines) + "\n")


def write_1bpp_bmp(filename, grid):
    h = len(grid)
    w = len(grid[0])
    assert all(len(row) == w for row in grid), f"Row width mismatch in {filename}"
    row_bytes = ((w + 31) // 32) * 4
    pixel_data = bytearray()
    for row in reversed(grid):
        val = 0
        for x, ch in enumerate(row):
            if ch == ".":  # 1 = white, 0 = black in standard 1-bit BMP palette
                val |= 1 << (31 - x)
        pixel_data += val.to_bytes(4, "big")[:row_bytes]

    header_size = 14 + 40 + 8
    file_size = header_size + len(pixel_data)
    bmp = (
        b"BM"
        + file_size.to_bytes(4, "little")
        + b"\x00\x00\x00\x00"
        + header_size.to_bytes(4, "little")
        + (40).to_bytes(4, "little")
        + w.to_bytes(4, "little")
        + h.to_bytes(4, "little")
        + (1).to_bytes(2, "little")
        + (1).to_bytes(2, "little")
        + (0).to_bytes(4, "little")
        + len(pixel_data).to_bytes(4, "little")
        + (2835).to_bytes(4, "little") * 2
        + (2).to_bytes(4, "little") * 2
        + b"\x00\x00\x00\x00\xff\xff\xff\x00"
        + pixel_data
    )
    with open(filename, "wb") as f:
        f.write(bmp)


# Native-style circular badge: a 1-pixel ring filling the 22x22 canvas
# (white corners/background, white interior) around a symmetric two-ring
# chain-link glyph.
large_icon = [
    ".........####.........",
    "......##########......",
    "....###........###....",
    "...##............##...",
    "..##..............##..",
    "..#................#..",
    ".##................##.",
    ".#..................#.",
    ".#...####....####...#.",
    "##..#....#..#....#..##",
    "##..#....#..#....#..##",
    "##..#....#..#....#..##",
    "##..#....#..#....#..##",
    ".#...####....####...#.",
    ".#..................#.",
    ".##................##.",
    "..#................#..",
    "..##..............##..",
    "...##............##...",
    "....###........###....",
    "......##########......",
    ".........####.........",
]

# Small Launcher list icon: the same circular badge and two-ring link glyph
# simplified for 15x9.
small_icon = [
    ".....#####.....",
    "...##.....##...",
    "..#.###.###.#..",
    ".#..#.#.#.#..#.",
    "#...#.#.#.#...#",
    ".#..#.#.#.#..#.",
    "..#.###.###.#..",
    "...##.....##...",
    ".....#####.....",
]


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for grid, stem in ((large_icon, "icon_lg_1bpp"), (small_icon, "icon_sm_1bpp")):
        write_1bpp_bmp(OUT_DIR / (stem + ".bmp"), grid)
        write_pbm(OUT_DIR / (stem + ".pbm"), grid)
    for stem in ("icon_lg_1bpp", "icon_sm_1bpp"):
        for ext in (".bmp", ".pbm"):
            name = stem + ext
            path = OUT_DIR / name
            print("wrote %s (%d bytes)" % (path.relative_to(ROOT), path.stat().st_size))
    return 0


if __name__ == "__main__":
    sys.exit(main())
