#!/usr/bin/env python3
"""ULTRAKILL's revolver - arm, gun, bones, clips - out of the player's own copy into UltraSam's viewmodel file
(D-002: never into git or a release; D-006 variant B: drawn by the plugin itself).

    <ukvenv>\\Scripts\\python.exe -I tools/convert_viewmodel.py [--clip-names Idle,Shoot,...]
        [--game "<ULTRAKILL folder>"] [--prefab "Revolver Pierce"] [--out assets_build/Mods/UltraSam/Viewmodels]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy: the prefab's transforms (its bones' rest pose), its
skinned meshes (vertices, normals, UVs, bone weights, bind poses), its materials' main textures, its Animator's clips -
unpacked by tools/unity_clip.py (the installer's own decoder, D-023), those named or all its controller's.
--clips <folder>: AssetRipper's clip YAMLs instead (the dev-only way they came before; kept to check against).

Writes <prefab>.usvm and its textures as TGA (ULTRAKILL's are small - 256x256 - and drawn with point filtering). The clips are sampled here (Unity's Hermite curves at FPS), and every
frame's skin matrices are worked out here too - in the gun camera's space, Serious Sam's axes (looking down -z) - so
the plugin only blends the vertices by their weights and draws them (plugin/Source/Viewmodel).

The file (little-endian): "USVM", version 2, fps, frames, clips, meshes, textures; textures: 64-byte file names;
clips: 32-byte name, first frame, frames, length (s), loop; meshes: kind (0 a part, 3 a heat glow - the shotgun's sinks, tinted and faded by the plugin, 1 the battery screen - its
textures by the charge, 2 the charge's glow - additive, only while charging, 4 a charge meter - a canvas's quad, from
its fill's start to its end, bottom then top: the plugin draws it; 5 a rigid mesh on its bone shown by the plugin - the
chainsaw on Sawed-On's gun; 6 the Sharpshooter's twirl sprite - blended by the alpha the plugin gives it), texture,
emissive texture (added over
it), two more textures (the battery's mid and low), bones, vertices, indices; the skin matrices [frame][bone] as 3x4
row-major floats; vertices (position, normal, uv, 4 bone indices as bytes, 4 weights); indices (uint32, triangles,
winding already turned for the flipped z). The battery and the glow are Unity's built-in quad on a bone.
Then, if the gun has a cylinder: "SPN1", its axis (its own space, z flipped), the speed it turns to a chamber (deg/s),
its chambers; per mesh a byte per bone (1: turns with it); every frame the cylinder's matrix (3x4, Sam's axes).
Then, if the gun twirls (the Sharpshooter): "TWL1", its axis (its bone's own space, z flipped); per mesh a byte per bone
(1: spins with it); every frame the twirl bone's matrix (3x4, Sam's axes). Then "DRV1", the bones its code moves. Then,
for the Whiplash's arm: "PNT1", its wire's texture (a number in the list); every frame the wire's start (HookArm.hand),
3 floats, Sam's axes. Then, for the JumpStart's nailgun and sawblade launcher: "ZAP1", every frame its zapper's cable's
start (its Nailgun's zapperAttachTransform), 3 floats, Sam's axes; for Sawed-On and its Jackhammer the same section, their
saw's chain's (their chainsawAttachPoint). Each section only after the one before it.
"""
import argparse
import math
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import unity_clip  # noqa: E402

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
FPS = 60.0
BUNDLES = ("gameprefabs_assets_all.bundle", "monoscript_monoscripts.bundle", "assets_assets_assets/models.bundle",
           "assets_assets_assets/textures.bundle", "assets_assets_assets/materials.bundle")
# (the animator controllers - and the clips made in Unity, not imported with a model)
ANIMATIONS = "assets_assets_assets/animations.bundle"
# materials not drawn as a part: the shotgun's heat glow over its sinks (its _TintColor set as it fires, fading - the
# plugin's to draw)
SKIP_MATERIALS = {"M_HeatSinkTest"}
# rigid meshes drawn on their bone (kind 5: shown by the plugin - Sawed-On's chainsaw while its charge is full)
RIGID_MESHES = {"Chainsaw", "Chainsaw_Blade", "Barrel_L", "Barrel_R", "Barrel_L (1)", "Barrel_R (1)", "Blade", "Blade (1)"}
# (the nailgun's barrels - spun by their Spin, DRV1 - and their heat over them, its barrelHeats: kind 3, as the
# shotgun's sinks' heat - added over by the plugin as hot as the gun is)
# ...and those that are the heat's (kind 3: added over, the plugin's tint and fade - the shotgun's sinks glowing red
# after a shot, Shotgun.heatSinkSMR.materials[3])
HEAT_MATERIALS = {"HeatSinkHeat"}


# --- small 4x4 matrices (row-major lists, column vectors: M * v)
def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def mat_trs(t, q, s):
    x, y, z, w = q
    r = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
         [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    return [[r[0][0] * s[0], r[0][1] * s[1], r[0][2] * s[2], t[0]],
            [r[1][0] * s[0], r[1][1] * s[1], r[1][2] * s[2], t[1]],
            [r[2][0] * s[0], r[2][1] * s[1], r[2][2] * s[2], t[2]],
            [0.0, 0.0, 0.0, 1.0]]


FLIP = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, -1, 0], [0, 0, 0, 1]]  # Unity's +z ahead -> Sam's -z ahead


def qnorm(q):
    n = math.sqrt(sum(c * c for c in q)) or 1.0
    return tuple(c / n for c in q)


def quat_rotate(q, v):
    """v turned by the quaternion q (x, y, z, w)"""
    m = mat_trs((0.0, 0.0, 0.0), q, (1.0, 1.0, 1.0))
    return tuple(sum(m[i][k] * v[k] for k in range(3)) for i in range(3))


# --- AssetRipper's clip YAML: the curves (path, keys: time, value, in/out slope) of rotation, position and scale
NUM = r"-?Infinity|[-+0-9.eE]+"


def parse_vec(s):
    return {k: float(v.replace("Infinity", "inf")) for k, v in re.findall(r"(\w+): (" + NUM + r")", s)}


def parse_clip(path: Path):
    text = path.read_text(encoding="utf-8", errors="replace").splitlines()
    clip = {"name": path.stem, "rot": {}, "pos": {}, "scale": {}, "length": 0.0, "loop": False}
    section, keys, key = None, [], None
    for line in text:
        m = re.match(r"^  m_(Rotation|Position|Scale|Euler|Float)Curves:", line)
        if m:
            section = {"Rotation": "rot", "Position": "pos", "Scale": "scale"}.get(m.group(1))
            keys = []
            continue
        if re.match(r"^  m_\w+", line) and not line.startswith("  m_" + "Curve"):
            if not re.match(r"^  m_(Rotation|Position|Scale|Euler|Float)Curves", line):
                section = None if not line.startswith("  m_") else section
        if section is None:
            mm = re.match(r"^    m_StopTime: ([-+0-9.eE]+)", line)
            if mm:
                clip["length"] = float(mm.group(1))
            mm = re.match(r"^    m_LoopTime: (\d)", line)
            if mm:
                clip["loop"] = mm.group(1) == "1"
            continue
        if re.match(r"^  - curve:", line):
            keys = []
        elif re.match(r"^\s+time: ", line):
            key = {"t": float(line.split(":", 1)[1])}
            keys.append(key)
        elif re.match(r"^\s+value: \{", line) and key is not None:
            key["v"] = parse_vec(line)
        elif re.match(r"^\s+inSlope: \{", line) and key is not None:
            key["in"] = parse_vec(line)
        elif re.match(r"^\s+outSlope: \{", line) and key is not None:
            key["out"] = parse_vec(line)
        elif re.match(r"^    path: ", line):
            clip[section][line.split(":", 1)[1].strip()] = keys
            keys, key = [], None
    return clip


def hermite(keys, t, comp):
    """Unity's curve at t (one component): cubic Hermite between keys, steps where a slope is infinite"""
    if t <= keys[0]["t"]:
        return keys[0]["v"][comp]
    if t >= keys[-1]["t"]:
        return keys[-1]["v"][comp]
    for a, b in zip(keys, keys[1:]):
        if a["t"] <= t <= b["t"]:
            h = b["t"] - a["t"]
            if h <= 1e-9:
                return b["v"][comp]
            m0, m1 = a["out"][comp], b["in"][comp]
            if math.isinf(m0) or math.isinf(m1):
                return a["v"][comp]
            s = (t - a["t"]) / h
            s2, s3 = s * s, s * s * s
            return ((2 * s3 - 3 * s2 + 1) * a["v"][comp] + (s3 - 2 * s2 + s) * h * m0 +
                    (-2 * s3 + 3 * s2) * b["v"][comp] + (s3 - s2) * h * m1)
    return keys[-1]["v"][comp]


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--clips", default="", help="the folder of AssetRipper's clip YAMLs (<name>.anim) - instead of the "
                    "bundles' own")
    ap.add_argument("--clip-names", default="", help="the clips to take, by name, comma-separated (all its Animator's "
                    "controller's if not given)")
    ap.add_argument("--clip-from", default="", help="clips of another animator controller: name=controller,...")
    ap.add_argument("--prefab", default="Revolver Pierce")
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Viewmodels")
    ap.add_argument("--anim-root", default="", help="the node whose Animator the clips are for (its paths start "
                    "there; the first with an Animator if not given) - the Feedbacker's arm: Feedbacker")
    ap.add_argument("--debug-nodes", default="", help="nodes whose place at the first frame is printed (a check)")
    ap.add_argument("--root", default="0,0,0", help="where the prefab hangs in the camera (ULTRAKILL's units), e.g. the "
                    "fist's Punch object: 0,-0.225,0")
    ap.add_argument("--plain", action="store_true", help="its _MainTex as it is, no _IDTex custom colours baked in (the "
                    "Electric railcannon's material has placeholder ones - ULTRAKILL draws it plain without custom colours)")
    a = ap.parse_args(argv)
    try:
        import UnityPy
        from UnityPy.helpers.MeshHelper import MeshHandler
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    env = UnityPy.load(*[str(aa / b) for b in BUNDLES + (() if a.clips else (ANIMATIONS,))])
    prefab = next((o.read() for o in env.objects if o.type.name == "GameObject" and o.read().m_Name == a.prefab), None)
    if prefab is None:
        print(f"no {a.prefab}", file=sys.stderr)
        return 1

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

    # the transforms under the prefab: name, parent, rest TRS; the animator's root (clip paths start there)
    nodes = {}   # path_id -> dict

    def walk(go, parent, path):
        tr = (comps(go, "Transform") or comps(go, "RectTransform"))[0]
        p, r, s = tr.m_LocalPosition, tr.m_LocalRotation, tr.m_LocalScale
        pt = (p.x, p.y, p.z)
        # (a canvas under a plain transform: its place in x, y is its anchored position - its stored one stale)
        rect = tr.object_reader.type.name == "RectTransform"
        if rect and parent is not None and not nodes[parent]["rect"]:
            pt = (tr.m_AnchoredPosition.x, tr.m_AnchoredPosition.y, p.z)
        nodes[tr.object_reader.path_id] = {"name": go.m_Name, "parent": parent, "path": path, "go": go, "rect": rect,
                                          "tr": tr, "t": pt, "q": (r.x, r.y, r.z, r.w), "s": (s.x, s.y, s.z)}
        for ch in tr.m_Children:
            cgo = ch.read().m_GameObject.read()
            walk(cgo, tr.object_reader.path_id, (path + "/" if path else "") + cgo.m_Name)
    walk(prefab, None, "")
    # (the prefab's own place under the camera: its root moved there)
    rx, ry, rz = (float(x) for x in a.root.split(","))
    for nd in nodes.values():
        if nd["parent"] is None:
            nd["t"] = (nd["t"][0] + rx, nd["t"][1] + ry, nd["t"][2] + rz)
    # (its clips' paths start at the Animator's node - or at the node named, Animator or not: the Jackhammer's clips are
    # from its ImpactHammer, its Animator on the prefab's root)
    anim_root = next(pid for pid, n in nodes.items() if (n["name"] == a.anim_root if a.anim_root else comps(n["go"], "Animator")))
    root_path = nodes[anim_root]["path"]

    def rel(pid):
        """a node's path from the animator's root (the clips' paths)"""
        p = nodes[pid]["path"]
        # (the Animator on the prefab's root itself - the Knuckleblaster's Arm Red: every path is its own)
        if root_path == "":
            return p
        return p[len(root_path) + 1:] if p.startswith(root_path + "/") else ("" if p == root_path else None)

    # the bones its code moves over the clips (the Jackhammer's ShotgunHammer.LateUpdate: its hammerPullable slid down by
    # the swing's charge, its meterHand turned by the speed, its rotatingMotor spun) - kept at rest in the clips' frames
    # (its code sets them every frame over whatever they hold), the plugin's to move: [(path_id, kind 0 turn / 1 slide,
    # its axis in its own space - Unity's)]
    drives = []
    for pid, nd in nodes.items():
        for mb in comps(nd["go"], "MonoBehaviour"):
            try:
                if mb.m_Script.read().m_ClassName != "ShotgunHammer":
                    continue
                tt = mb.object_reader.read_typetree()
            except Exception:
                continue
            for field, kind in (("hammerPullable", 1), ("meterHand", 0), ("rotatingMotor", 0)):
                dp = tt.get(field, {}).get("m_PathID", 0)
                if dp not in nodes:
                    continue
                # (the pull and the meter's turn are in its parent's up - Vector3.up of localPosition, Euler's y;
                # the motor's Rotate in its own up)
                up = (0.0, 1.0, 0.0)
                if field != "rotatingMotor":
                    qx, qy, qz, qw = nodes[dp]["q"]
                    up = quat_rotate((-qx, -qy, -qz, qw), up)
                drives.append((dp, kind, up, True))
    # (the nailgun's barrels: its Spin components - each turned about its spinDirection, its own space, at the Nailgun's
    # spinSpeed)
    def class_of(mb):
        try:
            return mb.m_Script.read().m_ClassName
        except Exception:
            return ""
    if any(class_of(mb) == "Nailgun" for nd in nodes.values() for mb in comps(nd["go"], "MonoBehaviour")):
        for pid, nd in nodes.items():
            for mb in comps(nd["go"], "MonoBehaviour"):
                try:
                    if mb.m_Script.read().m_ClassName != "Spin":
                        continue
                    sd = mb.object_reader.read_typetree()["spinDirection"]
                except Exception:
                    continue
                drives.append((pid, 0, (sd["x"], sd["y"], sd["z"]), False))
    # (the railcannon's pips - its RailCannonPip's LateUpdate: under its chargeLevel pushed out to its pushAmount (a
    # hundredth, its localPosition's - its parent's space), at its level back in and turned about its own up at -2400 a
    # second: kind 10 + its level, its push in its own space - the tester, 2026-11-21: "the railgun's parts don't move")
    for pid, nd in nodes.items():
        for mb in comps(nd["go"], "MonoBehaviour"):
            if class_of(mb) != "RailCannonPip":
                continue
            try:
                tt = mb.object_reader.read_typetree()
                pa, lvl = tt["pushAmount"], int(round(tt["chargeLevel"]))
            except Exception:
                continue
            qx, qy, qz, qw = nd["q"]
            v = quat_rotate((-qx, -qy, -qz, qw), (pa["x"] * 0.01, pa["y"] * 0.01, pa["z"] * 0.01))
            sx, sy, sz = (c if abs(c) > 1e-6 else 1.0 for c in nd["s"])
            drives.append((pid, 10 + lvl, (v[0] / sx, v[1] / sy, v[2] / sz), True))
    # (only the hammer's kept at rest - its LateUpdate sets them over the clips, as the pips'; a Spin turns on over its
    # clip's pose - the launcher's blade grows back in its clips)
    driven = {d[0] for d in drives if d[3]}

    # the clips, sampled
    if a.clips:
        clips = [parse_clip(f) for f in sorted(Path(a.clips).glob("*.anim"))]
    else:
        # (its Animator: on the clips' root node, then up its parents, then anywhere in the prefab)
        order, pid = [], anim_root
        while pid is not None:
            order.append(nodes[pid]["go"])
            pid = nodes[pid]["parent"]
        clips = unity_clip.bundle_clips(env, order + [nd["go"] for nd in nodes.values()],
                                        [p for p in map(rel, nodes) if p is not None], a.clip_names, a.clip_from)
    clip_meta, frames_local = [], []    # frames_local: [frame] -> {path_id: (t, q, s)}
    for c in clips:
        first = len(frames_local)
        n = max(1, int(round(c["length"] * FPS)) + 1)
        for f in range(n):
            t = min(f / FPS, c["length"])
            pose = {}
            for pid in nodes:
                rp = rel(pid)
                if rp is None or pid in driven:
                    continue
                nd = nodes[pid]
                tt = tuple(hermite(c["pos"][rp], t, k) for k in "xyz") if rp in c["pos"] else nd["t"]
                qq = qnorm(tuple(hermite(c["rot"][rp], t, k) for k in "xyzw")) if rp in c["rot"] else nd["q"]
                ss = tuple(hermite(c["scale"][rp], t, k) for k in "xyz") if rp in c["scale"] else nd["s"]
                pose[pid] = (tt, qq, ss)
            frames_local.append(pose)
        clip_meta.append((c["name"], first, n, c["length"], c["loop"]))
        print(f"clip {c['name']}: {n} frames, {c['length']:.3f} s{' loop' if c['loop'] else ''}, "
              f"{len(c['rot'])} rotation / {len(c['pos'])} position / {len(c['scale'])} scale curves")
        # (a check: curves whose path is no node here - they move nothing)
        bound = {rel(pid) for pid in nodes} - {None}
        lost = sorted((set(c["rot"]) | set(c["pos"]) | set(c["scale"])) - bound)
        if lost:
            print(f"  {len(lost)} of its paths bound to no node: {', '.join(lost[:6])}{' ...' if len(lost) > 6 else ''}")

    def globals_at(pose):
        """every node's matrix in the gun camera's space (the prefab hangs in Guns, at the camera)"""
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

    # the meshes
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    textures, meshes = [], []

    def save_texture(t2d):
        fname = re.sub(r"[^A-Za-z0-9_]", "_", t2d.m_Name) + ".tga"
        if fname not in textures:
            img = t2d.image.convert("RGBA")
            if max(img.size) > 1024:
                k = 1024 / max(img.size)
                img = img.resize((max(1, int(img.size[0] * k)), max(1, int(img.size[1] * k))))
            img.save(out / fname)
            textures.append(fname)
        return textures.index(fname)

    def tinted_texture(mat, t2d):
        """its ULTRAKILL/Master _IDTex: where its red, green, blue are on, the picture takes _CustomColor1, 2, 3 (the
        Sawed-On's chainsaw: its housing red - the variant's 1, 0.235, 0.235; ours was grey: the audit, 2026-10-20).
        Baked in: x the colour x 1.5, its picture's brightness kept as ULTRAKILL's looks (measured on both screens)"""
        idt = next((e.m_Texture for n, e in mat.m_SavedProperties.m_TexEnvs if n == "_IDTex" and e.m_Texture.m_PathID != 0),
                   None)
        if idt is None:
            return None
        cols = dict(mat.m_SavedProperties.m_Colors)
        cc = [cols.get(f"_CustomColor{k}") for k in (1, 2, 3)]
        fname = re.sub(r"[^A-Za-z0-9_]", "_", t2d.m_Name) + "_tinted.tga"
        if fname not in textures:
            from PIL import Image
            img = t2d.image.convert("RGBA")
            mask = idt.read().image.convert("RGBA").resize(img.size)
            px, mk = img.load(), mask.load()
            for y in range(img.size[1]):
                for x in range(img.size[0]):
                    r, g, b, al = px[x, y]
                    m = mk[x, y]
                    f = [1.0, 1.0, 1.0]
                    for k in range(3):
                        if cc[k] is None or m[k] == 0:
                            continue
                        w = m[k] / 255.0
                        for i, cv in enumerate((cc[k].r, cc[k].g, cc[k].b)):
                            f[i] *= 1.0 + (cv * 1.5 - 1.0) * w
                    px[x, y] = (min(255, int(r * f[0] + 0.5)), min(255, int(g * f[1] + 0.5)), min(255, int(b * f[2] + 0.5)), al)
            img.save(out / fname)
            textures.append(fname)
        return textures.index(fname)

    def gun_materials(go, rend):
        """the renderer's materials - or its GunColorGetter's defaultMaterials, which ULTRAKILL puts on it (the nailguns'
        variants: one model, each its own coloured materials - the owner's blue, green, red)"""
        for c in comps(go, "MonoBehaviour"):
            try:
                if c.m_Script.read().m_ClassName != "GunColorGetter":
                    continue
                tt = c.object_reader.read_typetree()
                refs = [r for r in tt.get("defaultMaterials", []) if r.get("m_PathID", 0)]
                mm = []
                for r in refs:
                    m = next((o.read() for o in env.objects if o.path_id == r["m_PathID"] and o.type.name == "Material"), None)
                    if m is not None:
                        mm.append(m)
                if mm:
                    return mm
            except Exception:
                pass
        return [m.read() for m in rend.m_Materials] if rend.m_Materials else [None]

    def texture_of(mat, slot):
        if mat is None:
            return -1
        for name, env_ in mat.m_SavedProperties.m_TexEnvs:
            if name == slot and env_.m_Texture.m_PathID != 0:
                try:
                    t2d = env_.m_Texture.read()
                    if slot == "_MainTex" and not a.plain:
                        ti = tinted_texture(mat, t2d)
                        if ti is not None:
                            return ti
                    return save_texture(t2d)
                except Exception:
                    return -1
        return -1

    def flat_texture(mat):
        """a material with a colour and no texture (the shotgun's heat sinks): a 4 x 4 of its _Color"""
        col = next((c for n, c in mat.m_SavedProperties.m_Colors if n == "_Color"), None)
        if col is None:
            return -1
        rgb = tuple(int(max(0.0, min(1.0, v)) * 255.0 + 0.5) for v in (col.r, col.g, col.b))
        fname = "flat_%02x%02x%02x.tga" % rgb
        if fname not in textures:
            from PIL import Image
            Image.new("RGBA", (4, 4), rgb + (255,)).save(out / fname)
            textures.append(fname)
        return textures.index(fname)

    def white_texture():
        fname = "flat_ffffff.tga"
        if fname not in textures:
            from PIL import Image
            Image.new("RGBA", (4, 4), (255, 255, 255, 255)).save(out / fname)
            textures.append(fname)
        return textures.index(fname)

    def hammer_meter_emissives():
        """the Jackhammer's ShotgunHammer.meterEmissives - its dial's glows by tier (T_DialGlow1, 2, 3)"""
        for nd_ in nodes.values():
            for mb in comps(nd_["go"], "MonoBehaviour"):
                try:
                    if mb.m_Script.read().m_ClassName != "ShotgunHammer":
                        continue
                    refs = mb.object_reader.read_typetree().get("meterEmissives", [])
                    out_ = []
                    for r in refs:
                        t2 = next((o.read() for o in env.objects if o.path_id == r.get("m_PathID", 0)
                                   and o.type.name == "Texture2D"), None)
                        if t2 is not None:
                            out_.append(t2)
                    return out_
                except Exception:
                    pass
        return []

    def battery_charges():
        """the Piercer's Revolver.batteryCharges - its screen's pictures while it charges (batterycharging1..3): in the file's
        list of textures by their names, no mesh's own (the plugin finds them there)"""
        for nd_ in nodes.values():
            for mb in comps(nd_["go"], "MonoBehaviour"):
                try:
                    if mb.m_Script.read().m_ClassName != "Revolver":
                        continue
                    return [r.read() for r in mb.batteryCharges if r.m_PathID]
                except Exception:
                    pass
        return []

    def material_named(name):
        for o in env.objects:
            if o.type.name == "Material":
                m = o.read()
                if m.m_Name == name:
                    return m
        return None
    def active(pid):
        """the node and all over it (but the prefab's root, off until spawned) active"""
        while pid is not None and nodes[pid]["parent"] is not None:
            if not nodes[pid]["go"].m_IsActive:
                return False
            pid = nodes[pid]["parent"]
        return True
    for pid, nd in nodes.items():
        if not active(pid):
            continue
        for smr in comps(nd["go"], "SkinnedMeshRenderer"):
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
            tris = h.get_triangles()
            # each submesh by its own material (the shotgun's: its body, its screen, its heat sinks - a colour only, no
            # texture); those sharing one texture drawn as one part
            mats = gun_materials(nd["go"], smr)
            parts = {}   # (kind, tex, emis) -> indices
            alts = {}    # (kind, tex, emis) -> its two other glows (the Jackhammer's dial: its meterEmissives 2 and 3)
            for s, sub in enumerate(tris):
                mat = mats[min(s, len(mats) - 1)]
                if mat is not None and mat.m_Name in SKIP_MATERIALS:
                    continue
                # (the shotgun's heat over its sinks: its own kind, white - the plugin tints it as its _TintColor goes)
                kind = 3 if mat is not None and mat.m_Name in HEAT_MATERIALS else 0
                tex = texture_of(mat, "_MainTex")
                if kind == 3:
                    tex = white_texture()
                # (no texture, or Unity's plain White: its colour baked in)
                elif (tex < 0 or textures[tex].lower() == "white.tga") and mat is not None:
                    tex = flat_texture(mat)
                print(f"  submesh {s}: {len(sub)} triangles, material {mat.m_Name if mat else None}, texture {textures[tex] if tex >= 0 else None}")
                key = (kind, tex, texture_of(mat, "_EmissiveTex") if kind == 0 else -1)
                parts.setdefault(key, []).extend(i for tri in sub for i in (tri[0], tri[2], tri[1]))
                # (the Jackhammer's dial - its ShotgunHammer's meter, material 1: its glow by the speed's tier, its
                # meterEmissives; the first its own, the other two here)
                if mat is not None and mat.m_Name == "ImpactHammerDial":
                    em = hammer_meter_emissives()
                    if len(em) >= 3:
                        alts[key] = (save_texture(em[1]), save_texture(em[2]))
            for (kind, tex, emis), idx in parts.items():
                # (each part only its own vertices: the plugin skins every vertex of a part each frame - the shotgun's
                # three parts of one 2185-vertex mesh skinned it three times over; optimization, 2026-10-20)
                used = sorted(set(idx))
                remap = {k: j for j, k in enumerate(used)}
                meshes.append({"name": mesh.m_Name, "kind": kind, "tex": tex, "emis": emis,
                               "alt": alts.get((kind, tex, emis), (-1, -1)),
                               "bones": bones, "binds": binds, "verts": [verts[k] for k in used],
                               "nrms": [nrms[k] for k in used], "uvs": [uvs[k] for k in used],
                               "bidx": [bidx[k] for k in used], "bw": [bw[k] for k in used],
                               "idx": [remap[k] for k in idx]})
                print(f"mesh {mesh.m_Name}: {len(used)} of its {len(verts)} vertices, {len(idx) // 3} triangles, {len(bones)} bones, "
                      f"texture {textures[tex] if tex >= 0 else '-'}")

    # rigid meshes on a bone (a MeshFilter, not skinned): Sawed-On's chainsaw on its gun - kind 5, drawn by the plugin only
    # while its saw's charge is full (its ChainSawAttachPoint active then); one bone, the node itself, its vertices in its
    # own space
    # (the blade's look while the saw's held: its Shotgun's chainsawBladeMotionMaterial - a blurred blade, scrolled by
    # the force / 6 a second: the owner, 2026-10-20 "the saw doesn't spin while I hold it")
    blade_motion = -1
    for pid, nd in nodes.items():
        for mb in comps(nd["go"], "MonoBehaviour"):
            try:
                # (the Jackhammer's ShotgunHammer has its own - its Saw's blade spun too, the owner 2026-10-21)
                if mb.m_Script.read().m_ClassName in ("Shotgun", "ShotgunHammer"):
                    ref = mb.object_reader.read_typetree().get("chainsawBladeMotionMaterial", {})
                    if ref.get("m_PathID", 0):
                        mm = next((o.read() for o in env.objects if o.path_id == ref["m_PathID"]
                                   and o.type.name == "Material"), None)
                        blade_motion = texture_of(mm, "_MainTex")
            except Exception:
                pass
    for pid, nd in nodes.items():
        if nd["go"].m_Name not in RIGID_MESHES or not active(pid):
            continue
        mfs = comps(nd["go"], "MeshFilter")
        rends = comps(nd["go"], "MeshRenderer")
        if not mfs or not rends:
            continue
        mesh = mfs[0].m_Mesh.read()
        h = MeshHandler(mesh)
        h.process()
        verts = h.m_Vertices
        nrms = h.m_Normals or [(0.0, 1.0, 0.0)] * len(verts)
        uvs = h.m_UV0 or [(0.0, 0.0)] * len(verts)
        mats = gun_materials(nd["go"], rends[0])
        ident = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
        for s, sub in enumerate(h.get_triangles()):
            mat = mats[min(s, len(mats) - 1)]
            tex = texture_of(mat, "_MainTex")
            if (tex < 0 or textures[tex].lower() == "white.tga") and mat is not None:
                tex = flat_texture(mat)
            idx = [i for tri in sub for i in (tri[0], tri[2], tri[1])]
            used = sorted(set(idx))
            remap = {k: j for j, k in enumerate(used)}
            alt = (blade_motion, -1) if nd["go"].m_Name == "Chainsaw_Blade" else (-1, -1)
            # (the chainsaw's: kind 5, shown with the saw; the nailgun's barrels: parts, their heat: kind 3)
            kind = 5 if nd["go"].m_Name.startswith("Chainsaw") else 3 if nd["go"].m_Name.endswith(" (1)") else 0
            if kind == 3:
                tex = white_texture() if tex < 0 else tex
            # (the barrels' glow - their variant's colour - as the skinned parts': its material's _EmissiveTex)
            meshes.append({"name": nd["go"].m_Name, "kind": kind, "tex": tex,
                           "emis": texture_of(mat, "_EmissiveTex") if kind == 0 else -1, "alt": alt,
                           "bones": [pid], "binds": [ident], "verts": [verts[k] for k in used],
                           "nrms": [nrms[k] for k in used], "uvs": [uvs[k] for k in used],
                           "bidx": [(0,)] * len(used), "bw": [(1.0,)] * len(used), "idx": [remap[k] for k in idx]})
            print(f"rigid {nd['go'].m_Name} on its bone: {len(used)} vertices, {len(idx) // 3} triangles, kind {kind}, "
                  f"texture {textures[tex] if tex >= 0 else '-'}")

    # Unity's built-in quad (not in the bundles) on a bone: the battery screen, the charge's glow
    QUAD_V = [(-0.5, -0.5, 0.0), (0.5, -0.5, 0.0), (-0.5, 0.5, 0.0), (0.5, 0.5, 0.0)]
    QUAD_UV = [(0.0, 0.0), (1.0, 0.0), (0.0, 1.0), (1.0, 1.0)]
    QUAD_IDX = [(0, 3, 1), (3, 0, 2)]
    for pid, nd in nodes.items():
        # (the alternative Piercer's screen is "Monitor (1)" - ours took only "Monitor": no battery on it, the owner's
        # "doesn't the blue one have a screen? I can't tell when it's charged")
        kind = 1 if nd["go"].m_Name.startswith("Monitor") else {"ChargeEffect": 2}.get(nd["go"].m_Name)
        if kind is None or not comps(nd["go"], "MeshFilter"):
            continue
        rends = comps(nd["go"], "MeshRenderer")
        mat = rends[0].m_Materials[0].read() if rends and rends[0].m_Materials else None
        alt = (-1, -1)
        if kind == 1:
            alt = (texture_of(material_named("BatteryMid"), "_MainTex"), texture_of(material_named("BatteryLow"), "_MainTex"))
            for t2 in battery_charges():
                print(f"  its screen charging: {textures[save_texture(t2)]}")
        ident = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
        meshes.append({"name": nd["go"].m_Name, "kind": kind, "tex": texture_of(mat, "_MainTex"), "emis": -1, "alt": alt,
                       "bones": [pid], "binds": [ident], "verts": QUAD_V, "nrms": [(0.0, 0.0, -1.0)] * 4, "uvs": QUAD_UV,
                       "bidx": [(0,)] * 4, "bw": [(1.0,)] * 4,
                       "idx": [i for t in QUAD_IDX for i in (t[0], t[2], t[1])]})
        print(f"quad {nd['go'].m_Name} on its bone: kind {kind}, texture {textures[meshes[-1]['tex']] if meshes[-1]['tex'] >= 0 else '-'}")

    # the charge meter (the shotgun's: a world-space canvas over its screen, its Slider's fill - 0..60, the core's force):
    # kind 4, a quad of the canvas's size on its node, white - the plugin draws its black ground, its fill and its three
    # marks; its vertices from where the fill starts to where it ends (the slider's direction), bottom then top
    def has_slider(pid):
        for c in comps(nodes[pid]["go"], "MonoBehaviour"):
            try:
                if c.m_Script.read().m_ClassName == "Slider":
                    return c
            except Exception:
                pass
        for cid, cn in nodes.items():
            if cn["parent"] == pid:
                s = has_slider(cid)
                if s is not None:
                    return s
        return None
    for pid, nd in nodes.items():
        if not comps(nd["go"], "Canvas") or not active(pid):
            continue
        sl = has_slider(pid)
        if sl is None:
            continue
        w, hgt = nd["tr"].m_SizeDelta.x / 2.0, nd["tr"].m_SizeDelta.y / 2.0
        # (LeftToRight 0, RightToLeft 1, BottomToTop 2, TopToBottom 3)
        d = getattr(sl, "m_Direction", 0)
        corners = {0: [(-w, -hgt), (-w, hgt), (w, -hgt), (w, hgt)], 1: [(w, -hgt), (w, hgt), (-w, -hgt), (-w, hgt)],
                   2: [(-w, -hgt), (w, -hgt), (-w, hgt), (w, hgt)], 3: [(-w, hgt), (w, hgt), (-w, -hgt), (w, -hgt)]}[d]
        ident = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
        meshes.append({"name": nd["go"].m_Name, "kind": 4, "tex": white_texture(), "emis": -1, "alt": (-1, -1),
                       "bones": [pid], "binds": [ident], "verts": [(x, y, 0.0) for x, y in corners],
                       "nrms": [(0.0, 0.0, -1.0)] * 4, "uvs": [(0.0, 0.0), (0.0, 1.0), (1.0, 0.0), (1.0, 1.0)],
                       "bidx": [(0,)] * 4, "bw": [(1.0,)] * 4, "idx": [0, 1, 2, 2, 1, 3]})
        print(f"meter {nd['go'].m_Name}: {nd['tr'].m_SizeDelta.x:g} x {nd['tr'].m_SizeDelta.y:g} at {nd['t']}, scale {nd['s']}, "
              f"slider {getattr(sl, 'm_MinValue', '?')}..{getattr(sl, 'm_MaxValue', '?')} direction {d}")

    # a gun's own screen (the Marksman's coins, the Sharpshooter's charges: a world-space canvas without a slider on the
    # revolver's bone - its black Panel, its Images): kind 7, a quad an Image, in the canvas's own space (its rect from
    # its anchors, offsets and pivot under its parents'), its sprite tinted by its colour baked in; a Filled one's
    # element number (its name's order among its filled siblings, from 1) and its fill method in "alt" - the plugin fills
    # it by the gun's state (the audit, 2026-10-20: ours showed the Piercer's battery there, or nothing)
    def image_of(pid):
        for c in comps(nodes[pid]["go"], "MonoBehaviour"):
            try:
                if c.m_Script.read().m_ClassName == "Image" and c.m_Enabled:
                    return c
            except Exception:
                pass
        return None

    def rect_in(pid, prect):
        tr = nodes[pid]["tr"]
        out_ = []
        for k, (a0, a1, ap, sd, pv) in enumerate(zip((tr.m_AnchorMin.x, tr.m_AnchorMin.y), (tr.m_AnchorMax.x, tr.m_AnchorMax.y),
                                                     (tr.m_AnchoredPosition.x, tr.m_AnchoredPosition.y),
                                                     (tr.m_SizeDelta.x, tr.m_SizeDelta.y), (tr.m_Pivot.x, tr.m_Pivot.y))):
            lo, hi = prect[k], prect[k + 2]
            r0, r1 = lo + (hi - lo) * a0, lo + (hi - lo) * a1
            size = (r1 - r0) + sd
            piv = r0 + (r1 - r0) * pv + ap
            out_.append((piv - size * pv, piv + size * (1.0 - pv)))
        return (out_[0][0], out_[1][0], out_[0][1], out_[1][1])

    def tinted_sprite(img_c):
        sp = img_c.m_Sprite.read()
        col = img_c.m_Color
        fname = "ui_" + re.sub(r"[^A-Za-z0-9_]", "_", sp.m_Name) + "_%02x%02x%02x.tga" % tuple(
            int(max(0.0, min(1.0, v)) * 255 + 0.5) for v in (col.r, col.g, col.b))
        if fname not in textures:
            from PIL import Image
            im = sp.image.convert("RGBA")
            px = im.load()
            for y in range(im.size[1]):
                for x in range(im.size[0]):
                    r, g, b, al = px[x, y]
                    px[x, y] = (int(r * col.r + 0.5), int(g * col.g + 0.5), int(b * col.b + 0.5), int(al * col.a + 0.5))
            im.save(out / fname)
            textures.append(fname)
        return textures.index(fname)

    # (the order its Revolver fills them in: its coinPanels - a coin, a Sharpshooter's charge each)
    panel_order = {}
    for pid, nd in nodes.items():
        for mb in comps(nd["go"], "MonoBehaviour"):
            try:
                if mb.m_Script.read().m_ClassName == "Revolver":
                    for i, pp in enumerate(mb.object_reader.read_typetree().get("coinPanels", [])):
                        panel_order[pp.get("m_PathID", 0)] = i + 1
            except Exception:
                pass

    def white_sprite(img_c):
        sp = img_c.m_Sprite.read()
        fname = "ui_" + re.sub(r"[^A-Za-z0-9_]", "_", sp.m_Name) + ".tga"
        if fname not in textures:
            sp.image.convert("RGBA").save(out / fname)
            textures.append(fname)
        return textures.index(fname)

    # (the nailguns' screens have sliders and pictures both: the pictures brought over too, the sliders' insides - their
    # backgrounds, fills, handles - left to the plugin, which draws them by the gun's state)
    nail = any(class_of(mb) == "Nailgun" for nd in nodes.values() for mb in comps(nd["go"], "MonoBehaviour"))
    slider_parts = {"Background", "Fill Area", "Handle Slide Area"}
    for pid, nd in nodes.items():
        if not comps(nd["go"], "Canvas") or not active(pid) or (has_slider(pid) is not None and not nail):
            continue
        tr = nd["tr"]
        w, hgt = tr.m_SizeDelta.x, tr.m_SizeDelta.y
        crect = (-w * tr.m_Pivot.x, -hgt * tr.m_Pivot.y, w * (1.0 - tr.m_Pivot.x), hgt * (1.0 - tr.m_Pivot.y))
        ident = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
        order = [0]

        # (a node's local scale and turn about z - the launcher's Image (1), twice as high and a quarter turned - take it
        # and all under it about its pivot: xf takes a point of its parent's rect space to the canvas's)
        def visit(cid, prect, depth, xf=lambda q: q):
            cn = nodes[cid]
            if not cn["go"].m_IsActive:
                return
            if cn["name"] in slider_parts and any(class_of(mb) == "Slider" for mb in comps(nodes[cn["parent"]]["go"], "MonoBehaviour")):
                return
            r = rect_in(cid, prect)
            tr_ = cn["tr"]
            pv = (r[0] + (r[2] - r[0]) * tr_.m_Pivot.x, r[1] + (r[3] - r[1]) * tr_.m_Pivot.y)
            sx, sy = cn["s"][0], cn["s"][1]
            rq = tr_.m_LocalRotation
            th = 2.0 * math.atan2(rq.z, rq.w)
            ct, st = math.cos(th), math.sin(th)
            xf_in = (lambda q, pv=pv, sx=sx, sy=sy, ct=ct, st=st, xf=xf:
                     xf((pv[0] + ct * (q[0] - pv[0]) * sx - st * (q[1] - pv[1]) * sy,
                         pv[1] + st * (q[0] - pv[0]) * sx + ct * (q[1] - pv[1]) * sy)))
            ic = image_of(cid)
            if ic is not None and ic.m_Sprite.m_PathID != 0:
                filled = getattr(ic, "m_Type", 0) == 3
                elem = 0
                if filled:
                    elem = panel_order.get(ic.object_reader.path_id, 0)
                    if elem == 0:
                        sibs = sorted(nodes[s]["name"] for s in nodes if nodes[s]["parent"] == cn["parent"]
                                      and image_of(s) is not None and getattr(image_of(s), "m_Type", 0) == 3)
                        elem = sibs.index(cn["name"]) + 1
                method = (getattr(ic, "m_FillMethod", 0) * 4 + getattr(ic, "m_FillOrigin", 0)) if filled else -1
                order[0] += 1
                # (each nearer the eye by its depth and order - the panel under its marks)
                z = -0.001 * order[0]
                c00, c10 = xf_in((r[0], r[1])), xf_in((r[2], r[1]))
                c01, c11 = xf_in((r[0], r[3])), xf_in((r[2], r[3]))
                x0, y0, x1, y1 = c00[0], c00[1], c11[0], c11[1]
                # (a filled one white - the plugin colours it by its state; the rest their own colour baked in)
                meshes.append({"name": cn["name"], "kind": 7, "tex": white_sprite(ic) if elem > 0 else tinted_sprite(ic),
                               "emis": -1, "alt": (elem, method),
                               "bones": [pid], "binds": [ident],
                               "verts": [(c00[0], c00[1], z), (c10[0], c10[1], z), (c01[0], c01[1], z), (c11[0], c11[1], z)],
                               "nrms": [(0.0, 0.0, -1.0)] * 4, "uvs": [(0.0, 0.0), (1.0, 0.0), (0.0, 1.0), (1.0, 1.0)],
                               "bidx": [(0,)] * 4, "bw": [(1.0,)] * 4,
                               "idx": [i for tri in [(0, 3, 1), (3, 0, 2)] for i in (tri[0], tri[2], tri[1])]})
                print(f"screen image {cn['path']}: {x1 - x0:g} x {y1 - y0:g} at {x0:g},{y0:g}, sprite "
                      f"{ic.m_Sprite.read().m_Name}, element {elem}, fill method {method}")
            for ch in sorted((c for c in nodes if nodes[c]["parent"] == cid), key=lambda c: nodes[c]["name"]):
                visit(ch, r, depth + 1, xf_in)

        for ch in sorted((c for c in nodes if nodes[c]["parent"] == pid), key=lambda c: nodes[c]["name"]):
            visit(ch, crect, 1)

    # the Sharpshooter's twirl sprite (its Revolver.twirlSprite on its twirl bone: a SpriteRenderer, Sprites-Default -
    # blended by its alpha, which the plugin sets by the twirl's charge): kind 6, a quad of the sprite's size on its node
    # (and the Jackhammer's motor swirl - its ShotgunHammer.motorSprite on its MotorSpinner, turned with it: blended by
    # its alpha, which the plugin sets as the speed / 3 - the owner, 2026-10-26: "a turbine with air as it speeds up")
    for pid, nd in nodes.items():
        if nd["go"].m_Name not in ("TwirlSprite", "SpinSprite"):
            continue
        srs = comps(nd["go"], "SpriteRenderer")
        if not srs:
            continue
        try:
            sp = srs[0].m_Sprite.read()
        except Exception:
            continue
        fname = "twirl_" + re.sub(r"[^A-Za-z0-9_]", "_", sp.m_Name) + ".tga"
        sp.image.convert("RGBA").save(out / fname)
        if fname not in textures:
            textures.append(fname)
        hw = sp.m_Rect.width / sp.m_PixelsToUnits / 2.0
        hh = sp.m_Rect.height / sp.m_PixelsToUnits / 2.0
        ident = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
        u0, u1 = (1.0, 0.0) if getattr(srs[0], "m_FlipX", False) else (0.0, 1.0)
        meshes.append({"name": nd["go"].m_Name, "kind": 6, "tex": textures.index(fname), "emis": -1, "alt": (-1, -1),
                       "bones": [pid], "binds": [ident], "verts": [(-hw, -hh, 0.0), (hw, -hh, 0.0), (-hw, hh, 0.0), (hw, hh, 0.0)],
                       "nrms": [(0.0, 0.0, -1.0)] * 4, "uvs": [(u0, 0.0), (u1, 0.0), (u0, 1.0), (u1, 1.0)],
                       "bidx": [(0,)] * 4, "bw": [(1.0,)] * 4,
                       "idx": [i for tri in [(0, 3, 1), (3, 0, 2)] for i in (tri[0], tri[2], tri[1])]})
        print(f"twirl sprite {sp.m_Name}: {hw * 2:g} x {hh * 2:g} u on its bone, kind 6, texture {fname}")

    # the beams' muzzle flashes (prefabs Revolver Beam / Revolver Beam Super: MuzzleFlash/muzzleflash's sprite - the
    # charged one's blue) - drawn by Beams.cpp
    flashes = {"muzzleflash", "muzzleflashblue"}
    for o in env.objects:
        if o.type.name == "Sprite":
            sp = o.read()
            if sp.m_Name in flashes:
                flashes.discard(sp.m_Name)
                sp.image.convert("RGBA").save(out / f"{sp.m_Name}.tga")
                if f"{sp.m_Name}.tga" not in textures:
                    textures.append(f"{sp.m_Name}.tga")
                print(f"sprite {sp.m_Name}.tga")
                if not flashes:
                    break
    # (the nailgun's - its NailgunMuzzleFlash's sprite: drawn by Nailgun.cpp)
    if any(class_of(mb) == "Nailgun" for nd in nodes.values() for mb in comps(nd["go"], "MonoBehaviour")):
        for o in env.objects:
            if o.type.name == "Sprite":
                sp = o.read()
                if sp.m_Name == "muzzleflashnailgun":
                    sp.image.convert("RGBA").save(out / "muzzleflashnailgun.tga")
                    if "muzzleflashnailgun.tga" not in textures:
                        textures.append("muzzleflashnailgun.tga")
                    print(f"sprite muzzleflashnailgun.tga: {sp.m_Rect.width / sp.m_PixelsToUnits:g} x "
                          f"{sp.m_Rect.height / sp.m_PixelsToUnits:g} u")
                    break

    # the Whiplash's wire (Hook Arm: its HookArm.hand - the Wire Start on the hand's bone - and its LineRenderer's
    # WhiplashWire): its texture; every frame the wire's start (PNT1, below) - the plugin starts the line it draws in the
    # world where the arm's hand is on the screen (the owner, 2026-11-21: "the rope comes out of the hand all through the
    # animation, not out of the middle of the screen; it has its own wire texture")
    wire = None
    for pid, nd in nodes.items():
        for mb in comps(nd["go"], "MonoBehaviour"):
            if class_of(mb) != "HookArm":
                continue
            hp = mb.object_reader.read_typetree().get("hand", {}).get("m_PathID", 0)
            lrs = comps(nd["go"], "LineRenderer")
            if hp in nodes and lrs and lrs[0].m_Materials:
                wire = (hp, texture_of(lrs[0].m_Materials[0].read(), "_MainTex"))
                print(f"wire: from {nodes[hp]['path']}, texture "
                      f"{textures[wire[1]] if wire[1] >= 0 else '-'}")

    # the JumpStart's zapper (its Nailgun's zapperAttachTransform - the cable's lineStartTransform while the gun's in hand:
    # ZapperPosition on the nailgun, ZapperAttach on the sawblade launcher): every frame its place (ZAP1, below) - the
    # plugin starts the cable there, moved by the gun's clips as ULTRAKILL's is (the tester, 2026-11-28: "the cable flies
    # out as if from the camera" - ours held still before the eyes as the gun kicked up). Sawed-On's and its Jackhammer's
    # the same way: their saw's chain hangs from its ChainSawAttachPoint (Shotgun's, ShotgunHammer's chainsawAttachPoint)
    zap = None
    starts = {"Nailgun": "zapperAttachTransform", "Shotgun": "chainsawAttachPoint", "ShotgunHammer": "chainsawAttachPoint"}
    for pid, nd in nodes.items():
        for mb in comps(nd["go"], "MonoBehaviour"):
            field = starts.get(class_of(mb))
            if field is None:
                continue
            zp = mb.object_reader.read_typetree().get(field, {}).get("m_PathID", 0)
            if zp in nodes:
                zap = zp
                print(f"its cable or chain: from {nodes[zp]['path']}")

    # every frame's skin matrices, Sam's axes: S (G B) S
    all_globals = [globals_at(p) for p in frames_local]
    if a.debug_nodes:
        # (checking its placement against ULTRAKILL's - tools/ukprobe xform: these nodes at the first frame, Unity's axes)
        for pid, nd in nodes.items():
            if nd["name"] in a.debug_nodes.split(","):
                m = all_globals[next((c[1] for c in clip_meta if c[0] == "Idle"), 0)][pid]
                print(f"node {nd['name']}: at {m[0][3]:.4f} {m[1][3]:.4f} {m[2][3]:.4f}")
    blob = bytearray()
    blob += b"USVM" + struct.pack("<ifiiii", 2, FPS, len(frames_local), len(clip_meta), len(meshes), len(textures))
    for t in textures:
        blob += t.encode("ascii")[:63].ljust(64, b"\0")
    for name, first, n, length, loop in clip_meta:
        blob += name.encode("ascii")[:31].ljust(32, b"\0") + struct.pack("<iifi", first, n, length, 1 if loop else 0)
    for m in meshes:
        blob += struct.pack("<iiiiiiii", m["kind"], m["tex"], m["emis"], m["alt"][0], m["alt"][1], len(m["bones"]),
                            len(m["verts"]), len(m["idx"]))
        for g in all_globals:
            for bi, bpid in enumerate(m["bones"]):
                sk = mat_mul(FLIP, mat_mul(mat_mul(g[bpid], m["binds"][bi]), FLIP))
                blob += struct.pack("<12f", *(sk[r][c] for r in range(3) for c in range(4)))
        for v, nn, uv, bi, w in zip(m["verts"], m["nrms"], m["uvs"], m["bidx"], m["bw"]):
            bi = (list(bi if isinstance(bi, (list, tuple)) else [bi]) + [0, 0, 0, 0])[:4]
            w = (list(w if isinstance(w, (list, tuple)) else [w]) + [0.0, 0.0, 0.0, 0.0])[:4]
            blob += struct.pack("<8f4B4f", v[0], v[1], -v[2], nn[0], nn[1], -nn[2], uv[0], 1.0 - uv[1],
                                *[int(x) & 0xFF for x in bi], *[float(x) for x in w])
        blob += struct.pack(f"<{len(m['idx'])}I", *m["idx"])
    # the cylinder (its RevolverCylinder): which bones turn with it, its axis, its chambers, how fast it turns to one;
    # every frame its node's matrix (Sam's axes) - the plugin spins it about that while charging, and a chamber on a shot
    cyl = None
    for pid, nd in nodes.items():
        for mb in comps(nd["go"], "MonoBehaviour"):
            try:
                if mb.m_Script.read().m_ClassName == "RevolverCylinder":
                    tt = mb.object_reader.read_typetree()
                    cyl = (pid, tt["rotationAxis"], float(tt["speed"]), int(tt["bulletAmount"]))
            except Exception:
                pass
    if cyl is not None:
        cpid, axis, speed, chambers = cyl

        def under(pid):
            while pid is not None:
                if pid == cpid:
                    return True
                pid = nodes[pid]["parent"]
            return False
        blob += b"SPN1" + struct.pack("<3ffi", axis["x"], axis["y"], -axis["z"], speed, chambers)
        for m in meshes:
            blob += bytes(1 if b in nodes and under(b) else 0 for b in m["bones"])
        for g in all_globals:
            sk = mat_mul(FLIP, mat_mul(g[cpid], FLIP))
            blob += struct.pack("<12f", *(sk[r][c] for r in range(3) for c in range(4)))
        print(f"cylinder {nodes[cpid]['name']}: axis {axis}, {chambers} chambers, {speed} deg/s to one")
    # the twirl (the Sharpshooter's - its Revolver.twirlBone, gunVariation 2): which bones spin with it; every frame its
    # bone's matrix (Sam's axes) - the plugin spins it about its own forward axis (Unity's z, flipped) while twirling
    twl = None
    twl_alt = False
    for pid, nd in nodes.items():
        for mb in comps(nd["go"], "MonoBehaviour"):
            try:
                if mb.m_Script.read().m_ClassName == "Revolver":
                    tt = mb.object_reader.read_typetree()
                    tb = tt.get("twirlBone", {}).get("m_PathID", 0)
                    if int(tt.get("gunVariation", -1)) == 2 and tb in nodes:
                        twl = tb
                        twl_alt = bool(tt.get("altVersion", 0))
            except Exception:
                pass
    if twl is not None:
        def under_twirl(pid):
            while pid is not None:
                if pid == twl:
                    return True
                pid = nodes[pid]["parent"]
            return False
        # (its Revolver's: about Vector3.forward - the alternative one's about Vector3.left; z flipped)
        blob += b"TWL1" + (struct.pack("<3f", -1.0, 0.0, 0.0) if twl_alt else struct.pack("<3f", 0.0, 0.0, -1.0))
        for m in meshes:
            blob += bytes(1 if b in nodes and under_twirl(b) else 0 for b in m["bones"])
        for g in all_globals:
            sk = mat_mul(FLIP, mat_mul(g[twl], FLIP))
            blob += struct.pack("<12f", *(sk[r][c] for r in range(3) for c in range(4)))
        print(f"twirl {nodes[twl]['name']}: spins its bones about its {'left' if twl_alt else 'forward'} axis")
    # the bones its code moves (the Jackhammer's): which bones go with each (the nearest one over them, 0 none); each
    # one's kind and axis (its own space, z flipped - a turn's negated too, so Unity's angle turns it as there); every
    # frame its node's matrix (Sam's axes)
    if drives:
        def drive_of(pid):
            while pid is not None:
                for k, d in enumerate(drives):
                    if d[0] == pid:
                        return k + 1
                pid = nodes[pid]["parent"]
            return 0
        blob += b"DRV1" + struct.pack("<i", len(drives))
        for dp, kind, ax, _rest in drives:
            v = (ax[0], ax[1], -ax[2])
            if kind == 0:
                v = (-v[0], -v[1], -v[2])
            blob += struct.pack("<i3f", kind, *v)
        for m in meshes:
            blob += bytes(drive_of(b) if b in nodes else 0 for b in m["bones"])
        for dp, kind, ax, _rest in drives:
            for g in all_globals:
                sk = mat_mul(FLIP, mat_mul(g[dp], FLIP))
                blob += struct.pack("<12f", *(sk[r][c] for r in range(3) for c in range(4)))
            print(f"driven {nodes[dp]['name']}: " + (f"a pip of level {kind - 10}, pushed {ax}" if kind >= 10 else
                  f"{'slides' if kind else 'turns'} along {ax}") + " (its own space)")
    # the wire (Hook Arm's): its texture's number; every frame its start in the gun camera's space (Sam's axes)
    if wire is not None:
        hp, wtex = wire
        blob += b"PNT1" + struct.pack("<i", wtex)
        for g in all_globals:
            blob += struct.pack("<3f", g[hp][0][3], g[hp][1][3], -g[hp][2][3])
    # the zapper's cable's start (the Nailgun's zapperAttachTransform): every frame its place in the gun camera's space
    # (Sam's axes)
    if zap is not None:
        blob += b"ZAP1"
        for g in all_globals:
            blob += struct.pack("<3f", g[zap][0][3], g[zap][1][3], -g[zap][2][3])
    target = out / (re.sub(r"[^A-Za-z0-9_]", "_", a.prefab) + ".usvm")
    target.write_bytes(bytes(blob))
    print(f"{target}: {len(blob)} bytes, {len(frames_local)} frames, {len(clip_meta)} clips, {len(meshes)} meshes, "
          f"{len(textures)} textures")
    return 0


if __name__ == "__main__":
    sys.exit(main())
