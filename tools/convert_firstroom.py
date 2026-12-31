#!/usr/bin/env python3
"""ULTRAKILL's first room (its prefab "FirstRoom": the pit V1 falls down at a mission's start, the room, the hallway, the
final door) out of the player's own copy into UltraSam's model files (D-002: never into git or a release; placed and
drawn by the plugin - World/FirstRoom.cpp - lit by Sam's picture, D-025).

    <ukvenv>\\Scripts\\python.exe -I tools/convert_firstroom.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Models/FirstRoom]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy. The room is ProBuilder's: each piece's mesh is in its
ProBuilderMesh (positions, faces, UVs; a face's submesh - its MeshRenderer's material), built only when the game runs -
read here from those. The prefab's "Room" alone (its player, its HUD, its managers aren't ours; its shop is ours already -
Shop.cpp - only its place is kept), its active pieces with a renderer; every piece's whole transform chain up to the
prefab's root baked in. The static pieces go into one USMD a material (the coin's format: Coins.cpp), with its main
texture as TGA; each half of the final door into one of its own. FirstRoom.txt (Sam's axes - Unity's z flipped -,
ULTRAKILL's units, from the prefab's root):
  part <file.usmd> <r g b a>                      - the static pieces of one material, its colour
  door <file.usmd> <dx dy dz> <speed>             - a half of the final door: its move open (u), its speed (u/s)
  solid <x0 y0 z0> <x1 y1 z1> [door <n>]          - a box the player can't go into (a piece with a collider: its
                                                    bounds); a door's moves with it (n: the door lines' order, from 0)
  trigger <x0 y0 z0> <x1 y1 z1>                   - the final door's opener: the player in it - its sound, a second
                                                    later the door opens and the music starts (FinalDoorOpener)
  spawn <x y z>                                   - V1's start: the prefab's player
  shop <x y z> <nx nz>                            - its shop's place on the floor and the way its screen faces
  exit <x y z> <nx nz>                            - the final door's middle on the floor and the way out
"""
import argparse
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_shop import GAME, BUNDLES, mat_mul, trs, apply, sam, f   # noqa: E402

SKIP_MATERIALS = ("ZeroStencilBuffer", "Trigger", "TriggerEnemy")   # (masks and triggers: they draw nothing)
SKIP_NODES = ("Shop", "FakePitSystem")   # (ours already; switched off)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Models/FirstRoom")
    a = ap.parse_args()
    try:
        import UnityPy
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    env = UnityPy.load(*[str(aa / b) for b in BUNDLES])

    def comps(go):
        out = []
        for c in go.m_Components:
            try:
                out.append(c.read())
            except Exception:
                continue
        return out

    def comp(go, kind):
        for r in comps(go):
            if r.object_reader.type.name == kind:
                return r
        return None

    def script(go, name):
        for r in comps(go):
            try:
                if r.object_reader.type.name == "MonoBehaviour" and r.m_Script.read().m_ClassName == name:
                    return r
            except Exception:
                continue
        return None

    # the prefab: "FirstRoom" with its FirstRoomPrefab, not inside another
    root = None
    for o in env.objects:
        if o.type.name != "GameObject":
            continue
        try:
            go = o.read()
        except Exception:
            continue
        if go.m_Name != "FirstRoom" or script(go, "FirstRoomPrefab") is None:
            continue
        t = comp(go, "Transform")
        if t is not None and t.m_Father is not None and t.m_Father.m_PathID != 0:
            continue
        root = go
        break
    if root is None:
        print("no FirstRoom prefab", file=sys.stderr)
        return 1

    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    ident = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
    by_mat = {}       # material name -> (texture, colour, verts, uvs, tris)
    textures = {}     # material name -> (tex file, colour)
    doors = []        # (name, verts, uvs, tris, texfile, colour, move, speed, solid box)
    solids, triggers, lines = [], [], []
    spawn, shop, exit_ = None, None, None

    def material(mat):
        if mat.m_Name in textures:
            return textures[mat.m_Name]
        tex_name, col = "", (1.0, 1.0, 1.0, 1.0)
        for name, e in mat.m_SavedProperties.m_TexEnvs:
            if name == "_MainTex" and e.m_Texture.m_PathID != 0:
                try:
                    t2d = e.m_Texture.read()
                    tex_name = re.sub(r"[^A-Za-z0-9_]", "_", t2d.m_Name) + ".tga"
                    if not (out / tex_name).exists():
                        t2d.image.convert("RGBA").save(out / tex_name)
                except Exception as ex:
                    print(f"  (texture of {mat.m_Name} unread: {ex})")
        for name, c in mat.m_SavedProperties.m_Colors:
            if name == "_Color":
                col = (c.r, c.g, c.b, c.a)
        textures[mat.m_Name] = (tex_name, col)
        return textures[mat.m_Name]

    def pb_geometry(go, m):
        """a ProBuilderMesh's triangles in the root's space, by submesh: {submesh: (verts, uvs, tris)}"""
        pb = script(go, "ProBuilderMesh")
        if pb is None:
            return None
        tt = pb.object_reader.read_typetree()
        pos = [(p["x"], p["y"], p["z"]) for p in tt["m_Positions"]]
        uv = [(t["x"], t["y"]) for t in tt["m_Textures0"]] or [(0.0, 0.0)] * len(pos)
        det = (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
               + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]))
        # (the turn's handedness: a mirror flips the winding, so does the z flip)
        flip = det > 0
        subs = {}
        for face in tt["m_Faces"]:
            idx = face["m_Indexes"]
            s = face.get("m_SubmeshIndex", 0)
            vs, us, ts = subs.setdefault(s, ([], [], []))
            for k in range(0, len(idx) - 2, 3):
                base = len(vs)
                for i in idx[k:k + 3]:
                    vs.append(sam(apply(m, pos[i])))
                    us.append(uv[i])
                ts.append((base, base + 2, base + 1) if flip else (base, base + 1, base + 2))
        return subs

    def bounds(verts):
        lo = [min(v[i] for v in verts) for i in range(3)]
        hi = [max(v[i] for v in verts) for i in range(3)]
        return lo, hi

    def walk(go, m, under_room):
        t = comp(go, "Transform") or comp(go, "RectTransform")
        if go is not root:
            m = mat_mul(m, trs(t.m_LocalPosition, t.m_LocalRotation, t.m_LocalScale))
        nonlocal spawn, shop, exit_
        if go.m_Name == "Player" and spawn is None:
            spawn = sam(apply(m, (0, 0, 0)))
            return
        if not go.m_IsActive and go.m_Name != "FinalDoorOpener":
            return
        if under_room and go.m_Name == "Shop" and comp(go, "BoxCollider") is not None:
            # (its shop: where it stands, the way its screen faces - the prefab's +z, Shop.cpp's model)
            n = sam(apply(m, (0, 0, 1), 0.0))
            ln = max((n[0] ** 2 + n[2] ** 2) ** 0.5, 1e-9)
            shop = (sam(apply(m, (0, 0, 0))), (n[0] / ln, n[2] / ln))
            return
        if go.m_Name in SKIP_NODES:
            return
        if go.m_Name == "FinalDoor" and script(go, "FinalDoor") is not None:
            # (its middle on the floor; out: the hallway's way - the prefab's +z)
            n = sam(apply(m, (0, 0, 1), 0.0))
            ln = max((n[0] ** 2 + n[2] ** 2) ** 0.5, 1e-9)
            exit_ = (sam(apply(m, (0, 0, 0))), (n[0] / ln, n[2] / ln))
        room = under_room or go.m_Name == "Room"
        if room:
            mr = comp(go, "MeshRenderer")
            subs = pb_geometry(go, m) if mr is not None else None
            door = script(go, "Door")
            box = comp(go, "BoxCollider")
            if box is not None and box.m_IsTrigger and script(go, "ObjectActivator") is not None:
                c, sz = box.m_Center, box.m_Size
                pts = [sam(apply(m, (c.x + sx * sz.x / 2, c.y + sy * sz.y / 2, c.z + sz_ * sz.z / 2)))
                       for sx in (-1, 1) for sy in (-1, 1) for sz_ in (-1, 1)]
                lo, hi = bounds(pts)
                triggers.append((go.m_Name, lo, hi))
            if subs:
                mats = list(mr.m_Materials)
                allv = []
                door_geo = ([], [], [], None)
                for s, (vs, us, ts) in subs.items():
                    if s >= len(mats) or mats[s].m_PathID == 0:
                        continue
                    mat = mats[s].read()
                    if mat.m_Name in SKIP_MATERIALS:
                        continue
                    allv += vs
                    tex, col = material(mat)
                    if door is not None:
                        b = len(door_geo[0])
                        door_geo[0].extend(vs)
                        door_geo[1].extend(us)
                        door_geo[2].extend((x + b, y + b, z + b) for x, y, z in ts)
                        door_geo = (door_geo[0], door_geo[1], door_geo[2], (tex, col))
                        continue
                    e = by_mat.setdefault(mat.m_Name, (tex, col, [], [], []))
                    b = len(e[2])
                    e[2].extend(vs)
                    e[3].extend(us)
                    e[4].extend((x + b, y + b, z + b) for x, y, z in ts)
                has_col = comp(go, "MeshCollider") is not None or (box is not None and not box.m_IsTrigger)
                if door is not None and door_geo[3] is not None:
                    dt = door.object_reader.read_typetree()
                    op = dt.get("openPos", {"x": 0, "y": 0, "z": 0})
                    # (its move open: openPos in its parent's space - its local position + it)
                    pm = mat_mul(m, [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]])
                    par = comp(go, "Transform").m_Father.read()
                    pmat = m
                    # (m is the door's own matrix: its parent's = m without its own local trs - the move's direction
                    # is the parent's axes; the door's own turn and scale left out)
                    lt = comp(go, "Transform")
                    loc = trs(lt.m_LocalPosition, lt.m_LocalRotation, lt.m_LocalScale)
                    inv = invert(loc)
                    parent_m = mat_mul(m, inv)
                    move = sam(apply(parent_m, (op["x"], op["y"], op["z"]), 0.0))
                    doors.append((go.m_Name, door_geo, move, dt.get("speed", 5.0), bounds(door_geo[0])))
                elif has_col and allv:
                    solids.append(bounds(allv))
        for ch in t.m_Children:
            try:
                walk(ch.read().m_GameObject.read(), m, room)
            except Exception as ex:
                print(f"  (a child skipped: {ex})")

    walk(root, ident, False)

    def write_usmd(name, tex, verts, uvs, tris):
        blob = bytearray(b"USMD" + struct.pack("<i", 1) + tex.encode("ascii")[:63].ljust(64, b"\0"))
        blob += struct.pack("<ii", len(verts), len(tris) * 3)
        for v, uv in zip(verts, uvs):
            blob += struct.pack("<8f", v[0], v[1], v[2], 0.0, 1.0, 0.0, uv[0], 1.0 - uv[1])
        for t in tris:
            blob += struct.pack("<3I", *t)
        (out / name).write_bytes(bytes(blob))

    for k, (mname, (tex, col, vs, us, ts)) in enumerate(sorted(by_mat.items())):
        if not vs or len(vs) >= 60000:
            print(f"  {mname}: {len(vs)} vertices - skipped")
            continue
        name = f"Part{k}_{re.sub(r'[^A-Za-z0-9_]', '_', mname)}.usmd"
        write_usmd(name, tex, vs, us, ts)
        lines.append(f"part {name} {' '.join(f(c) for c in col)}")
        print(f"  {name}: {len(vs)} vertices, {len(ts)} triangles, texture {tex or '-'}")
    for i, (dname, (vs, us, ts, tc), move, speed, box) in enumerate(doors):
        name = f"Door{i}_{re.sub(r'[^A-Za-z0-9_]', '_', dname)}.usmd"
        write_usmd(name, tc[0], vs, us, ts)
        lines.append(f"door {name} {' '.join(f(c) for c in move)} {f(speed)}")
        lines.append(f"solid {' '.join(f(c) for c in box[0])} {' '.join(f(c) for c in box[1])} door {i}")
        print(f"  {name}: {len(vs)} vertices, open by {move}, speed {speed}")
    for lo, hi in solids:
        lines.append(f"solid {' '.join(f(c) for c in lo)} {' '.join(f(c) for c in hi)}")
    for tname, lo, hi in triggers:
        print(f"  trigger {tname}: {lo} .. {hi}")
    # (the final door's opener: the trigger nearest the door)
    if exit_ is not None and triggers:
        ex = exit_[0]
        best = min(triggers, key=lambda t: sum(((t[1][i] + t[2][i]) / 2 - ex[i]) ** 2 for i in (0, 2)))
        lines.append(f"trigger {' '.join(f(c) for c in best[1])} {' '.join(f(c) for c in best[2])}")
    if spawn is not None:
        lines.append(f"spawn {' '.join(f(c) for c in spawn)}")
    if shop is not None:
        lines.append(f"shop {' '.join(f(c) for c in shop[0])} {f(shop[1][0])} {f(shop[1][1])}")
    if exit_ is not None:
        lines.append(f"exit {' '.join(f(c) for c in exit_[0])} {f(exit_[1][0])} {f(exit_[1][1])}")
    (out / "FirstRoom.txt").write_text("usfirstroom 1\n" + "\n".join(lines) + "\n", encoding="ascii")
    print(f"FirstRoom.txt: {len(by_mat)} materials, {len(doors)} doors, {len(solids)} solids; "
          + "; ".join(l for l in lines if not l.startswith(("part", "solid"))))
    return 0


def invert(m):
    """a 4x4 affine matrix's inverse (its 3x3 by cofactors)"""
    a = [row[:3] for row in m[:3]]
    det = (a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
           + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]))
    inv = [[(a[(j + 1) % 3][(i + 1) % 3] * a[(j + 2) % 3][(i + 2) % 3] - a[(j + 1) % 3][(i + 2) % 3] * a[(j + 2) % 3][(i + 1) % 3]) / det
            for j in range(3)] for i in range(3)]
    t = [m[0][3], m[1][3], m[2][3]]
    it = [-sum(inv[i][k] * t[k] for k in range(3)) for i in range(3)]
    return [inv[0] + [it[0]], inv[1] + [it[1]], inv[2] + [it[2]], [0, 0, 0, 1]]


if __name__ == "__main__":
    sys.exit(main())
