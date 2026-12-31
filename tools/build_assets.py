#!/usr/bin/env python3
"""Every file UltraSam makes out of the player's own ULTRAKILL, in one go (D-002: from his copy, never into git or a
release): the installer's asset step (PLAN M7.2), and ours to make assets_build/ again from nothing.

    <ukvenv>\\Scripts\\python.exe -I tools/build_assets.py [--game "<ULTRAKILL folder>"] [--out assets_build]
        [--work <its in-between files>] [--jobs N] [--only step,...] [--ffmpeg <folder>] [--list]

The steps are our converters (tools/convert_*.py, extract_*.py, draw_*.py) with their arguments, each in a process of
its own (this script again with --step <name> - the installer's exe, frozen), several at once (--jobs), each after the
ones it needs. A step writes into its own folder (<work>/stage/<step>: steps share file names - the viewmodels' arm
textures), moved into --out when it's done; one failing stops the rest. Its log: <work>/logs/<step>.txt.
Out: Mods/UltraSam/... and Sounds/UltraSam/... under --out, as tools/deploy.ps1 and the installer copy them.
Then every file of EXPECTED (tools/assets_expected.txt: what a whole build made from the ULTRAKILL we checked) is
looked for - one missing fails the build.
"""
import argparse
import importlib
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
HERE = Path(__file__).resolve().parent
EXPECTED = HERE / "assets_expected.txt"
MODS, SOUNDS = "Mods/UltraSam", "Sounds/UltraSam"

# the viewmodels: (prefab, its clips by name - or all its Animator's -, more arguments)
REVOLVER = "Idle,PickUp,Shoot,Shoot2,Shoot3,Twirl"
ALT_REVOLVER = "Idle,PickUp,PickUpWithReload,Shoot,Shoot2,Shoot3,ShootTwirl,Twirl"
SHOTGUN = "Equip,FireNoReload,FireWithPump,FireWithReload,FireWithThrowReload,Idle,Idle2,IdleSawing,Pump2"
VIEWMODELS = [
    ("Revolver Pierce", REVOLVER, []), ("Revolver Ricochet", REVOLVER, []), ("Revolver Twirl", REVOLVER, []),
    ("Alternative Revolver Pierce", ALT_REVOLVER, []), ("Alternative Revolver Ricochet", ALT_REVOLVER, []),
    ("Alternative Revolver Twirl", ALT_REVOLVER, []),
    ("Arm Blue", "CoinFlip,Hook,Idle,Jab,Jab2,ShopIdle,ShopTap", ["--anim-root", "Feedbacker", "--root", "0,-0.225,0"]),
    ("Arm Red", "CoinFlip,Equip,Hold,Hook,Idle,Punch,PunchBlast", ["--root", "0,-0.225,0"]),
    ("Hook Arm", "", ["--anim-root", "GreenArmFinal"]),
    ("Shotgun Grenade", "Equip,FireWithReload,FireWithThrowReload,Idle", []),
    ("Shotgun Pump", SHOTGUN, []), ("Shotgun Saw", SHOTGUN, []),
    ("Nailgun Magnet", "", ["--anim-root", "Nailgun New New"]),
    ("Nailgun Overheat", "", ["--anim-root", "Nailgun New New"]),
    ("Nailgun Zapper", "", ["--anim-root", "Nailgun New New"]),
    ("Sawblade Launcher Magnet", "", []), ("Sawblade Launcher Overheat", "", []), ("Sawblade Launcher Zapper", "", []),
    ("Hammer Grenade", "", ["--anim-root", "ImpactHammer"]), ("Hammer Pump", "", ["--anim-root", "ImpactHammer"]),
    ("Hammer Saw", "", ["--anim-root", "ImpactHammer"]),
    ("Railcannon Electric", "", ["--plain"]), ("Railcannon Harpoon", "", []), ("Railcannon Malicious", "", []),
]

# name: (script, its arguments, the steps it needs). In the arguments: {game}; {out} its own folder (as --out's root:
# Mods/UltraSam/... under it); {work} the in-between files'; {built} --out itself (a step needing another's files)
STEPS = {
    "sounds_take": ("extract_ultrakill_audio", ["--game", "{game}", "--out", "{work}/Audio"], ()),
    "sounds": ("convert_audio", ["{work}/Audio", "{out}/" + SOUNDS, "--stereo"], ("sounds_take",)),
    "music": ("extract_ultrakill_music", ["--game", "{game}", "--wav", "{work}/Music", "--out", "{out}/" + SOUNDS + "/Music"],
              ()),
    "hud": ("extract_hud", ["--game", "{game}", "--out", "{out}/" + MODS + "/Hud"], ()),
    "ranks": ("draw_ranks", ["--hud", "{built}/" + MODS + "/Hud"], ("hud",)),
    "cannon_icon": ("draw_cannon_icon", ["--out", "{out}/" + MODS + "/Hud"], ()),
    "slot4_icons": ("draw_slot4_icons", ["--out", "{out}/" + MODS + "/Hud"], ()),
    "menu": ("extract_menu", ["--game", "{game}", "--out", "{work}/Textures/Menu", "--texts",
                              "{out}/" + MODS + "/Menu/MenuTexts.txt"], ()),
    "death": ("extract_ultrakill_ui", ["--game", "{game}", "--out", "{work}", "--build", "{out}/" + MODS + "/Text"], ()),
    "textures": ("convert_textures", ["{work}/Textures", "{out}/" + MODS + "/Textures"], ("menu", "death")),
    "beams": ("extract_beams", ["--game", "{game}", "--out", "{out}/" + MODS + "/Beams"], ()),
    "particles": ("extract_particles", ["--game", "{game}", "--out", "{out}/" + MODS + "/Particles"], ()),
    "coin": ("convert_coin", ["--game", "{game}", "--out", "{out}/" + MODS + "/Models"], ()),
    "chunks": ("convert_chunks", ["--game", "{game}", "--out", "{out}/" + MODS + "/Models"], ()),
    "pickups": ("convert_pickups", ["--game", "{game}", "--out", "{out}/" + MODS + "/Models"], ()),
    "projectiles": ("convert_projectile", ["--game", "{game}", "--out", "{out}/" + MODS + "/Models"], ()),
    "zapper": ("convert_zapper", ["--game", "{game}", "--out", "{out}/" + MODS + "/Models"], ()),
    "shop": ("convert_shop", ["--game", "{game}", "--out", "{out}/" + MODS + "/Models/Shop"], ()),
    "firstroom": ("convert_firstroom", ["--game", "{game}", "--out", "{out}/" + MODS + "/Models/FirstRoom"], ()),
    "v1body": ("convert_v1body", ["--game", "{game}", "--out", "{out}/" + MODS + "/Models"], ()),
}
for _prefab, _clips, _more in VIEWMODELS:
    STEPS["vm_" + _prefab.replace(" ", "_")] = (
        "convert_viewmodel", ["--game", "{game}", "--prefab", _prefab, "--out", "{out}/" + MODS + "/Viewmodels"] +
        (["--clip-names", _clips] if _clips else []) + _more, ())
# (the heavy ones first: the longest wait starts soonest)
HEAVY = ("music", "sounds_take", "particles", "firstroom", "v1body", "hud")
# a step's memory at its peak, MB - with the biggest bundles unpacked (tools/ukload.py); measured 2026-11-03 (the logs'
# "peak memory" lines), then some to spare. The rest: 0.7 - 1.1 GB
PEAK_MB = {"particles": 2200, "music": 1600, "pickups": 1500, "sounds_take": 1400}
PEAK_DEFAULT = 1200


def utf8_out():
    """what's printed goes out in UTF-8 whatever the Windows' code page, and what couldn't be is replaced. A step prints its folders: on an
    English Windows with the user's name in Russian - its temporary folder's - the first print ended the setup (31.12.2026, found by a try
    of it; the frozen exe doesn't look at PYTHONIOENCODING, nor does python -I)"""
    for s in (sys.stdout, sys.stderr):
        if s is not None and hasattr(s, "reconfigure"):
            s.reconfigure(encoding="utf-8", errors="replace")


def fill(args, game, out, work, built):
    return [a.format(game=game, out=out, work=work, built=built) for a in args]


def run_step(name, game, out, work, built):
    """one step, here, in this process: its script's main() with its arguments"""
    script, args, _ = STEPS[name]
    if str(HERE) not in sys.path:
        sys.path.insert(0, str(HERE))
    # (the biggest bundles from their unpacked files: tools/ukload.py)
    os.environ.setdefault("US_RAW", str(Path(work) / "raw"))
    importlib.import_module("ukload")
    mod = importlib.import_module(script)
    argv = fill(args, game, out, work, built)
    sys.argv = [script + ".py"] + argv
    print(f"step {name}: {script} {' '.join(argv)}", flush=True)
    try:
        rc = mod.main()
    except SystemExit as e:
        rc = e.code if isinstance(e.code, int) else (0 if e.code is None else 1)
    print(f"step {name}: peak memory {peak_mb()} MB", flush=True)
    return rc or 0


def peak_mb():
    """this process's peak committed memory, MB (Windows; what several steps at once must fit in)"""
    try:
        import ctypes
        from ctypes import wintypes

        class Counters(ctypes.Structure):
            _fields_ = [("cb", wintypes.DWORD), ("PageFaultCount", wintypes.DWORD),
                        ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
                        ("QuotaPeakPagedPoolUsage", ctypes.c_size_t), ("QuotaPagedPoolUsage", ctypes.c_size_t),
                        ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t), ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                        ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t)]
        c = Counters()
        c.cb = ctypes.sizeof(c)
        psapi = ctypes.WinDLL("psapi")
        psapi.GetProcessMemoryInfo.argtypes = [wintypes.HANDLE, ctypes.POINTER(Counters), wintypes.DWORD]
        if psapi.GetProcessMemoryInfo(ctypes.windll.kernel32.GetCurrentProcess(), ctypes.byref(c), c.cb):
            return c.PeakPagefileUsage // (1 << 20)
    except Exception:
        pass
    return -1


def merge(src: Path, dst: Path):
    """a step's folder into the build: its files moved over (a file made by two steps: the later one's)"""
    for p in src.rglob("*"):
        if p.is_file():
            q = dst / p.relative_to(src)
            q.parent.mkdir(parents=True, exist_ok=True)
            try:
                os.replace(p, q)
            except OSError:
                # (another drive)
                shutil.copy2(p, q)
                p.unlink()


def step_command(name, a):
    me = [sys.executable] if getattr(sys, "frozen", False) else [sys.executable, "-I", str(Path(__file__).resolve())]
    return me + ["--step", name, "--game", a.game, "--out", str(a.out), "--work", str(a.work)]


def free_mb():
    """the physical memory free now, MB (Windows)"""
    try:
        import ctypes

        class Status(ctypes.Structure):
            _fields_ = [("dwLength", ctypes.c_ulong), ("dwMemoryLoad", ctypes.c_ulong),
                        ("ullTotalPhys", ctypes.c_ulonglong), ("ullAvailPhys", ctypes.c_ulonglong),
                        ("ullTotalPageFile", ctypes.c_ulonglong), ("ullAvailPageFile", ctypes.c_ulonglong),
                        ("ullTotalVirtual", ctypes.c_ulonglong), ("ullAvailVirtual", ctypes.c_ulonglong),
                        ("ullAvailExtendedVirtual", ctypes.c_ulonglong)]
        s = Status()
        s.dwLength = ctypes.sizeof(s)
        if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(s)):
            return min(s.ullAvailPhys, s.ullAvailPageFile) // (1 << 20)
    except Exception:
        pass
    return 4096


def build(a, steps, report=print):
    """the steps, each after those it needs, as many at once as a.jobs and the free memory allow (PEAK_MB each, in 70 %
    of what's free as it starts); first the biggest bundles unpacked for them (tools/ukload.py). report(text): a line
    each start and finish - the installer's progress. Returns the failed step's name or None."""
    out, work = Path(a.out), Path(a.work)
    (work / "logs").mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    if a.ffmpeg:
        env["PATH"] = str(Path(a.ffmpeg)) + os.pathsep + env.get("PATH", "")
    env["PYTHONIOENCODING"] = "utf-8"
    env["US_RAW"] = os.environ["US_RAW"] = str(work / "raw")
    if str(HERE) not in sys.path:
        sys.path.insert(0, str(HERE))
    import ukload
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64" / "assets_assets_assets"
    for name in ukload.UNPACK:
        report(f"unpack {name}")
        ukload.unpacked(aa / name)
    budget = max(PEAK_DEFAULT, free_mb() * 7 // 10)
    report(f"memory for the steps: {budget} MB, at most {a.jobs} at once")
    todo = sorted(steps, key=lambda s: (s not in HEAVY, s))
    running, done, failed = {}, set(), None
    t0 = time.time()
    while (todo or running) and failed is None:
        ready = [s for s in todo if all(n in done or n not in steps for n in STEPS[s][2])]
        while ready and len(running) < a.jobs:
            s = ready[0]
            used = sum(PEAK_MB.get(r, PEAK_DEFAULT) for r in running)
            if running and used + PEAK_MB.get(s, PEAK_DEFAULT) > budget:
                break
            ready.pop(0)
            todo.remove(s)
            stage = work / "stage" / s
            shutil.rmtree(stage, ignore_errors=True)
            stage.mkdir(parents=True)
            log = open(work / "logs" / f"{s}.txt", "w", encoding="utf-8")
            cmd = step_command(s, a) + ["--stage", str(stage)]
            running[s] = (subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, env=env,
                                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)), log, time.time())
            report(f"start {s}")
        time.sleep(0.2)
        for s, (p, log, ts) in list(running.items()):
            if p.poll() is None:
                continue
            log.close()
            del running[s]
            if p.returncode != 0:
                failed = s
                report(f"FAILED {s} (exit {p.returncode}) - its log: {work / 'logs' / (s + '.txt')}")
                break
            merge(work / "stage" / s, out)
            done.add(s)
            report(f"done {s} in {time.time() - ts:.0f} s ({len(done)} of {len(steps)}, {time.time() - t0:.0f} s)")
    for s, (p, log, _) in running.items():
        p.kill()
        log.close()
    if failed is None and not a.keep_raw:
        shutil.rmtree(work / "raw", ignore_errors=True)
    return failed


def missing_files(out: Path):
    if not EXPECTED.exists():
        return []
    want = [ln.strip() for ln in EXPECTED.read_text(encoding="utf-8").splitlines() if ln.strip() and ln[0] != "#"]
    return [w for w in want if not (out / w).is_file()]


def main(argv=None) -> int:
    utf8_out()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default=str(HERE.parent / "assets_build"))
    ap.add_argument("--work", default=str(HERE.parent / "assets_src" / "ultrakill"))
    ap.add_argument("--jobs", type=int, default=max(1, min(4, (os.cpu_count() or 2) // 2)))
    ap.add_argument("--only", default="", help="these steps alone (comma-separated; the ones they need are not run)")
    ap.add_argument("--ffmpeg", default="", help="the folder of ffmpeg.exe (else the one on PATH)")
    ap.add_argument("--keep-raw", action="store_true", help="keep the unpacked bundles (<work>/raw, ~2 GB) after")
    ap.add_argument("--expected-from", default="", help="write EXPECTED: the files of a whole build into a clean folder")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--step", default="", help=argparse.SUPPRESS)
    ap.add_argument("--stage", default="", help=argparse.SUPPRESS)
    a = ap.parse_args(argv)
    if a.step:
        return run_step(a.step, a.game, a.stage, a.work, a.out)
    if a.expected_from:
        d = Path(a.expected_from)
        made = sorted(p.relative_to(d).as_posix() for top in (MODS, SOUNDS) for p in (d / top).rglob("*") if p.is_file())
        EXPECTED.write_text(f"# Every file tools/build_assets.py makes out of ULTRAKILL ({len(made)}, made "
                            f"{time.strftime('%Y-%m-%d')}): one missing - the build failed. Paths from the game's folder.\n"
                            "# Remade from a whole build into a clean folder: tools/build_assets.py --expected-from <it>\n"
                            + "".join(m + "\n" for m in made), encoding="utf-8")
        print(f"{EXPECTED}: {len(made)} files")
        return 0
    if a.list:
        for s, (script, args, needs) in STEPS.items():
            print(f"{s}: {script} {' '.join(args)}{'  (after ' + ', '.join(needs) + ')' if needs else ''}")
        return 0
    steps = [s.strip() for s in a.only.split(",") if s.strip()] or list(STEPS)
    bad = [s for s in steps if s not in STEPS]
    if bad:
        print(f"no such step: {', '.join(bad)}", file=sys.stderr)
        return 2
    if not (Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64").is_dir():
        print(f"no ULTRAKILL in {a.game}", file=sys.stderr)
        return 2
    if build(a, steps):
        return 1
    if not a.only:
        lost = missing_files(Path(a.out))
        for w in lost:
            print("MISSING", w)
        if lost:
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
