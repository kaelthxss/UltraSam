#!/usr/bin/env python3
"""UltraSam's icon, drawn by code from nothing of anyone's: the page's U before its red sun. The setup's exe, its window and the
desktop's shortcut have it (build_release.py writes it into the payload).

    python installer/icon.py <UltraSam.ico>
"""
import sys

from PIL import Image, ImageDraw

NIGHT, DEEP, RED, HOT = (11, 10, 13), (58, 10, 14), (206, 26, 18), (255, 74, 34)
WHITE, GREY = (246, 243, 236), (178, 170, 160)
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
# (the page's U: on a 26 x 34 box, its strokes 8 wide, its corners cut)
U_W, U_H = 26, 34
U = [(0, 0), (8, 0), (8, 26), (18, 26), (18, 0), (26, 0), (26, 28), (20, 34), (6, 34), (0, 28)]
# each size drawn on its own pixels: its U's width and height, its sun's radius, every which row of the sun's foot left out
SIZES = {16: (8, 10, 7.0, 3), 24: (12, 15, 10.5, 4), 32: (16, 20, 14.0, 5), 48: (23, 30, 20.5, 6), 64: (30, 39, 27.5, 6)}


def dither(x, y, t):
    """is this pixel the second colour, t (0..1) of the way to it"""
    return (BAYER[y % 4][x % 4] + 0.5) / 16.0 < t


def drawn(n):
    w, h, sun, gap = SIZES[n]
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    px = im.load()
    corner = max(1, n // 8) - 1 + (n >= 32)
    for y in range(n):
        for x in range(n):
            if min(x, n - 1 - x) + min(y, n - 1 - y) >= corner:
                px[x, y] = (*(DEEP if dither(x, y, max(0.0, y / n - 0.2)) else NIGHT), 255)
    cx, cy = (n - 1) / 2, n * 0.47
    for y in range(n):
        if (y - cy) / sun > 0.15 and int(y - cy) % gap == 0:
            continue
        for x in range(n):
            if (x - cx) ** 2 + (y - cy) ** 2 <= sun * sun:
                px[x, y] = (*(HOT if dither(x, y, 0.55 - 0.75 * (y - cy + sun) / (2 * sun)) else RED), 255)
    big = Image.new("L", (U_W * 16, U_H * 16), 0)
    ImageDraw.Draw(big).polygon([(x * 16, y * 16) for x, y in U], fill=255)
    letter = big.resize((w, h), Image.BOX).point(lambda v: 255 if v >= 128 else 0).convert("1")
    x0, y0, shade = (n - w) // 2, (n - h) // 2, max(1, n // 24)
    im.paste((*NIGHT, 255), (x0 + shade, y0 + shade), letter)
    im.paste((*WHITE, 255), (x0, y0), letter)
    # (its foot darker, as the page's word - where there are pixels enough for it)
    foot, on = h // 4, letter.load()
    for y in range(h - foot, h) if n >= 32 else ():
        for x in range(w):
            if on[x, y] and dither(x0 + x, y0 + y, (y - h + foot) / foot * 0.5):
                px[x0 + x, y0 + y] = (*GREY, 255)
    return im


def write(path):
    small = [drawn(n) for n in SIZES]
    big = small[-1].resize((256, 256), Image.NEAREST)
    # (plain bitmaps inside: every reader of icons knows them)
    big.save(path, format="ICO", sizes=[im.size for im in (*small, big)], append_images=small, bitmap_format="bmp")


if __name__ == "__main__":
    write(sys.argv[1])
