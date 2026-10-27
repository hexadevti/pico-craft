#!/usr/bin/env python3
"""Draw the PicoMultiLoader icon: a grass block, 32x32, 4-bit BMP.

Pixel values are PicoMultiLoader palette roles, not colours (see its
docs/apps.md): the loader paints each role in the user's theme. The BMP's own
palette holds the default (Graphite) theme colours so the file also looks
right in an image viewer.

usage: python tools/make_icon.py [pml/icon.bmp]
"""
import struct
import sys

from PIL import Image, ImageDraw

CLEAR, PANEL, FIELD, LINE, DIM, FG, BRIGHT, ACCENT, ACCDK, OK, WARN = range(11)

GRAPHITE = [
    0x000000, 0x172030, 0x212C40, 0x33415C, 0x7A88A3, 0xD5DDEB, 0xFFFFFF,
    0x4CC3FF, 0x1D5F86, 0x5FD98A, 0xFFB347, 0xFF6B6B, 0xB48CFF,
    0x4CC3FF, 0xB48CFF, 0x5FD98A,
]


def draw():
    img = Image.new('P', (32, 32), CLEAR)
    d = ImageDraw.Draw(img)
    # Isometric cube: top face, then the two side faces.
    top, left, right, mid = (16, 2), (3, 8), (28, 8), (16, 14)
    bl, br, bottom = (3, 22), (28, 22), (16, 28)
    d.polygon([left, mid, bottom, bl], fill=WARN)        # dirt, lit side
    d.polygon([mid, right, br, bottom], fill=DIM)        # dirt, shaded side
    # Grass hanging over the sides, with a ragged lower edge.
    drip = [3, 4, 2, 4, 3, 2, 4, 3, 2, 3, 4, 2, 3]
    for i in range(13):
        for x in (3 + i, 4 + i + 12):
            if x > 28:
                continue
            # Upper edge of the side faces at this column.
            y0 = 8 + (x - 3) * 6 // 13 if x <= 16 else 14 - (x - 16) * 6 // 12
            for y in range(y0, y0 + drip[(x * 7) % 13]):
                if img.getpixel((x, y)) in (WARN, DIM):
                    img.putpixel((x, y), OK)
    d.polygon([top, right, mid, left], fill=OK)          # grass top
    # Outlines and the front edge highlight.
    d.line([top, right, br, bottom, bl, left, top], fill=PANEL)
    d.line([left, mid, right], fill=BRIGHT)
    d.line([mid, bottom], fill=BRIGHT)
    # A few lighter blades on top.
    for x, y in [(12, 6), (19, 7), (15, 10), (22, 9), (9, 9)]:
        img.putpixel((x, y), BRIGHT)
    return img


def write_bmp(path, img):
    w, h = img.size
    row_bytes = (w * 4 + 31) // 32 * 4
    pixels = bytearray()
    for y in range(h - 1, -1, -1):          # bottom-up
        row = bytearray(row_bytes)
        for x in range(w):
            v = img.getpixel((x, y)) & 15
            row[x // 2] |= v << 4 if x % 2 == 0 else v
        pixels += row
    palette = b''.join(struct.pack('<BBBB', c & 255, c >> 8 & 255, c >> 16, 0)
                       for c in GRAPHITE)
    offset = 14 + 40 + len(palette)
    header = struct.pack('<2sIHHI', b'BM', offset + len(pixels), 0, 0, offset)
    info = struct.pack('<IiiHHIIiiII', 40, w, h, 1, 4, 0, len(pixels),
                       2835, 2835, 16, 16)
    with open(path, 'wb') as f:
        f.write(header + info + palette + pixels)


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'pml/icon.bmp'
    write_bmp(out, draw())
    print(out)
