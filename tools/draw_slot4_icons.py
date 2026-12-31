#!/usr/bin/env python3
"""The HUD icons of slot 4's rocket launcher and flamethrower (D-033) - ours, drawn here as the cannon's is
(tools/draw_cannon_icon.py): Sam's in-hand models in profile as outlines, the way ULTRAKILL's weapon icons are (a white
line ~10 px wide on a 700 x 358 picture, and its glow - the line with a soft halo; tinted by the plugin with the variant's
colour: the rocket launcher Freezeframe's blue, the flamethrower Firestarter's red - Hud/Hud.cpp's GunPanel).

    <ukvenv>\\Scripts\\python.exe -I tools/draw_slot4_icons.py [--out assets_build/Mods/UltraSam/Hud] [--preview x.png]

The outlines: traced once (2026-10-20) from his models' profiles on a flat colour (us_fTestCannonLook, us_bTestMatte) and
simplified - the points below, not his pictures. Writes Icon_Rocket(Glow).tga, Icon_Flamer(Glow).tga (32-bit, rows
top-down). Not ULTRAKILL's - ours to ship (D-023).
"""
import argparse
import sys
from pathlib import Path

W, H = 700, 358
SS = 4            # drawn this many times bigger, then brought down: smooth edges
LINE = 10         # the line's width (ULTRAKILL's revolvers': 9-10 px)
DETAIL = 7        # its details' (their panels, seams, vents - thinner, as theirs inside)
GLOW = 10         # the halo's blur radius

# the rocket launcher (muzzle right): its outline; a slot along its side (closed polylines)
ROCKET = [
    [(336.8, 40.0), (355.3, 41.3), (391.0, 78.4), (516.8, 78.4), (626.7, 111.5), (625.4, 120.8), (585.6, 132.7),
     (596.2, 145.9), (649.2, 145.9), (649.2, 213.4), (633.3, 270.3), (647.9, 316.7), (624.0, 316.7), (589.6, 283.6),
     (338.1, 287.6), (238.8, 239.9), (237.5, 225.3), (140.8, 214.7), (117.0, 200.2), (73.3, 250.5), (60.1, 225.3),
     (79.9, 176.4), (66.7, 165.8), (48.2, 103.5), (54.8, 86.3), (89.2, 74.4), (109.1, 94.3), (152.8, 81.0),
     (166.0, 65.2), (226.9, 59.9), (245.4, 78.4), (311.6, 78.4), (315.6, 119.4), (315.6, 78.4), (336.8, 77.1)],
    [(543.3, 239.9), (548.6, 253.1), (387.1, 254.5), (395.0, 247.8), (518.1, 247.8)],
]
# the flamethrower (nozzle right): its outline; the gap by its grip
FLAMER = [
    [(219.0, 79.3), (330.1, 79.3), (347.0, 87.0), (357.2, 117.5), (360.6, 112.4), (436.1, 113.3), (437.8, 117.5),
     (649.8, 116.7), (650.7, 129.4), (637.9, 155.7), (619.3, 158.2), (617.6, 186.2), (613.4, 196.4), (454.7, 195.5),
     (457.3, 212.5), (626.1, 211.7), (641.3, 198.9), (643.9, 182.8), (649.8, 179.4), (649.0, 172.6), (654.9, 155.7),
     (659.2, 157.4), (654.9, 178.6), (659.2, 187.1), (654.1, 202.3), (630.3, 224.4), (471.7, 226.9), (453.9, 223.5),
     (451.4, 233.7), (434.4, 248.1), (401.3, 249.0), (384.4, 244.7), (381.8, 250.7), (285.1, 277.8), (246.9, 258.3),
     (246.1, 215.9), (242.7, 204.9), (205.4, 265.1), (162.1, 254.1), (214.7, 182.8), (208.8, 176.9), (191.0, 206.6),
     (66.3, 261.7), (40.0, 176.9), (180.8, 146.3), (181.6, 141.3), (196.9, 126.0), (192.7, 108.2), (198.6, 92.9),
     (203.7, 85.3)],
    [(362.3, 207.4), (386.0, 213.4), (427.6, 210.0), (438.6, 221.8), (427.6, 230.3), (401.3, 230.3), (375.0, 220.1)],
]

# their details (the owner, 2026-10-21: "ULTRAKILL's icons have lots of details - give ours the same"): on the models'
# own parts - their profiles under the outlines; ("line", points), ("box", x0, y0, x1, y1), ("circle", x, y, r)
ROCKET_DETAILS = [
    # the rocket loaded on top: its belly, its cone's base, its back band
    ("line", [(318, 147), (585, 147)]), ("line", [(525, 92), (525, 143)]), ("line", [(347, 90), (347, 143)]),
    ("line", [(362, 90), (362, 143)]),
    # its hazard panel: a box, its stripes
    ("box", 336, 154, 430, 180), ("line", [(352, 176), (364, 158)]), ("line", [(372, 176), (384, 158)]),
    ("line", [(392, 176), (404, 158)]), ("line", [(412, 176), (424, 158)]),
    # the tube under it: its top seam, its vents
    ("line", [(325, 198), (548, 198)]),
    ("line", [(452, 210), (452, 228)]), ("line", [(468, 210), (468, 228)]), ("line", [(484, 210), (484, 228)]),
    ("line", [(500, 210), (500, 228)]), ("line", [(516, 210), (516, 228)]),
    # the muzzle's ring: a double band
    ("line", [(566, 154), (566, 262)]), ("line", [(584, 160), (584, 256)]),
    # the body behind: its seam, its top panel
    ("line", [(306, 104), (306, 212)]), ("line", [(232, 122), (296, 122)]),
    # the grip's bar and its bolt
    ("line", [(126, 104), (186, 172)]), ("circle", 196, 180, 11),
]
FLAMER_DETAILS = [
    # its tank on top: its bottom, its two knobs, their stems
    ("line", [(200, 121), (350, 121)]), ("circle", 258, 97, 9), ("circle", 308, 97, 9),
    ("line", [(288, 121), (288, 136)]), ("line", [(330, 121), (330, 136)]),
    # the body's seam to the barrel's housing; the housing's top and bottom lines; its band
    ("line", [(362, 120), (362, 196)]), ("line", [(372, 138), (598, 138)]), ("line", [(440, 182), (600, 182)]),
    ("line", [(520, 118), (520, 150)]), ("line", [(545, 118), (545, 150)]),
    # the canister under it: its plate, its two bars
    ("box", 266, 212, 326, 246), ("line", [(286, 220), (286, 238)]), ("line", [(306, 220), (306, 238)]),
    # the stock: its edge, its butt plate; the grip's edge
    ("line", [(66, 186), (176, 154)]), ("line", [(54, 186), (74, 246)]), ("line", [(184, 246), (214, 196)]),
]


def details(d, items, s, lw):
    """its details on the drawing (s: its scale, lw: their width there)"""
    for item in items:
        if item[0] == "line":
            pts = [(x * s, y * s) for x, y in item[1]]
            d.line(pts, fill=255, width=lw, joint="curve")
            for x, y in (pts[0], pts[-1]):
                d.ellipse([x - lw / 2, y - lw / 2, x + lw / 2, y + lw / 2], fill=255)
        elif item[0] == "box":
            _, x0, y0, x1, y1 = item
            d.rectangle([x0 * s, y0 * s, x1 * s, y1 * s], outline=255, width=lw)
        elif item[0] == "circle":
            _, cx, cy, r = item
            d.ellipse([(cx - r) * s, (cy - r) * s, (cx + r) * s, (cy + r) * s], outline=255, width=lw)


def write_tga(path, img):
    img = img.convert("RGBA")
    w, h = img.size
    data = img.tobytes()
    px = bytearray(len(data))
    px[0::4], px[1::4], px[2::4], px[3::4] = data[2::4], data[1::4], data[0::4], data[3::4]
    with open(path, "wb") as f:
        f.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, w & 255, w >> 8, h & 255, h >> 8, 32, 0x28]))
        f.write(px)


def draw(polys, items=()):
    from PIL import Image, ImageDraw
    s = SS
    img = Image.new("L", (W * s, H * s), 0)
    d = ImageDraw.Draw(img)
    lw = LINE * s
    for poly in polys:
        pts = [(x * s, y * s) for x, y in poly]
        d.line(pts + [pts[0], pts[1]], fill=255, width=lw, joint="curve")
    details(d, items, s, DETAIL * s)
    return img.resize((W, H), Image.LANCZOS)


def main() -> int:
    from PIL import Image, ImageFilter, ImageChops
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=str(Path(__file__).resolve().parent.parent / "assets_build" / "Mods" / "UltraSam" / "Hud"))
    ap.add_argument("--preview", default="")
    a = ap.parse_args()
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    previews = []
    for name, polys, items, tint in (("Icon_Rocket", ROCKET, ROCKET_DETAILS, (40, 170, 255)),
                                     ("Icon_Flamer", FLAMER, FLAMER_DETAILS, (255, 60, 50))):
        line = draw(polys, items)
        halo = line.filter(ImageFilter.GaussianBlur(GLOW)).point(lambda v: min(255, int(v * 0.9)))
        glow = ImageChops.lighter(line, halo)
        for n, alpha in ((name, line), (name + "Glow", glow)):
            img = Image.new("RGBA", (W, H), (255, 255, 255, 0))
            img.putalpha(alpha)
            write_tga(out / f"{n}.tga", img)
        previews.append((line, glow, tint))
        print(f"{name}: {out / (name + '.tga')}, {out / (name + 'Glow.tga')}")
    if a.preview:
        pv = Image.new("RGBA", (W * 2, H * 2), (20, 20, 20, 255))
        for i, (line, glow, tint) in enumerate(previews):
            for j, alpha in enumerate((line, glow)):
                t = Image.new("RGBA", (W, H), tint + (255,))
                t.putalpha(alpha)
                pv.alpha_composite(t, (W * j, H * i))
        pv.convert("RGB").save(a.preview)
    return 0


if __name__ == "__main__":
    sys.exit(main())
