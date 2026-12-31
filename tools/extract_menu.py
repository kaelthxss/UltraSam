#!/usr/bin/env python3
"""Sam's menu in ULTRAKILL's style (the owner, 2026-10-20 - a placeholder he'll redraw in Sam's style later): its backdrop
and logo made from the player's own ULTRAKILL (D-002: never into git or a release).

    <UnityPy venv python> -I tools/extract_menu.py [--game "<ULTRAKILL folder>"] [--out assets_src/ultrakill/Textures/Menu]

Writes <out>/Backdrop.png (1920x1080: black, ULTRAKILL's circuit at its 0.25 grey, V1 drawn in text mode on the right -
as its main menu, docs/notes/ultrakill-menu.md), <out>/Circuit.png (the circuit alone, for the other menus),
<out>/Logo.png (its text-mode logo), <out>/Frame.png and Fill.png (its buttons' rounded border and fill - 9-sliced, their
corners each a quarter) and <out>/Font.png (its font VCR OSD Mono: ASCII 32..126 in 16 columns of 32x40 cells - the
plugin makes Sam's font of it). The main menu alive (the plugin draws its layers): <out>/V1.png (V1 on clear),
<out>/CircuitTile.png (the circuit's tile) and --texts (Mods/UltraSam/Menu/MenuTexts.txt: its code, V1's statuses and
its left side's lines, with their places on its 1280x720 canvas - from its main menu's scene - and its logo's box, its
Title's). Our name: <out>/LogoUS.png (ULTRASAM in its logo's letters - its ULTRA and A, our S and M drawn in its
grid; its size in --texts). Then:
    <venv python> -I tools/convert_textures.py assets_src/ultrakill/Textures assets_build/Mods/UltraSam/Textures
"""
import argparse
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
WANT = ("TextmodeCircuit", "TextmodeV1", "TextmodeV1Wings", "TextmodeLogo", "Round_BorderLarge", "Round_FillLarge")
FONT = "VCR_OSD_MONO_1.001"
CELL_W, CELL_H, FONT_PX = 32, 40, 36
W, H = 1920, 1080
# ULTRAKILL's main menu (seen at 1920x1080): V1 about 900 px high, its middle ~450 px right of the screen's.
V1_AT, V1_SCALE = (470, 10), 1.0
CIRCUIT_GREY = 0.25


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", type=Path, default=Path("assets_src/ultrakill/Textures/Menu"))
    ap.add_argument("--texts", type=Path, default=Path("assets_build/Mods/UltraSam/Menu/MenuTexts.txt"))
    a = ap.parse_args()
    try:
        import UnityPy
        from PIL import Image
    except ImportError:
        print("UnityPy and Pillow needed (run it with the UnityPy venv's python)", file=sys.stderr)
        return 2
    bundle = Path(a.game) / "ULTRAKILL_Data/StreamingAssets/aa/StandaloneWindows64/assets_assets_assets/textures.bundle"
    if not bundle.exists():
        print(f"not found: {bundle}", file=sys.stderr)
        return 1
    env = UnityPy.load(str(bundle))
    img = {}
    for o in env.objects:
        if o.type.name != "Texture2D":
            continue
        t = o.read()
        if t.m_Name in WANT and t.m_Name not in img:
            img[t.m_Name] = t.image.convert("RGBA")
    font = None
    fonts = Path(a.game) / "ULTRAKILL_Data/StreamingAssets/aa/StandaloneWindows64/assets_assets_assets/fonts.bundle"
    for o in UnityPy.load(str(fonts)).objects:
        if o.type.name == "Font":
            f = o.read()
            if f.m_Name == FONT and f.m_FontData:
                font = bytes(f.m_FontData)
    if font is None:
        print(f"its font {FONT} not found in {fonts}", file=sys.stderr)
        return 1
    missing = [n for n in WANT if n not in img]
    if missing:
        print(f"missing in its textures: {missing}", file=sys.stderr)
        return 1

    out = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    # the circuit, tiled, at its grey
    c = img["TextmodeCircuit"]
    c = Image.merge("RGBA", (*(ch.point(lambda v: int(v * CIRCUIT_GREY)) for ch in c.split()[:3]), c.getchannel("A")))
    for y in range(0, H, c.height):
        for x in range(0, W, c.width):
            out.alpha_composite(c, (x, y))

    # V1 in text mode: its parts around its middle
    def put(name, size, offset):
        im = img[name].resize((int(size[0] * V1_SCALE), int(size[1] * V1_SCALE)), Image.LANCZOS)
        cx = W / 2 + (V1_AT[0] + offset[0] * V1_SCALE)
        cy = H / 2 - (V1_AT[1] + offset[1] * V1_SCALE)
        out.alpha_composite(im, (int(cx - im.width / 2), int(cy - im.height / 2)))

    # (its body has its left wings; its right ones on the same canvas - their place taken by its arms in ULTRAKILL when
    # the player has them: here its wings, a placeholder)
    put("TextmodeV1Wings", (740, 825), (0, 0))
    put("TextmodeV1", (740, 825), (0, 0))

    a.out.mkdir(parents=True, exist_ok=True)
    out.convert("RGB").save(a.out / "Backdrop.png")
    img["TextmodeLogo"].save(a.out / "Logo.png")
    # the circuit alone (as ULTRAKILL's options: its 0.12 grey)
    circ = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    c2 = img["TextmodeCircuit"]
    c2 = Image.merge("RGBA", (*(ch.point(lambda v: int(v * 0.12)) for ch in c2.split()[:3]), c2.getchannel("A")))
    for y in range(0, H, c2.height):
        for x in range(0, W, c2.width):
            circ.alpha_composite(c2, (x, y))
    circ.convert("RGB").save(a.out / "Circuit.png")
    # the buttons' sprites, white on clear
    for name, dst in (("Round_BorderLarge", "Frame.png"), ("Round_FillLarge", "Fill.png")):
        s = img[name]
        # (128 px: the texture's power of two above its 83 - its rounding kept)
        s = s.resize((128, 128), Image.LANCZOS)
        Image.merge("RGBA", (*Image.new("RGB", s.size, (255, 255, 255)).split(), s.getchannel("A"))).save(a.out / dst)
    # its font in a grid: white, its shape in the alpha
    import io
    from PIL import ImageDraw, ImageFont
    ft = ImageFont.truetype(io.BytesIO(font), FONT_PX)
    grid = Image.new("RGBA", (16 * CELL_W, 256), (255, 255, 255, 0))
    alpha = Image.new("L", grid.size, 0)
    d = ImageDraw.Draw(alpha)
    asc, desc = ft.getmetrics()
    for i, code in enumerate(range(32, 127)):
        cx, cy = (i % 16) * CELL_W, (i // 16) * CELL_H
        ch = chr(code)
        w = d.textlength(ch, font=ft)
        d.text((cx + (CELL_W - w) / 2, cy + (CELL_H - (asc + desc)) / 2), ch, font=ft, fill=255)
    grid.putalpha(alpha)
    grid.save(a.out / "Font.png")
    bb = Image.new("L", (64, 64), 0)
    ImageDraw.Draw(bb).text((0, 0), "H", font=ft, fill=255)
    print(f"font: {FONT} {FONT_PX}px, its H {bb.getbbox()}, ascent {asc} descent {desc}")
    # a slider's fill: diagonal stripes, white on clear, tiling (ours - drawn here, as ULTRAKILL's sliders look)
    hatch = Image.new("L", (32, 32), 0)
    hp = hatch.load()
    for y in range(32):
        for x in range(32):
            if (x + y) % 16 < 6:
                hp[x, y] = 255
    Image.merge("RGBA", (*Image.new("RGB", (32, 32), (255, 255, 255)).split(), hatch)).save(a.out / "Hatch.png")
    print(f"menu: Backdrop.png {W}x{H}, Logo.png {img['TextmodeLogo'].size[0]}x{img['TextmodeLogo'].size[1]} -> {a.out}")
    # the main menu alive (the plugin draws its layers - its backdrop's swapper: the circuit crawling, its code typed): V1
    # on clear, the circuit's tile white on clear, and its texts with their places (Mods\UltraSam\Menu\MenuTexts.txt)
    v1 = Image.new("RGBA", (740, 825), (0, 0, 0, 0))
    wings = img["TextmodeV1Wings"].resize((740, 825), Image.LANCZOS)
    v1.alpha_composite(wings)
    body = img["TextmodeV1"]
    k = min(740 / body.width, 825 / body.height)   # (its image keeps its aspect - preserveAspect)
    body = body.resize((round(body.width * k), round(body.height * k)), Image.LANCZOS)
    v1.alpha_composite(body, ((740 - body.width) // 2, (825 - body.height) // 2))
    v1.resize((1024, 1024), Image.LANCZOS).save(a.out / "V1.png")
    img["TextmodeCircuit"].resize((1024, 1024), Image.LANCZOS).save(a.out / "CircuitTile.png")
    texts = main_menu_texts(Path(a.game), UnityPy)
    # our name in its logo's letters (the owner, 2026-10-22: "our name's ULTRASAM - can you make it like ULTRAKILL's?")
    logo = ultrasam_logo(img["TextmodeLogo"], Image)
    if logo is not None:
        logo.save(a.out / "LogoUS.png")
        texts += f"logo\t{logo.width}\t{logo.height}\n"
        print(f"menu: LogoUS.png {logo.width}x{logo.height} (ULTRASAM)")
    if texts:
        a.texts.parent.mkdir(parents=True, exist_ok=True)
        a.texts.write_text(texts, encoding="utf-8")
        print(f"menu: its texts and places -> {a.texts}")
    return 0


# ---- ULTRASAM in ULTRAKILL's logo's letters. Its text-mode logo is pixel art in cells of 4.25 px (its dither's cells
# 4,4,4,5...): sampled back to its cells (the phase that remakes it best - 0.978 of its pixels), its letters found by their
# columns; its ULTRA and its A again, our S and M drawn in its grid (ours - shapes in cells, each cell's cover by 8x8
# samples: most covered solid, about half a checkerboard, about a quarter every other cell of every other row - its
# dither; their inner edges a third of a cell off the grid, as its letters' are - their rows of dots), 4 cells between
# letters as its; drawn back at 4.25 px a cell, white, its shape in the alpha.
LOGO_CELL = 4.25
LOGO_SW, LOGO_BH, LOGO_CUT = 16, 15, 12.5   # its strokes' width, its bars' height, its outer cuts (U's: ~13 cells)


def logo_cells(logo):
    a = logo.getchannel("A").load()
    w, h = logo.size

    def sample(px, py):
        cw, ch = int((w - px) / LOGO_CELL), int((h - py) / LOGO_CELL)
        return [[a[min(w - 1, int((i + 0.5) * LOGO_CELL + px)), min(h - 1, int((j + 0.5) * LOGO_CELL + py))] > 127
                 for i in range(cw)] for j in range(ch)]

    def score(cells, px, py):
        good = tot = 0
        for y in range(0, h, 3):
            j = int((y - py) / LOGO_CELL)
            for x in range(0, w, 3):
                i = int((x - px) / LOGO_CELL)
                if 0 <= j < len(cells) and 0 <= i < len(cells[0]):
                    tot += 1
                    good += cells[j][i] == (a[x, y] > 127)
        return good / max(tot, 1)

    best = max(((score(sample(px / 10, py / 10), px / 10, py / 10), px / 10, py / 10)
                for px in range(0, 43, 3) for py in range(0, 43, 3)))
    return sample(best[1], best[2]), best[0]


def logo_raster(polys, w, h, cuts=()):
    def inside(poly, x, y):
        c = False
        for i in range(len(poly)):
            x1, y1 = poly[i]
            x2, y2 = poly[(i + 1) % len(poly)]
            if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1:
                c = not c
        return c

    def on(x, y):
        return any(inside(p, x, y) for p in polys) and not any(inside(c, x, y) for c in cuts)
    rows = []
    for j in range(h):
        row = []
        for i in range(w):
            cov = sum(on(i + (sx + 0.5) / 8, j + (sy + 0.5) / 8) for sx in range(8) for sy in range(8)) / 64.0
            row.append(cov >= 0.75 or (cov >= 0.4 and (i + j) % 2 == 0) or (cov >= 0.15 and i % 2 == 0 and j % 2 == 0))
        rows.append(row)
    return rows


def logo_slash(x, y, y0, y1, down_right):
    # its cut as its L's: a band at 45 degrees through (x, y), 5 cells along a row (3 or so clear, its edges dithered by
    # the cover rule), from row y0 to y1
    k, s = (1.0 if down_right else -1.0), 2.5
    a, b = x + k * (y0 - y), x + k * (y1 - y)
    return [(a - s, y0), (a + s, y0), (b + s, y1), (b - s, y1)]


def letter_s(h, w=55):
    # one ring: top bar (its top-left cut), left upright, middle bar, right upright, bottom bar (its bottom-right cut);
    # the turns' outer corners cut, the inner ones a little; its middle bar cut through down-right (the owner, 2026-10-22:
    # "slanted cuts" - as ULTRAKILL's L's)
    sw, bh, c, o = LOGO_SW, LOGO_BH, LOGO_CUT, 0.3
    m0, m1 = 32 - o, 32 + bh + o
    return logo_raster([[(c, 0), (w, 0), (w, bh + o), (sw + 4 + o, bh + o), (sw + o, bh + 4 + o), (sw + o, m0),
                         (w - 8.5, m0), (w, m0 + 8.5), (w, h - c), (w - c, h), (0, h), (0, h - bh - o),
                         (w - sw - 4 - o, h - bh - o), (w - sw - o, h - bh - 4 - o), (w - sw - o, m1), (8.5, m1),
                         (0, m1 - 8.5), (0, c)]], w, h, [logo_slash(27.5, 39.5, m0 - 1, m1 + 1, True)])


def letter_m(h, w=78):
    # two uprights; from each one's top a stroke down to the middle - a V, its foot at row 54; its right upright's foot
    # cut through down-left (as ULTRAKILL's last L's foot - the word's end)
    sw, c, o = LOGO_SW, LOGO_CUT, 0.3
    vy, d, mx = 54, LOGO_SW * 1.25 * 1.1, w / 2
    left = [(c * 0.6, 0), (sw + 3, 0), (mx, vy - d), (mx, vy + 1), (sw + o, 26), (sw + o, h), (0, h), (0, c * 0.6)]
    return logo_raster([left, [(w - x, y) for (x, y) in reversed(left)]], w, h, [logo_slash(w - 8, 57, 47, 67, False)])


def ultrasam_logo(logo, Image):
    cells, fit = logo_cells(logo)
    h = len(cells)
    cols = [any(cells[j][i] for j in range(h)) for i in range(len(cells[0]))]
    runs, s = [], None
    for i, c in enumerate(cols + [False]):
        if c and s is None:
            s = i
        if not c and s is not None:
            runs.append((s, i - 1))
            s = None
    # (ULTRAKILL: U, LT (one run), R, A, K's two, I, L, L - its A the fourth)
    if fit < 0.95 or len(runs) != 9:
        print(f"its logo isn't as known (remade {fit:.3f}, {len(runs)} letter runs): no ULTRASAM", file=sys.stderr)
        return None
    ultra, a0, a1 = runs[3][1], runs[3][0], runs[3][1]
    gap = [[False] * 4 for _ in range(h)]
    s_cells, m_cells = letter_s(h), letter_m(h)
    rows = [cells[j][0:ultra + 1] + gap[j] + s_cells[j] + gap[j] + cells[j][a0:a1 + 1] + gap[j] + m_cells[j]
            for j in range(h)]
    cw = len(rows[0])
    pw, ph = round(cw * LOGO_CELL), round(h * LOGO_CELL)
    alpha = Image.new("L", (pw, ph))
    alpha.putdata([255 if rows[min(h - 1, int(y / LOGO_CELL))][min(cw - 1, int(x / LOGO_CELL))] else 0
                   for y in range(ph) for x in range(pw)])
    out = Image.new("RGBA", (pw, ph), (255, 255, 255, 0))
    out.putalpha(alpha)
    return out


# ---- the main menu's layout from its scene: each RectTransform's rect in its 1280x720 canvas (its CanvasScaler's: 1.5 at
# 1080p - checked against a live shot), y down
CANVAS_W, CANVAS_H = 1280.0, 720.0
PITCH = 0.98   # its TMP font's line height in ems (its live shot: 22 px at 22.5, 12 at 12)


def main_menu_texts(game: Path, UnityPy) -> str:
    bundle = game / "ULTRAKILL_Data/StreamingAssets/aa/StandaloneWindows64/specialscenes_scenes_mainmenu.bundle"
    if not bundle.exists():
        print(f"its main menu's scene not found: {bundle}", file=sys.stderr)
        return ""
    env = UnityPy.load(str(bundle))
    tr, comps = {}, {}
    for o in env.objects:
        if o.type.name in ("Transform", "RectTransform"):
            tr[o.path_id] = (o.type.name, o.read())
        elif o.type.name == "MonoBehaviour":
            try:
                t = o.read_typetree()
            except Exception:
                continue
            comps.setdefault(t.get("m_GameObject", {}).get("m_PathID"), []).append(t)
    by_path = {}

    def walk(pid, path, parent_rect):
        kind, t = tr[pid]
        g = t.m_GameObject.read()
        p = f"{path}/{g.m_Name}" if path else g.m_Name
        rect = parent_rect
        # (the canvas itself: its rect the canvas - its own RectTransform is the screen's, set at run time)
        if kind == "RectTransform" and path:
            x0, y0, x1, y1 = parent_rect   # (y up, Unity's)
            ax0, ax1 = x0 + (x1 - x0) * t.m_AnchorMin.x, x0 + (x1 - x0) * t.m_AnchorMax.x
            ay0, ay1 = y0 + (y1 - y0) * t.m_AnchorMin.y, y0 + (y1 - y0) * t.m_AnchorMax.y
            w, h = ax1 - ax0 + t.m_SizeDelta.x, ay1 - ay0 + t.m_SizeDelta.y
            px = ax0 + (ax1 - ax0) * t.m_Pivot.x + t.m_AnchoredPosition.x
            py = ay0 + (ay1 - ay0) * t.m_Pivot.y + t.m_AnchoredPosition.y
            rect = (px - t.m_Pivot.x * w, py - t.m_Pivot.y * h, px + (1 - t.m_Pivot.x) * w, py + (1 - t.m_Pivot.y) * h)
            sx, sy = t.m_LocalScale.x, t.m_LocalScale.y
            if (sx, sy) != (1.0, 1.0):
                rect = (px + (rect[0] - px) * sx, py + (rect[1] - py) * sy, px + (rect[2] - px) * sx, py + (rect[3] - py) * sy)
        by_path[p] = (rect, comps.get(t.m_GameObject.path_id, []))
        for ch in t.m_Children:
            if ch.path_id in tr:
                walk(ch.path_id, p, rect)

    for pid, (kind, t) in tr.items():
        if t.m_GameObject.read().m_Name == "Canvas" and not (t.m_Father and t.m_Father.path_id):
            walk(pid, "", (0.0, 0.0, CANVAS_W, CANVAS_H))
            break

    def tmp(path):
        rect, cs = by_path.get(path, (None, []))
        for c in cs:
            if isinstance(c.get("m_text"), str):
                return rect, c
        return None, None

    out = ["# ULTRAKILL's main menu's texts and places - made by tools/extract_menu.py from the player's ULTRAKILL (D-002).",
           "# kind x y halign valign em pitch grey mark delay text - x, y: its box's corner its alignment names, on a "
           "1280x720 canvas, y down; em, pitch: its letters' size and its lines' step; delay: lines (code) or letters"]

    def rec(kind, path, delay, mark=0, text_path=None):
        rect, c = tmp(path)
        if c is None:
            print(f"its scene has no {path}", file=sys.stderr)
            return
        txt = tmp(text_path)[1]["m_text"] if text_path else c["m_text"]
        ha = {1: "L", 2: "C", 4: "R"}.get(c["m_HorizontalAlignment"], "L")
        va = {256: "T", 512: "M", 1024: "B"}.get(c["m_VerticalAlignment"], "T")
        x0, y0, x1, y1 = rect
        x = {"L": x0, "C": (x0 + x1) / 2, "R": x1}[ha]
        y = {"T": CANVAS_H - y1, "M": CANVAS_H - (y0 + y1) / 2, "B": CANVAS_H - y0}[va]
        em = c["m_fontSize"]
        pitch = em * (PITCH + c.get("m_lineSpacing", 0) / 100.0)
        grey = c["m_fontColor"]["r"] if not text_path else tmp(text_path)[1]["m_fontColor"]["r"]
        body = txt.replace("\r\n", "\n").replace("\\", "\\\\").replace("\n", "\\n")
        out.append(f"{kind}\t{x:.1f}\t{y:.1f}\t{ha}\t{va}\t{em:g}\t{pitch:.3f}\t{grey:.3g}\t{mark}\t{delay:g}\t{body}")

    base = "Canvas/Main Menu (1)/BackgroundSwapper/Text (TMP)"
    rec("code", base, 0.1)
    for name in ("Text (TMP)", "Text (TMP) (1)", "Text (TMP) (2)", "Text (TMP) (4)", "Text (TMP) (3)"):
        rec("status", f"{base}/V1Text/{name}", 0.015)
    rec("left", "Canvas/Main Menu (1)/LeftSide/Text (3)", 0.05, 1, "Canvas/Main Menu (1)/LeftSide/Text (3)/Text")
    rec("left", "Canvas/Main Menu (1)/LeftSide/Text (2)", 0.10, 1, "Canvas/Main Menu (1)/LeftSide/Text (2)/Text (1)")
    # its V1 and its circuit's rect (and its tiles across it) - pictures, no text
    for kind, path in (("v1", "Canvas/Main Menu (1)/V1"), ("circuit", "Canvas/Main Menu (1)/BackgroundSwapper/CircuitBG (1)"),
                       ("title", "Canvas/Main Menu (1)/LeftSide/Title")):
        rect = by_path.get(path, (None,))[0]
        if rect is None:
            print(f"its scene has no {path}", file=sys.stderr)
            continue
        x0, y0, x1, y1 = rect
        out.append(f"{kind}\t{x0:.1f}\t{CANVAS_H - y1:.1f}\t{x1:.1f}\t{CANVAS_H - y0:.1f}")
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    sys.exit(main())
