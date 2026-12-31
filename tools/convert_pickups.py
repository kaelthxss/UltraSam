#!/usr/bin/env python3
"""ULTRAKILL's guns as things to pick up, out of the player's own copy into UltraSam's small model files (D-002: never
into git or a release; drawn by the plugin where Sam's weapon items lie, lit by Sam's picture - D-025; PLAN M5 8).

    <ukvenv>\\Scripts\\python.exe -I tools/convert_pickups.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Models]

Each gun: its meshes as they rest (their bind pose - the skinned ones' own vertices, no bones), their materials' main
textures. The revolver: its body and cylinder (Revolver_Body, Revolver_Cylinder - its viewmodel's, the arm left out; it
has no pickup of its own); the shotgun: its pickup's (ShotgunPickUp's Plane005_lp).
Those from a prefab (no pickup of their own either - the owner, 2026-10-22: the nailgun on Sam's tommyguns and miniguns,
the railcannon on his lasers, a skull on a story's item): its renderers by their objects' names, each placed as the
prefab holds it - a skinned one where its renderer is (its bones at rest) - so the whole as it's held: the nailgun's
body and barrels, the railcannon's body and pips, the skull.

Writes Pickup<Gun>_<i>.usmd (one a material) and their textures as TGA, in the coin's format (tools/convert_coin.py),
the whole gun centred and scaled to a length of 1 along its longest side - the plugin sizes it.
"""
import argparse
import math
import re
import struct
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
BUNDLES = ("assets_assets_assets/models.bundle", "assets_assets_assets/textures.bundle",
           "assets_assets_assets/materials.bundle", "gameprefabs_assets_all.bundle")
# our name: its meshes, each with its materials (a submesh each, in order)
PICKUPS = {
    "Revolver": (("Revolver_Body", ("Pistol New",)), ("Revolver_Cylinder", ("Pistol New",))),
    "Shotgun": (("Plane005_lp", ("ShotgunUnlit", "Material__38", "Material_001")),),
}
# (the skull as its prefab holds it lies on its side - its face along +x, its top along +z, for a hand or an altar's turn:
# turned upright, its face ahead to -z - toward a camera before it once z is turned over for Sam; the owner, 2026-10-23:
# "is that where a skull's put, correct?")
UPRIGHT = [[0.0, -1.0, 0.0, 0.0], [0.0, 0.0, 1.0, 0.0], [-1.0, 0.0, 0.0, 0.0], [0.0, 0.0, 0.0, 1.0]]
# our name: its prefab, the objects whose renderers are drawn (the barrels' heat glow, the arms, the hats left out), and
# a turn of the whole (None: as held)
PREFAB_PICKUPS = {
    "Nailgun": ("Nailgun Magnet", ("Nailgun New", "Barrel_L", "Barrel_R"), None),
    "Railcannon": ("Railcannon Electric", ("Railcannon", "BigPip", "Pips_1", "Pips_2", "Pips_3", "Pips_4"), None),
    "SkullRed": ("SkullRed", ("NewSkull",), UPRIGHT),
    "SkullBlue": ("SkullBlue", ("NewSkull",), UPRIGHT),
}

# our name: a sprite's (its picture alone: Dual Wield's sign over its orb)
SPRITES = {"DualWield_sign": "dualwieldpowerup"}


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def mat_trs(t, q, s):
    x, y, z, w = q
    n = math.sqrt(x * x + y * y + z * z + w * w) or 1.0
    x, y, z, w = x / n, y / n, z / n, w / n
    r = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
         [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    return [[r[i][0] * s[0], r[i][1] * s[1], r[i][2] * s[2], t[i]] for i in range(3)] + [[0.0, 0.0, 0.0, 1.0]]


IDENTITY = [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]


def comps(go):
    out = {}
    for c in go.m_Components:
        p = c.component if hasattr(c, "component") else c
        try:
            o = p.read()
        except Exception:
            continue
        out.setdefault(o.object_reader.type.name, o)
    return out


def prefab_parts(env, prefab, names):
    """(mesh, its materials' names, its matrix to the prefab's root) for each object named, as the prefab holds it."""
    root = None
    for o in env.objects:
        if o.type.name != "GameObject":
            continue
        try:
            if o.peek_name() != prefab:
                continue
        except Exception:
            continue
        go = o.read()
        tr = comps(go).get("Transform")
        if tr is not None and (tr.m_Father is None or tr.m_Father.m_PathID == 0):
            root = go
            break
    if root is None:
        return None
    found = {}

    def walk(go, m):
        cs = comps(go)
        if go.m_Name in names and go.m_Name not in found:
            rend = cs.get("SkinnedMeshRenderer") or cs.get("MeshRenderer")
            mesh_ptr = cs["SkinnedMeshRenderer"].m_Mesh if "SkinnedMeshRenderer" in cs else (
                cs["MeshFilter"].m_Mesh if "MeshFilter" in cs else None)
            if rend is not None and mesh_ptr is not None and mesh_ptr.m_PathID != 0:
                found[go.m_Name] = (mesh_ptr.read(), tuple(p.read().m_Name for p in rend.m_Materials), m)
        tr = cs.get("Transform")
        if tr is None:
            return
        for ch in tr.m_Children:
            ctr = ch.read()
            lp, lq, ls = ctr.m_LocalPosition, ctr.m_LocalRotation, ctr.m_LocalScale
            mc = mat_mul(m, mat_trs((lp.x, lp.y, lp.z), (lq.x, lq.y, lq.z, lq.w), (ls.x, ls.y, ls.z)))
            walk(ctr.m_GameObject.read(), mc)

    walk(root, IDENTITY)
    return [found[n] for n in names if n in found]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Models")
    ap.add_argument("--only", default="", help="one of ours alone (its name)")
    a = ap.parse_args()
    try:
        import UnityPy
        from UnityPy.helpers.MeshHelper import MeshHandler
        from PIL import Image
    except ImportError:
        print("UnityPy and Pillow needed (the ukvenv)", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    env = UnityPy.load(*[str(aa / b) for b in BUNDLES])
    meshes, mats = {}, {}
    for o in env.objects:
        if o.type.name == "Mesh":
            m = o.read()
            meshes.setdefault(m.m_Name, m)
        elif o.type.name == "Material":
            m = o.read()
            mats.setdefault(m.m_Name, m)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    ok = True
    # our name: (mesh, its materials' names, its matrix)
    wanted = {}
    for name, parts in PICKUPS.items():
        wanted[name] = []
        for mesh_name, mat_names in parts:
            mesh = meshes.get(mesh_name)
            if mesh is None:
                print(f"{name}: no mesh {mesh_name}", file=sys.stderr)
                ok = False
                continue
            wanted[name].append((mesh, mat_names, IDENTITY))
    for name, (prefab, names, turn) in PREFAB_PICKUPS.items():
        parts = prefab_parts(env, prefab, names)
        if not parts:
            print(f"{name}: no prefab {prefab} (or none of {names})", file=sys.stderr)
            ok = False
            continue
        if len(parts) < len(names):
            print(f"{name}: {len(parts)} of {len(names)} parts found", file=sys.stderr)
        if turn is not None:
            parts = [(mesh, mat_names, mat_mul(turn, m)) for mesh, mat_names, m in parts]
        wanted[name] = parts
    for name, parts in wanted.items():
        if a.only and name != a.only:
            continue
        # its material -> (vertices, normals, uvs, triangles), all its meshes' submeshes with that material together
        by_mat = {}
        allv = []
        for mesh, mat_names, m in parts:
            h = MeshHandler(mesh)
            h.process()
            verts = [tuple(m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2] + m[i][3] for i in range(3))
                     for v in h.m_Vertices]
            nrms = [tuple(m[i][0] * n[0] + m[i][1] * n[1] + m[i][2] * n[2] for i in range(3))
                    for n in (h.m_Normals or [(0.0, 1.0, 0.0)] * len(verts))]
            uvs = list(h.m_UV0 or [(0.0, 0.0)] * len(verts))
            allv += verts
            for i, sub in enumerate(h.get_triangles()):
                mn = mat_names[min(i, len(mat_names) - 1)]
                vs, ns, us, ts = by_mat.setdefault(mn, ([], [], [], []))
                used = sorted({k for tri in sub for k in tri})
                base = len(vs)
                remap = {k: base + j for j, k in enumerate(used)}
                vs += [verts[k] for k in used]
                ns += [nrms[k] for k in used]
                us += [uvs[k] for k in used]
                ts += [(remap[t[0]], remap[t[1]], remap[t[2]]) for t in sub]
        if not allv:
            continue
        lo = [min(v[j] for v in allv) for j in range(3)]
        hi = [max(v[j] for v in allv) for j in range(3)]
        mid = [(lo[j] + hi[j]) / 2 for j in range(3)]
        size = max(hi[j] - lo[j] for j in range(3)) or 1.0
        print(f"{name}: {len(allv)} vertices, from {[round(x, 4) for x in lo]} to {[round(x, 4) for x in hi]} (its own "
              f"units), longest {size:.4f}")
        for i, (mn, (vs, ns, us, ts)) in enumerate(by_mat.items()):
            mat = mats.get(mn)
            tex_name = ""
            if mat is not None:
                for tn, e in mat.m_SavedProperties.m_TexEnvs:
                    if tn == "_MainTex" and e.m_Texture.m_PathID != 0:
                        t2d = e.m_Texture.read()
                        tex_name = f"Pickup{name}_" + re.sub(r"[^A-Za-z0-9_]", "_", t2d.m_Name) + ".tga"
                        t2d.image.convert("RGBA").save(out / tex_name)
                if not tex_name:
                    # (one colour and no texture - the shells in the shotgun's window: a small picture of that colour)
                    c = dict(mat.m_SavedProperties.m_Colors).get("_Color")
                    rgb = tuple(round(255 * min(1.0, max(0.0, x))) for x in ((c.r, c.g, c.b) if c else (0.6, 0.6, 0.6)))
                    tex_name = f"Pickup{name}_" + re.sub(r"[^A-Za-z0-9_]", "_", mn) + ".tga"
                    Image.new("RGBA", (4, 4), rgb + (255,)).save(out / tex_name)
            blob = bytearray(b"USMD" + struct.pack("<i", 1) + tex_name.encode("ascii")[:63].ljust(64, b"\0"))
            blob += struct.pack("<ii", len(vs), len(ts) * 3)
            for v, n, uv in zip(vs, ns, us):
                p = [(v[j] - mid[j]) / size for j in range(3)]
                ln = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2) or 1.0
                blob += struct.pack("<8f", p[0], p[1], -p[2], n[0] / ln, n[1] / ln, -n[2] / ln, uv[0], 1.0 - uv[1])
            for t in ts:
                blob += struct.pack("<3I", t[0], t[2], t[1])
            fname = f"Pickup{name}_{i}.usmd"
            (out / fname).write_bytes(bytes(blob))
            print(f"  {fname}: material {mn}, {len(vs)} vertices, {len(ts)} triangles, texture {tex_name or '-'}")
    for name, sprite_name in SPRITES.items():
        if a.only and name != a.only:
            continue
        sprite = next((o.read() for o in env.objects if o.type.name == "Sprite" and o.peek_name() == sprite_name), None)
        if sprite is None:
            print(f"{name}: no sprite {sprite_name}", file=sys.stderr)
            ok = False
            continue
        sprite.image.convert("RGBA").save(out / f"Pickup{name}.tga")
        print(f"  Pickup{name}.tga: the sprite {sprite_name}, {sprite.image.width} x {sprite.image.height}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
