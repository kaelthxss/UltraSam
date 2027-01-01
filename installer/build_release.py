#!/usr/bin/env python3
"""UltraSam's release: the installer as a folder and a zip for players (PLAN M7) - our code, our plugin (the players' build:
none of our commands, D-050 - plugin/build.sh public), our own files, Classics Patch's official zip and ffmpeg; nothing of
ULTRAKILL's (D-002: the installer makes those from the player's copy).

    <ukvenv>\\Scripts\\python.exe -I installer/build_release.py [--dll <UltraSam.dll>] [--out dist] [--no-exe]

Out: <out>/UltraSam-<version>/ - UltraSamSetup.exe (PyInstaller, one folder: Python, UnityPy, numpy, Pillow inside) and
payload/ (what the installer copies or uses) - and <out>/UltraSam-<version>.zip of it. --no-exe: the payload alone (the
installer run from the source: installer/ultrasam_setup.py --payload <it>).
In the payload AssetSteps.json: each asset step's fingerprint - an update makes again only the steps whose one changed
(D-054).
"""
import argparse
import hashlib
import importlib.metadata
import json
import os
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "installer"))
sys.path.insert(0, str(ROOT / "tools"))
import icon  # noqa: E402
from ultrasam_setup import CP_ZIP, VERSION  # noqa: E402

# Classics Patch's official zip and an ffmpeg build (its bin/ffmpeg.exe, LICENSE, README.txt): --classics-patch, --ffmpeg, or
# where these look
DEPS = Path(os.environ.get("ULTRASAM_DEPS", ROOT.parent / "_deps"))
CLASSICS_PATCH = DEPS / "ClassicsPatch_1.10" / CP_ZIP
FFMPEG = Path(shutil.which("ffmpeg") or DEPS / "ffmpeg" / "bin" / "ffmpeg.exe").resolve().parent.parent
# the plugin's tables, as tools/deploy.ps1 copies them: ours -> where in the game
TABLES = {"Music.txt": "Mods/UltraSam", "Bosses.txt": "Mods/UltraSam", "LevelNames.txt": "Mods/UltraSam",
          "LevelRanks.txt": "Mods/UltraSam", "Checkpoints.txt": "Mods/UltraSam",
          "CheckpointCandidates.txt": "Mods/UltraSam", "FirstRooms.txt": "Mods/UltraSam",
          "LevelStarts.txt": "Mods/UltraSam", "Difficulties.txt": "Mods/UltraSam/Text"}
# Sam's lines read by SAM: our own sound, from nothing of ULTRAKILL's, shipped made (the installer hasn't SAM's program). Not in the
# repository: --voice, a release's payload/Sounds/UltraSam/Quotes
VOICE = ROOT / "assets_build" / "Sounds" / "UltraSam" / "Quotes"
# the options page's lines of our debugging - not in the players' build (D-050)
DEBUGGING = ("us_bDamageDebug", "us_bHitLog", "us_iBindMark", "us_bPixelLook", "us_iPixelSize", "us_bPixelSkyHold")
# the converters the installer runs (tools/build_assets.py imports them by name)
MODULES = ["build_assets", "ukload", "unbundle", "unity_clip", "convert_audio", "convert_chunks", "convert_coin",
           "convert_firstroom", "convert_pickups", "convert_projectile", "convert_shop", "convert_textures",
           "convert_v1body", "convert_viewmodel", "convert_zapper", "extract_beams", "extract_hud", "extract_menu",
           "extract_particles", "extract_ultrakill_audio", "extract_ultrakill_music", "extract_ultrakill_ui", "fsb5",
           "draw_cannon_icon", "draw_ranks", "draw_slot4_icons"]
# the libraries the asset steps read ULTRAKILL's files and write ours with (their versions in each step's fingerprint)
LIBS = ("UnityPy", "numpy", "Pillow", "texture2ddecoder", "etcpak", "astc_encoder")


def asset_stamps() -> dict:
    """each asset step's fingerprint (D-054): its script and every module of ours it imports (ukload's too - each step
    loads it), its arguments, the libraries' versions, ffmpeg itself where the step runs it. An update makes again only
    the steps whose fingerprint isn't the one its game's Install.json recorded"""
    import build_assets
    tools = ROOT / "tools"

    def ours(name, seen):
        if name in seen or not (tools / f"{name}.py").is_file():
            return
        seen.add(name)
        for m in re.finditer(r"(?m)^\s*(?:import|from)\s+(\w+)", (tools / f"{name}.py").read_text(encoding="utf-8")):
            ours(m.group(1), seen)
    libs = []
    for lib in LIBS:
        try:
            libs.append(f"{lib} {importlib.metadata.version(lib)}")
        except importlib.metadata.PackageNotFoundError:
            libs.append(f"{lib} -")
    ffmpeg = hashlib.sha256((FFMPEG / "bin" / "ffmpeg.exe").read_bytes()).hexdigest()
    stamps = {}
    for step, (script, args, needs) in build_assets.STEPS.items():
        seen = set()
        for name in (script, "ukload"):
            ours(name, seen)
        h = hashlib.sha256()
        for name in sorted(seen):
            h.update(name.encode() + b"\0" + (tools / f"{name}.py").read_bytes())
        h.update(repr((script, args, needs)).encode())
        h.update("\n".join(libs).encode())
        if "ffmpeg" in (tools / f"{script}.py").read_text(encoding="utf-8"):
            h.update(ffmpeg.encode())
        stamps[step] = h.hexdigest()[:16]
    return stamps


def players_page(text: str) -> str:
    """the mod's options page without our debugging (D-050: no such variable in the players' build): each "Gadget:"
    block whose Var is one of DEBUGGING left out"""
    blocks = re.split(r"(?m)^(?=Gadget:|MenuEnd)", text)     # (its last line kept, whichever block's the last)
    keep = [b for b in blocks if not any(re.search(r"(?m)^Var:\s+" + v + r"\s*$", b) for v in DEBUGGING)]
    if "Gadget: Debugging\n" in text.replace("\r\n", "\n"):      # (its heading too, and the empty line before it)
        i = next(n for n, b in enumerate(keep) if b.startswith("Gadget: Debugging"))
        del keep[i - 1:i + 1]
    return "".join(keep)


def players_dll(dll: Path):
    """refused if it's our PC's build: its commands in it (D-050)"""
    b = dll.read_bytes()
    ours = [n for n in (b"us_Status", b"us_TestDamage", b"us_GoTo", b"us_bQuickSaves;", b"us_bStrazh;", b"us_bRayGrid;")
            if n in b]
    if ours:
        raise SystemExit(f"{dll} is our PC's build ({', '.join(x.decode() for x in ours)} in it): "
                         "plugin/build.sh public makes the players'")
    if f"UltraSam/{VERSION}\0".encode("utf-16le") not in b:
        raise SystemExit(f"{dll} isn't {VERSION}'s: plugin/Source/Version.h and installer/ultrasam_setup.py differ")


def payload(out: Path, dll: Path):
    players_dll(dll)
    p = out / "payload"
    shutil.rmtree(p, ignore_errors=True)
    (p / "Bin" / "Plugins").mkdir(parents=True)
    shutil.copy2(dll, p / "Bin" / "Plugins" / "UltraSam.dll")
    for name, where in TABLES.items():
        (p / where).mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / "plugin" / name, p / where / name)
    icon.write(p / "Mods" / "UltraSam" / "UltraSam.ico")
    (p / "Scripts" / "CustomOptions").mkdir(parents=True)
    for f in (ROOT / "plugin" / "CustomOptions").glob("UltraSam.*"):
        if f.suffix.lower() == ".cfg":
            (p / "Scripts" / "CustomOptions" / f.name).write_text(players_page(f.read_text(encoding="utf-8")),
                                                                 encoding="utf-8")
        else:
            shutil.copy2(f, p / "Scripts" / "CustomOptions" / f.name)
    if VOICE.is_dir():
        shutil.copytree(VOICE, p / "Sounds" / "UltraSam" / "Quotes")
    else:
        print(f"without the robo-voice: no {VOICE} (--voice: a release's payload/Sounds/UltraSam/Quotes)")
    (p / "ClassicsPatch").mkdir()
    shutil.copy2(CLASSICS_PATCH, p / "ClassicsPatch" / CP_ZIP)
    (p / "ffmpeg").mkdir()
    shutil.copy2(FFMPEG / "bin" / "ffmpeg.exe", p / "ffmpeg" / "ffmpeg.exe")
    shutil.copy2(FFMPEG / "LICENSE", p / "ffmpeg" / "LICENSE.txt")
    shutil.copy2(FFMPEG / "README.txt", p / "ffmpeg" / "README.txt")
    (p / "AssetSteps.json").write_text(json.dumps(asset_stamps(), indent=1), encoding="utf-8")
    return p


def version_file(to: Path) -> Path:
    """what Windows says of the exe: its properties, and the window it shows before it runs it as the administrator"""
    v = tuple(int(x) for x in (re.findall(r"\d+", VERSION) + ["0"] * 4)[:4])
    words = {"CompanyName": "kaelthxs", "FileDescription": "UltraSam setup", "FileVersion": VERSION, "ProductName": "UltraSam",
             "ProductVersion": VERSION, "OriginalFilename": "UltraSamSetup.exe", "LegalCopyright": "GPL-2.0, github.com/kaelthxss/UltraSam"}
    table = ", ".join(f"StringStruct({k!r}, {s!r})" for k, s in words.items())
    to.parent.mkdir(parents=True, exist_ok=True)
    to.write_text(f"VSVersionInfo(ffi=FixedFileInfo(filevers={v}, prodvers={v}), kids=[StringFileInfo([StringTable('040904B0', [{table}])]), "
                  "VarFileInfo([VarStruct('Translation', [1033, 1200])])])\n", encoding="utf-8")
    return to


def exe(out: Path, work: Path):
    py = Path(sys.executable)
    cmd = [str(py), "-m", "PyInstaller", "--noconfirm", "--clean", "--onedir", "--windowed",
           "--name", "UltraSamSetup", "--icon", str(out / "payload" / "Mods" / "UltraSam" / "UltraSam.ico"), "--distpath", str(work / "dist"), "--workpath", str(work / "build"),
           "--specpath", str(work), "--paths", str(ROOT / "tools"), "--version-file", str(version_file(work / "version.txt")),
           "--add-data", f"{ROOT / 'tools' / 'assets_expected.txt'};.",
           # (no FMOD: its library isn't ours to give, tools/fsb5.py reads the sound - UnityPy's own import of it met by
           # tools/ukload.py)
           "--collect-all", "UnityPy", "--exclude-module", "fmod_toolkit", "--exclude-module", "pyfmodex",
           "--collect-all", "texture2ddecoder", "--collect-all", "etcpak", "--collect-all", "astc_encoder",
           "--collect-all", "archspec", "--collect-all", "tpk_ar"]
    for m in MODULES:
        cmd += ["--hidden-import", m]
    cmd.append(str(ROOT / "installer" / "ultrasam_setup.py"))
    subprocess.run(cmd, check=True)
    built = work / "dist" / "UltraSamSetup"
    shutil.rmtree(out / "_internal", ignore_errors=True)      # (an earlier build's: what this one has no more)
    for item in built.iterdir():
        dst = out / item.name
        if item.is_dir():
            shutil.copytree(item, dst, dirs_exist_ok=True)
        else:
            shutil.copy2(item, dst)


def main(argv=None) -> int:
    global CLASSICS_PATCH, FFMPEG, VOICE
    ap = argparse.ArgumentParser()
    # (the players' build - plugin/build.sh public, D-050)
    ap.add_argument("--dll", default=str(ROOT / "plugin" / "dist" / "Release_TSE107_Public" / "UltraSam.dll"))
    ap.add_argument("--out", default=str(ROOT / "dist"))
    ap.add_argument("--no-exe", action="store_true")
    ap.add_argument("--classics-patch", default=str(CLASSICS_PATCH), help=f"Classics Patch's {CP_ZIP} (default: %(default)s)")
    ap.add_argument("--ffmpeg", default=str(FFMPEG), help="an ffmpeg build's folder (default: %(default)s)")
    ap.add_argument("--voice", default=str(VOICE), help="the robo-voice's sounds (default: %(default)s)")
    a = ap.parse_args(argv)
    CLASSICS_PATCH, FFMPEG, VOICE = Path(a.classics_patch), Path(a.ffmpeg), Path(a.voice)
    name = "UltraSam-" + VERSION.replace(" ", "-")
    out = Path(a.out) / name
    out.mkdir(parents=True, exist_ok=True)
    p = payload(out, Path(a.dll))
    print(f"payload: {p}")
    if a.no_exe:
        return 0
    exe(out, Path(a.out) / "_pyinstaller")
    for doc in ("README_PLAYERS.txt", "THIRD_PARTY.txt"):
        if (ROOT / "installer" / doc).is_file():
            shutil.copy2(ROOT / "installer" / doc, out / doc)
    shutil.copy2(ROOT / "LICENSE", out / "LICENSE.txt") if (ROOT / "LICENSE").is_file() else None
    z = Path(a.out) / (name + ".zip")
    with zipfile.ZipFile(z, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for f in sorted(out.rglob("*")):
            if f.is_file():
                zf.write(f, Path(name) / f.relative_to(out))
    print(f"{z}: {z.stat().st_size // (1 << 20)} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
