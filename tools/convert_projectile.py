#!/usr/bin/env python3
"""ULTRAKILL's projectiles out of the player's own copy into UltraSam's small model files (D-002: never into git or a
release; drawn by the plugin itself, lit by Sam's picture - D-025): the shotgun's core, the rocket, Sawed-On's saw,
the Screwdriver's drill.

    <ukvenv>\\Scripts\\python.exe -I tools/convert_projectile.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Models]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy. Each projectile: the prefab whose Grenade script's object
has its name, its child with the mesh - the root's scale and the child's whole place (position, turn, scale) baked in -
and each of its materials' main texture, the material's _Color multiplied in (the saws': half grey, the heated one's
orange - their shader, psx/unlit/transparent/nocull, has it times the texture). Not its _TintColor: none of these shaders
has one (the Projectile material's 1, 0.476, 0 is left from another - with it the core and the rocket were red, 251 57 0 for
ULTRAKILL's 251 122 6, till 2026-12-02). What a shader reads is in its own list of properties and its programs, not in the
material's. The rocket's levelled-up material too (its ChangeMaterials': the red parts light blue), a texture beside.

Writes <name>.usmd (one material) or <name>_<i>.usmd (one a material) and their textures as TGA, in the coin's format
(tools/convert_coin.py): "USMD", version 1, the texture's 64-byte file name, vertices (position in ULTRAKILL's units, Sam's
axes - z flipped; normal; uv), indices (uint32, triangles, winding turned for the flipped z).
"""
import argparse
import math
import re
import struct
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
BUNDLES = ("gameprefabs_assets_all.bundle", "monoscript_monoscripts.bundle", "assets_assets_assets/models.bundle",
           "assets_assets_assets/textures.bundle", "assets_assets_assets/materials.bundle")
# our name: (the prefab - its Grenade's object, the child with the mesh - a path of children - and the script that names
# the prefab's object)
PROJECTILES = {"Core": ("Grenade", "Grenade", "Grenade"), "Rocket": ("Rocket", "Model", "Grenade"),
               # (Sawed-On's thrown saw: its body and its blade under it)
               "Chainsaw": ("ChainsawProjectile", "Chainsaw", "Chainsaw"),
               "ChainsawBlade": ("ChainsawProjectile", "Chainsaw/Chainsaw_Blade", "Chainsaw"),
               # (the Screwdriver railcannon's drill: Harpoon Malicious' Spear)
               "Drill": ("Harpoon Malicious", "Spear", "Harpoon"),
               # (the nailgun's nail - the heated one the same, its trail longer; its magnet: Harpoon's Plane002)
               "Nail": ("Nail", "GameObject", "Nail"), "Magnet": ("Harpoon", "Plane002", "Harpoon"),
               # (the saws: Unity's own quad - its blade's picture - under the hub's cylinder; the heated one its own)
               "Saw": ("NailAlt", "Cylinder/Quad", "Nail"), "SawHeated": ("NailAltHeated", "Cylinder/Quad", "Nail")}
# Unity's built-in quad (its "unity default resources", not in the bundles): 1 x 1 in x, y facing -z - here both sides
QUAD = ([(-0.5, -0.5, 0.0), (0.5, -0.5, 0.0), (-0.5, 0.5, 0.0), (0.5, 0.5, 0.0)], [(0.0, 0.0, -1.0)] * 4,
        [(0.0, 0.0), (1.0, 0.0), (0.0, 1.0), (1.0, 1.0)], [[(0, 3, 1), (3, 0, 2), (1, 3, 0), (2, 0, 3)]])
# a part's variant colour (its ColorBlindGet: the Sawed-On's red - variationColors[2]) where its _IDTex marks it
VARIANT_COLOUR = {"Chainsaw": (1.0, 0.235, 0.235)}
# sprites the plugin draws with a projectile (the thrown saw's spinning flash: its New Sprite's, 3600 deg/s)
SPRITES = {"SawFlash": "muzzleflashnailgun"}


def picture(mat):
    """a material's main texture (its name, its image times the material's _Color) or None"""
    from PIL import Image
    tint = (1.0, 1.0, 1.0)
    for cn, c in mat.m_SavedProperties.m_Colors:
        if cn == "_Color":
            tint = (c.r, c.g, c.b)
    for tn, e in mat.m_SavedProperties.m_TexEnvs:
        if tn == "_MainTex" and e.m_Texture.m_PathID != 0:
            t2d = e.m_Texture.read()
            rr, gg, bb, al = t2d.image.convert("RGBA").split()
            rr = rr.point(lambda x, f=tint[0]: min(255, int(x * f + 0.5)))
            gg = gg.point(lambda x, f=tint[1]: min(255, int(x * f + 0.5)))
            bb = bb.point(lambda x, f=tint[2]: min(255, int(x * f + 0.5)))
            return re.sub(r"[^A-Za-z0-9_]", "_", t2d.m_Name), Image.merge("RGBA", (rr, gg, bb, al)), tint
    return None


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
    # t = 2 q.xyz x v; v' = v + w t + q.xyz x t
    tx = 2 * (y * v[2] - z * v[1])
    ty = 2 * (z * v[0] - x * v[2])
    tz = 2 * (x * v[1] - y * v[0])
    return (v[0] + w * tx + (y * tz - z * ty), v[1] + w * ty + (z * tx - x * tz), v[2] + w * tz + (x * ty - y * tx))


def convert(env, MeshHandler, name, prefab, child, script, out):
    root = None
    for o in env.objects:
        if o.type.name != "MonoBehaviour":
            continue
        try:
            mb = o.read()
            if mb.m_Script.read().m_ClassName == script and mb.m_GameObject.read().m_Name == prefab:
                root = mb.m_GameObject.read()
                break
        except Exception:
            continue
    if root is None:
        print(f"{name}: no {prefab} prefab", file=sys.stderr)
        return False
    rtr = comp(root, "Transform")
    # (down the path of children: each one's place, the mesh's last)
    chain = []
    tr0 = rtr
    for part in child.split("/"):
        nxt = None
        for ch in tr0.m_Children:
            tr = ch.read()
            if tr.m_GameObject.read().m_Name == part:
                nxt = tr
                break
        if nxt is None:
            break
        chain.append(nxt)
        tr0 = nxt
    model = chain[-1] if len(chain) == len(child.split("/")) else None
    if model is None or comp(model.m_GameObject.read(), "MeshFilter") is None:
        print(f"{name}: no {child} child with a mesh", file=sys.stderr)
        return False
    rs = rtr.m_LocalScale

    def place(v):
        for tr in reversed(chain):
            s, p, r = tr.m_LocalScale, tr.m_LocalPosition, tr.m_LocalRotation
            a = rotate((r.x, r.y, r.z, r.w), (v[0] * s.x, v[1] * s.y, v[2] * s.z))
            v = (a[0] + p.x, a[1] + p.y, a[2] + p.z)
        return (v[0] * rs.x, v[1] * rs.y, v[2] * rs.z)

    def turn(n):
        for tr in reversed(chain):
            r = tr.m_LocalRotation
            n = rotate((r.x, r.y, r.z, r.w), n)
        ln = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2) or 1.0
        return (n[0] / ln, n[1] / ln, n[2] / ln)
    mgo = model.m_GameObject.read()
    mats = [m.read() for m in comp(mgo, "MeshRenderer").m_Materials]
    try:
        mesh = comp(mgo, "MeshFilter").m_Mesh.read()
        h = MeshHandler(mesh)
        h.process()
        raw_v, raw_n, uvs, subs = h.m_Vertices, h.m_Normals, h.m_UV0, h.get_triangles()
    except FileNotFoundError:
        # (a built-in mesh - the saws' quad)
        class _M:
            m_Name = "Quad (built-in)"
        mesh = _M()
        raw_v, raw_n, uvs, subs = QUAD
    verts = [place(v) for v in raw_v]
    nrms = [turn(n) for n in (raw_n or [(0.0, 1.0, 0.0)] * len(verts))]
    uvs = uvs or [(0.0, 0.0)] * len(verts)
    from PIL import Image
    # (its ChangeMaterials': a material it changes to - the rocket levelled up - its picture beside, same uv)
    for c in mgo.m_Components:
        try:
            r = c.read()
            if r.object_reader.type.name != "MonoBehaviour" or r.m_Script.read().m_ClassName != "ChangeMaterials":
                continue
            others = r.materials
        except Exception:
            continue
        for m in others:
            mat2 = m.read()
            if mat2.m_Name in [q.m_Name for q in mats]:
                continue
            pic = picture(mat2)
            if pic is not None:
                pic[1].save(out / f"{name}_{pic[0]}.tga")
                print(f"{name}_{pic[0]}.tga: its other material {mat2.m_Name}'s picture (its ChangeMaterials)")
    for i, sub in enumerate(subs):
        mat = mats[min(i, len(mats) - 1)]
        tint = (1.0, 1.0, 1.0)
        tex_name = ""
        pic = picture(mat)
        if pic is not None:
            tex_name, im, tint = f"{name}_{pic[0]}.tga", pic[1], pic[2]
            # (its _IDTex mask's red: the variant's colour there - its ColorBlindGet's (the thrown saw's housing red,
            # as on the gun: x 1.5, convert_viewmodel's tinted_texture; ours was grey - the audit, 2026-10-20)
            idt = next((e2.m_Texture for n2, e2 in mat.m_SavedProperties.m_TexEnvs
                        if n2 == "_IDTex" and e2.m_Texture.m_PathID != 0), None)
            if idt is not None and name in VARIANT_COLOUR:
                cc = VARIANT_COLOUR[name]
                mask = idt.read().image.convert("RGBA").resize(im.size)
                px, mk = im.load(), mask.load()
                for y in range(im.size[1]):
                    for x in range(im.size[0]):
                        w = mk[x, y][0] / 255.0
                        if w <= 0.0:
                            continue
                        r, g, b, a_ = px[x, y]
                        f = [1.0 + (c * 1.5 - 1.0) * w for c in cc]
                        px[x, y] = (min(255, int(r * f[0] + 0.5)), min(255, int(g * f[1] + 0.5)), min(255, int(b * f[2] + 0.5)), a_)
            im.save(out / tex_name)
        # (this submesh's vertices only, renumbered)
        used = sorted({k for tri in sub for k in tri})
        remap = {k: j for j, k in enumerate(used)}
        blob = bytearray(b"USMD" + struct.pack("<i", 1) + tex_name.encode("ascii")[:63].ljust(64, b"\0"))
        blob += struct.pack("<ii", len(used), len(sub) * 3)
        for k in used:
            v, n, uv = verts[k], nrms[k], uvs[k]
            blob += struct.pack("<8f", v[0], v[1], -v[2], n[0], n[1], -n[2], uv[0], 1.0 - uv[1])
        for tri in sub:
            blob += struct.pack("<3I", remap[tri[0]], remap[tri[2]], remap[tri[1]])
        fname = f"{name}.usmd" if len(subs) == 1 else f"{name}_{i}.usmd"
        (out / fname).write_bytes(bytes(blob))
        pts = [verts[k] for k in used]
        lo = [round(min(v[j] for v in pts), 3) for j in range(3)]
        hi = [round(max(v[j] for v in pts), 3) for j in range(3)]
        print(f"{fname}: mesh {mesh.m_Name} submesh {i}, {len(used)} vertices, {len(sub)} triangles, from {lo} to {hi} u "
              f"(Unity's axes), texture {tex_name or '-'} (material {mat.m_Name}, tint {tuple(round(x, 3) for x in tint)})")
    return True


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
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    ok = all([convert(env, MeshHandler, n, pf, ch, sc, out) for n, (pf, ch, sc) in PROJECTILES.items()])
    for ours, theirs in SPRITES.items():
        sp = None
        for o in env.objects:
            if o.type.name == "Sprite":
                try:
                    s = o.read()
                except Exception:
                    continue
                if s.m_Name == theirs:
                    sp = s
                    break
        if sp is None:
            print(f"no sprite {theirs}", file=sys.stderr)
            ok = False
            continue
        sp.image.convert("RGBA").save(out / f"{ours}.tga")
        print(f"{ours}.tga <- sprite {theirs} {sp.m_Rect.width:g}x{sp.m_Rect.height:g}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
