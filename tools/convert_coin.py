#!/usr/bin/env python3
"""ULTRAKILL's coin (the Marksman's) out of the player's own copy into UltraSam's small model file (D-002: never into
git or a release; drawn by the plugin itself, lit by Sam's picture - D-025).

    <ukvenv>\\Scripts\\python.exe -I tools/convert_coin.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Models]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy: the prefab Coin's Model child (its mesh, the transform's
scale baked in) and its material's main texture.

Writes Coin.usmd and its texture as TGA. The file (little-endian): "USMD", version 1, the texture's 64-byte file name,
vertices, indices; vertices (position in ULTRAKILL's units, Sam's axes - z flipped; normal; uv); indices (uint32,
triangles, winding turned for the flipped z).
"""
import argparse
import re
import struct
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
BUNDLES = ("gameprefabs_assets_all.bundle", "monoscript_monoscripts.bundle", "assets_assets_assets/models.bundle",
           "assets_assets_assets/textures.bundle", "assets_assets_assets/materials.bundle")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Models")
    a = ap.parse_args()
    try:
        import UnityPy
        from UnityPy.helpers.MeshHelper import MeshHandler
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    env = UnityPy.load(*[str(aa / b) for b in BUNDLES])
    coin = None
    for o in env.objects:
        if o.type.name != "MonoBehaviour":
            continue
        try:
            mb = o.read()
            if mb.m_Script.read().m_ClassName == "Coin":
                coin = mb.m_GameObject.read()
                break
        except Exception:
            continue
    if coin is None:
        print("no Coin prefab", file=sys.stderr)
        return 1

    def comp(go, kind):
        for c in go.m_Components:
            try:
                r = c.read()
            except Exception:
                continue
            if r.object_reader.type.name == kind:
                return r
        return None
    model = comp(coin, "Transform").m_Children[0].read()
    scale = model.m_LocalScale
    mgo = model.m_GameObject.read()
    mesh = comp(mgo, "MeshFilter").m_Mesh.read()
    mat = comp(mgo, "MeshRenderer").m_Materials[0].read()
    h = MeshHandler(mesh)
    h.process()
    verts = [(v[0] * scale.x, v[1] * scale.y, v[2] * scale.z) for v in h.m_Vertices]
    nrms = h.m_Normals or [(0.0, 1.0, 0.0)] * len(verts)
    uvs = h.m_UV0 or [(0.0, 0.0)] * len(verts)
    tris = [t for sub in h.get_triangles() for t in sub]
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    tex_name = ""
    for name, e in mat.m_SavedProperties.m_TexEnvs:
        if name == "_MainTex" and e.m_Texture.m_PathID != 0:
            t2d = e.m_Texture.read()
            tex_name = re.sub(r"[^A-Za-z0-9_]", "_", t2d.m_Name) + ".tga"
            t2d.image.convert("RGBA").save(out / tex_name)
    lo = [min(v[i] for v in verts) for i in range(3)]
    hi = [max(v[i] for v in verts) for i in range(3)]
    blob = bytearray(b"USMD" + struct.pack("<i", 1) + tex_name.encode("ascii")[:63].ljust(64, b"\0"))
    blob += struct.pack("<ii", len(verts), len(tris) * 3)
    for v, n, uv in zip(verts, nrms, uvs):
        blob += struct.pack("<8f", v[0], v[1], -v[2], n[0], n[1], -n[2], uv[0], 1.0 - uv[1])
    for t in tris:
        blob += struct.pack("<3I", t[0], t[2], t[1])
    (out / "Coin.usmd").write_bytes(bytes(blob))
    print(f"Coin.usmd: mesh {mesh.m_Name} x {scale.x:g} {scale.y:g} {scale.z:g}, {len(verts)} vertices, {len(tris)} "
          f"triangles, size {[round(hi[i] - lo[i], 4) for i in range(3)]} u, texture {tex_name or '-'} "
          f"(material {mat.m_Name})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
