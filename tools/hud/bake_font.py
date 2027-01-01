#!/usr/bin/env python3
"""Bakes assets/hud_*.tgf from Chakra Petch, spaced as fpvOS's receivers set their text. Needs Pillow.

bake_font.py service/hud_font/ChakraPetch-SemiBold.ttf assets

As kestrel-gnd's tools/ui_font_bake.py has it (GPL-3.0): every glyph's advance is a whole pixel at 40 px, scaled to the
size and never kerned, and its ink starts 2 px in at 40 px. The sizes are the canopy's own (ui/canopy.hpp kText*), so not
whole pixels. The .tgf layout is that of tinkerglass's device/lib/ui/font/gen_font.py, with the last 16 bits of a glyph's
record, unused there, the 256ths of a pixel of its advance. Stored gzipped: the HUD reads it through zlib.
"""
import gzip
import math
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

FH = math.tan(0.785 / 2) * 3.2          # ui/canopy.hpp screen_frame, at 1920x1080
_target = FH * 16 / 9 - 0.02
_ex = _target * 3.2 / (math.cos(0.26) * 3.2 + _target * math.sin(0.26))
WORLD = 540 / FH * 3.2 / (3.2 - math.sin(0.26) * _ex)  # pixels of the flat panel to a world unit


def world(size):
    """The pixels of a text that is `size` world units high: 40 of its cell's 64."""
    return size * WORLD * 40 / 64


SIZES = {
    "label": world(0.040), "note": world(0.055), "row": world(0.058), "unit": world(0.082), "state": world(0.125),
    "big": world(0.185), "arena": world(0.07),
    # flat text: the menu's 15, 18, 20, 21, 23 and 30, the Stats screen's, the idle screen's
    "s15": 15, "s17": 17, "s18": 18, "s19": 19, "s20": 20, "s21": 21, "s23": 23, "s25": 25, "small": 30, "s36": 36, "mid": 44, "idle": 45.8,
}
OVER = 8  # drawn this many times larger, then averaged


def bake(path, px):
    font = ImageFont.truetype(path, px * OVER)
    reference = ImageFont.truetype(path, 40)
    ascent = math.ceil(font.getmetrics()[0] / OVER)
    line = math.ceil(sum(font.getmetrics()) / OVER)
    table, data = b"", b""
    codes = list(range(32, 127)) + [0x95, 0xB0]  # 0x95: the bullet, as in Windows-1252
    for code in codes:
        char = "\u2022" if code == 0x95 else chr(code)
        pad = 4
        size = (math.ceil(px * 2) + 2 * pad, ascent + line + 2 * pad)
        big = Image.new("L", (size[0] * OVER, size[1] * OVER))
        at = (pad * OVER + 2 * px / 40 * OVER, (pad + ascent) * OVER)
        ImageDraw.Draw(big).text(at, char, font=font, fill=255, anchor="ls")
        image = big.resize(size, Image.Resampling.BOX)
        box = image.getbbox() or (pad, pad, pad, pad)
        ink = image.crop(box).tobytes() if box[2] > box[0] else b""
        advance = round(round(reference.getlength(char)) * px / 40 * 256)
        table += struct.pack("<IHHhhHHI", code, box[2] - box[0], box[3] - box[1], box[0] - pad, box[1] - pad,
                             advance >> 8, advance & 255, len(data))
        data += ink
    return b"TGF1" + struct.pack("<HHHHI", round(px), line, ascent, len(codes), 0) + table + data


def main():
    face, out = sys.argv[1:3]
    for name, px in SIZES.items():
        blob = gzip.compress(bake(face, px), 9, mtime=0)
        with open(f"{out}/hud_{name}.tgf", "wb") as f:
            f.write(blob)
        print(f"hud_{name}.tgf: {px:.2f} px, {len(blob)} bytes")


if __name__ == "__main__":
    main()
