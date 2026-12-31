#!/usr/bin/env python3
"""Take ULTRAKILL's death screen out of the player's own copy (D-002: never into git or a release; D-012: its saved
data read-only, no code): the diagnostic text the DeathSequence types out, the BlackScreen's text, and its images.

    <UnityPy venv python> -I tools/extract_ultrakill_ui.py [--game "<ULTRAKILL folder>"] [--out assets_src/ultrakill]

Writes <out>/UI/death.txt (the diagnostic lines, one a line, each after "O|" (orange) or "R|" (the text's red), then
a "---" line and the black screen's lines) and <out>/Textures/Death/<sprite>.png. Then:
    <venv python> -I tools/convert_textures.py assets_src/ultrakill/Textures assets_build/Mods/UltraSam/Textures
and the text is copied to assets_build/Mods/UltraSam/Text/ (this script does it with --build).
"""
import argparse
import re
import shutil
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
SPRITES = ("crtbg", "SkullFrameDoubleA", "SkullFrameDoubleB", "ISeeYou")


def children(go):
    for c in go.m_Components:
        cp = c.component if hasattr(c, "component") else c
        try:
            co = cp.deref()
        except Exception:
            continue
        if co.type.name in ("Transform", "RectTransform"):
            for ch in co.read().m_Children:
                try:
                    yield ch.read().m_GameObject.read()
                except Exception:
                    pass


def texts(go):
    """the text fields of a GameObject's components"""
    for c in go.m_Components:
        cp = c.component if hasattr(c, "component") else c
        try:
            co = cp.deref()
            if co.type.name != "MonoBehaviour":
                continue
            tree = co.read_typetree()
        except Exception:
            continue
        for k in ("m_text", "m_KeyboardText", "m_Text"):
            if isinstance(tree.get(k), str) and tree[k]:
                yield k, tree[k]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_src/ultrakill")
    ap.add_argument("--build", default="assets_build/Mods/UltraSam/Text")
    a = ap.parse_args()
    try:
        import UnityPy
    except ImportError:
        print("UnityPy missing: run it with the UnityPy venv's python", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa"
    env = UnityPy.load(str(aa / "StandaloneWindows64" / "gameprefabs_assets_all.bundle"))
    diag, black = None, None
    for obj in env.objects:
        if obj.type.name != "GameObject":
            continue
        go = obj.read()
        if go.m_Name == "DeathSequence" and diag is None:
            for ch in children(go):
                for k, v in texts(ch):
                    if k == "m_text":
                        diag = v
        if go.m_Name == "BlackScreen" and black is None:
            for ch in children(go):
                if ch.m_Name == "YouDiedText":
                    found = dict(texts(ch))
                    black = found.get("m_KeyboardText") or found.get("m_Text")
        if diag and black:
            break
    del env
    if not diag or not black:
        print(f"not found: {'the diagnostic' if not diag else ''} {'the black screen' if not black else ''}", file=sys.stderr)
        return 1
    lines = []
    for line in diag.split("\n"):
        orange = "<color=orange>" in line
        lines.append(("O|" if orange else "R|") + re.sub(r"<[^>]+>", "", line))
    out = Path(a.out)
    (out / "UI").mkdir(parents=True, exist_ok=True)
    text = "\n".join(lines) + "\n---\n" + black + "\n"
    (out / "UI" / "death.txt").write_text(text, encoding="utf-8")
    print(f"death.txt: {len(lines)} diagnostic lines, the black screen's {black.count(chr(10)) + 1}")
    if a.build:
        Path(a.build).mkdir(parents=True, exist_ok=True)
        shutil.copy(out / "UI" / "death.txt", Path(a.build) / "death.txt")
    # the images
    want = set(SPRITES)
    for b in sorted(aa.rglob("textures*.bundle")):
        env = UnityPy.load(str(b))
        for obj in env.objects:
            if obj.type.name != "Sprite":
                continue
            sp = obj.read()
            if sp.m_Name in want:
                (out / "Textures" / "Death").mkdir(parents=True, exist_ok=True)
                sp.image.save(out / "Textures" / "Death" / f"{sp.m_Name}.png")
                want.discard(sp.m_Name)
                print(f"{sp.m_Name}.png")
        del env
    if want:
        print(f"missing images: {sorted(want)}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
