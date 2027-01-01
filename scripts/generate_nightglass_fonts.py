#!/usr/bin/env python3
"""Build the small bitmap fonts used by the in-engine Nightglass HUD.

The HUD renders with the engine's 640x480 GUI coordinate space.  These atlases
and idTech font descriptors let it draw Barlow at the sizes the design uses,
without depending on fonts installed on the player's machine.

Run from the repository root with Pillow available:

    python scripts/generate_nightglass_fonts.py

The generated files live under game/nightglass/assets/nightglass_fonts and are
tracked so a normal engine build does not need Pillow.
"""

from __future__ import annotations

import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


ROOT = Path(__file__).resolve().parent.parent
FONT_SOURCE = ROOT / "docs" / "ui" / "fonts"
OUTPUT_ROOT = ROOT / "game" / "nightglass" / "assets" / "nightglass_fonts"

FONT_STYLES = {
    "barlow_display": "BarlowCondensed-600.ttf",
    "barlow_body": "Barlow-500.ttf",
}
SIZES = (12, 24, 48)
PADDING = 2
FIRST_CHAR = 32
LAST_CHAR = 126


def next_power_of_two(value: int) -> int:
    result = 1
    while result < value:
        result *= 2
    return result


def pack_atlas(font_path: Path, size: int):
    font = ImageFont.truetype(str(font_path), size)
    glyphs = {}
    for code in range(FIRST_CHAR, LAST_CHAR + 1):
        character = chr(code)
        left, top, right, bottom = font.getbbox(character, anchor="ls")
        advance = round(font.getlength(character))
        glyphs[code] = {
            "left": left,
            "top": top,
            "width": max(0, right - left),
            "height": max(0, bottom - top),
            "advance": advance,
        }

    atlas_width = next_power_of_two(max(glyphs[code]["advance"] for code in glyphs) + PADDING * 2)
    while True:
        positions = {}
        x = PADDING
        y = PADDING
        row_height = 0
        fit = True
        for code, glyph in glyphs.items():
            if glyph["width"] == 0 or glyph["height"] == 0:
                positions[code] = None
                continue
            if x + glyph["width"] + PADDING > atlas_width:
                x = PADDING
                y += row_height + PADDING
                row_height = 0
            if y + glyph["height"] + PADDING > atlas_width:
                fit = False
                break
            positions[code] = (x, y)
            x += glyph["width"] + PADDING
            row_height = max(row_height, glyph["height"])
        if fit:
            atlas_height = atlas_width
            break
        atlas_width *= 2

    image = Image.new("RGBA", (atlas_width, atlas_height), (255, 255, 255, 0))
    draw = ImageDraw.Draw(image)
    for code, position in positions.items():
        if position is None:
            continue
        x, y = position
        glyph = glyphs[code]
        # Put the glyph's bitmap origin at (x, y). Pillow's "ls" anchor places
        # the pen on the baseline, relative to the earlier measured bbox.
        draw.text(
            (x - glyph["left"], y - glyph["top"]),
            chr(code),
            font=font,
            fill=(255, 255, 255, 255),
            anchor="ls",
        )

    records = {}
    for code in range(256):
        glyph = glyphs.get(code)
        position = positions.get(code)
        if glyph is None or position is None or glyph["width"] == 0 or glyph["height"] == 0:
            records[code] = (0, 0, 0, 0, glyph["advance"] if glyph else 0, 0, 0, 0.0, 0.0, 0.0, 0.0)
            continue
        x, y = position
        records[code] = (
            font.getmetrics()[0] + font.getmetrics()[1],  # line height, not used by painter
            glyph["top"],
            glyph["top"] + glyph["height"],
            glyph["left"],
            glyph["advance"],
            glyph["width"],
            glyph["height"],
            x / atlas_width,
            y / atlas_height,
            (x + glyph["width"]) / atlas_width,
            (y + glyph["height"]) / atlas_height,
        )
    return image, records


def write_font_dat(path: Path, atlas_name: str, records: dict):
    data = bytearray()
    for code in range(256):
        height, top, bottom, left, advance, width, image_height, s, t, s2, t2 = records[code]
        shader_name = (b"fonts/" + atlas_name.encode("ascii")).ljust(32, b"\0")
        data += struct.pack(
            "<7i4fi32s",
            height,
            top,
            bottom,
            left,
            advance,
            width,
            image_height,
            s,
            t,
            s2,
            t2,
            0,
            shader_name,
        )
    data += struct.pack("<f", 1.0)
    data += b"Nightglass Barlow".ljust(64, b"\0")
    if len(data) != 20548:
        raise RuntimeError(f"font descriptor has unexpected size {len(data)}")
    path.write_bytes(data)


def main():
    for style, font_file in FONT_STYLES.items():
        output_dir = OUTPUT_ROOT / style
        output_dir.mkdir(parents=True, exist_ok=True)
        font_path = FONT_SOURCE / font_file
        for size in SIZES:
            atlas, records = pack_atlas(font_path, size)
            atlas_name = f"atlas_{size}.tga"
            atlas.save(output_dir / atlas_name, compression="tga_rle")
            write_font_dat(output_dir / f"fontImage_{size}.dat", atlas_name, records)
            print(f"wrote {style}/atlas_{size}.tga ({atlas.width}x{atlas.height})")


if __name__ == "__main__":
    main()
