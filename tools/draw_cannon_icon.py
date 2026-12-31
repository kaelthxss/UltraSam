#!/usr/bin/env python3
"""The cannon's HUD icon (D-031) - ours, drawn here: Sam's SBC cannon in profile as an outline, the way ULTRAKILL's weapon
icons are (its revolvers': a white line ~10 px wide on a 700 x 358 picture, and its glow - the line with a soft halo,
tinted by the plugin with the variant's colour; Hud/Hud.cpp's GunPanel).

    <ukvenv>\\Scripts\\python.exe -I tools/draw_cannon_icon.py [--out assets_build/Mods/UltraSam/Hud] [--preview x.png]

Writes Icon_Cannon.tga and Icon_CannonGlow.tga (32-bit, rows top-down). Not ULTRAKILL's - ours to ship (D-023).
"""
import argparse
import math
import sys
from pathlib import Path

W, H = 700, 358
SS = 4            # drawn this many times bigger, then brought down: smooth edges
LINE = 10         # the line's width (its revolvers': 9-10 px)
GLOW = 10         # the halo's blur radius (theirs fades out over ~20 px, ~85 of 255 at the line)
SCALE = 1.15      # the cannon this much bigger round the picture's middle (the owner: "a touch bigger")
TILT = 0.0        # and its muzzle up this many degrees (the owner tried 7: level it is)
# its details, as ULTRAKILL's icons have (the owner, 2026-10-21), in the picture's own place (draw_slot4_icons.details):
# the breech's band doubled, a row of vents by the muzzle, the neck's band before the ring
CANNON_DETAILS = [
    ("line", [(140, 94), (140, 268)]),
    ("line", [(466, 162), (466, 186)]), ("line", [(486, 162), (486, 186)]), ("line", [(506, 162), (506, 186)]),
    ("line", [(526, 162), (526, 186)]), ("line", [(546, 162), (546, 186)]),
    ("line", [(578, 104), (578, 258)]),
]


def write_tga(path, img):
    img = img.convert("RGBA")
    w, h = img.size
    data = img.tobytes()
    px = bytearray(len(data))
    px[0::4], px[1::4], px[2::4], px[3::4] = data[2::4], data[1::4], data[0::4], data[3::4]
    with open(path, "wb") as f:
        f.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, w & 255, w >> 8, h & 255, h >> 8, 32, 0x28]))
        f.write(px)


def arc(cx, cy, r, a0, a1, n=24):
    """points on a circle from a0 to a1 degrees (0 right, 90 down - the picture's y)"""
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
            for i in range(n + 1)]


def shape():
    """the outline: (closed, points) polylines, and the circles: (cx, cy, r, cut) - the cannon pointing right, as Sam holds
    it (his in-hand model: a bare straight barrel - its breech a flattened dome, a ring at
    the muzzle; a seam along its side)"""
    lines, circles = [], []
    x0, xb, xn, xl0, xl1 = 95.0, 160.0, 548.0, 572.0, 625.0      # the back, the dome's edge, the neck, the ring
    top0, bot0, topn, botn, tl, bl = 98.0, 264.0, 111.0, 251.0, 95.0, 267.0     # (a gentle taper to the muzzle)
    R = 54.0                                                     # the dome's corners
    out = arc(x0 + R, top0 + R, R, 180, 270, 12)                 # back top corner
    out += [(xn, topn), (xl0 - 6, tl + 10), (xl0, tl), (xl1, tl), (xl1, bl), (xl0, bl), (xl0 - 6, bl - 10), (xn, botn)]
    out += arc(x0 + R, bot0 - R, R, 90, 180, 12)                 # back bottom corner, up to the back's middle
    lines.append((True, out))

    def edge(x):
        t = (x - x0) / (xn - x0)
        return top0 + (topn - top0) * t, bot0 + (botn - bot0) * t
    # the dome's edge: a band round the breech
    a, b = edge(xb)
    lines.append((False, [(xb, a), (xb, b)]))
    # the seam along its side (a third up from its bottom), with its step by the breech
    _, b0 = edge(xb + 28)
    _, b1 = edge(xn - 22)
    lines.append((False, [(xb + 28, b0 - 66), (xb + 52, b0 - 52), (xn - 22, b1 - 46)]))
    # a gleam along its top (the revolvers' inner lines)
    a0, _ = edge(xb + 60)
    a1, _ = edge(xn - 60)
    lines.append((False, [(xb + 60, a0 + 24), (xn - 60, a1 + 24)]))
    # the bore's rim inside the ring
    lines.append((False, [(xl1 - 22, tl + 22), (xl1 - 22, bl - 22)]))
    return place(lines), circles


def place(lines):
    """the drawing scaled by SCALE and turned by TILT (the muzzle up) round its middle, set in the picture's middle"""
    xs = [x for _, pts in lines for x, _ in pts]
    ys = [y for _, pts in lines for _, y in pts]
    cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
    c, s = math.cos(math.radians(TILT)), math.sin(math.radians(TILT))

    def at(x, y):
        dx, dy = (x - cx) * SCALE, (y - cy) * SCALE
        return W / 2 + dx * c + dy * s, H / 2 - dx * s + dy * c
    return [(closed, [at(x, y) for x, y in pts]) for closed, pts in lines]


def draw():
    from PIL import Image, ImageDraw
    s = SS
    img = Image.new("L", (W * s, H * s), 0)
    d = ImageDraw.Draw(img)
    lines, circles = shape()
    lw = LINE * s

    def poly(points, closed):
        pts = [(x * s, y * s) for x, y in points]
        if closed:
            pts = pts + [pts[0], pts[1]]
        d.line(pts, fill=255, width=lw, joint="curve")
        for x, y in (pts[0], pts[-1]):
            d.ellipse([x - lw / 2, y - lw / 2, x + lw / 2, y + lw / 2], fill=255)

    for closed, pts in lines:
        poly(pts, closed)
    # (its sibling's details drawing: run isolated (-I), its folder isn't on the path by itself)
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from draw_slot4_icons import details, DETAIL
    details(d, CANNON_DETAILS, s, DETAIL * s)
    for cx, cy, r, bCut in circles:
        if bCut:
            # (what's behind the wheel cut away, then the rim and the spokes)
            d.ellipse([(cx - r) * s, (cy - r) * s, (cx + r) * s, (cy + r) * s], fill=0)
            for k in range(6):
                a = math.radians(30 + 60 * k)
                r0, r1 = 20.0, r - LINE / 2
                poly([(cx + r0 * math.cos(a), cy + r0 * math.sin(a)), (cx + r1 * math.cos(a), cy + r1 * math.sin(a))], False)
        d.ellipse([(cx - r) * s, (cy - r) * s, (cx + r) * s, (cy + r) * s], outline=255, width=lw)
    return img.resize((W, H), Image.LANCZOS)


def main() -> int:
    from PIL import Image, ImageFilter, ImageChops
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=str(Path(__file__).resolve().parent.parent / "assets_build" / "Mods" / "UltraSam" / "Hud"))
    ap.add_argument("--preview", default="")
    a = ap.parse_args()
    line = draw()
    halo = line.filter(ImageFilter.GaussianBlur(GLOW)).point(lambda v: min(255, int(v * 0.9)))
    glow = ImageChops.lighter(line, halo)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    for name, alpha in (("Icon_Cannon", line), ("Icon_CannonGlow", glow)):
        img = Image.new("RGBA", (W, H), (255, 255, 255, 0))
        img.putalpha(alpha)
        write_tga(out / f"{name}.tga", img)
    if a.preview:
        # (as the HUD shows it: green - the cannonball's variant - on its dark panel, the icon and the glow over it)
        pv = Image.new("RGBA", (W, H * 2), (20, 20, 20, 255))
        for i, alpha in enumerate((line, glow)):
            tint = Image.new("RGBA", (W, H), (60, 220, 60, 255))
            tint.putalpha(alpha)
            pv.alpha_composite(tint, (0, H * i))
        pv.convert("RGB").save(a.preview)
    print(f"cannon icon: {out / 'Icon_Cannon.tga'}, {out / 'Icon_CannonGlow.tga'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
