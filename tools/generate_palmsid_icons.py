#!/usr/bin/env python3
"""Generate the PalmSid Launcher icon bitmaps.

Writes the icon bitmaps that src/app.rcp embeds as the application icon
families:

  resources/icons/icon_lg_1bpp.bmp        22x22   tAIB ID 1000 low density
  resources/icons/icon_sm_1bpp.bmp        15x9    tAIB ID 1001 low density
  resources/icons/icon_lg_1bpp.pbm        22x22   same pixels, fed to PilRC
  resources/icons/icon_sm_1bpp.pbm        15x9    same pixels, fed to PilRC
  resources/icons/icon_lg_8bpp_d144.ppm   44x44   144 dpi colour, fed to PilRC
  resources/icons/icon_sm_8bpp_d144.ppm   30x18   144 dpi colour, fed to PilRC

Why PBM/PPM as well as BMP: the pinned toolchain image ships PilRC v3.2 built
for x86_64, whose BMP loader mis-reads the BITMAPINFOHEADER (it declares
biWidth/biHeight as `long`, 8 bytes on LP64) and fails every BMP with
"Bitmap not monochrome, 16, 256, 16bit, 24bit or 32bit color". That is
upstream bug 33a01e6076e5 (MacPorts palm/pilrc files/64bit.diff). PilRC's
netpbm reader is unaffected, so src/app.rcp references the .pbm/.ppm files.
The .bmp files are kept as the human-facing 1-bit artwork and a test pins
that both encodings carry the same pixels. PilRC 3.2 supports 8bpp indexed
colour via PPM (input colours are mapped to the Palm OS 256-colour system
palette), so the 144 dpi entries use PPM P6 with only palette-exact colours.

Sizes and resource IDs come from the Palm OS Programmer's Companion,
Volume I (2004), "Application Launcher": a large icon of type tAIB with
ID 1000 (22x22 pixels; 22x32 only for Palm OS 2.0 compatibility) and a
small icon of type tAIB with ID 1001 at 15x9 pixels. The UI Guidelines
(2003), "Application Icons" and "Graphics", specify a double-density large
icon at the same physical size (44x44) with a blue circle, a one-pixel
anti-aliased blue border, a two-pixel white inner ring, and a solid blue
centre, and a 30x18 small icon. The Launcher shows the large icon in the
application list and the small icon in list mode.

Encoding: standard Windows 1-bit BMP, palette entry 0 = black, entry 1 =
white, so '.' in the 1-bit ASCII grids below is white (background) and '#'
is black (foreground). Rows are written bottom-up, which is BMP order. In
the PBM, netpbm flips the convention: 1 = black, 0 = white, and rows are
written top-down. In the colour grids, '.' is white, 'b' is light blue
(102,153,255) and 'B' is blue (0,0,204); all three are exact colours in the
Palm OS 256-colour system palette (indices 0, 56, and 101).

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


# Exact Palm OS 256-colour system palette colours (see PilRC bitmap.c
# PalmPalette8bpp): white index 0, light blue index 56, blue index 101.
COLOR_PALETTE = {
    ".": (255, 255, 255),
    "b": (102, 153, 255),
    "B": (0, 0, 204),
}


def write_ppm(filename, grid):
    """Write a binary netpbm colour image (P6) with the colour grid."""
    h = len(grid)
    w = len(grid[0])
    assert all(len(row) == w for row in grid), f"Row width mismatch in {filename}"
    pixels = bytearray()
    for row in grid:
        for ch in row:
            pixels.extend(COLOR_PALETTE[ch])
    with open(filename, "wb") as f:
        f.write(("P6\n%d %d\n255\n" % (w, h)).encode("ascii"))
        f.write(pixels)


# Native-style circular badge: a 1-pixel ring filling the 22x22 canvas
# (white corners/background, white interior) around the old symmetric gem
# diamond glyph scaled to fit inside the ring.
large_icon = [
    ".........####.........",
    "......##########......",
    "....###........###....",
    "...##............##...",
    "..##......##......##..",
    "..#......####......#..",
    ".##.....##..##.....##.",
    ".#.....##.##.##.....#.",
    ".#....##.####.##....#.",
    "##...##.##..##.##...##",
    "##..##.##....##.##..##",
    "##..##.##....##.##..##",
    "##...##.##..##.##...##",
    ".#....##.####.##....#.",
    ".#.....##.##.##.....#.",
    ".##.....##..##.....##.",
    "..#......####......#..",
    "..##......##......##..",
    "...##............##...",
    "....###........###....",
    "......##########......",
    ".........####.........",
]

# Small Launcher list icon: the same circular badge with the old gem glyph
# simplified for 15x9.
small_icon = [
    ".....#####.....",
    "...##.....##...",
    "..#....#....#..",
    ".#...#####...#.",
    "#..###...###..#",
    ".#...#####...#.",
    "..#....#....#..",
    "...##.....##...",
    ".....#####.....",
]

# Double-density (144 dpi) colour large icon, 44x44: the built-in Launcher
# convention from UI Guidelines ch. 2 "Application Icons" and ch. 8
# "Graphics" -- a one-pixel light-blue anti-aliased border, a two-pixel
# white inner ring, a solid blue centre, and the old gem glyph in white at
# double scale.
large_icon_color = [
    ".................bbbbbbbbbb.................",
    "..............bbb..........bbb..............",
    "............bb................bb............",
    "..........bb......BBBBBBBB......bb..........",
    ".........b.....BBBBBBBBBBBBBB.....b.........",
    ".......bb....BBBBBBBBBBBBBBBBBB....bb.......",
    "......bb...BBBBBBBBBBBBBBBBBBBBBB...bb......",
    ".....bb...BBBBBBBBBBBBBBBBBBBBBBBB...bb.....",
    ".....b...BBBBBBBBBBBBBBBBBBBBBBBBBB...b.....",
    "....b...BBBBBBBBBBBBB..BBBBBBBBBBBBB...b....",
    "...b...BBBBBBBBBBBBBB..BBBBBBBBBBBBBB...b...",
    "...b..BBBBBBBBBBBBB......BBBBBBBBBBBBB..b...",
    "..b...BBBBBBBBBBBBB......BBBBBBBBBBBBB...b..",
    "..b..BBBBBBBBBBBB..BBBBBB..BBBBBBBBBBBB..b..",
    ".b...BBBBBBBBBBBB..BBBBBB..BBBBBBBBBBBB...b.",
    ".b..BBBBBBBBBBB....BB..BB....BBBBBBBBBBB..b.",
    ".b..BBBBBBBBBBB....BB..BB....BBBBBBBBBBB..b.",
    "b...BBBBBBBBB....BB......BB....BBBBBBBBB...b",
    "b..BBBBBBBBBB....BB......BB....BBBBBBBBBB..b",
    "b..BBBBBBBB..BBBB..BBBBBB..BBBB..BBBBBBBB..b",
    "b..BBBBBBBB..BBBB..BBBBBB..BBBB..BBBBBBBB..b",
    "b..BBBBBB....BB....BBBBBB....BB....BBBBBB..b",
    "b..BBBBBB....BB....BBBBBB....BB....BBBBBB..b",
    "b..BBBBBBBB..BBBB..BBBBBB..BBBB..BBBBBBBB..b",
    "b..BBBBBBBB..BBBB..BBBBBB..BBBB..BBBBBBBB..b",
    "b..BBBBBBBBBB....BB......BB....BBBBBBBBBB..b",
    "b...BBBBBBBBB....BB......BB....BBBBBBBBB...b",
    ".b..BBBBBBBBBBB....BB..BB....BBBBBBBBBBB..b.",
    ".b..BBBBBBBBBBB....BB..BB....BBBBBBBBBBB..b.",
    ".b...BBBBBBBBBBBB..BBBBBB..BBBBBBBBBBBB...b.",
    "..b..BBBBBBBBBBBB..BBBBBB..BBBBBBBBBBBB..b..",
    "..b...BBBBBBBBBBBBB......BBBBBBBBBBBBB...b..",
    "...b..BBBBBBBBBBBBB......BBBBBBBBBBBBB..b...",
    "...b...BBBBBBBBBBBBBB..BBBBBBBBBBBBBB...b...",
    "....b...BBBBBBBBBBBBB..BBBBBBBBBBBBB...b....",
    ".....b...BBBBBBBBBBBBBBBBBBBBBBBBBB...b.....",
    ".....bb...BBBBBBBBBBBBBBBBBBBBBBBB...bb.....",
    "......bb...BBBBBBBBBBBBBBBBBBBBBB...bb......",
    ".......bb....BBBBBBBBBBBBBBBBBB....bb.......",
    ".........b.....BBBBBBBBBBBBBB.....b.........",
    "..........bb......BBBBBBBB......bb..........",
    "............bb................bb............",
    "..............bbb..........bbb..............",
    ".................bbbbbbbbbb.................",
]

# Double-density (144 dpi) colour small icon, 30x18: the 15x9 badge at
# double physical size, blue oval with the old gem glyph in white.
small_icon_color = [
    "..............................",
    "........bbbbbbbbbbbbbb........",
    "......bbBBBBBBBBBBBBBBbb......",
    "....bbBBBBBBBBBBBBBBBBBBbb....",
    "...bBBBBBBBBBB..BBBBBBBBBBb...",
    "..bBBBBBBBBBBB..BBBBBBBBBBBb..",
    ".bBBBBBBBB..........BBBBBBBBb.",
    ".bBBBBBBBB..........BBBBBBBBb.",
    ".bBBBB......BBBBBB......BBBBb.",
    ".bBBBB......BBBBBB......BBBBb.",
    ".bBBBBBBBB..........BBBBBBBBb.",
    ".bBBBBBBBB..........BBBBBBBBb.",
    "..bBBBBBBBBBBB..BBBBBBBBBBBb..",
    "...bBBBBBBBBBB..BBBBBBBBBBb...",
    "....bbBBBBBBBBBBBBBBBBBBbb....",
    "......bbBBBBBBBBBBBBBBbb......",
    "........bbbbbbbbbbbbbb........",
    "..............................",
]


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for grid, stem in ((large_icon, "icon_lg_1bpp"), (small_icon, "icon_sm_1bpp")):
        write_1bpp_bmp(OUT_DIR / (stem + ".bmp"), grid)
        write_pbm(OUT_DIR / (stem + ".pbm"), grid)
    for grid, stem in ((large_icon_color, "icon_lg_8bpp_d144"),
                       (small_icon_color, "icon_sm_8bpp_d144")):
        write_ppm(OUT_DIR / (stem + ".ppm"), grid)
    for stem in ("icon_lg_1bpp", "icon_sm_1bpp"):
        for ext in (".bmp", ".pbm"):
            name = stem + ext
            path = OUT_DIR / name
            print("wrote %s (%d bytes)" % (path.relative_to(ROOT), path.stat().st_size))
    for stem in ("icon_lg_8bpp_d144", "icon_sm_8bpp_d144"):
        path = OUT_DIR / (stem + ".ppm")
        print("wrote %s (%d bytes)" % (path.relative_to(ROOT), path.stat().st_size))
    return 0


if __name__ == "__main__":
    sys.exit(main())
