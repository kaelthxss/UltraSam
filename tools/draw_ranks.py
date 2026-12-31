#!/usr/bin/env python3
"""The style meter's ranks with Devil May Cry 4's words (the owner, 2026-10-21: "change D, SSS and the rest for their
analogues from DMC4"; ULTRAKILL's top rank gives way to SSS): DEADLY!, CARNAGE!, BRUTAL!, ATOMIC!, SMOKIN'!,
SMOKIN' STYLE!!, SMOKIN' SEXY STYLE!!! (SSS: Devil May Cry 5's - the owner's friends' praise for something badass, his
word 2026-11-28; DMC4's was SMOKIN' SICK STYLE!!!) - drawn as ULTRAKILL's rank pictures are (its RankD..RankSSS, read
from assets_build: extract_hud.py): the rank's letters big in their colour, the rest of the word white, a condensed bold
face (Windows' Bahnschrift, width 75, weight 700 - the nearest to its pictures' face), its letters' heights, its colours.

    <ukvenv>\\Scripts\\python.exe -I tools/draw_ranks.py [--hud assets_build/Mods/UltraSam/Hud] [--preview x.png]

Writes StyleRank0.tga .. StyleRank6.tga (32-bit, rows top-down) next to ULTRAKILL's. Ours to ship but for the colours,
read from the player's own ULTRAKILL pictures (D-002).
"""
import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from extract_hud import write_tga  # noqa: E402

FONT = r"C:\Windows\Fonts\bahnschrift.ttf"
AXES = (700, 75)   # its weight, its width
SS = 3             # drawn this many times bigger, then brought down: smooth edges
LETTERS_SQUEEZE = 0.8   # SS and SSS: their letters this narrow
LETTERS_PACK = 0.06     # and this much of their size closer
# (the rank's letters, the rest of its word)
RANKS = [("D", "EADLY!"), ("C", "ARNAGE!"), ("B", "RUTAL!"), ("A", "TOMIC!"), ("S", "MOKIN'!"),
         ("SS", "MOKIN' STYLE!!"), ("SSS", "MOKIN' SEXY STYLE!!!")]


def boxes(img):
    """ULTRAKILL's picture: the coloured letters' box and the white word's box"""
    px = img.load()
    w, h = img.size
    col, wht = [w, h, -1, -1], [w, h, -1, -1]
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a < 128:
                continue
            box = wht if min(r, g, b) > 200 else col if max(r, g, b) - min(r, g, b) > 80 else None
            if box is None:
                continue
            box[0], box[1], box[2], box[3] = min(box[0], x), min(box[1], y), max(box[2], x), max(box[3], y)
    return col, wht


def colour(img, box):
    """its letters' colour: the commonest strong one in their box"""
    px = img.load()
    seen = {}
    for y in range(box[1], box[3] + 1):
        for x in range(box[0], box[2] + 1):
            r, g, b, a = px[x, y]
            if a > 200 and max(r, g, b) - min(r, g, b) > 80:
                seen[(r, g, b)] = seen.get((r, g, b), 0) + 1
    return max(seen, key=seen.get) if seen else (255, 255, 255)


def font(size):
    from PIL import ImageFont
    f = ImageFont.truetype(FONT, size)
    f.set_variation_by_axes(list(AXES))
    return f


def cap_size(height):
    """the font size whose capitals are this tall"""
    f = font(100)
    t = f.getbbox("H")
    return max(1, round(100 * height / (t[3] - t[1])))


def draw(uk, letters, word):
    from PIL import Image, ImageDraw
    w, h = uk.size
    col, wht = boxes(uk)
    c = colour(uk, col)
    W, H = w * SS, h * SS
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    big = font(cap_size((col[3] - col[1] + 1) * SS))
    small = font(cap_size((wht[3] - wht[1] + 1) * SS))
    base = (col[3] + 1) * SS
    x = col[0] * SS
    # (SS and SSS: their letters packed closer and narrower - at full width they left the long words no room, the owner
    # 2026-10-21: "SS and SSS don't fit because of the big S's")
    squeeze = 1.0 if len(letters) == 1 else LETTERS_SQUEEZE
    pack = 0 if len(letters) == 1 else LETTERS_PACK * big.size
    lw = sum(d.textlength(ch, font=big) for ch in letters) - pack * (len(letters) - 1)
    tmpL = Image.new("RGBA", (int(lw) + 8 * SS, H), (0, 0, 0, 0))
    dl = ImageDraw.Draw(tmpL)
    xl = 0.0
    for ch in letters:
        dl.text((xl, base), ch, font=big, fill=c + (255,), anchor="ls")
        xl += d.textlength(ch, font=big) - pack
    tmpL = tmpL.resize((max(1, int(tmpL.width * squeeze)), H), Image.LANCZOS)
    img.alpha_composite(tmpL, (int(x), 0))
    x2 = x + lw * squeeze + 2 * SS
    # (the word: as tall as ULTRAKILL's, squeezed across to fit the picture)
    ww = d.textlength(word, font=small)
    room = W - x2 - 4 * SS
    if ww <= room:
        d.text((x2, base), word, font=small, fill=(255, 255, 255, 255), anchor="ls")
    else:
        tmp = Image.new("RGBA", (int(ww) + 8 * SS, H), (0, 0, 0, 0))
        ImageDraw.Draw(tmp).text((0, base), word, font=small, fill=(255, 255, 255, 255), anchor="ls")
        tmp = tmp.resize((int(room), H), Image.LANCZOS)
        img.alpha_composite(tmp, (int(x2), 0))
    return img.resize((w, h), Image.LANCZOS)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--hud", default="assets_build/Mods/UltraSam/Hud")
    ap.add_argument("--preview", default="")
    a = ap.parse_args()
    from PIL import Image
    hud = Path(a.hud)
    out = []
    for i, (letters, word) in enumerate(RANKS):
        src = hud / f"Rank{i}.tga"
        if not src.exists():
            print(f"{src} missing - tools/extract_hud.py first", file=sys.stderr)
            return 1
        img = draw(Image.open(src).convert("RGBA"), letters, word)
        write_tga(hud / f"StyleRank{i}.tga", img)
        out.append(img)
        print(f"StyleRank{i}.tga  {letters}{word}")
    if a.preview:
        w, h = out[0].size
        sheet = Image.new("RGBA", (w, h * len(out)), (40, 40, 40, 255))
        for i, img in enumerate(out):
            sheet.alpha_composite(img, (0, i * h))
        sheet.save(a.preview)
    return 0


if __name__ == "__main__":
    sys.exit(main())
