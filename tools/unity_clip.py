#!/usr/bin/env python3
"""Unity's animation clips read straight from ULTRAKILL's bundles with UnityPy - the installer's own decoder (D-023: no
AssetRipper). Gives what tools/convert_viewmodel.py's parse_clip gives from AssetRipper's YAML: per path, its rotation,
position and scale keys (the time; each component's value, in and out slopes - Unity's Hermite curves), the clip's
length and loop.
A built game keeps a clip packed (its m_MuscleClip): streamed curves - keys each holding its segment's cubic, value =
((a x + b) x + c) x + d, x the time since the key -, dense ones (samples at a rate, straight lines between) and constant
ones. Its bindings (m_ClipBindingConstant) name the curves in that order - streamed, dense, constant: a path's CRC-32 from
the Animator's node, and on a Transform an attribute (1 position, 2 rotation, 3 scale, 4 euler: 3, 4, 3, 3 curves);
anything else is one curve. Made after AssetStudio's StreamedClip and GenericBinding (MIT).
The keys are put at every time any of a binding's curves has one (and at the clip's start and stop): between two of them
each curve is one cubic, so the Hermite curve through their values and slopes is that cubic exactly; a flat segment
(a = b = c = 0) gives the key after it an infinite in slope - a step, as Unity's.
"""
import math
import struct
import zlib

# a Transform binding's attribute: (what, its components)
TRANSFORM = {1: ("pos", "xyz"), 2: ("rot", "xyzw"), 3: ("scale", "xyz"), 4: ("euler", "xyz")}
TRANSFORM_TYPE = 4
# (the first and last streamed frames are Unity's ends: their times are beyond any clip's)
FAR = 1e30


def path_crc(path: str) -> int:
    return zlib.crc32(path.encode("utf-8")) & 0xFFFFFFFF


def streamed_segments(words):
    """the streamed curves: {curve: [(time, a, b, c, d)]} in time order"""
    buf = struct.pack(f"<{len(words)}I", *(w & 0xFFFFFFFF for w in words))
    segs = {}
    i = 0
    while i + 8 <= len(buf):
        t, n = struct.unpack_from("<fi", buf, i)
        i += 8
        for _ in range(n):
            idx, a, b, c, d = struct.unpack_from("<i4f", buf, i)
            i += 20
            segs.setdefault(idx, []).append((t, a, b, c, d))
    return segs


def all_segments(tt):
    """every curve of the clip as segments [(time, a, b, c, d)]: streamed, then dense, then constant"""
    clip = tt["m_MuscleClip"]["m_Clip"]
    clip = clip.get("data", clip)
    sc, dc, cc = clip["m_StreamedClip"], clip["m_DenseClip"], clip["m_ConstantClip"]
    start = float(tt["m_MuscleClip"]["m_StartTime"])
    curves = []
    streamed = streamed_segments(sc["data"])
    for k in range(int(sc["curveCount"])):
        segs = []
        for (t, a, b, c, d) in streamed.get(k, []):
            if t < -FAR:
                # (before the first real key: its value held)
                segs.append((-math.inf, 0.0, 0.0, 0.0, d))
            elif t <= FAR:
                segs.append((t, a, b, c, d))
        curves.append(segs)
    n, m = int(dc["m_FrameCount"]), int(dc["m_CurveCount"])
    rate, begin, arr = float(dc["m_SampleRate"]), float(dc["m_BeginTime"]), dc["m_SampleArray"]
    for k in range(m):
        segs = []
        for f in range(n):
            v = arr[f * m + k]
            slope = (arr[(f + 1) * m + k] - v) * rate if f + 1 < n else 0.0
            segs.append((begin + f / rate, 0.0, 0.0, slope, v))
        curves.append(segs)
    for v in cc["data"]:
        curves.append([(start, 0.0, 0.0, 0.0, float(v))])
    return curves


def bindings(tt):
    """[(path crc, what - pos/rot/scale/euler, or None for a curve on anything else -, first curve, curves)]"""
    out, k = [], 0
    for b in tt["m_ClipBindingConstant"]["genericBindings"]:
        what, n = None, 1
        if int(b["typeID"]) == TRANSFORM_TYPE and int(b["attribute"]) in TRANSFORM:
            what = TRANSFORM[int(b["attribute"])][0]
            n = len(TRANSFORM[int(b["attribute"])][1])
        out.append((int(b["path"]) & 0xFFFFFFFF, what, k, n))
        k += n
    return out


def _seg_at(segs, t, left=False):
    """the segment holding t (left: the one ending at t - the one before a key at exactly t)"""
    got = None
    for s in segs:
        if s[0] < t or (s[0] == t and not left):
            got = s
        else:
            break
    return got if got is not None else (segs[0] if segs else None)


def _value(s, t):
    x = t - s[0] if s[0] != -math.inf else 0.0
    return ((s[1] * x + s[2]) * x + s[3]) * x + s[4]


def _slope(s, t):
    x = t - s[0] if s[0] != -math.inf else 0.0
    return (3.0 * s[1] * x + 2.0 * s[2]) * x + s[3]


def keys_of(curves, comps, start, stop):
    """the binding's curves (one a component) as vector keys [{t, v, in, out}]"""
    times = {start, stop}
    for segs in curves:
        times.update(s[0] for s in segs if start < s[0] < stop)
    keys = []
    for t in sorted(times):
        key = {"t": t, "v": {}, "in": {}, "out": {}}
        for comp, segs in zip(comps, curves):
            if not segs:
                key["v"][comp] = key["in"][comp] = key["out"][comp] = 0.0
                continue
            right, left = _seg_at(segs, t), _seg_at(segs, t, left=True)
            key["v"][comp] = _value(right, t)
            key["out"][comp] = _slope(right, t)
            flat = left[1] == 0.0 and left[2] == 0.0 and left[3] == 0.0
            key["in"][comp] = math.inf if flat and left is not right else _slope(left, t)
        keys.append(key)
    return keys


def decode(tt, paths):
    """a clip (its typetree) as parse_clip gives it; paths: the nodes' paths from the Animator's (or the clips') root.
    Also 'unbound': its Transform bindings whose path is no node there."""
    mc = tt["m_MuscleClip"]
    start, stop = float(mc["m_StartTime"]), float(mc["m_StopTime"])
    by_crc = {path_crc(p): p for p in paths}
    curves = all_segments(tt)
    clip = {"name": tt["m_Name"], "rot": {}, "pos": {}, "scale": {}, "length": stop, "loop": bool(mc["m_LoopTime"]),
            "unbound": 0}
    for crc, what, k, n in bindings(tt):
        if what not in ("rot", "pos", "scale"):
            # (euler curves and anything not a Transform's: parse_clip keeps none of them either)
            continue
        path = by_crc.get(crc)
        if path is None:
            clip["unbound"] += 1
            # (named by its CRC: it moves nothing, as a YAML curve with a path no node has)
            path = f"#{crc:08x}"
        clip[what][path] = keys_of(curves[k:k + n], TRANSFORM[{"pos": 1, "rot": 2, "scale": 3}[what]][1], start, stop)
    return clip


def score(tt, paths):
    """how many of a clip's Transform bindings land on these paths"""
    crcs = {path_crc(p) for p in paths}
    return sum(1 for crc, what, _, _ in bindings(tt) if what is not None and crc in crcs)


def animator_clips(env, node_gos):
    """the clips (object readers) of the first Animator among these GameObjects: its controller's"""
    for go in node_gos:
        for c in go.m_Components:
            try:
                co = (c.component if hasattr(c, "component") else c).deref()
            except Exception:
                continue
            if co.type.name != "Animator":
                continue
            ctl = co.read().m_Controller
            if not ctl or not ctl.m_PathID:
                continue
            ctrl = ctl.deref()
            if ctrl.type.name == "AnimatorOverrideController":
                ctrl = ctrl.read().m_Controller.deref()
            out = []
            for pp in ctrl.read().m_AnimationClips:
                try:
                    out.append(pp.deref())
                except Exception:
                    pass
            return out
    return []


def controller_clips(env, name):
    """the clips (object readers) of the AnimatorController of this name"""
    for o in env.objects:
        if o.type.name != "AnimatorController":
            continue
        try:
            ctrl = o.read()
        except Exception:
            continue
        if ctrl.m_Name != name:
            continue
        out = []
        for pp in ctrl.m_AnimationClips:
            try:
                out.append(pp.deref())
            except Exception:
                pass
        return out
    raise LookupError(f"no animator controller {name}")


def find_clips(env, paths, names=None, preferred=(), sources=None):
    """the clips to sample: by name, each the one whose bindings land on most of these paths - among the preferred
    (the Animator's controller's) first, then among all the clips loaded; sources: {clip name: the controller it's
    taken from} (two clips of one name on one skeleton - V2's KnockedDown and another). names None: every preferred one.
    In name order, as AssetRipper's files were globbed. Returns [(typetree, path id, score)]."""
    pref = []
    for o in preferred:
        try:
            pref.append((o, o.read_typetree()))
        except Exception:
            pass
    if names is None:
        names = sorted({tt["m_Name"] for _, tt in pref})
    rest = None
    picked = []
    for name in sorted(names):
        cands = [(o, tt) for o, tt in pref if tt["m_Name"] == name]
        if sources and name in sources:
            cands = [(o, o.read_typetree()) for o in controller_clips(env, sources[name])]
            cands = [(o, tt) for o, tt in cands if tt["m_Name"] == name]
        if not cands:
            if rest is None:
                rest = []
                for o in env.objects:
                    if o.type.name == "AnimationClip":
                        try:
                            rest.append((o, o.read_typetree()))
                        except Exception:
                            pass
            cands = [(o, tt) for o, tt in rest if tt["m_Name"] == name]
        if not cands:
            raise LookupError(f"no clip {name}")
        o, tt = max(cands, key=lambda c: score(c[1], paths))
        picked.append((tt, o.path_id, score(tt, paths)))
    return picked


def bundle_clips(env, gos, paths, names="", sources=""):
    """the converters' way in: the clips of the first Animator among gos (in that order) - those named
    (comma-separated) or all its controller's; sources "name=controller,..." - decoded on these paths, in name order"""
    names = [n.strip() for n in names.split(",") if n.strip()] or None
    src = dict(s.strip().split("=", 1) for s in sources.split(",") if "=" in s) or None
    out = []
    for tt, pid, bound in find_clips(env, paths, names, animator_clips(env, gos), src):
        c = decode(tt, paths)
        print(f"clip {c['name']}: from the bundles (path id {pid}): {bound} curves bound, {c['unbound']} not")
        out.append(c)
    return out
