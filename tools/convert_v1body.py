#!/usr/bin/env python3
"""V1 whole - ULTRAKILL's own third-person V1 (4-S Clash of the Brandicoot's PlatformerController: its v1_combined, the
v1_mdl skinned mesh, 59 bones) and its clips - out of the player's own copy into UltraSam's body file (D-002: never into
git or a release), drawn by the plugin in Sam's body's place (Feel/V1Body.h: the owner, 2026-11-03 - "V1 in the third
person; above all, no Sam to be seen").

    <ukvenv>\\Scripts\\python.exe -I tools/convert_v1body.py [--game "<ULTRAKILL folder>"]
        [--out assets_build/Mods/UltraSam/Models] [--clips <AssetRipper's clip YAMLs: instead of the bundles' own>]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy (as tools/convert_viewmodel.py, whose curve sampling it
shares): the prefab's nodes under v1_combined (its rest pose; the clips' paths start there - metarig/...), the mesh, its
bind poses, its materials' textures (the body's v1colour_tex; the wings' v1_wingcolour_tex and their glow, its
emissive tinted by the material's _EmissiveColor baked in). The clips - V1Platformer's (Idle, Running, Jump, Falling,
Landing, Dash, Sliding, Spin, SlamStart, SlamEnd), its VictoryDance, V2's KnockedDown (V2Blend: the same metarig but
its fingers) - unpacked by tools/unity_clip.py (D-023), sampled here at FPS, each frame's skin matrices worked out in the
body's own space: v1_combined's parent's (its feet at the origin), Sam's axes (looking down -z), ULTRAKILL's units.

The file (little-endian): "USVB", version 1, fps, frames, clips, parts, textures, bones; its rest height (the feet to
the top of the head, units) and its feet's height (the lowest vertex at rest); textures: 64-byte file names; clips:
32-byte name, first frame, frames, length (s), loop; parts: texture, emissive texture (-1 none), vertices, indices -
vertices (position, normal, uv, 4 bone indices as bytes, 4 weights), indices (uint32, triangles, winding turned for
the flipped z); then the skin matrices [frame][bone] as 3x4 row-major floats (every part shares the bones).
"""
import argparse
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_viewmodel import ANIMATIONS, FLIP, hermite, mat_mul, mat_trs, parse_clip, qnorm  # noqa: E402
import unity_clip  # noqa: E402

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
FPS = 30.0
BUNDLES = ("gameprefabs_assets_all.bundle", "monoscript_monoscripts.bundle", "assets_assets_assets/models.bundle",
           "assets_assets_assets/textures.bundle", "assets_assets_assets/materials.bundle",
           "assets_assets_assets/shaders.bundle")
PREFAB, ROOT, MESH = "PlatformerController", "v1_combined", "v1_mdl"
# its clips, in the file's order: V1Platformer's (its Player's Animator), then two of other controllers
ORDER = ["Idle", "Running", "Jump", "Falling", "Landing", "Dash", "Sliding", "Spin", "SlamStart", "SlamEnd",
         "VictoryDance", "KnockedDown"]
CLIP_FROM = "VictoryDance=V1PlatformerVictoryDance,KnockedDown=V2Blend"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--clips", default="", help="the folder of AssetRipper's clip YAMLs (<name>.anim) - instead of the "
                    "bundles' own")
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Models")
    a = ap.parse_args(argv)
    try:
        import UnityPy
        from UnityPy.helpers.MeshHelper import MeshHandler
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    env = UnityPy.load(*[str(aa / b) for b in BUNDLES + (() if a.clips else (ANIMATIONS,))])

    def comps(go, kind):
        out = []
        for c in go.m_Components:
            try:
                co = (c.component if hasattr(c, "component") else c).read()
            except Exception:
                continue
            if co.object_reader.type.name == kind:
                out.append(co)
        return out

    prefab = None
    for o in env.objects:
        if o.type.name != "GameObject":
            continue
        go = o.read()
        if go.m_Name == PREFAB and comps(go, "Transform") and comps(go, "Transform")[0].m_Father.m_PathID == 0:
            prefab = go
            break
    if prefab is None:
        print(f"no {PREFAB}", file=sys.stderr)
        return 1

    # its nodes from v1_combined down: name, parent, path (the clips' - metarig/...), rest TRS
    def find(go, name):
        if go.m_Name == name:
            return go
        for ch in comps(go, "Transform")[0].m_Children:
            got = find(ch.read().m_GameObject.read(), name)
            if got is not None:
                return got
        return None
    root = find(prefab, ROOT)
    if root is None:
        print(f"no {ROOT} in {PREFAB}", file=sys.stderr)
        return 1
    nodes = {}

    def walk(go, parent, path):
        tr = comps(go, "Transform")[0]
        p, r, s = tr.m_LocalPosition, tr.m_LocalRotation, tr.m_LocalScale
        nodes[tr.object_reader.path_id] = {"name": go.m_Name, "parent": parent, "path": path, "go": go,
                                          "t": (p.x, p.y, p.z), "q": (r.x, r.y, r.z, r.w), "s": (s.x, s.y, s.z)}
        for ch in tr.m_Children:
            cgo = ch.read().m_GameObject.read()
            walk(cgo, tr.object_reader.path_id, (path + "/" if path else "") + cgo.m_Name)
    walk(root, None, "")

    # the clips, sampled (each node's curves by its path from v1_combined; none: its rest)
    if a.clips:
        clips = [parse_clip(f) for f in sorted(Path(a.clips).glob("*.anim"))]
    else:
        # (V1Platformer: the Animator of v1_combined's parent, Player)
        player = comps(root, "Transform")[0].m_Father.read().m_GameObject.read()
        clips = unity_clip.bundle_clips(env, [root, player], [nd["path"] for nd in nodes.values()], ",".join(ORDER),
                                        CLIP_FROM)
    clips.sort(key=lambda c: ORDER.index(c["name"]) if c["name"] in ORDER else len(ORDER))
    clip_meta, frames_local = [], []
    for c in clips:
        first = len(frames_local)
        n = max(1, int(round(c["length"] * FPS)) + 1)
        for f in range(n):
            t = min(f / FPS, c["length"])
            pose = {}
            for pid, nd in nodes.items():
                rp = nd["path"]
                tt = tuple(hermite(c["pos"][rp], t, k) for k in "xyz") if rp in c["pos"] else nd["t"]
                qq = qnorm(tuple(hermite(c["rot"][rp], t, k) for k in "xyzw")) if rp in c["rot"] else nd["q"]
                ss = tuple(hermite(c["scale"][rp], t, k) for k in "xyz") if rp in c["scale"] else nd["s"]
                pose[pid] = (tt, qq, ss)
            frames_local.append(pose)
        clip_meta.append((c["name"], first, n, c["length"], c["loop"]))
        bound = {nd["path"] for nd in nodes.values()}
        lost = sorted((set(c["rot"]) | set(c["pos"]) | set(c["scale"])) - bound)
        print(f"clip {c['name']}: {n} frames, {c['length']:.3f} s{' loop' if c['loop'] else ''}, {len(c['rot'])} rotation "
              f"curves; {len(lost)} paths bound to no node{': ' + ', '.join(lost[:3]) if lost else ''}")

    def globals_at(pose):
        g = {}

        def get(pid):
            if pid in g:
                return g[pid]
            nd = nodes[pid]
            t, q, s = pose.get(pid, (nd["t"], nd["q"], nd["s"]))
            m = mat_trs(t, q, s)
            g[pid] = mat_mul(get(nd["parent"]), m) if nd["parent"] is not None else m
            return g[pid]
        for pid in nodes:
            get(pid)
        return g

    # the mesh and its parts (a part a texture)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    smr_pid = next(pid for pid, nd in nodes.items() if nd["name"] == MESH)
    smr = comps(nodes[smr_pid]["go"], "SkinnedMeshRenderer")[0]
    mesh = smr.m_Mesh.read()
    h = MeshHandler(mesh)
    h.process()
    bones = [b.m_PathID for b in smr.m_Bones]
    binds = [[[bp.e00, bp.e01, bp.e02, bp.e03], [bp.e10, bp.e11, bp.e12, bp.e13],
              [bp.e20, bp.e21, bp.e22, bp.e23], [bp.e30, bp.e31, bp.e32, bp.e33]] for bp in mesh.m_BindPose]
    verts = h.m_Vertices
    nrms = h.m_Normals or [(0.0, 1.0, 0.0)] * len(verts)
    uvs = h.m_UV0 or [(0.0, 0.0)] * len(verts)
    bidx = h.m_BoneIndices or [(0, 0, 0, 0)] * len(verts)
    bw = h.m_BoneWeights or [(1.0, 0.0, 0.0, 0.0)] * len(verts)
    textures = []

    def save(img, name):
        fname = "V1Body_" + re.sub(r"[^A-Za-z0-9_]", "_", name) + ".tga"
        if fname not in textures:
            if max(img.size) > 1024:
                k = 1024 / max(img.size)
                img = img.resize((max(1, int(img.size[0] * k)), max(1, int(img.size[1] * k))))
            img.save(out / fname)
            textures.append(fname)
        return textures.index(fname)

    def tex_of(mat, slot):
        for name, e in mat.m_SavedProperties.m_TexEnvs:
            if name == slot and e.m_Texture.m_PathID != 0:
                return e.m_Texture.read()
        return None

    parts = {}   # (tex, emis) -> indices
    mats = [m.read() for m in smr.m_Materials]
    for s, sub in enumerate(h.get_triangles()):
        mat = mats[min(s, len(mats) - 1)]
        cols = {n: c for n, c in mat.m_SavedProperties.m_Colors}
        main = tex_of(mat, "_MainTex")
        tex = save(main.image.convert("RGBA"), main.m_Name) if main is not None else -1
        emis = -1
        et = tex_of(mat, "_EmissiveTex")
        if et is not None:
            # (the wings' glow: its colourless texture times the material's _EmissiveColor and _EmissiveIntensity)
            ec = cols.get("_EmissiveColor")
            fl = {n: v for n, v in mat.m_SavedProperties.m_Floats}
            k = fl.get("_EmissiveIntensity", 1.0)
            rgb = (ec.r, ec.g, ec.b) if ec is not None else (1.0, 1.0, 1.0)
            img = et.image.convert("RGBA")
            px = img.load()
            for y in range(img.size[1]):
                for x in range(img.size[0]):
                    r, g, b, al = px[x, y]
                    px[x, y] = (min(255, int(r * rgb[0] * k)), min(255, int(g * rgb[1] * k)), min(255, int(b * rgb[2] * k)), al)
            emis = save(img, et.m_Name + "_lit")
        print(f"submesh {s}: {len(sub)} triangles, material {mat.m_Name}, texture {textures[tex] if tex >= 0 else None}, "
              f"glow {textures[emis] if emis >= 0 else None}; colours "
              + ", ".join(f"{n}=({c.r:.2f},{c.g:.2f},{c.b:.2f},{c.a:.2f})" for n, c in cols.items()))
        parts.setdefault((tex, emis), []).extend(i for tri in sub for i in (tri[0], tri[2], tri[1]))

    # the rest pose's height: every vertex where its mesh's node puts it at rest (under v1_combined's parent), Unity's y
    rest = globals_at({})
    mesh_m = rest[smr_pid]
    ys = []
    for v in verts:
        p = [v[0], v[1], v[2], 1.0]
        ys.append(sum(mesh_m[1][k] * p[k] for k in range(4)))
    feet, top = min(ys), max(ys)
    print(f"mesh {mesh.m_Name}: {len(verts)} vertices, {len(bones)} bones, {len(parts)} parts; at rest its feet at "
          f"{feet:.3f}, its head's top at {top:.3f} (units, under {ROOT}'s parent)")

    all_globals = [globals_at(p) for p in frames_local]
    blob = bytearray()
    blob += b"USVB" + struct.pack("<ifiiiii", 1, FPS, len(frames_local), len(clip_meta), len(parts), len(textures),
                                  len(bones))
    blob += struct.pack("<ff", top - feet, feet)
    for t in textures:
        blob += t.encode("ascii")[:63].ljust(64, b"\0")
    for name, first, n, length, loop in clip_meta:
        blob += name.encode("ascii")[:31].ljust(32, b"\0") + struct.pack("<iifi", first, n, length, 1 if loop else 0)
    for (tex, emis), idx in parts.items():
        used = sorted(set(idx))
        remap = {k: j for j, k in enumerate(used)}
        blob += struct.pack("<iiii", tex, emis, len(used), len(idx))
        for k in used:
            v, nn, uv = verts[k], nrms[k], uvs[k]
            bi = (list(bidx[k]) + [0, 0, 0, 0])[:4]
            w = (list(bw[k]) + [0.0, 0.0, 0.0, 0.0])[:4]
            blob += struct.pack("<8f4B4f", v[0], v[1], -v[2], nn[0], nn[1], -nn[2], uv[0], 1.0 - uv[1],
                                *[int(x) & 0xFF for x in bi], *[float(x) for x in w])
        blob += struct.pack(f"<{len(idx)}I", *[remap[k] for k in idx])
    for g in all_globals:
        for bi, bpid in enumerate(bones):
            sk = mat_mul(FLIP, mat_mul(mat_mul(g[bpid], binds[bi]), FLIP))
            blob += struct.pack("<12f", *(sk[r][c] for r in range(3) for c in range(4)))
    (out / "V1Body.usvb").write_bytes(bytes(blob))
    print(f"wrote {out / 'V1Body.usvb'}: {len(blob)} bytes, {len(frames_local)} frames, {len(clip_meta)} clips, "
          f"{len(textures)} textures")
    return 0


if __name__ == "__main__":
    sys.exit(main())
