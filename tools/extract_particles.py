#!/usr/bin/env python3
"""ULTRAKILL's effects (Unity particle systems) out of the player's own copy, for UltraSam's particles (D-002: never into
git or a release; run by the plugin, Feel/Particles.cpp).

    <ukvenv>\\Scripts\\python.exe -I tools/extract_particles.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Particles]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy: the prefabs its code spawns for the movement
(NewMovement's dodgeParticle, slideParticle, fallParticle, impactDust), the blood (BloodsplatterManager's head, limb,
body, small, smallest, splatter) and a checkpoint reached (CheckPoint's activateEffect; its banner's texture). For each, every ParticleSystem in it (its children's transforms; the root's scale) with
the modules they use - the main one, shape, emission, colour and size over lifetime, trails - and its renderer's
materials (blend, colour, texture). Writes <Name>.txt per effect and its textures as 32-bit TGAs (rows top-down).

The file, a line each (numbers in ULTRAKILL's units and seconds):
  usfx 1
  system <name>                         - a particle system, its lines follow
  xform px py pz qx qy qz qw sx sy sz    - its transform under the effect's root (the root's: scale only; a child's:
                                         its parents' composed, the root's scale in it)
  main <duration> <loop> <world> <maxParticles>
  curve <what> <state> <scalar> <minScalar> <n> t v ... <n> t v ...   - a MinMaxCurve (lifetime, speed, size, gravity,
                                         rotation, delay, rate, trail_lifetime, trail_width, size_life): max curve, min curve
  grad <what> <state> <maxColor rgba> <minColor rgba> <nc> t r g b ... <na> t a ... <nc> ... <na> ...  - a MinMaxGradient
                                         (color, color_life, trail_color_life, trail_color): max gradient, min gradient
  shape <type> <radius> <angle> <arc> <radiusThickness> <length> px py pz rx ry rz sx sy sz <randomDir> <sphericalDir>
  burst <time> <count> <cycles> <interval> <probability>
  trail <ratio> <minVertexDistance> <world> <dieWithParticles> <sizeAffectsWidth> <inheritParticleColor>
  render <mode> <lengthScale> <velocityScale> <maxParticleSize>
  material <slot 0 particle | 1 trail> <blend> <r g b a> <cutoff> <texture or -> [<r g b a>]   - blend: add, alpha,
                                         premul, mul2, test (alpha test), invisible; the last: the material's own colour
                                         where its shader takes its tint instead (the plugin's us_bUkTrails 0)
  collide                               - its drops die on the world (its ThreadedParticleCollision)
  tinted                                - its particles are the colour of the surface they're off (its EnviroGibModifier:
                                         SceneHelper.SetParticlesColors - the slide's and the wall's grass, wood and dirt)
  gradient <name> ...                   - a named Gradient of the effect (the slide's normal and invincible ones)
  stain <size> r g b a <tiles> <chance> <texture>   - BloodStain.txt: its blood stain (the mesh's size in u, the
                                         material's colour, its atlas of splatters in a row, the chance a drop leaves one)
  root px py pz qx qy qz qw             - the root's own place under what it's spawned on (its code's Instantiate with a
                                         parent keeps it: the slam's fall on the player)
  rootscale sx sy sz                    - the root's scale (what its sprites and meshes are drawn under)
  grow <speed> <maxSize>                - its PhysicalShockwave: the root's x and z scale grow by speed a second; past
                                         maxSize its sprites and meshes fade by speed / 10 a second
  sprite <blend> r g b a <texture> <w> <h> <fade> <fadeSpeed> <scaleSpeed> <n> (px py pz qx qy qz qw sx sy sz) x n
                                       - a SpriteRenderer (a quad w x h u in its xy plane, its colour) and its ScaleNFade
                                         (fade 1: its alpha down by fadeSpeed a second, gone at 0; its scale up by
                                         scaleSpeed); its transforms from its own up to the root's child
  mesh <blend> r g b a <texture> <emission> <lit> <fade> <fadeSpeed> <nv> <nt> <n> (transforms) x n   then nv lines
  light px py pz r g b <range> <intensity> <fade> <fadeSpeed> <life>   - a Point Light: where (the root's axes, u),
                                         its colour, range (u), intensity; its ScaleNFade (fade 1: its range down by
                                         fadeSpeed a second, 2: its intensity; 0 none), the root's RemoveOnTime
  flatgrow <scaleSpeed> <fadeDelay> <fadeSpeed>   - after a sprite or mesh on an Explosion: its own scale up by
                                         scaleSpeed a second (its FixedUpdate's 0.05 x speed a step, 125 a second), its alpha down by
                                         fadeSpeed a second once it's past its maxSize (fadeDelay s on)
  mv x y z u v and nt lines mt a b c    - a MeshRenderer (its material: blend, colour, emission, lit or not) and its
                                         ScaleNFade (fade 1: its _OpacScale down by fadeSpeed a second, gone at 0)
  camfade <near> <far>                  - after a mesh: its material's camera fade (Unity's particle shaders): its alpha
                                         none near u ahead of the eye, whole from far on
"""
import argparse
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
# (a shader this big isn't read - Extractor.shader; the next biggest is 0.2 MB)
BIG_SHADER = 32 << 20
MOVEMENT = {"dodgeParticle": "Dash", "slideParticle": "Slide", "fallParticle": "Fall", "impactDust": "ImpactDust"}
# (and its FootstepSet's slide and wall scrapes: SlideScrape[Dust|Grass|Wood|Snow|Dirt|...], WallScrape[...])
# (and its weapons' hits: LaserHitParticle, SuperLaserHitParticle, SharpLaserHitParticle, PunchDust; its cannonball's
# Explosion Big and break, its rocket launcher's muzzle flash - ExplosionBig, BreakParticleBig, RocketLauncherFire)
# GroundCheck's shockwave: the slam's, the slide key held through its landing (a PhysicalShockwave - a ring that grows)
GROUND = {"shockwave": "SlamWave"}
BLOOD = {"head": "BloodHead", "limb": "BloodLimb", "body": "BloodBody", "small": "BloodSmall", "smallest": "BloodSmallest",
         "splatter": "BloodSplatter"}


def qmul(a, b):
    """quaternions (x, y, z, w): a then b's rotation applied first"""
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def qrot(q, v):
    x, y, z, w = q
    vx, vy, vz = v
    # (v + 2w (q x v) + 2 q x (q x v))
    cx, cy, cz = y * vz - z * vy, z * vx - x * vz, x * vy - y * vx
    ccx, ccy, ccz = y * cz - z * cy, z * cx - x * cz, x * cy - y * cx
    return (vx + 2 * (w * cx + ccx), vy + 2 * (w * cy + ccy), vz + 2 * (w * cz + ccz))


def compose(parent, local):
    """a child's transform in its parent's parent: (pos, rot, scale) - its scale taken along its own axes, as Unity's
    is for the uniform scales these effects use"""
    pp, pq, ps = parent
    lp, lq, ls = local
    sp = (lp[0] * ps[0], lp[1] * ps[1], lp[2] * ps[2])
    r = qrot(pq, sp)
    return ((pp[0] + r[0], pp[1] + r[1], pp[2] + r[2]), qmul(pq, lq), (ps[0] * ls[0], ps[1] * ls[1], ps[2] * ls[2]))


def f(x):
    return f"{x:.5g}"


def curve_pts(c):
    pts = (c or {}).get("m_Curve", [])
    return [str(len(pts))] + [f"{f(p['time'])} {f(p['value'])}" for p in pts]


def minmax_curve(what, v):
    if not isinstance(v, dict):
        return None
    return " ".join(["curve", what, str(v.get("minMaxState", 0)), f(v.get("scalar", 0)), f(v.get("minScalar", 0))]
                    + curve_pts(v.get("maxCurve")) + curve_pts(v.get("minCurve")))


def rgba(c):
    return " ".join(f(c[k]) for k in "rgba")


def gradient_keys(g):
    if not g:
        return ["0", "0"]
    nc, na = g.get("m_NumColorKeys", 0), g.get("m_NumAlphaKeys", 0)
    out = [str(nc)]
    for i in range(nc):
        k = g[f"key{i}"]
        out.append(f"{f(g[f'ctime{i}'] / 65535.0)} {f(k['r'])} {f(k['g'])} {f(k['b'])}")
    out.append(str(na))
    for i in range(na):
        out.append(f"{f(g[f'atime{i}'] / 65535.0)} {f(g[f'key{i}']['a'])}")
    return out


def minmax_gradient(what, v):
    if not isinstance(v, dict):
        return None
    return " ".join(["grad", what, str(v.get("minMaxState", 0)), rgba(v["maxColor"]), rgba(v["minColor"])]
                    + gradient_keys(v.get("maxGradient")) + gradient_keys(v.get("minGradient")))


class Extractor:
    def __init__(self, aa, out):
        import UnityPy
        self.out = out
        self.env = UnityPy.load(str(aa / "gameprefabs_assets_all.bundle"), str(aa / "monoscript_monoscripts.bundle"),
                                str(aa / "assets_assets_assets" / "materials.bundle"),
                                str(aa / "assets_assets_assets" / "shaders.bundle"),
                                str(aa / "assets_assets_assets" / "textures.bundle"),
                                str(aa / "assets_assets_assets" / "models.bundle"),
                                str(aa / "other_assets_all.bundle"),
                                # (Unity's own shaders - its legacy particle ones: their blend is in them, not in the
                                # material's floats, which may be left from another shader)
                                str(aa / "shader_unitybuiltinshaders.bundle"))
        self.byid = {}
        for o in self.env.objects:
            self.byid.setdefault(o.path_id, o)
        self.textures = {}
        self.shaders = {}

    def shader(self, pptr):
        """a shader's (name, its declared properties' names), read once; None, set() if it can't be. A huge one isn't read:
        ULTRAKILL/Master - 464 MB of variants, 4 GB of memory to read, minutes with it read for every material - is no
        particle shader its blend or tint are asked about (those by their names), so as unreadable: the material's own"""
        pid = pptr.m_PathID
        if pid not in self.shaders:
            name, declared = None, set()
            try:
                o = pptr.deref()
                if o.byte_size <= BIG_SHADER:
                    s = o.read().m_ParsedForm
                    name = s.m_Name
                    declared = {p.m_Name for p in s.m_PropInfo.m_Props}
            except Exception:
                pass
            self.shaders[pid] = (name, declared)
        return self.shaders[pid]

    def mono(self, cls, need=None):
        for o in self.env.objects:
            if o.type.name != "MonoBehaviour":
                continue
            try:
                if o.read().m_Script.read().m_ClassName != cls:
                    continue
                t = o.read_typetree()
            except Exception:
                continue
            if need is None or (t.get(need) or {}).get("m_PathID"):
                return t
        return None

    def texture(self, pid):
        o = self.byid.get(pid)
        if o is None:
            return "-"
        tex = o.read()
        name = tex.m_Name.replace(" ", "_")
        if name not in self.textures:
            img = tex.image.convert("RGBA")
            w, h = img.size
            data = img.tobytes()
            px = bytearray(len(data))
            px[0::4], px[1::4], px[2::4], px[3::4] = data[2::4], data[1::4], data[0::4], data[3::4]
            with open(self.out / f"{name}.tga", "wb") as fo:
                fo.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, w & 255, w >> 8, h & 255, h >> 8, 32, 0x28]))
                fo.write(px)
            self.textures[name] = (w, h)
        return name

    def material(self, slot, ref):
        o = self.byid.get(ref.get("m_PathID"))
        if o is None:
            return f"material {slot} invisible 1 1 1 1 0 -"
        m = o.read()
        t = o.read_typetree()
        props = t["m_SavedProperties"]
        cols = {k: v for k, v in props["m_Colors"]}
        flts = {k: v for k, v in props["m_Floats"]}
        texs = {k: v["m_Texture"]["m_PathID"] for k, v in props["m_TexEnvs"]}
        shader, declared = self.shader(m.m_Shader)
        shader = shader or m.m_Name
        src, dst = flts.get("_SrcBlend", 5.0), flts.get("_DstBlend", 10.0)
        if "HideVertices" in shader or m.m_Name == "InvisibleFace":
            blend = "invisible"
        elif "Particles/Additive" in shader or shader == "ULTRAKILL/Additive":
            # (Unity's legacy additive: SrcAlpha One by itself - the material's _SrcBlend/_DstBlend left from before mean
            # nothing to it; the slide's sparks read as "alpha" from them: orange smears, not hot sparks. ULTRAKILL's own
            # Additive the same - its pass: SrcAlpha One, its tint x 2 - its fire's material, FireMaterial)
            blend = "add"
        elif "Particles/Alpha Blended Premultiply" in shader:
            blend = "premul"
        elif "Multiply (Double)" in shader:
            blend = "mul2"
        elif "alphatest" in shader.lower():
            # (its pass: One Zero, depth written - opaque where its alpha's over the cutoff. The modes left in the material from
            # another shader mean nothing to it: the blood drops' trails were read as premultiplied from them)
            blend = "test"
        elif dst == 1.0:
            blend = "add"
        elif src == 1.0 and dst == 10.0:
            blend = "premul"
        else:
            blend = "alpha"
        col = cols.get("_Color") or {"r": 1, "g": 1, "b": 1, "a": 1}
        # (Unity's legacy particle shaders tint by _TintColor x 2, their _Color unused - left 0)
        tint = cols.get("_TintColor")
        was = None
        if tint is not None and all(col[c] == 0 for c in "rgba"):
            col = {c: min(1.0, 2.0 * tint[c]) for c in "rgba"}
        elif tint is not None and "_TintColor" in declared and "_Color" not in declared:
            # (...or left from another shader, not 0: a shader with its tint alone takes that - the trails' shared Additive,
            # _Color 1 and tint 0.25, drawn at 0.5 as ULTRAKILL's, its alpha x 2 too (unclamped: the plugin clamps it times
            # the particle's, Unity's saturate) - the owner's choice, 2026-10-27; the material's own after it, as it was
            # drawn till then: us_bUkTrails 0)
            was = col
            col = {c: 2.0 * tint[c] if c == "a" else min(1.0, 2.0 * tint[c]) for c in "rgba"}
        tex = self.texture(texs["_MainTex"]) if texs.get("_MainTex") else "-"
        line = f"material {slot} {blend} {rgba(col)} {f(flts.get('_Cutoff', 0.5))} {tex}"
        return line + (f" {rgba(was)}" if was is not None else "")

    def system(self, go, lines, xform):
        ps = rend = None
        collide = tinted = False
        for c in go.m_Components:
            try:
                r = c.read()
            except Exception:
                continue
            k = r.object_reader.type.name
            if k == "ParticleSystem":
                ps = r.object_reader.read_typetree()
            elif k == "ParticleSystemRenderer":
                rend = r.object_reader.read_typetree()
            elif k == "MonoBehaviour":
                try:
                    cls = r.m_Script.read().m_ClassName
                except Exception:
                    continue
                collide |= cls == "ThreadedParticleCollision"
                tinted |= cls == "EnviroGibModifier"
        if ps is None:
            return
        im = ps["InitialModule"]
        lines.append(f"system {go.m_Name.replace(' ', '_')}")
        lines.append("xform " + " ".join(f(x) for x in xform))
        lines.append(f"main {f(ps['lengthInSec'])} {int(ps['looping'])} {int(ps['moveWithTransform'] == 1)} {im['maxNumParticles']}")
        for what, v in (("lifetime", im["startLifetime"]), ("speed", im["startSpeed"]), ("size", im["startSize"]),
                        ("gravity", im["gravityModifier"]), ("rotation", im["startRotation"]), ("delay", ps.get("startDelay"))):
            s = minmax_curve(what, v)
            if s:
                lines.append(s)
        lines.append(minmax_gradient("color", im["startColor"]))
        sh = ps.get("ShapeModule", {})
        if sh.get("enabled"):
            p, rr, sc = sh["m_Position"], sh["m_Rotation"], sh["m_Scale"]
            lines.append(f"shape {sh['type']} {f(sh['radius']['value'])} {f(sh['angle'])} {f(sh['arc']['value'])} "
                         f"{f(sh['radiusThickness'])} {f(sh['length'])} {f(p['x'])} {f(p['y'])} {f(p['z'])} {f(rr['x'])} "
                         f"{f(rr['y'])} {f(rr['z'])} {f(sc['x'])} {f(sc['y'])} {f(sc['z'])} "
                         f"{f(sh.get('randomDirectionAmount', 0))} {f(sh.get('sphericalDirectionAmount', 0))}")
        em = ps.get("EmissionModule", {})
        if em.get("enabled"):
            lines.append(minmax_curve("rate", em["rateOverTime"]))
            for b in em.get("m_Bursts", [])[:em.get("m_BurstCount", 0)]:
                lines.append(f"burst {f(b['time'])} {f(b['countCurve']['scalar'])} {b['cycleCount']} {f(b['repeatInterval'])} {f(b['probability'])}")
        if ps.get("ColorModule", {}).get("enabled"):
            lines.append(minmax_gradient("color_life", ps["ColorModule"]["gradient"]))
        if ps.get("SizeModule", {}).get("enabled"):
            lines.append(minmax_curve("size_life", ps["SizeModule"]["curve"]))
        tr = ps.get("TrailModule", {})
        if tr.get("enabled"):
            lines.append(f"trail {f(tr['ratio'])} {f(tr['minVertexDistance'])} {int(tr['worldSpace'])} {int(tr['dieWithParticles'])} "
                         f"{int(tr['sizeAffectsWidth'])} {int(tr['inheritParticleColor'])}")
            lines.append(minmax_curve("trail_lifetime", tr["lifetime"]))
            lines.append(minmax_curve("trail_width", tr["widthOverTrail"]))
            lines.append(minmax_gradient("trail_color_life", tr["colorOverLifetime"]))
            lines.append(minmax_gradient("trail_color", tr["colorOverTrail"]))
        if rend is not None:
            lines.append(f"render {rend['m_RenderMode']} {f(rend['m_LengthScale'])} {f(rend['m_VelocityScale'])} {f(rend['m_MaxParticleSize'])}")
            mats = rend.get("m_Materials", [])
            for slot, ref in enumerate(mats[:2]):
                lines.append(self.material(slot, ref))
        if collide:
            lines.append("collide")
        if tinted:
            lines.append("tinted")

    def comps(self, go):
        out = {}
        for c in go.m_Components:
            try:
                r = c.read()
            except Exception:
                continue
            k = r.object_reader.type.name
            if k == "MonoBehaviour":
                try:
                    k = r.m_Script.read().m_ClassName
                except Exception:
                    continue
            out.setdefault(k, r)
        return out

    def sprite_texture(self, ref):
        o = self.byid.get(ref.get("m_PathID"))
        if o is None:
            return None, 1, 1
        s = o.read()
        name = "sprite_" + s.m_Name.replace(" ", "_")
        if name not in self.textures:
            img = s.image.convert("RGBA")
            w, h = img.size
            data = img.tobytes()
            px = bytearray(len(data))
            px[0::4], px[1::4], px[2::4], px[3::4] = data[2::4], data[1::4], data[0::4], data[3::4]
            with open(self.out / f"{name}.tga", "wb") as fo:
                fo.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, w & 255, w >> 8, h & 255, h >> 8, 32, 0x28]))
                fo.write(px)
            self.textures[name] = (w, h)
        return name, s.m_Rect.width / s.m_PixelsToUnits, s.m_Rect.height / s.m_PixelsToUnits

    def explosion_grow(self, cs, chain):
        """an Explosion on it: its growth (its own scale, a second), when it's past its maxSize, its fade (2 a second)"""
        ex = cs.get("Explosion")
        if ex is None:
            return None
        et = ex.object_reader.read_typetree()
        speed = et.get("speed", 1.0) or 1.0
        col = cs.get("SphereCollider")
        radius = col.object_reader.read_typetree().get("m_Radius", 0.5) if col is not None else 0.5
        local0 = chain[0][7] if chain else 1.0
        lossy0 = getattr(self, "_rootscale", 1.0)
        for c in chain:
            lossy0 *= c[7]
        grow = 0.05 * speed * 125.0   # (its FixedUpdate 125 a second: its TimeManager's Fixed Timestep 0.008)
        per_local = radius * lossy0 / max(local0, 1e-6)
        delay = max((et.get("maxSize", 10.0) / max(per_local, 1e-6) - local0) / grow, 0.0)
        return f"flatgrow {f(grow)} {f(delay)} 2"

    def flat(self, go, lines, chain):
        """its sprites and meshes (with their ScaleNFade) - drawn as they are, not particles"""
        cs = self.comps(go)
        grow = self.explosion_grow(cs, chain)
        snf = cs.get("ScaleNFade")
        snt = snf.object_reader.read_typetree() if snf is not None else {}
        fade, fspeed, sspeed = int(snt.get("fade", 0)), snt.get("fadeSpeed", 0.0), snt.get("scaleSpeed", 0.0) if snt.get("scale") else 0.0
        xs = " ".join(" ".join(f(x) for x in c) for c in chain)
        if "SpriteRenderer" in cs:
            st = cs["SpriteRenderer"].object_reader.read_typetree()
            tex, w, h = self.sprite_texture(st["m_Sprite"])
            mat = self.material(0, st["m_Materials"][0]).split()
            blend = mat[2] if mat[2] != "invisible" else "alpha"
            lines.append(f"sprite {blend} {rgba(st['m_Color'])} {tex or '-'} {f(w)} {f(h)} {fade} {f(fspeed)} {f(sspeed)} {len(chain)} {xs}")
            if grow:
                lines.append(grow)
        if "MeshFilter" in cs and "MeshRenderer" in cs:
            mt = cs["MeshRenderer"].object_reader.read_typetree()
            ref = mt["m_Materials"][0]
            mo = self.byid.get(ref.get("m_PathID"))
            try:
                obj = cs["MeshFilter"].m_Mesh.read().export()
            except Exception:
                print(f"  (its mesh on {go.m_Name} not found)", file=sys.stderr)
                return
            mat = self.material(0, ref).split()
            em, lit = 0.0, 0
            camfade = None
            if mo is not None:
                tt = mo.read_typetree()
                cols = {k: v for k, v in tt["m_SavedProperties"]["m_Colors"]}
                flts = {k: v for k, v in tt["m_SavedProperties"]["m_Floats"]}
                e = cols.get("_EmissionColor")
                em = (e["r"] + e["g"] + e["b"]) / 3.0 if e else 0.0
                sname = self.shader(mo.read().m_Shader)[0] or ""
                lit = int("vertexlit" in sname.lower())
                # (Unity's Standard particle shader added, its emission on - the explosions' shockwave sphere, its
                # ExplosionShockwave: a dark metallic albedo, 0.06, all but unlit, and its emission, 0.16, over all of it.
                # By the albedo alone ours was all but black - unseen: the owner, 2026-11-21, "our rocket's explosion has
                # no sphere", a coin's harmless one neither. The emission added in; its camera fade kept. Only that
                # shader's: the fireball's ULTRAKILL/Master and the slam ring's psx shader have neither, the floats
                # left in their materials from another)
                if sname.startswith("Particles/Standard"):
                    if mat[2] == "add" and flts.get("_EmissionEnabled", 0) == 1 and e:
                        for i, c in enumerate("rgb"):
                            mat[3 + i] = f(min(1.0, float(mat[3 + i]) + e[c]))
                    if flts.get("_CameraFadingEnabled", 0) == 1:
                        camfade = (flts.get("_CameraNearFadeDistance", 1.0), flts.get("_CameraFarFadeDistance", 2.0))
            vs, uvs, tris = [], [], []
            for l in obj.splitlines():
                a = l.split()
                if not a:
                    continue
                if a[0] == "v":
                    vs.append((-float(a[1]), float(a[2]), float(a[3])))   # (its OBJ's x mirrored back)
                elif a[0] == "vt":
                    uvs.append((float(a[1]), float(a[2])))
                elif a[0] == "f":
                    tris.append(tuple(int(x.split("/")[0]) - 1 for x in a[1:4]))
            lines.append(f"mesh {mat[2]} {' '.join(mat[3:7])} {mat[8]} {f(em)} {lit} {fade} {f(fspeed)} {len(vs)} {len(tris)} "
                         f"{len(chain)} {xs}")
            for i, v in enumerate(vs):
                u = uvs[i] if i < len(uvs) else (0.0, 0.0)
                lines.append(f"mv {f(v[0])} {f(v[1])} {f(v[2])} {f(u[0])} {f(u[1])}")
            for a in tris:
                lines.append(f"mt {a[0]} {a[1]} {a[2]}")
            if grow:
                lines.append(grow)
            if camfade:
                lines.append(f"camfade {f(camfade[0])} {f(camfade[1])}")

    def comps_parent(self, go):
        """the components of its parent (an Explosion's light is on a child of it)"""
        for c in go.m_Components:
            try:
                r = c.read()
                if r.object_reader.type.name == "Transform" and r.m_Father is not None:
                    return self.comps(r.m_Father.read().m_GameObject.read())
            except Exception:
                pass
        return {}

    def light(self, go, lines, acc, depth):
        """its Point Light (a Light component), its ScaleNFade's fade; the root's RemoveOnTime its life"""
        cs = self.comps(go)
        if "Light" not in cs or not go.m_IsActive:
            return
        lt = cs["Light"].object_reader.read_typetree()
        if lt.get("m_Type", 2) != 2:   # (point lights only)
            return
        snf = cs.get("ScaleNFade")
        st = snf.object_reader.read_typetree() if snf is not None else {}
        kind, speed = 0, 0.0
        if "Explosion" in cs or "Explosion" in self.comps_parent(go):
            kind, speed = 2, 65.0
        if st.get("fade") and st.get("ft") == 2:
            kind = 2 if st.get("lightUseIntensityInsteadOfRange") else 1
            speed = st.get("fadeSpeed", 0.0)
        life = getattr(self, "_life", 1.0)
        c = lt["m_Color"]
        pos = acc[0]
        lines.append(f"light {f(pos[0])} {f(pos[1])} {f(pos[2])} {f(c['r'])} {f(c['g'])} {f(c['b'])} {f(lt['m_Range'])} "
                     f"{f(lt['m_Intensity'])} {kind} {f(speed)} {f(life)}")

    def walk(self, go, lines, depth, chain=(), acc=None):
        # (an effect of live parts only - effect's live_only: one off and not turned on, left out with all under it)
        live = getattr(self, "_live", None)
        if live is not None and depth > 0 and not go.m_IsActive and go.object_reader.path_id not in live:
            return
        tr = None
        for c in go.m_Components:
            try:
                r = c.read()
            except Exception:
                continue
            if r.object_reader.type.name in ("Transform", "RectTransform"):
                tr = r
        t = tr.object_reader.read_typetree()
        p, q, s = t["m_LocalPosition"], t["m_LocalRotation"], t["m_LocalScale"]
        if depth == 0:
            xform = (0, 0, 0, 0, 0, 0, 1, s["x"], s["y"], s["z"])
            lines.append("root " + " ".join(f(x) for x in (p["x"], p["y"], p["z"], q["x"], q["y"], q["z"], q["w"])))
            lines.append(f"rootscale {f(s['x'])} {f(s['y'])} {f(s['z'])}")
            self._rootscale = s["x"]
            acc = ((0.0, 0.0, 0.0), (0.0, 0.0, 0.0, 1.0), (s["x"], s["y"], s["z"]))
            rot = self.comps(go).get("RemoveOnTime")
            self._life = rot.object_reader.read_typetree().get("time", 1.0) if rot is not None else 1.0
            psw = self.comps(go).get("PhysicalShockwave")
            if psw is not None:
                pt = psw.object_reader.read_typetree()
                lines.append(f"grow {f(pt['speed'])} {f(pt['maxSize'])}")
            chain = ()
        else:
            chain = (tuple((p["x"], p["y"], p["z"], q["x"], q["y"], q["z"], q["w"], s["x"], s["y"], s["z"])),) + tuple(chain)
            # (a system's transform under the root: its parents' composed, the root's scale in it)
            acc = compose(acc, ((p["x"], p["y"], p["z"]), (q["x"], q["y"], q["z"], q["w"]), (s["x"], s["y"], s["z"])))
            xform = acc[0] + acc[1] + acc[2]
        self.system(go, lines, xform)
        self.light(go, lines, acc if depth > 0 else ((0.0, 0.0, 0.0), (0.0, 0.0, 0.0, 1.0), (1.0, 1.0, 1.0)), depth)
        if depth > 0:
            self.flat(go, lines, chain)
        for ch in tr.m_Children:
            try:
                self.walk(ch.read().m_GameObject.read(), lines, depth + 1, chain, acc)
            except Exception as e:
                print(f"  ({go.m_Name}'s child: {e})", file=sys.stderr)

    def stain(self, bsm):
        """its blood stain: BloodsplatterManager's stainMesh (a plane: its size), stainMat (its colour, its atlas)"""
        mesh = self.byid.get((bsm.get("stainMesh") or {}).get("m_PathID"))
        mat = self.byid.get((bsm.get("stainMat") or {}).get("m_PathID"))
        if mat is None:
            print("missing the blood stain", file=sys.stderr)
            return False
        size = 0.32   # its BloodPlane (in a bundle of its own): a quad of +-0.16 u
        try:
            vs = [l.split()[1:4] for l in mesh.read().export().splitlines() if l.startswith("v ")]
            xs = [float(v[0]) for v in vs]
            size = max(xs) - min(xs)
        except Exception:
            pass
        t = mat.read_typetree()
        props = t["m_SavedProperties"]
        col = {k: v for k, v in props["m_Colors"]}.get("_Color", {"r": 1, "g": 0, "b": 0, "a": 1})
        texs = {k: v["m_Texture"]["m_PathID"] for k, v in props["m_TexEnvs"]}
        name = self.texture(texs.get("_SplatterAtlas") or texs.get("_MainTex"))
        w, h = self.textures.get(name, (1, 1))
        (self.out / "BloodStain.txt").write_text(f"usfx 1\nstain {f(size)} {rgba(col)} {max(1, w // max(h, 1))} 0.5 {name}\n",
                                                 encoding="ascii")
        print(f"BloodStain.txt  {f(size)} u, {name} {w}x{h}")
        return True

    def sprite_sheet(self, pid):
        """the texture a prefab's first SpriteRenderer's sprite is cut from, whole (a flipbook's frames)"""
        o = self.byid.get(pid)
        todo = [o.read()] if o is not None else []
        while todo:
            go = todo.pop()
            for c in go.m_Components:
                try:
                    r = c.read()
                except Exception:
                    continue
                k = r.object_reader.type.name
                if k == "SpriteRenderer":
                    so = self.byid.get(r.object_reader.read_typetree()["m_Sprite"]["m_PathID"])
                    if so is not None:
                        name = self.texture(so.read().m_RD.texture.path_id)
                        print(f"{name}.tga  (a sprite sheet)")
                        return name != "-"
                elif k == "Transform":
                    todo.extend(ch.read().m_GameObject.read() for ch in r.m_Children)
        print("missing a sprite sheet", file=sys.stderr)
        return False

    def checkpoint(self):
        """A checkpoint's (CheckPoint, the first room's): its activateEffect - an Addressables reference, the bundle's
        container holds the prefab by its GUID - as CheckpointActivate, spawned at the player as one's reached; and its
        graphic's texture (the quad's material's _MainTex, checkpoint: the banner across its way) - the plugin draws the
        banner itself by its numbers (Game/Checkpoints.cpp)."""
        for o in self.env.objects:
            if o.type.name != "MonoBehaviour":
                continue
            try:
                if o.read().m_Script.read().m_ClassName != "CheckPoint":
                    continue
                t = o.read_typetree()
            except Exception:
                continue
            guid = (t.get("activateEffect") or {}).get("m_AssetGUID")
            go = self.byid.get((t.get("graphic") or {}).get("m_PathID"))
            try:
                pref = self.env.container[guid] if guid else None
            except KeyError:
                pref = None
            if go is None or pref is None:
                continue
            ok = self.effect("CheckpointActivate", {"m_FileID": 0, "m_PathID": pref.m_PathID})
            rend = self.comps(go.read()).get("MeshRenderer")
            mats = rend.object_reader.read_typetree().get("m_Materials", []) if rend is not None else []
            mo = self.byid.get(mats[0].get("m_PathID")) if mats else None
            texs = {k: v["m_Texture"]["m_PathID"] for k, v in mo.read_typetree()["m_SavedProperties"]["m_TexEnvs"]} \
                if mo is not None else {}
            if not texs.get("_MainTex"):
                print("missing the checkpoint's banner", file=sys.stderr)
                return False
            print(f"checkpoint banner: {self.texture(texs['_MainTex'])}.tga")
            return ok
        print("missing CheckPoint", file=sys.stderr)
        return False

    def effect(self, name, ref, extra=(), live_only=False):
        """live_only: only its parts the game has on - those active, and those its ExplosionController's toActivate
        turns on at its start (the player's simple explosions off); the others left out with all under them (Explosion
        Rocket Harmless: its Sphere_8, the fireball and its light, never on). Not for the effects before it: they keep
        their inactive parts (the usual Explosion's Shockwave (1) too - never on in ULTRAKILL)."""
        o = self.byid.get(ref["m_PathID"]) if ref else None
        if o is None:
            print(f"missing {name}", file=sys.stderr)
            return False
        self._live = None
        if live_only:
            self._live = set()
            for c in o.read().m_Components:
                try:
                    r = c.read()
                    if r.object_reader.type.name == "MonoBehaviour" and r.m_Script.read().m_ClassName == "ExplosionController":
                        self._live = {p.get("m_PathID") for p in r.object_reader.read_typetree().get("toActivate") or []}
                except Exception:
                    pass
        lines = ["usfx 1"]
        self.walk(o.read(), lines, 0)
        self._live = None
        lines.extend(extra)
        (self.out / f"{name}.txt").write_text("\n".join(l for l in lines if l) + "\n", encoding="ascii")
        print(f"{name}.txt  {sum(1 for l in lines if l.startswith('system'))} systems, "
              f"{sum(1 for l in lines if l.startswith(('sprite', 'mesh ')))} sprites and meshes")
        return True


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Particles")
    a = ap.parse_args()
    try:
        import UnityPy  # noqa: F401
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    x = Extractor(aa, out)
    nm = x.mono("NewMovement")
    bsm = x.mono("BloodsplatterManager")
    gc = x.mono("GroundCheck", "shockwave")
    ok = True
    for field, name in MOVEMENT.items():
        extra = []
        if field == "slideParticle":
            # (its invincibleSlideGradient is a MinMaxGradient - its gradient as its mode says; normalSlideGradient isn't
            # in its data: its code takes the trail's own colour over lifetime at Awake - none written, the plugin's own)
            for g in ("normalSlideGradient", "invincibleSlideGradient"):
                v = nm.get(g)
                if v and "m_Mode" in v:
                    v = v.get("m_GradientMax") if v["m_Mode"] in (1, 3, 4) else None
                if v:
                    extra.append(" ".join(["gradient", g] + gradient_keys(v)))
        ok &= x.effect(name, nm.get(field), extra)
    # (its FootstepSet's slide and wall scrape particles by surface: each prefab once, by its own name)
    fs = x.mono("FootstepSet")
    for field in ("slideParticles", "wallScrapeParticles"):
        seen = set()
        for e in (fs or {}).get(field, []):
            ref = e.get("<particle>k__BackingField") or {}
            o = x.byid.get(ref.get("m_PathID"))
            if o is None:
                continue
            name = o.read().m_Name.replace(" ", "_")
            if name not in seen:
                seen.add(name)
                ok &= x.effect(name, ref)
    # (its weapons' hits: each Revolver's beams' RevolverBeam.hitParticle - LaserHitParticle, the charged ones'; the
    # Punch's dustParticle on a wall - PunchDust)
    done = set()
    for o in x.env.objects:
        if o.type.name != "MonoBehaviour":
            continue
        try:
            cls = o.read().m_Script.read().m_ClassName
        except Exception:
            continue
        # (a rocket's into anything not an enemy: its Grenade's harmlessExplosion, Explosion Rocket Harmless - its live
        # parts alone: its fireball and light never on)
        if cls == "RocketLauncher" and "ExplosionHarmless" not in done:
            go_ = x.byid.get((o.read_typetree().get("rocket") or {}).get("m_PathID"))
            for c in (go_.read().m_Components if go_ is not None and go_.type.name == "GameObject" else []):
                try:
                    r = c.read()
                    if r.object_reader.type.name == "MonoBehaviour" and r.m_Script.read().m_ClassName == "Grenade":
                        ref = r.object_reader.read_typetree().get("harmlessExplosion") or {}
                        if x.byid.get(ref.get("m_PathID")) is not None:
                            done.add("ExplosionHarmless")
                            ok &= x.effect("ExplosionHarmless", ref, live_only=True)
                except Exception:
                    pass
        if cls == "Revolver":
            t = o.read_typetree()
            for f in ("revolverBeam", "revolverBeamSuper"):
                bo = x.byid.get((t.get(f) or {}).get("m_PathID"))
                if bo is None:
                    continue
                for c in bo.read().m_Components:
                    try:
                        r = c.read()
                        if r.object_reader.type.name != "MonoBehaviour" or r.m_Script.read().m_ClassName != "RevolverBeam":
                            continue
                        ref = r.object_reader.read_typetree().get("hitParticle") or {}
                        ho = x.byid.get(ref.get("m_PathID"))
                        if ho is not None and ho.read().m_Name not in done:
                            done.add(ho.read().m_Name)
                            ok &= x.effect(ho.read().m_Name.replace(" ", "_"), ref)
                    except Exception:
                        pass
        elif cls == "Railcannon" and "ExplosionMalice" not in done:
            # (the Malicious railcannon's beam - Railcannon Beam Malicious: its hitParticle, Explosion Malicious Railcannon)
            t = o.read_typetree()
            if t.get("variation") == 2:
                bo = x.byid.get((t.get("beam") or {}).get("m_PathID"))
                for c in (bo.read().m_Components if bo is not None else []):
                    try:
                        r = c.read()
                        if r.object_reader.type.name == "MonoBehaviour" and r.m_Script.read().m_ClassName == "RevolverBeam":
                            ref = r.object_reader.read_typetree().get("hitParticle") or {}
                            if x.byid.get(ref.get("m_PathID")) is not None:
                                done.add("ExplosionMalice")
                                ok &= x.effect("ExplosionMalice", ref)
                    except Exception:
                        pass
        elif cls == "TimeBomb" and "BreakParticleMetal" not in done:
            # (the nailgun's magnet, its Harpoon: its TimeBomb's explosion at 12 s - BreakParticleMetal, broken metal)
            ref = o.read_typetree().get("explosion") or {}
            eo = x.byid.get(ref.get("m_PathID"))
            if eo is not None and eo.read().m_Name == "BreakParticleMetal":
                done.add("BreakParticleMetal")
                ok &= x.effect("BreakParticleMetal", ref)
        elif cls == "Zapper" and "SparksNail" not in done:
            # (the JumpStart's zapper: its zap on each limb - SparksNail; broken - BreakParticleMetalSaw, metal and sparks)
            t = o.read_typetree()
            for f, name in (("zapParticle", "SparksNail"), ("breakParticle", "BreakParticleMetalSaw")):
                ref = t.get(f) or {}
                if x.byid.get(ref.get("m_PathID")) is not None:
                    done.add(name)
                    ok &= x.effect(name, ref)
        elif cls == "Cannonball" and "ExplosionBig" not in done:
            # (its cannonball: the physics one - the cannon's; its explosion, its break)
            t = o.read_typetree()
            if t.get("physicsCannonball"):
                for f, name in (("interruptionExplosion", "ExplosionBig"), ("breakEffect", "BreakParticleBig")):
                    ref = t.get(f) or {}
                    if x.byid.get(ref.get("m_PathID")) is not None:
                        done.add(name)
                        ok &= x.effect(name, ref)
        elif cls == "ShotgunHammer" and "HammerHitLight" not in done:
            # (the Jackhammer's impact: its hitImpactParticle by tier - HammerHitLight, HammerHitMedium, HammerHitHeavy -
            # at the hit, turned as the camera is)
            for ref in o.read_typetree().get("hitImpactParticle") or []:
                ho = x.byid.get((ref or {}).get("m_PathID"))
                if ho is not None and ho.read().m_Name not in done:
                    done.add(ho.read().m_Name)
                    ok &= x.effect(ho.read().m_Name.replace(" ", "_"), ref)
        elif cls == "Shotgun" and "BulletSpark" not in done:
            # (its shotgun, Core Eject's: its pellet's hit - its Projectile's explosionEffect, BulletSpark; its muzzle
            # flash - ShotgunMuzzleFlash)
            t = o.read_typetree()
            if t.get("variation") == 0:
                bo = x.byid.get((t.get("bullet") or {}).get("m_PathID"))
                for c in (bo.read().m_Components if bo is not None else []):
                    try:
                        r = c.read()
                        if r.object_reader.type.name == "MonoBehaviour" and r.m_Script.read().m_ClassName == "Projectile":
                            ref = r.object_reader.read_typetree().get("explosionEffect") or {}
                            if x.byid.get(ref.get("m_PathID")) is not None:
                                done.add("BulletSpark")
                                ok &= x.effect("BulletSpark", ref)
                    except Exception:
                        pass
                ref = t.get("muzzleFlash") or {}
                if x.byid.get(ref.get("m_PathID")) is not None:
                    done.add("ShotgunMuzzleFlash")
                    ok &= x.effect("ShotgunMuzzleFlash", ref)
                # (its heat sinks' steam as their heat's let go - its heatReleaseParticles, played at its clip's
                # ReleaseHeat: ShotgunHeat0, 1, ... each its own system's object)
                # (its core - the Grenade: its explosion is the plain Explosion; shot, its superExplosion)
                go_ = x.byid.get((t.get("grenade") or {}).get("m_PathID"))
                for c in (go_.read().m_Components if go_ is not None else []):
                    try:
                        r = c.read()
                        if r.object_reader.type.name == "MonoBehaviour" and r.m_Script.read().m_ClassName == "Grenade":
                            ref = r.object_reader.read_typetree().get("superExplosion") or {}
                            if x.byid.get(ref.get("m_PathID")) is not None:
                                done.add("ExplosionSuper")
                                ok &= x.effect("ExplosionSuper", ref)
                    except Exception:
                        pass
                seen_go = []
                for pref in t.get("heatReleaseParticles") or []:
                    po = x.byid.get(pref.get("m_PathID"))
                    if po is None:
                        continue
                    gid = po.read().m_GameObject.path_id
                    if gid in seen_go:
                        continue
                    seen_go.append(gid)
                    ok &= x.effect(f"ShotgunHeat{len(seen_go) - 1}", {"m_FileID": 0, "m_PathID": gid})
        elif cls == "RocketLauncher" and o.read_typetree().get("variation") == 2 and "NapalmMuzzleFlash" not in done:
            # (the Firestarter's spray at its muzzle while it sprays - its napalmMuzzleFlashTransform is its spinning
            # star sprite; that one's parent, Napalm Muzzle Flash, holds it and its drops' particles)
            po = x.byid.get((o.read_typetree().get("napalmMuzzleFlashTransform") or {}).get("m_PathID"))
            if po is not None and po.read().m_Father.path_id != 0:
                done.add("NapalmMuzzleFlash")
                parent = po.read().m_Father.read()
                ok &= x.effect("NapalmMuzzleFlash", {"m_FileID": 0, "m_PathID": parent.m_GameObject.path_id})
                # (its drops alone - the star the plugin draws itself, spinning (its Spin, 720 a second) and shrinking
                # as RocketLauncher shrinks it once the spray stops)
                for ch in parent.m_Children:
                    cgo = ch.read().m_GameObject.read()
                    if "ParticleSystem" in x.comps(cgo):
                        ok &= x.effect("NapalmMuzzleDrops", {"m_FileID": 0, "m_PathID": ch.read().m_GameObject.path_id})
        elif cls == "RocketLauncher" and "RocketLauncherFire" not in done:
            t = o.read_typetree()
            ref = t.get("muzzleFlash") or {}
            if t.get("variation") == 1 and x.byid.get(ref.get("m_PathID")) is not None:
                done.add("RocketLauncherFire")
                ok &= x.effect("RocketLauncherFire", ref)
        elif cls == "FireObjectPool" and "Fire" not in done:
            # (fire: an enemy or a gasoline stain burning - its firePrefab, the simple one on stains: Fire, FireSimple;
            # and the texture its fire's sprite is cut from, whole - fire1_64: its Animator's 60 frames, 64 px each, 10 a
            # row from the top left; the plugin flips through them itself, Weapons/Gasoline.cpp)
            t = o.read_typetree()
            for f, name in (("firePrefab", "Fire"), ("simpleFirePrefab", "FireSimple")):
                ref = t.get(f) or {}
                if x.byid.get(ref.get("m_PathID")) is not None:
                    done.add(name)
                    ok &= x.effect(name, ref)
            ok &= x.sprite_sheet((t.get("simpleFirePrefab") or {}).get("m_PathID"))
        elif cls == "Punch":
            t = o.read_typetree()
            # (the Knuckleblaster's blast wave - Arm Red's blastWave, Explosion Wave Knuckleblaster)
            ref = t.get("blastWave") or {}
            bo = x.byid.get(ref.get("m_PathID"))
            if bo is not None and "ExplosionWave" not in done and "Knuckleblaster" in bo.read().m_Name:
                done.add("ExplosionWave")
                ok &= x.effect("ExplosionWave", ref)
            if "PunchDust" in done:
                continue
            ref = t.get("dustParticle")
            if ref and x.byid.get(ref.get("m_PathID")) is not None:
                done.add("PunchDust")
                ok &= x.effect("PunchDust", ref)
            # (its parried projectile's hit - a boosted pellet's: the plain Explosion, the shotgun's core's too)
            ref = t.get("parriedProjectileHitObject")
            if ref and x.byid.get(ref.get("m_PathID")) is not None and "Explosion" not in done:
                done.add("Explosion")
                ok &= x.effect("Explosion", ref)
    # (the rocket's flame - the Rocket prefab's muzzleflash, a SpriteRenderer: its picture alone, the plugin draws it
    # (Weapons/Rockets.cpp); the frozen rocket's ring and its levelled up stars come with the hammer's hits' and the
    # napalm's: RageEffectWhite, muzzleflashwhite)
    for o in x.env.objects:
        if o.type.name == "Sprite" and o.read().m_Name == "muzzleflashshotgun 1":
            x.sprite_texture({"m_PathID": o.path_id})
            break
    else:
        print("the rocket's flame: no sprite muzzleflashshotgun 1", file=sys.stderr)
        ok = False
    for field, name in GROUND.items():
        ok &= x.effect(name, (gc or {}).get(field))
    for field, name in BLOOD.items():
        ok &= x.effect(name, (bsm or {}).get(field))
    ok &= x.stain(bsm)
    ok &= x.checkpoint()
    print(f"textures: {', '.join(f'{k} {w}x{h}' for k, (w, h) in x.textures.items())}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
