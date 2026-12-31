#!/usr/bin/env python3
"""The JumpStart's zapper out of the player's own ULTRAKILL into UltraSam's small model files (D-002: never into git or a
release; drawn by the plugin itself - Nailgun.cpp).

    <ukvenv>\\Scripts\\python.exe -I tools/convert_zapper.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Models]

Its prefab (Zapper) is Unity's built-in cubes - meshes not in its bundles - so they're made here: each cube a box through
its whole chain of transforms (its place, turn and scale, the parents' too), each face the whole texture as Unity's cube
has it. Its materials' main textures:

    ZapperBody.usmd    its body - Cube, Metal Decoration 2B (lit)
    ZapperOpen.usmd    its prongs flying - Open's four, WallUnlit (shining by itself)
    ZapperClosed.usmd  ...caught in an enemy - Closed's four
                       (their colours as its frames show them - BepInEx/ukprobe uk_zap_c1: the faces to and from its way
                       and their outer ends cyan, their sides dark; WallUnlit's texture there is grey, its shader's own -
                       so a texture of two texels, each face on its own)
    ZapperCable.tga    its cable's texture (its LineRenderer's Gradient material)
    ZapperSpark.tga    its orb's lightning sprites (its ParticleSystem's Lightning1)
    ZapperOrb.tga      the pulse running down its cable (LightningPulseOrb's Charge: a glow all round its sphere - drawn
                       as a sprite facing the view)

In the coin's format (tools/convert_coin.py): "USMD", version 1, the texture's 64-byte file name, vertices (position in
ULTRAKILL's units, Sam's axes - z flipped; normal; uv), indices (uint32, triangles, winding turned for the flipped z).
"""
import argparse
import struct
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
BUNDLES = ("gameprefabs_assets_all.bundle", "monoscript_monoscripts.bundle", "assets_assets_assets/models.bundle",
           "assets_assets_assets/textures.bundle", "assets_assets_assets/materials.bundle")
# our file: its cubes (paths of children from the prefab's root)
PARTS = {"ZapperBody": ["Cube"],
         "ZapperOpen": ["Open/Cube", "Open/Cube (1)", "Open/Cube (2)", "Open/Cube (3)"],
         "ZapperClosed": ["Closed/Cube", "Closed/Cube (1)", "Closed/Cube (2)", "Closed/Cube (3)"]}
# the prongs' two colours (sampled off its frame: the lit faces, the sides)
PRONG_LIT, PRONG_SIDE = (40, 222, 255, 255), (22, 40, 48, 255)


def comp(go, kind):
    for c in go.m_Components:
        try:
            r = c.read()
        except Exception:
            continue
        if r.object_reader.type.name == kind:
            return r
    return None


def rotate(q, v):
    """v turned by the quaternion q (x, y, z, w)"""
    x, y, z, w = q
    tx = 2 * (y * v[2] - z * v[1])
    ty = 2 * (z * v[0] - x * v[2])
    tz = 2 * (x * v[1] - y * v[0])
    return (v[0] + w * tx + (y * tz - z * ty), v[1] + w * ty + (z * tx - x * tz), v[2] + w * tz + (x * ty - y * tx))


def child(tr, name):
    for ch in tr.m_Children:
        t = ch.read()
        if t.m_GameObject.read().m_Name == name:
            return t
    return None


def cube():
    """Unity's cube: 6 faces, each 4 corners with the whole texture (its own UVs), outward normals"""
    verts = []
    faces = [((1, 0, 0), (0, 0, -1), (0, 1, 0)), ((-1, 0, 0), (0, 0, 1), (0, 1, 0)), ((0, 1, 0), (1, 0, 0), (0, 0, -1)),
             ((0, -1, 0), (1, 0, 0), (0, 0, 1)), ((0, 0, 1), (1, 0, 0), (0, 1, 0)), ((0, 0, -1), (-1, 0, 0), (0, 1, 0))]
    tris = []
    for n, a, b in faces:
        k = len(verts)
        for (s, t) in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            p = tuple(0.5 * n[i] + 0.5 * s * a[i] + 0.5 * t * b[i] for i in range(3))
            verts.append((p, n, ((s + 1) / 2, (t + 1) / 2)))
        # (Unity's winding: clockwise seen from outside - its left-handed front)
        tris += [(k, k + 2, k + 1), (k, k + 3, k + 2)]
    return verts, tris


def main_texture(mat):
    for tn, e in mat.m_SavedProperties.m_TexEnvs:
        if tn == "_MainTex" and e.m_Texture.m_PathID != 0:
            return e.m_Texture.read()
    return None


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Models")
    a = ap.parse_args()
    try:
        import UnityPy
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    env = UnityPy.load(*[str(aa / b) for b in BUNDLES])
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    root = None
    for o in env.objects:
        if o.type.name != "MonoBehaviour":
            continue
        try:
            mb = o.read()
            if mb.m_Script.read().m_ClassName == "Zapper" and mb.m_GameObject.read().m_Name == "Zapper":
                root = mb.m_GameObject.read()
                break
        except Exception:
            continue
    if root is None:
        print("no Zapper prefab", file=sys.stderr)
        return 1
    rtr = comp(root, "Transform")
    ok = True
    for name, paths in PARTS.items():
        verts, tris, tex = [], [], None
        for path in paths:
            chain, tr = [], rtr
            for part in path.split("/"):
                tr = child(tr, part)
                if tr is None:
                    break
                chain.append(tr)
            if tr is None:
                print(f"{name}: no {path}", file=sys.stderr)
                ok = False
                continue
            mats = [m.read() for m in comp(tr.m_GameObject.read(), "MeshRenderer").m_Materials]
            t2d = main_texture(mats[0])
            if t2d is not None and tex is None:
                tex = (t2d, mats[0].m_Name)
            mv, mt = cube()

            def place(v):
                for t in reversed(chain):
                    s, p, r = t.m_LocalScale, t.m_LocalPosition, t.m_LocalRotation
                    w = rotate((r.x, r.y, r.z, r.w), (v[0] * s.x, v[1] * s.y, v[2] * s.z))
                    v = (w[0] + p.x, w[1] + p.y, w[2] + p.z)
                return v

            def turn(n):
                for t in reversed(chain):
                    r = t.m_LocalRotation
                    n = rotate((r.x, r.y, r.z, r.w), n)
                return n
            k0 = len(verts)
            if name != "ZapperBody":
                # (the prong's place - its face outward along it, away from the middle, lit too)
                c = place((0.0, 0.0, 0.0))
                out_dir = (c[0], c[1], 0.0)

                def lit(n):
                    return abs(n[2]) > 0.5 or n[0] * out_dir[0] + n[1] * out_dir[1] > 0.1
                mv = [(p_, n_, (0.25 if lit(turn(n_)) else 0.75, 0.5)) for (p_, n_, uv_) in mv]
            verts += [(place(p), turn(n), uv) for (p, n, uv) in mv]
            tris += [(k0 + i, k0 + j, k0 + k) for (i, j, k) in mt]
        tex_name = ""
        if name != "ZapperBody":
            from PIL import Image
            im = Image.new("RGBA", (2, 1))
            im.putpixel((0, 0), PRONG_LIT)
            im.putpixel((1, 0), PRONG_SIDE)
            tex_name = f"{name}.tga"
            im.save(out / tex_name)
            tex = None
        elif tex is not None:
            tex_name = f"{name}.tga"
            tex[0].image.convert("RGBA").save(out / tex_name)
        blob = bytearray(b"USMD" + struct.pack("<i", 1) + tex_name.encode("ascii")[:63].ljust(64, b"\0"))
        blob += struct.pack("<ii", len(verts), len(tris) * 3)
        for (v, n, uv) in verts:
            blob += struct.pack("<8f", v[0], v[1], -v[2], n[0], n[1], -n[2], uv[0], 1.0 - uv[1])
        for (i, j, k) in tris:
            blob += struct.pack("<3I", i, k, j)
        (out / f"{name}.usmd").write_bytes(bytes(blob))
        lo = [round(min(v[0][j] for v in verts), 3) for j in range(3)]
        hi = [round(max(v[0][j] for v in verts), 3) for j in range(3)]
        print(f"{name}.usmd: {len(verts)} vertices, {len(tris)} triangles, from {lo} to {hi} u (Unity's axes), texture "
              f"{tex_name or '-'}" + (f" ({tex[0].m_Name}, material {tex[1]})" if tex else ""))
    # its cable's texture and its orb's sprites
    lr = comp(root, "LineRenderer")
    t2d = main_texture(lr.m_Materials[0].read()) if lr else None
    orb = child(rtr, "LightningPulseOrb")
    psr = comp(orb.m_GameObject.read(), "ParticleSystemRenderer") if orb else None
    t2s = main_texture(psr.m_Materials[0].read()) if psr else None
    mr = comp(orb.m_GameObject.read(), "MeshRenderer") if orb else None
    t2o = main_texture(mr.m_Materials[0].read()) if mr else None
    for ours, t in (("ZapperCable", t2d), ("ZapperSpark", t2s), ("ZapperOrb", t2o)):
        if t is None:
            print(f"no texture for {ours}", file=sys.stderr)
            ok = False
            continue
        t.image.convert("RGBA").save(out / f"{ours}.tga")
        print(f"{ours}.tga <- {t.m_Name} {t.m_Width}x{t.m_Height}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
