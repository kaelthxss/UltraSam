#!/usr/bin/env python3
"""ULTRAKILL's beam pictures out of the player's own copy, for the railcannon's beams (D-002: never into git or a release;
drawn by the plugin, Weapons/Rail.cpp).

    <ukvenv>\\Scripts\\python.exe -I tools/extract_beams.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Beams]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy. Writes, as 32-bit TGAs (rows top-down):
  Arcs_00.tga .. Arcs_09.tga - the electric arcs (Railcannon Beam's child Line: its ElectricityLine's electricityArray,
                               T_ElectricArcs - a Texture2DArray of 10 slices, 64 x 64, R8G8B8A8; one picked at random
                               every 0.05 s);
  LineGlow16.tga             - its other line's glow (GlowLine16's lineglow16, 16 x 16);
  Charge2.tga                - the Malicious beam's line (ChargeEnemy's charge2, 32 x 32).
"""
import argparse
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
TEXTURES = {"lineglow16": "LineGlow16", "charge2": "Charge2"}


def write_tga(path, img):
    img = img.convert("RGBA")
    w, h = img.size
    data = img.tobytes()
    px = bytearray(len(data))
    px[0::4], px[1::4], px[2::4], px[3::4] = data[2::4], data[1::4], data[0::4], data[3::4]
    with open(path, "wb") as f:
        # (uncompressed true colour, 32 bits, origin top-left)
        f.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, w & 255, w >> 8, h & 255, h >> 8, 32, 0x28]))
        f.write(px)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Beams")
    a = ap.parse_args()
    try:
        import UnityPy
        from PIL import Image
    except ImportError:
        print("UnityPy and Pillow needed", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    env = UnityPy.load(str(aa / "assets_assets_assets" / "textures.bundle"), str(aa / "gameprefabs_assets_all.bundle"))
    done = set()
    for o in env.objects:
        if o.type.name == "Texture2D":
            t = o.read()
            if t.m_Name in TEXTURES and t.m_Name not in done:
                done.add(t.m_Name)
                write_tga(out / (TEXTURES[t.m_Name] + ".tga"), t.image)
                print(f"{TEXTURES[t.m_Name]}.tga <- {t.m_Name} {t.m_Width}x{t.m_Height}")
        elif o.type.name == "Texture2DArray" and "T_ElectricArcs" not in done:
            tt = o.read_typetree()
            if tt.get("m_Name") != "T_ElectricArcs":
                continue
            done.add("T_ElectricArcs")
            w, h, n = tt["m_Width"], tt["m_Height"], tt["m_Depth"]
            raw = tt.get("image data") or b""
            if not raw:
                sd = tt["m_StreamData"]
                raw = o.assets_file.get_resource(sd["path"])[sd["offset"]:sd["offset"] + sd["size"]] \
                    if hasattr(o.assets_file, "get_resource") else b""
                if not raw:
                    # (the resource file next to it in the bundle)
                    # (a bundle's: among its files; unpacked - tools/ukload.py -: a file of its own. Their keys can be
                    # numbers - a serialized file's objects)
                    res = next((f for name, f in env.files.items() if str(name).endswith(Path(sd["path"]).name)), None)
                    if res is None:
                        for f in env.files.values():
                            for name, sub in getattr(f, "files", {}).items():
                                if str(name).endswith(Path(sd["path"]).name):
                                    res = sub
                    data = res.bytes if hasattr(res, "bytes") else res.read() if res is not None else b""
                    raw = data[sd["offset"]:sd["offset"] + sd["size"]]
            if isinstance(raw, str):
                raw = raw.encode("latin1")
            per = w * h * 4
            if len(raw) < per * n:
                print(f"T_ElectricArcs: {len(raw)} bytes, want {per * n}", file=sys.stderr)
                return 1
            for i in range(n):
                # (Unity's rows bottom-up)
                img = Image.frombytes("RGBA", (w, h), bytes(raw[i * per:(i + 1) * per])).transpose(Image.FLIP_TOP_BOTTOM)
                write_tga(out / f"Arcs_{i:02d}.tga", img)
            print(f"Arcs_00..{n - 1:02d}.tga <- T_ElectricArcs {w}x{h}x{n}")
    missing = [k for k in list(TEXTURES) + ["T_ElectricArcs"] if k not in done]
    if missing:
        print(f"missing: {missing}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
