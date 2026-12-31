#!/usr/bin/env python3
"""ULTRAKILL's shop (its prefab "Shop": the terminal, its drawer, its booth) out of the player's own copy into UltraSam's
model files (D-002: never into git or a release; placed and drawn by the plugin - Weapons/Shop.cpp - lit by Sam's
picture, D-025).

    <ukvenv>\\Scripts\\python.exe -I tools/convert_shop.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Models/Shop]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy. Each of the prefab's meshes, its whole transform chain up
to the prefab's root baked in (the root's scale too, not its turn: the plugin turns it), goes into a USMD file of its own
(the coin's format: Coins.cpp) with its material's main texture as TGA. Shop.txt (Sam's axes - Unity's z flipped -,
ULTRAKILL's units, from the prefab's root; the terminal faces +z, Sam's -z after the flip):
  part <file.usmd> <r g b a>                 - a mesh, its material's colour
  zone <cx cy cz> <sx sy sz>                 - its ShopZone's trigger box (in it, facing the screen: the shop is on)
  screen <cx cy cz> <nx ny nz> <w h>         - its canvas: its middle, the way it faces, its size (u)
  solid <x0 y0 z0> <x1 y1 z1>                - a box the player can't go into (a mesh collider's mesh's bounds)
  floor <y>                                  - the lowest point of it all: what stands on the ground
  music <x y z>                              - its ScreenZone's "Music" source (its jingle's beside it): the shop's
                                               music and jingle heard from there
"""
import argparse
import re
import struct
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
BUNDLES = ("gameprefabs_assets_all.bundle", "monoscript_monoscripts.bundle", "assets_assets_assets/models.bundle",
           "assets_assets_assets/textures.bundle", "assets_assets_assets/materials.bundle")
SKIP_MATERIALS = ("ZeroStencilBuffer",)   # (a mask only: draws nothing)


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def trs(p, q, s):
    """Unity's local matrix from its position, rotation (x y z w), scale"""
    x, y, z, w = q.x, q.y, q.z, q.w
    r = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
         [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    return [[r[0][0] * s.x, r[0][1] * s.y, r[0][2] * s.z, p.x],
            [r[1][0] * s.x, r[1][1] * s.y, r[1][2] * s.z, p.y],
            [r[2][0] * s.x, r[2][1] * s.y, r[2][2] * s.z, p.z],
            [0, 0, 0, 1]]


def apply(m, v, w=1.0):
    return tuple(m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2] + m[i][3] * w for i in range(3))


def sam(v):
    """Unity's axes to Sam's: z flipped"""
    return (v[0], v[1], -v[2])


def f(x):
    return f"{x:.5g}"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Models/Shop")
    a = ap.parse_args()
    try:
        import UnityPy
        from UnityPy.helpers.MeshHelper import MeshHandler
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    env = UnityPy.load(*[str(aa / b) for b in BUNDLES])

    def comp(go, kind):
        for c in go.m_Components:
            try:
                r = c.read()
            except Exception:
                continue
            if r.object_reader.type.name == kind:
                return r
        return None

    def script(go, name):
        for c in go.m_Components:
            try:
                r = c.read()
                if r.object_reader.type.name == "MonoBehaviour" and r.m_Script.read().m_ClassName == name:
                    return r
            except Exception:
                continue
        return None

    # the prefab itself: a "Shop" with a ShopZone, not inside another (its transform has no father)
    root = None
    for o in env.objects:
        if o.type.name != "GameObject":
            continue
        try:
            go = o.read()
        except Exception:
            continue
        if go.m_Name != "Shop" or script(go, "ShopZone") is None:
            continue
        t = comp(go, "Transform")
        if t is not None and t.m_Father is not None and t.m_Father.m_PathID != 0:
            continue
        root = go
        break
    if root is None:
        print("no Shop prefab", file=sys.stderr)
        return 1
    rt = comp(root, "Transform")
    s = rt.m_LocalScale
    # its scale, not its place; its turn as ULTRAKILL stands it (every level's FirstRoom: its Shop turned 0 180 180 - a
    # half turn about x - else it's upside down, the owner saw it 2026-10-21); a half turn about z of it, the other half
    # (about y) its heading, which we choose
    base = [[-s.x, 0, 0, 0], [0, -s.y, 0, 0], [0, 0, s.z, 0], [0, 0, 0, 1]]

    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    lines, lo_y = [], [1e9]
    parts = [0]

    def write_part(go, m):
        mf, mr = comp(go, "MeshFilter"), comp(go, "MeshRenderer")
        if mf is None or mr is None or mf.m_Mesh.m_PathID == 0:
            return
        mesh = mf.m_Mesh.read()
        h = MeshHandler(mesh)
        h.process()
        subs = h.get_triangles()
        mats = list(mr.m_Materials)
        for si, tris in enumerate(subs):
            if si >= len(mats) or mats[si].m_PathID == 0:
                continue
            mat = mats[si].read()
            if mat.m_Name in SKIP_MATERIALS or not tris:
                continue
            tex_name, col = "", (1.0, 1.0, 1.0, 1.0)
            for name, e in mat.m_SavedProperties.m_TexEnvs:
                if name == "_MainTex" and e.m_Texture.m_PathID != 0:
                    t2d = e.m_Texture.read()
                    tex_name = re.sub(r"[^A-Za-z0-9_]", "_", t2d.m_Name) + ".tga"
                    if not (out / tex_name).exists():
                        t2d.image.convert("RGBA").save(out / tex_name)
                # (its glow - the STORE sign lit: its emissive texture, added over it unlit; the owner saw it lit)
                if name == "_EmissiveTex" and e.m_Texture.m_PathID != 0:
                    t2d = e.m_Texture.read()
                    glow_name = re.sub(r"[^A-Za-z0-9_]", "_", t2d.m_Name) + ".tga"
                    if not (out / glow_name).exists():
                        t2d.image.convert("RGBA").save(out / glow_name)
                    if f"glow {glow_name}" not in lines:
                        lines.append(f"glow {glow_name}")
            for name, c in mat.m_SavedProperties.m_Colors:
                if name == "_Color":
                    col = (c.r, c.g, c.b, c.a)
            # (its vertices into the root's space - only those this submesh uses, renumbered)
            used = sorted({i for t in tris for i in t})
            remap = {v: k for k, v in enumerate(used)}
            nrm_m = [[m[i][j] for j in range(3)] + [0] for i in range(3)] + [[0, 0, 0, 1]]
            verts = [sam(apply(m, h.m_Vertices[i])) for i in used]
            nrms_src = h.m_Normals or [(0.0, 1.0, 0.0)] * len(h.m_Vertices)
            nrms = []
            for i in used:
                n = apply(nrm_m, nrms_src[i], 0.0)
                ln = max(sum(c * c for c in n) ** 0.5, 1e-9)
                nrms.append(sam(tuple(c / ln for c in n)))
            uvs_src = h.m_UV0 or [(0.0, 0.0)] * len(h.m_Vertices)
            uvs = [uvs_src[i] for i in used]
            lo_y[0] = min(lo_y[0], min(v[1] for v in verts))
            name = f"Part{parts[0]}_{re.sub(r'[^A-Za-z0-9_]', '_', go.m_Name)}.usmd"
            parts[0] += 1
            # (the turn's handedness: a mirror flips the winding, so does the z flip)
            det = (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
                   + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]))
            flip = det > 0
            blob = bytearray(b"USMD" + struct.pack("<i", 1) + tex_name.encode("ascii")[:63].ljust(64, b"\0"))
            blob += struct.pack("<ii", len(verts), len(tris) * 3)
            for v, n, uv in zip(verts, nrms, uvs):
                blob += struct.pack("<8f", v[0], v[1], v[2], n[0], n[1], n[2], uv[0], 1.0 - uv[1])
            for t in tris:
                i0, i1, i2 = remap[t[0]], remap[t[1]], remap[t[2]]
                blob += struct.pack("<3I", *((i0, i2, i1) if flip else (i0, i1, i2)))
            (out / name).write_bytes(bytes(blob))
            lines.append(f"part {name} {' '.join(f(c) for c in col)}")
            print(f"  {name}: {go.m_Name} ({mesh.m_Name}, material {mat.m_Name}, texture {tex_name or '-'}), "
                  f"{len(verts)} vertices, {len(tris)} triangles")
        # (a mesh collider: a solid box of its mesh's bounds)
        if comp(go, "MeshCollider") is not None:
            pts = [sam(apply(m, v)) for v in h.m_Vertices]
            lo = [min(p[i] for p in pts) for i in range(3)]
            hi = [max(p[i] for p in pts) for i in range(3)]
            lines.append(f"solid {' '.join(f(c) for c in lo)} {' '.join(f(c) for c in hi)}")

    def walk(go, m):
        t = comp(go, "Transform") or comp(go, "RectTransform")
        if go is not root:
            p = t.m_LocalPosition
            rt_tree = comp(go, "RectTransform")
            if rt_tree is not None:
                # (a RectTransform's place in its parent is its anchored position - its local x, y aren't kept)
                ap = rt_tree.object_reader.read_typetree()["m_AnchoredPosition"]
                p = type("P", (), {"x": ap["x"], "y": ap["y"], "z": p.z})()
            m = mat_mul(m, trs(p, t.m_LocalRotation, t.m_LocalScale))
        if go.m_Name == "Canvas" and comp(go, "Canvas") is not None:
            rect = comp(go, "RectTransform").object_reader.read_typetree()
            w, hh = rect["m_SizeDelta"]["x"], rect["m_SizeDelta"]["y"]
            c = sam(apply(m, (0, 0, 0)))
            fwd = apply(m, (0, 0, 1), 0.0)
            sx = sum(m[i][0] ** 2 for i in range(3)) ** 0.5
            sy = sum(m[i][1] ** 2 for i in range(3)) ** 0.5
            ln = max(sum(x * x for x in fwd) ** 0.5, 1e-9)
            # (a canvas is seen from its back: its front - where the player stands - is against its forward)
            n = sam(tuple(-x / ln for x in fwd))
            lines.append(f"screen {' '.join(f(x) for x in c)} {' '.join(f(x) for x in n)} {f(w * sx)} {f(hh * sy)}")
            return
        # (its own music's source - ScreenZone's "Music", 3D: the plugin hears it, and the jingle beside it, from there)
        if go.m_Name == "Music" and comp(go, "AudioSource") is not None:
            lines.append(f"music {' '.join(f(x) for x in sam(apply(m, (0, 0, 0))))}")
        write_part(go, m)
        for ch in t.m_Children:
            try:
                walk(ch.read().m_GameObject.read(), m)
            except Exception as e:
                print(f"  (a child skipped: {e})")

    walk(root, base)
    box = comp(root, "BoxCollider").object_reader.read_typetree()
    c, sz = box["m_Center"], box["m_Size"]
    zc = sam(apply(base, (c["x"], c["y"], c["z"])))
    lines.append(f"zone {' '.join(f(x) for x in zc)} {f(sz['x'] * s.x)} {f(sz['y'] * s.y)} {f(sz['z'] * s.z)}")
    lines.append(f"floor {f(lo_y[0])}")
    (out / "Shop.txt").write_text("usshop 1\n" + "\n".join(lines) + "\n", encoding="ascii")
    print(f"Shop.txt: {parts[0]} parts, scale {s.x:g}; " + "; ".join(l for l in lines if not l.startswith("part")))
    return 0


if __name__ == "__main__":
    sys.exit(main())
