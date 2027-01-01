#!/usr/bin/env python3
"""The idle screen's picture and wordmark, as fpvOS makes them, in assets/idle_bg.bin. Needs Pillow.

bake_bg.py background.png service/hud_font/ChakraPetch-SemiBold.ttf assets/idle_bg.bin

The picture is br-external/board/ascent-vrx-pro/rootfs-overlay/etc/kestrel/background.png of github.com/gehee/fpvOS
(GPL-3.0), a byte a pixel: stored as RGB it would take 6 MB of the install's RAM. The wordmark's size is fpvOS's
(hud/osd_images.cpp, hud/hud_idle.cpp): the largest whose ink fits 1024 x 133 of a 2048 x 256 texture drawn
0.3315 of the screen high.
"""
import gzip
import math
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

W, H, TILE = 1920, 1080, 120
SCALE = 0.3315 * H / 256
picture = Image.open(sys.argv[1]).convert("RGB").resize((W, H), Image.LANCZOS)
colours, pixels = b"", bytearray(W * H)
for top in range(0, H, TILE):
    for left in range(0, W, TILE):  # a palette for each: one for all of it loses the small red roofs
        part = picture.crop((left, top, left + TILE, top + TILE)).quantize(256, dither=Image.Dither.NONE)
        colours += bytes(part.getpalette()[:768]).ljust(768, b"\0")
        data = part.tobytes()
        for y in range(TILE):
            pixels[(top + y) * W + left:(top + y) * W + left + TILE] = data[y * TILE:(y + 1) * TILE]

size = 400
while True:  # in the texture's pixels, as fpvOS picks it
    font = ImageFont.truetype(sys.argv[2], size)
    at = [0]  # not kerned, each letter's advance a whole pixel or less, as cairo sets it
    for letter in "fpvOS":
        at.append(at[-1] + int(font.getlength(letter)))
    l, t, r, b = font.getbbox("fpvOS")
    # cairo measures the outline, Pillow the pixels it touches
    if at[4] + font.getbbox("S")[2] - l <= 1024 and b - t - 1 <= 256 * 0.52:
        break
    size -= 1
wide, tall = at[5] + 40, 256
masks = [Image.new("L", (wide, tall)) for _ in range(2)]
for i, letter in enumerate("fpvOS"):
    ImageDraw.Draw(masks[i >= 3]).text((20 + at[i], 20), letter, 255, font)
masks = [mask.resize((round(wide * SCALE), round(tall * SCALE)), Image.BILINEAR) for mask in masks]
boxes = [mask.getbbox() for mask in masks]
l, t = min(box[0] for box in boxes), min(box[1] for box in boxes)
r, b = max(box[2] for box in boxes), max(box[3] for box in boxes)
masks = [mask.crop((l, t, r, b)).tobytes() for mask in masks]
with gzip.GzipFile(sys.argv[3], "wb", mtime=0) as out:  # read through zlib
    out.write(struct.pack("<4sHH", b"FPBG", W, H) + colours + bytes(pixels))
    out.write(struct.pack("<HH", r - l, b - t) + masks[0] + masks[1])
