#!/usr/bin/env python3
"""Turn images taken from the player's own ULTRAKILL into TGAs Serious Engine 1 loads at run time (D-002: never into
git or a release - assets_src/ and assets_build/ are ignored).

    <venv python> -I tools/convert_textures.py assets_src/ultrakill/Textures assets_build/Mods/UltraSam/Textures

SE1 textures have sides of powers of two: each image is resized to the nearest ones (each side at most MAX, 1024), kept
32-bit with its alpha. Needs Pillow (the UnityPy venv has it). The folder layout is kept.
"""
import argparse
import sys
from pathlib import Path


# (each side at most this: the death screen shows the skull ~360 px high at 720p)
MAX = 1024
# line art drawn white
WHITE_LINES = ("SkullFrame",)


def pow2(n: int) -> int:
    p = 1
    while p * 2 <= n:
        p *= 2
    # (the nearer of the two)
    return min(p * 2, MAX) if n - p > p * 2 - n else min(p, MAX)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input", type=Path)
    ap.add_argument("output", type=Path)
    a = ap.parse_args()
    try:
        from PIL import Image
    except ImportError:
        print("Pillow missing (run it with the UnityPy venv's python)", file=sys.stderr)
        return 2
    files = sorted(a.input.rglob("*.png"))
    for src in files:
        img = Image.open(src).convert("RGBA")
        # line art kept as its shape alone, white (its lines are black on clear - drawn white over the death screen's
        # dark [check: ULTRAKILL's material])
        if any(src.stem.startswith(m) for m in WHITE_LINES):
            img = Image.merge("RGBA", (*Image.new("RGB", img.size, (255, 255, 255)).split(), img.getchannel("A")))
        size = (pow2(img.width), pow2(img.height))
        dst = a.output / src.relative_to(a.input).with_suffix(".tga")
        dst.parent.mkdir(parents=True, exist_ok=True)
        img.resize(size, Image.LANCZOS).save(dst)
        print(f"{dst.name}: {img.width}x{img.height} -> {size[0]}x{size[1]}")
    print(f"converted {len(files)} images -> {a.output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
