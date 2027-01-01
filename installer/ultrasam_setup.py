#!/usr/bin/env python3
"""UltraSam's installer (PLAN M7.2): ULTRAKILL's gameplay in Serious Sam Classic: The Second Encounter, set up from the
player's own two games. Nothing of ULTRAKILL's is in it (D-002): its models, sounds and music are made here from his copy
(tools/build_assets.py). In it: our plugin and our own files, Classics Patch 1.10 (its official zip, GPL-2), ffmpeg.

    UltraSamSetup.exe            - the window: finds both games, installs, uninstalls
    UltraSamSetup.exe --step ... - one asset step (the build runs them as processes of their own)

Run from the source: <ukvenv>\\Scripts\\python.exe -I installer/ultrasam_setup.py --payload <a release's payload folder>
(installer/build_release.py makes one). What it changes in the game's folder: Bin\\Plugins\\UltraSam.*, Mods\\UltraSam,
Sounds\\UltraSam, Scripts\\CustomOptions\\UltraSam.* (CLAUDE.md rule 5); Classics Patch's files if it installs it; the
4 GB flag of Bin\\SeriousSam_Custom.exe if asked (D-043, its original kept in Mods\\UltraSam\\Backup). Uninstalling takes
away only ours (the original exe back) - the game and Classics Patch stay.
Over an UltraSam installed before it updates (D-054): our files replaced, the player's records, checkpoints and settings
kept; of ULTRAKILL's files only the steps whose fingerprint isn't the one Install.json recorded are made again (the
release's AssetSteps.json: installer/build_release.py) - seconds, when none changed.
    UltraSamSetup.exe --update <the game's folder> --wait <its process> --start <its exe>
                                 - from the game's own menu (D-082, plugin/Source/Update): it waits for the game to close, updates it
                                   with nothing asked, starts it again and is gone
"""
import ctypes
import hashlib
import json
import locale
import os
import queue
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import zipfile
from pathlib import Path

# (the plugin's too: plugin/Source/Version.h)
VERSION = "1.1.1"
APP_TSE, APP_UK = "41060", "1229490"
# ULTRAKILL's builds the extraction was checked on (Steam's buildid) - and the one Steam can fetch again (PLAN M7.2)
UK_CHECKED = {"22957324"}
UK_DEPOT = ("1229490", "1229491", "478022536369056752")
CP_ZIP = "TSE1.07_2026_10_25.zip"
# ClassicsCore.dll by SHA-256: the Classics Patch it is (1.10 - ours - is read from the zip itself)
CP_KNOWN = {"1f13a561cc5ccc24a4ce9608674a5f6e52d92b41b3a7b28da334f986400683cc": "1.9.4"}
# room: the mod's files (~0.4 GB) on the game's drive (an update's: in their place); the build's in-between files (the
# biggest bundles unpacked)
NEED_GAME_MB, NEED_UPDATE_MB, NEED_WORK_MB = 1024, 200, 3500
# what a player made in Mods\UltraSam (kept when uninstalling, if he wants)
PLAYER_FILES = ("LevelRuns.txt", "CheckpointsAdded.txt", "CheckpointsDeleted.txt")

FROZEN = getattr(sys, "frozen", False)
HERE = Path(sys.executable).parent if FROZEN else Path(__file__).resolve().parent
if not FROZEN:
    sys.path.insert(0, str(HERE.parent / "tools"))

TEXTS = {
    "ru": {
        "title": "UltraSam {v} — установка",
        "intro": "ULTRAKILL в Serious Sam Classic: The Second Encounter. Модели, звуки и музыку ULTRAKILL установщик "
                 "берёт из твоей копии игры — в самом моде их нет.",
        "tse": "Serious Sam Classic: The Second Encounter",
        "uk": "ULTRAKILL",
        "browse": "Обзор…",
        "found": "найдена ({how})",
        "not_found": "не найдена — укажи папку игры",
        "bad_tse": "здесь нет Serious Sam TSE (нужна папка с Bin\\EntitiesMP.dll)",
        "bad_uk": "здесь нет ULTRAKILL (нужна папка с ULTRAKILL_Data)",
        "uk_checked": "версия {b} — проверена",
        "uk_other": "версия {b} — с ней не проверяли; попробуем",
        "uk_depot": "проверенная версия, скачанная Steam",
        "cp_ok": "Classics Patch 1.10 стоит",
        "cp_missing": "Classics Patch не стоит — поставлю 1.10 (он внутри установщика)",
        "cp_old": "Classics Patch {old} — поставлю 1.10 поверх",
        "cp_other": "Classics Patch другой версии",
        "cp_over": "Поставить Classics Patch 1.10 поверх (мод проверен с ним)",
        "laa": "Дать игре 4 ГБ памяти (флаг в SeriousSam_Custom.exe; без него длинные сессии могут вылетать)",
        "no_payload": "Рядом с установщиком нет папки payload. Распакуй архив целиком и запусти UltraSamSetup.exe оттуда.",
        "shortcut": "Ярлык UltraSam на рабочем столе",
        "installed": "Уже стоит UltraSam {old} — обновлю до {v} поверх. Удалять не нужно: рекорды, свои чекпоинты и "
                     "настройки останутся.",
        "installed_any": "UltraSam уже стоит — обновлю до {v} поверх. Удалять не нужно: рекорды, свои чекпоинты и "
                         "настройки останутся.",
        "rebuild": "Сделать файлы из ULTRAKILL заново (если с моделями, звуками или музыкой что-то не так)",
        "install": "Установить",
        "update": "Обновить",
        "uninstall": "Удалить",
        "close": "Закрыть",
        "lang": "English",
        "s_wait": "Жду, пока закроется игра",
        "s_check": "Проверка",
        "s_cp": "Classics Patch 1.10",
        "s_files": "Файлы мода",
        "s_unpack": "Распаковка ULTRAKILL",
        "s_assets": "Модели, звуки и музыка из ULTRAKILL",
        "s_verify": "Проверка файлов",
        "s_finish": "Последние штрихи",
        "running": "Закрой Serious Sam (и редактор) — пока игра открыта, её файлы заняты.",
        "no_room": "Мало места на диске {d}: нужно ещё {n} МБ.",
        "no_room_work": "Для временных файлов (~3.5 ГБ) нет места ни на {a}, ни на {b}.",
        "no_write": "Нет прав на запись в папку игры. Запусти установщик от имени администратора.",
        "as_admin": "Перезапустить от администратора",
        "done": "Готово! Запускай игру ярлыком UltraSam (или Bin\\SeriousSam_Custom.exe).\n"
                "Настройки мода — в игре: OPTIONS → ULTRASAM.",
        "updated": "Готово: UltraSam обновлён до {v}. Запускай игру ярлыком UltraSam (или Bin\\SeriousSam_Custom.exe).",
        "s_start": "Готово: UltraSam {v}. Запускаю игру…",
        "need_uk": "В этой версии часть файлов делается из ULTRAKILL заново, а её папки нет на месте.\n\nУкажи её в окне установщика "
                   "и нажми «Обновить».",
        "failed": "Не получилось: {e}\nЖурнал: {log}",
        "uk_failed": "Из твоей версии ULTRAKILL (сборка {b}) достаётся не всё — её с модом не проверяли.\n\n"
                     "Можно скачать проверенную версию через Steam (~3 ГБ; твою установленную игру это не тронет):\n"
                     "1. Открой консоль Steam: кнопка ниже (или Win+R → steam://open/console).\n"
                     "2. Вставь команду (она уже в буфере обмена) и нажми Enter:\n   {cmd}\n"
                     "3. Когда Steam напишет «Depot download complete», запусти установщик снова — он найдёт её сам.",
        "open_console": "Открыть консоль Steam",
        "confirm_uninstall": "Удалить UltraSam из\n{d}?\n\nИгра и Classics Patch останутся.",
        "keep_records": "Оставить твои рекорды уровней и свои чекпоинты (Mods\\UltraSam)?",
        "uninstalled": "UltraSam удалён.",
        "not_installed": "UltraSam здесь не установлен.",
        "work": "Работаю…",
        "minutes": "Это займёт несколько минут.",
    },
    "en": {
        "title": "UltraSam {v} — setup",
        "intro": "ULTRAKILL in Serious Sam Classic: The Second Encounter. ULTRAKILL's models, sounds and music are taken "
                 "from your own copy of the game — the mod itself carries none of them.",
        "tse": "Serious Sam Classic: The Second Encounter",
        "uk": "ULTRAKILL",
        "browse": "Browse…",
        "found": "found ({how})",
        "not_found": "not found — choose the game's folder",
        "bad_tse": "no Serious Sam TSE here (the folder with Bin\\EntitiesMP.dll)",
        "bad_uk": "no ULTRAKILL here (the folder with ULTRAKILL_Data)",
        "uk_checked": "version {b} — checked",
        "uk_other": "version {b} — not checked with the mod; will try",
        "uk_depot": "the checked version, downloaded by Steam",
        "cp_ok": "Classics Patch 1.10 is installed",
        "cp_missing": "Classics Patch isn't installed — will install 1.10 (it's in the setup)",
        "cp_old": "Classics Patch {old} — will install 1.10 over it",
        "cp_other": "Classics Patch of another version",
        "cp_over": "Install Classics Patch 1.10 over it (the mod is checked with it)",
        "laa": "Let the game use 4 GB of memory (a flag in SeriousSam_Custom.exe; long sessions may crash without it)",
        "no_payload": "There is no payload folder beside the setup. Unzip the whole archive and run UltraSamSetup.exe from there.",
        "shortcut": "UltraSam shortcut on the desktop",
        "installed": "UltraSam {old} is installed — it'll be updated to {v} over it. No need to uninstall: your records, "
                     "your own checkpoints and settings stay.",
        "installed_any": "UltraSam is installed — it'll be updated to {v} over it. No need to uninstall: your records, "
                         "your own checkpoints and settings stay.",
        "rebuild": "Make the files from ULTRAKILL again (if something's wrong with the models, sounds or music)",
        "install": "Install",
        "update": "Update",
        "uninstall": "Uninstall",
        "close": "Close",
        "lang": "Русский",
        "s_wait": "Waiting for the game to close",
        "s_check": "Checks",
        "s_cp": "Classics Patch 1.10",
        "s_files": "The mod's files",
        "s_unpack": "Unpacking ULTRAKILL",
        "s_assets": "Models, sounds and music from ULTRAKILL",
        "s_verify": "Checking the files",
        "s_finish": "Finishing",
        "running": "Close Serious Sam (and its editor) — its files are busy while it runs.",
        "no_room": "Not enough room on {d}: {n} MB more needed.",
        "no_room_work": "No room for the temporary files (~3.5 GB) on {a} or on {b}.",
        "no_write": "No permission to write into the game's folder. Run the setup as administrator.",
        "as_admin": "Restart as administrator",
        "done": "Done! Start the game with the UltraSam shortcut (or Bin\\SeriousSam_Custom.exe).\n"
                "The mod's settings are in the game: OPTIONS → ULTRASAM.",
        "updated": "Done: UltraSam is updated to {v}. Start the game with the UltraSam shortcut (or "
                   "Bin\\SeriousSam_Custom.exe).",
        "s_start": "Done: UltraSam {v}. Starting the game…",
        "need_uk": "This version makes some of its files from ULTRAKILL again, and its folder isn't there.\n\nChoose it in the setup's "
                   "window and press \"Update\".",
        "failed": "Failed: {e}\nLog: {log}",
        "uk_failed": "Not everything could be taken from your ULTRAKILL (build {b}) — the mod wasn't checked with it.\n\n"
                     "Steam can download the checked version (~3 GB; your installed game stays as it is):\n"
                     "1. Open Steam's console: the button below (or Win+R → steam://open/console).\n"
                     "2. Paste the command (it's on the clipboard) and press Enter:\n   {cmd}\n"
                     "3. When Steam says \"Depot download complete\", run the setup again — it finds it by itself.",
        "open_console": "Open Steam's console",
        "confirm_uninstall": "Uninstall UltraSam from\n{d}?\n\nThe game and Classics Patch stay.",
        "keep_records": "Keep your level records and your own checkpoints (Mods\\UltraSam)?",
        "uninstalled": "UltraSam is uninstalled.",
        "not_installed": "UltraSam isn't installed here.",
        "work": "Working…",
        "minutes": "This takes a few minutes.",
    },
}


def say(lang, key, /, **kw):
    """a text of ours with its values in; {v} is this version. (A caller's own v, given beside it by name, ended the window before anyone saw it -
    for everyone with a Classics Patch 1.9.4, in 1.0 and 1.1: github.com/kaelthxss/UltraSam/issues/1)"""
    return TEXTS[lang][key].format(**{"v": VERSION, **kw})


def log_path():
    return Path(tempfile.gettempdir()) / "UltraSam_setup.log"


def looked(look, unknown, *args):
    """look(*args) - or unknown, if it fell: what of the player's computer can't be seen (a file another program holds, a list of Steam's like
    no other) is what we don't know, not the window's end. What it fell on: in the setup's log"""
    try:
        return look(*args)
    except Exception:
        try:
            with open(log_path(), "a", encoding="utf-8") as f:
                f.write(f"--- {time.strftime('%Y-%m-%d %H:%M:%S')} {look.__name__} fell, {unknown!r} taken\n{traceback.format_exc()}")
        except OSError:
            pass
        return unknown


def system_lang():
    try:
        lang = locale.windows_locale.get(ctypes.windll.kernel32.GetUserDefaultUILanguage(), "")
    except Exception:
        lang = locale.getlocale()[0] or ""
    return "ru" if lang.lower().startswith(("ru", "be", "kk")) else "en"


# ---------------------------------------------------------------- finding the games

def steam_root():
    import winreg
    for hive, key, val in ((winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam", "SteamPath"),
                           (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath")):
        try:
            with winreg.OpenKey(hive, key) as k:
                p = Path(winreg.QueryValueEx(k, val)[0])
                if p.is_dir():
                    return p
        except OSError:
            pass
    return None


def steam_libraries(root):
    libs = [root]
    vdf = root / "steamapps" / "libraryfolders.vdf"
    if vdf.is_file():
        for m in re.finditer(r'"path"\s+"([^"]+)"', vdf.read_text(encoding="utf-8", errors="replace")):
            libs.append(Path(m.group(1).replace("\\\\", "\\")))
    seen, out = set(), []
    for lib in libs:
        k = os.path.normcase(str(lib))
        if k not in seen and os.path.isdir(lib):      # (pathlib's own raises at a drive that's locked)
            seen.add(k)
            out.append(lib)
    return out


def steam_app(libs, appid):
    """(its folder, its buildid) or (None, '')"""
    for lib in libs:
        acf = lib / "steamapps" / f"appmanifest_{appid}.acf"
        if not acf.is_file():
            continue
        t = acf.read_text(encoding="utf-8", errors="replace")
        inst, build = re.search(r'"installdir"\s+"([^"]+)"', t), re.search(r'"buildid"\s+"(\d+)"', t)
        if inst and (lib / "steamapps" / "common" / inst.group(1)).is_dir():
            return lib / "steamapps" / "common" / inst.group(1), build.group(1) if build else ""
    return None, ""


def gog_tse():
    import winreg
    try:
        games = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\GOG.com\Games")
    except OSError:
        return None
    i = 0
    while True:
        try:
            sub = winreg.EnumKey(games, i)
        except OSError:
            return None
        i += 1
        try:
            with winreg.OpenKey(games, sub) as k:
                name, path = winreg.QueryValueEx(k, "gameName")[0], winreg.QueryValueEx(k, "path")[0]
            if "second encounter" in name.lower() and is_tse(Path(path)):
                return Path(path)
        except OSError:
            continue


def is_tse(d):
    return d is not None and os.path.isfile(Path(d) / "Bin" / "EntitiesMP.dll")


def is_uk(d):
    return d is not None and os.path.isdir(Path(d) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64")


def uk_build(d):
    """the buildid of an ULTRAKILL folder: Steam's manifest of its library, or a depot's folder"""
    d = Path(d)
    if d.parent.name.startswith("app_") and d.name.startswith("depot_"):
        return "depot"
    acf = d.parent.parent / f"appmanifest_{APP_UK}.acf"
    if acf.is_file():
        m = re.search(r'"buildid"\s+"(\d+)"', acf.read_text(encoding="utf-8", errors="replace"))
        if m:
            return m.group(1)
    return ""


NO_GAMES = {"tse": (None, ""), "uk": (None, ""), "uk_depot": None}


def find_games(steam=None):
    """{'tse': (folder, how), 'uk': (folder, build), 'uk_depot': folder or None}; steam: a folder to take for Steam's (a test's)"""
    found = dict(NO_GAMES)
    root = Path(steam) if steam else steam_root()
    libs = steam_libraries(root) if root else []
    d, _ = steam_app(libs, APP_TSE)
    if is_tse(d):
        found["tse"] = (d, "Steam")
    else:
        g = gog_tse()
        if g:
            found["tse"] = (g, "GOG")
    d, b = steam_app(libs, APP_UK)
    if is_uk(d):
        found["uk"] = (d, b)
    if root:
        dep = root / "steamapps" / "content" / f"app_{UK_DEPOT[0]}" / f"depot_{UK_DEPOT[1]}"
        if is_uk(dep):
            found["uk_depot"] = dep
    return found


# ---------------------------------------------------------------- the game's state

def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def classics_patch(tse, payload):
    """'ok' (1.10), 'missing', or the version found ('1.9.4', or '?' unknown)"""
    core = Path(tse) / "Bin" / "ClassicsCore.dll"
    if not core.is_file():
        return "missing"
    with zipfile.ZipFile(payload / "ClassicsPatch" / CP_ZIP) as z:
        ours = hashlib.sha256(z.read("Bin/ClassicsCore.dll")).hexdigest()
    h = sha256(core)
    return "ok" if h == ours else CP_KNOWN.get(h, "?")


def installed(tse):
    """the record of the UltraSam installed in this game (Mods\\UltraSam\\Install.json; {} for one without it - put in
    by hand), or None"""
    tse = Path(tse)
    try:
        r = json.loads((tse / "Mods" / "UltraSam" / "Install.json").read_text(encoding="utf-8"))
        if isinstance(r, dict):
            return r
    except (OSError, ValueError):
        pass
    return {} if (tse / "Bin" / "Plugins" / "UltraSam.dll").is_file() else None


def asset_stamps(payload):
    """each asset step's fingerprint in this release (AssetSteps.json, installer/build_release.py), or {}"""
    try:
        return json.loads((Path(payload) / "AssetSteps.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}


def game_running():
    try:
        # (its text in the console's own code page, not Python's guess of one: what can't be read, replaced - not an error)
        r = subprocess.run(["tasklist", "/FO", "CSV", "/NH"], capture_output=True, text=True, errors="replace",
                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        names = {ln.split(",")[0].strip('"').lower() for ln in r.stdout.splitlines() if ln}
    except Exception:
        return False
    return any(n.startswith(("serioussam", "seriouseditor")) for n in names)


def wait_gone(pid: int, seconds: float) -> bool:
    """the game closed: its process ended, no other of it up"""
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.OpenProcess.restype = ctypes.c_void_p
    k.WaitForSingleObject.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    k.CloseHandle.argtypes = [ctypes.c_void_p]
    h = k.OpenProcess(0x00100000, False, pid) if pid else None      # (SYNCHRONIZE; gone already: none)
    if h:
        k.WaitForSingleObject(h, int(seconds * 1000))
        k.CloseHandle(h)
    until = time.time() + 5
    while game_running() and time.time() < until:
        time.sleep(0.2)
    return not game_running()


def start_game(exe: Path) -> None:
    """the game as the player starts it: nothing of this program's with it - PyInstaller's folder for DLLs (64-bit ones, found before
    the game's own), its variables"""
    ctypes.windll.kernel32.SetDllDirectoryW(None)
    if ctypes.windll.shell32.IsUserAnAdmin():
        # (this one's the administrator's - the game the player's: Explorer starts it)
        subprocess.Popen(["explorer.exe", str(exe)])
        return
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("_PYI", "_MEI", "TCL_LIB", "TK_LIB"))}
    subprocess.Popen([str(exe)], cwd=str(exe.parent), env=env)


def writable(d):
    try:
        t = Path(d) / f".ultrasam_write_test_{os.getpid()}"
        t.write_bytes(b"")
        t.unlink()
        return True
    except OSError:
        return False


def free_mb(d):
    try:
        return shutil.disk_usage(d).free // (1 << 20)
    except OSError:
        return 0


def set_laa(exe: Path, backup_dir: Path):
    """the Large Address Aware flag in the exe's PE header (D-043; tools/set_laa.ps1): its original kept once"""
    b = bytearray(exe.read_bytes())
    pe = int.from_bytes(b[0x3C:0x40], "little")
    if b[pe:pe + 4] != b"PE\0\0":
        raise ValueError(f"not a PE file: {exe}")
    at = pe + 4 + 18
    flags = int.from_bytes(b[at:at + 2], "little")
    if flags & 0x20:
        return False
    backup_dir.mkdir(parents=True, exist_ok=True)
    orig = backup_dir / "SeriousSam_Custom.exe.orig"
    if not orig.exists():
        shutil.copy2(exe, orig)
    b[at:at + 2] = (flags | 0x20).to_bytes(2, "little")
    exe.write_bytes(bytes(b))
    return True


ICON = Path("Mods", "UltraSam", "UltraSam.ico")      # (in the payload and in the game: icon.py's)


def make_shortcut(tse: Path):
    desktop = Path(os.path.expandvars(r"%USERPROFILE%\Desktop"))
    try:
        import winreg
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER,
                            r"Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders") as k:
            desktop = Path(os.path.expandvars(winreg.QueryValueEx(k, "Desktop")[0]))
    except OSError:
        pass
    link = desktop / "UltraSam.lnk"
    # (WScript.Shell's own paths are ANSI: a desktop under a user's name this Windows' code page hasn't got - a Russian one on an English
    # Windows - "Unable to save". Saved in the game's folder, whose path the engine needs ANSI anyway, and moved)
    made = tse / ICON.parent / "UltraSam.lnk"
    exe, wd = tse / "Bin" / "SeriousSam_Custom.exe", tse / "Bin"
    ps = ("$s=(New-Object -ComObject WScript.Shell).CreateShortcut($env:US_LNK);$s.TargetPath=$env:US_EXE;"
          "$s.WorkingDirectory=$env:US_WD;$s.Description='UltraSam - ULTRAKILL in Serious Sam';"
          "if($env:US_ICO){$s.IconLocation=$env:US_ICO};$s.Save()")
    env = dict(os.environ, US_LNK=str(made), US_EXE=str(exe), US_WD=str(wd),
               US_ICO=str(tse / ICON) if (tse / ICON).is_file() else "")
    subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", ps], env=env, check=True,
                   capture_output=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    shutil.move(made, link)
    return link


# ---------------------------------------------------------------- installing

class Abort(Exception):
    def __init__(self, key, /, **kw):
        super().__init__(key)
        self.key, self.kw = key, kw


class Installer:
    """the work, off the window's thread: post(kind, ...) tells the window"""

    def __init__(self, payload: Path, post):
        self.payload, self.post = payload, post
        self.log_path = log_path()
        self.log_file = open(self.log_path, "a", encoding="utf-8")
        self.log(f"--- UltraSam {VERSION} setup, {time.strftime('%Y-%m-%d %H:%M:%S')}")

    def log(self, text):
        self.log_file.write(text + "\n")
        self.log_file.flush()
        self.post("log", text)

    def stage(self, key, frac):
        self.post("stage", key, frac)

    def work_dir(self, tse: Path):
        """the build's in-between files: the temp folder, or the game's drive"""
        for base in (Path(tempfile.gettempdir()), tse.parent):
            if free_mb(base) >= NEED_WORK_MB:
                d = base / f"UltraSam_setup_{os.getpid()}"
                d.mkdir(parents=True, exist_ok=True)
                return d
        raise Abort("no_room_work", a=Path(tempfile.gettempdir()).anchor, b=tse.anchor)

    def install(self, tse: Path, uk: Path, opts):
        tse, uk = Path(tse), Path(uk)
        self.stage("s_check", 0.0)
        if game_running():
            raise Abort("running")
        if not writable(tse / "Bin"):
            raise Abort("no_write")
        was = installed(tse)
        need = NEED_UPDATE_MB if was is not None else NEED_GAME_MB
        if free_mb(tse) < need:
            raise Abort("no_room", d=tse.anchor, n=need - free_mb(tse))
        self.log(f"game: {tse}" + ("" if was is None else f" - UltraSam {was.get('version', '?')} there, updated") +
                 f"\nULTRAKILL: {uk} (build {uk_build(uk) or '?'})")
        cp = classics_patch(tse, self.payload)
        if cp != "ok" and (cp in ("missing", "1.9.4") or opts.get("cp_over")):
            self.stage("s_cp", 0.03)
            with zipfile.ZipFile(self.payload / "ClassicsPatch" / CP_ZIP) as z:
                z.extractall(tse)
            self.log(f"Classics Patch 1.10 installed (was: {cp})")
        stamps = asset_stamps(self.payload)
        steps = self.steps_to_make(tse, was, stamps, opts.get("rebuild"))
        if steps and not is_uk(uk):
            raise Abort("need_uk")
        self.stage("s_files", 0.05)
        for part in ("Bin", "Mods", "Scripts", "Sounds"):
            src = self.payload / part
            if src.is_dir():
                shutil.copytree(src, tse / part, dirs_exist_ok=True)
        self.log("the plugin and the mod's own files copied")
        if steps:
            work = self.work_dir(tse)
            self.log(f"work: {work}")
            try:
                self.build_assets(tse, uk, work, steps)
            finally:
                shutil.rmtree(work, ignore_errors=True)
        self.stage("s_finish", 0.97)
        update, was = was is not None, was or {}
        now = time.strftime("%Y-%m-%d %H:%M")
        # (an update: the first install's date and the Classics Patch found then kept)
        record = {"version": VERSION, "date": now, "installed": was.get("installed", was.get("date", now)),
                  "ultrakill": str(uk), "ultrakill_build": uk_build(uk),
                  "classics_patch_before": was.get("classics_patch_before", cp)}
        if update:
            record["updated_from"] = was.get("version", "?")
        if stamps:
            record["assets"] = stamps
        if opts.get("laa"):
            laa = set_laa(tse / "Bin" / "SeriousSam_Custom.exe", tse / "Mods" / "UltraSam" / "Backup")
            self.log("4 GB flag: " + ("set" if laa else "was set already"))
            record["laa"] = laa or bool(was.get("laa"))
        if opts.get("shortcut"):
            try:
                record["shortcut"] = str(make_shortcut(tse))
                self.log(f"shortcut: {record['shortcut']}")
            except Exception as e:
                self.log(f"no shortcut: {e}")
        elif was.get("shortcut"):
            record["shortcut"] = was["shortcut"]
        (tse / "Mods" / "UltraSam" / "Install.json").write_text(json.dumps(record, indent=1), encoding="utf-8")
        self.stage("done", 1.0)

    def steps_to_make(self, tse, was, stamps, rebuild):
        """the asset steps to run: all on a first install (or asked to, or no record of what made the files there); on
        an update (D-054) those whose fingerprint isn't the one recorded, with the steps they share files with (their
        needs - in-between files - and the steps needing them); none - its files there, all - one missing"""
        import build_assets
        steps = list(build_assets.STEPS)
        had = (was or {}).get("assets") or {}
        if rebuild or not stamps or not had:
            self.log("ULTRAKILL's files: all made" + (" again, as asked" if rebuild else ""))
            return steps
        todo = {s for s in steps if had.get(s) != stamps.get(s)}
        grown = True
        while grown:
            grown = False
            for s in steps:
                needs = set(build_assets.STEPS[s][2])
                if (s in todo and not needs <= todo) or (s not in todo and needs & todo):
                    todo |= needs | {s}
                    grown = True
        if not todo:
            lost = build_assets.missing_files(tse)
            if lost:
                self.log(f"ULTRAKILL's files: {len(lost)} missing ({', '.join(lost[:5])}) - all made again")
                return steps
            self.log(f"ULTRAKILL's files: all {len(steps)} steps the same in {VERSION} - kept")
            return []
        todo = [s for s in steps if s in todo]
        self.log(f"ULTRAKILL's files: {len(todo)} of {len(steps)} steps changed in {VERSION}, made again "
                 f"({', '.join(todo)}); the rest kept")
        return todo

    def build_assets(self, tse, uk, work, steps):
        import argparse
        import build_assets
        import ukload
        a = argparse.Namespace(game=str(uk), out=str(tse), work=str(work), keep_raw=False,
                               jobs=max(1, min(4, (os.cpu_count() or 2) // 2)),
                               ffmpeg=str(self.payload / "ffmpeg"))
        n = len(steps)
        state = {"done": 0, "unpacked": 0}
        self.stage("s_unpack", 0.06)

        def report(line):
            self.log(line)
            if line.startswith("unpack "):
                state["unpacked"] += 1
                self.stage("s_unpack", 0.06 + 0.04 * state["unpacked"] / len(ukload.UNPACK))
            elif line.startswith("done "):
                state["done"] += 1
                self.stage("s_assets", 0.10 + 0.84 * state["done"] / n)
            elif line.startswith("memory "):
                self.stage("s_assets", 0.10)
        failed = build_assets.build(a, steps, report)
        if failed:
            log = Path(work) / "logs" / f"{failed}.txt"
            text = log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""
            self.log(f"--- {failed}'s log:\n{text[-6000:]}")
            if uk_build(uk) not in UK_CHECKED and uk_build(uk) != "depot":
                raise Abort("uk_failed", b=uk_build(uk) or "?", cmd="download_depot " + " ".join(UK_DEPOT))
            raise RuntimeError(f"the step {failed} failed")
        self.stage("s_verify", 0.95)
        lost = build_assets.missing_files(Path(tse))
        if lost and n < len(build_assets.STEPS):
            # (an update's changed steps made theirs, but files of others are gone: all of them, once)
            self.log(f"missing after the changed steps: {', '.join(lost[:10])} - all made again")
            return self.build_assets(tse, uk, work, list(build_assets.STEPS))
        if lost:
            self.log("missing: " + ", ".join(lost[:30]))
            if uk_build(uk) not in UK_CHECKED and uk_build(uk) != "depot":
                raise Abort("uk_failed", b=uk_build(uk) or "?", cmd="download_depot " + " ".join(UK_DEPOT))
            raise RuntimeError(f"{len(lost)} files weren't made: {', '.join(lost[:5])}")

    def restore_settings(self, tse: Path):
        """the game's own settings ours changed, back as the player had them (Scripts\\PersistentSymbols.ini, the game
        closed): its textures' size and filtering under our pixel look (us_iPixelWasSize, us_iPixelWasFilter), Classics
        Patch's menu theme under ours (us_strMenuWasTheme), its blood's (theme 2 and no colour: ours, nobody's choice -
        its own defaults back); our lines gone with the mod. (Since 1.0 the game itself writes all but the menu's theme as
        the player's; the rest is for one uninstalling right after a beta.) The file kept in TEMP first."""
        ini = tse / "Scripts" / "PersistentSymbols.ini"
        if not ini.is_file():
            return
        raw = ini.read_bytes().decode("latin1")
        backup = Path(tempfile.gettempdir()) / f"UltraSam_PersistentSymbols_{time.strftime('%Y%m%d_%H%M%S')}.ini"
        shutil.copy2(ini, backup)

        def value(name):
            m = re.search(r"\b" + name + r"=(?:\(\w+\))?([^;\r\n]*);", raw)
            return m.group(1).strip() if m else None
        size, filt, theme = value("us_iPixelWasSize"), value("us_iPixelWasFilter"), value("us_strMenuWasTheme")
        blood = value("gam_iCustomBloodTheme") == "2" and value("gam_iCustomBloodColor") == "0"
        out, put = [], []
        for ln in raw.splitlines(keepends=True):
            if re.search(r"\b(?:extern|user) \w+ us_\w+=", ln):
                continue
            if size not in (None, "-1") and re.search(r"\bINDEX tex_iNormalSize=", ln):
                ln = re.sub(r"=\(INDEX\)-?\d+;", f"=(INDEX){size};", ln)
                put.append(f"textures {size}")
            if filt not in (None, "-1") and re.search(r"\bINDEX gap_iTextureFiltering=", ln):
                ln = re.sub(r"=\(INDEX\)-?\d+;", f"=(INDEX){filt};", ln)
                put.append(f"filtering {filt}")
            if blood and re.search(r"\bINDEX gam_iCustomBlood(Theme|Color)=", ln):
                was = "0" if "Theme=" in ln else "-16776961"
                ln = re.sub(r"=\(INDEX\)-?\d+;", f"=(INDEX){was};", ln)
                put.append(f"blood {was}")
            if "gam_strClassicsPatchTheme=" in ln and "UltraSam" in ln:
                was = theme if theme not in (None, '""') else r'"Scripts\\ClassicsPatch\\Themes\\03_TSE.ini"'
                ln = re.sub(r'=".*";', lambda _m: "=" + was + ";", ln)
                put.append(f"menu theme {was}")
            out.append(ln)
        ini.write_bytes("".join(out).encode("latin1"))
        self.log(f"the game's own settings back: {', '.join(put) or 'none changed'}; ours gone from {ini.name} "
                 f"(it was kept: {backup})")

    def uninstall(self, tse: Path, keep_records: bool):
        tse = Path(tse)
        if game_running():
            raise Abort("running")
        mod = tse / "Mods" / "UltraSam"
        record = installed(tse) or {}
        if not mod.is_dir() and not (tse / "Bin" / "Plugins" / "UltraSam.dll").exists():
            raise Abort("not_installed")
        # the exe's original back (D-043) - if it's still the one we flagged
        orig, exe = mod / "Backup" / "SeriousSam_Custom.exe.orig", tse / "Bin" / "SeriousSam_Custom.exe"
        if orig.is_file() and exe.is_file():
            b = exe.read_bytes()
            pe = int.from_bytes(b[0x3C:0x40], "little")
            flagged = bytearray(orig.read_bytes())
            at = pe + 4 + 18
            flagged[at] |= 0x20
            if bytes(flagged) == b:
                shutil.copy2(orig, exe)
                self.log("SeriousSam_Custom.exe: its original back")
        for f in (tse / "Bin" / "Plugins").glob("UltraSam.*"):
            f.unlink()
        for f in (tse / "Scripts" / "CustomOptions").glob("UltraSam.*"):
            f.unlink()
        shutil.rmtree(tse / "Sounds" / "UltraSam", ignore_errors=True)
        kept = {}
        if keep_records and mod.is_dir():
            for name in PLAYER_FILES:
                if (mod / name).is_file():
                    kept[name] = (mod / name).read_bytes()
        shutil.rmtree(mod, ignore_errors=True)
        if kept:
            mod.mkdir(parents=True, exist_ok=True)
            for name, data in kept.items():
                (mod / name).write_bytes(data)
            self.log("kept: " + ", ".join(kept))
        link = record.get("shortcut")
        if link and Path(link).is_file():
            Path(link).unlink()
        self.restore_settings(tse)
        self.log(f"UltraSam uninstalled from {tse}")
        self.stage("uninstalled", 1.0)


# ---------------------------------------------------------------- the window

class Window:
    def __init__(self, payload: Path, update: dict = None, steam: str = None):
        import tkinter as tk
        from tkinter import ttk
        self.tk, self.ttk = tk, ttk
        self.payload = payload
        self.lang = system_lang()
        self.q = queue.Queue()
        self.busy = False
        self.root = tk.Tk()
        try:
            self.root.iconbitmap(default=str(payload / ICON))
        except tk.TclError:
            pass
        self.root.minsize(640, 520)
        self.games = looked(find_games, NO_GAMES, steam)
        tse0 = self.games["tse"][0]
        uk0 = self.games["uk"][0]
        # (a checked version Steam downloaded: it, rather than an installed one not checked)
        if self.games["uk_depot"] and (uk0 is None or self.games["uk"][1] not in UK_CHECKED):
            uk0 = self.games["uk_depot"]
        self.v_tse = tk.StringVar(value=str(tse0) if tse0 else "")
        self.v_uk = tk.StringVar(value=str(uk0) if uk0 else "")
        self.v_laa = tk.BooleanVar(value=True)
        self.v_link = tk.BooleanVar(value=True)
        self.v_cp = tk.BooleanVar(value=True)
        self.v_rebuild = tk.BooleanVar(value=False)
        # (the record of an UltraSam in the chosen game: an update - or None)
        self.inst = None
        self.build()
        self.v_tse.trace_add("write", lambda *_: self.refresh())
        self.v_uk.trace_add("write", lambda *_: self.refresh())
        self.refresh()
        self.root.after(100, self.poll)
        if update:
            self.by_itself(update)

    def by_itself(self, update: dict):
        """from the game's menu: the folders known, nothing asked; trouble - and the window's the usual one, to go on by hand"""
        tse = update["tse"]
        was = installed(tse) or {}
        self.v_tse.set(str(tse))
        if is_uk(Path(was.get("ultrakill") or "?")):
            self.v_uk.set(was["ultrakill"])
        uk = Path(self.v_uk.get().strip() or was.get("ultrakill") or "?")
        # (what he chose then: the 4 GB flag as it was, his shortcut let be; a Classics Patch not known - his own, perhaps a newer one)
        opts = {"laa": bool(was.get("laa")), "shortcut": False, "cp_over": False, "rebuild": False}

        def job(inst):
            inst.stage("s_wait", 0.0)
            if not wait_gone(update["pid"], 60):
                raise Abort("running")
            inst.install(tse, uk, opts)
            exe = Path(update["start"]) if update["start"] else tse / "Bin" / "SeriousSam_Custom.exe"
            inst.log(f"starting {exe}")
            self.post("stage", "s_start", 1.0)
            start_game(exe)
            self.post("gone")
            return ""
        # (in front of whatever the game leaves behind it)
        self.root.attributes("-topmost", True)
        self.root.after(1500, lambda: self.root.attributes("-topmost", False))
        self.root.focus_force()
        self.run(job)

    def t(self, key, /, **kw):
        return say(self.lang, key, **kw)

    def build(self):
        tk, ttk = self.tk, self.ttk
        r = self.root
        pad = {"padx": 12, "pady": 4}
        self.w = {}
        head = ttk.Frame(r)
        head.pack(fill="x", padx=12, pady=(10, 0))
        ttk.Label(head, text=f"UltraSam {VERSION}", font=("Segoe UI", 16, "bold")).pack(side="left")
        self.w["lang"] = ttk.Button(head, width=9, command=self.switch_lang)
        self.w["lang"].pack(side="right")
        top = ttk.Frame(r)
        top.pack(fill="x", **pad)
        self.w["intro"] = ttk.Label(top, wraplength=610, justify="left")
        self.w["intro"].pack(side="left", fill="x", expand=True)
        for key, var in (("tse", self.v_tse), ("uk", self.v_uk)):
            f = ttk.LabelFrame(r)
            f.pack(fill="x", **pad)
            self.w[key + "_frame"] = f
            row = ttk.Frame(f)
            row.pack(fill="x", padx=6, pady=2)
            ttk.Entry(row, textvariable=var).pack(side="left", fill="x", expand=True)
            self.w[key + "_browse"] = ttk.Button(row, command=lambda v=var: self.pick(v))
            self.w[key + "_browse"].pack(side="right", padx=(6, 0))
            self.w[key + "_state"] = ttk.Label(f)
            self.w[key + "_state"].pack(anchor="w", padx=6, pady=(0, 4))
        opts = ttk.Frame(r)
        opts.pack(fill="x", **pad)
        self.w["inst_state"] = ttk.Label(opts, wraplength=610, justify="left")
        self.w["cp_state"] = ttk.Label(opts)
        self.w["cp_state"].pack(anchor="w")
        self.w["cp_over"] = ttk.Checkbutton(opts, variable=self.v_cp)
        self.w["laa"] = ttk.Checkbutton(opts, variable=self.v_laa)
        self.w["laa"].pack(anchor="w")
        self.w["shortcut"] = ttk.Checkbutton(opts, variable=self.v_link)
        self.w["shortcut"].pack(anchor="w")
        self.w["rebuild"] = ttk.Checkbutton(opts, variable=self.v_rebuild)
        prog = ttk.Frame(r)
        prog.pack(fill="x", **pad)
        self.w["stage"] = ttk.Label(prog)
        self.w["stage"].pack(anchor="w")
        self.bar = ttk.Progressbar(prog, maximum=1000)
        self.bar.pack(fill="x", pady=2)
        # (the buttons' room taken before the log's: a window taller than its screen - a small one, its text at 150 % - lost them past its
        # edge; the log gives way instead)
        btns = ttk.Frame(r)
        btns.pack(side="bottom", fill="x", **pad)
        self.w["close"] = ttk.Button(btns, command=self.close)
        self.w["close"].pack(side="right")
        self.w["uninstall"] = ttk.Button(btns, command=self.do_uninstall)
        self.w["uninstall"].pack(side="right", padx=6)
        self.w["install"] = ttk.Button(btns, command=self.do_install)
        self.w["install"].pack(side="right")
        self.w["admin"] = ttk.Button(btns, command=self.as_admin)
        self.w["console"] = ttk.Button(btns, command=self.open_console)
        logf = ttk.Frame(r)
        logf.pack(fill="both", expand=True, **pad)
        self.logbox = tk.Text(logf, height=8, wrap="word", state="disabled", font=("Consolas", 8))
        sb = ttk.Scrollbar(logf, command=self.logbox.yview)
        self.logbox.configure(yscrollcommand=sb.set)
        self.logbox.pack(side="left", fill="both", expand=True)
        sb.pack(side="right", fill="y")
        self.root.protocol("WM_DELETE_WINDOW", self.close)
        self.texts()

    def texts(self):
        self.root.title(self.t("title"))
        self.w["intro"].configure(text=self.t("intro"))
        self.w["lang"].configure(text=self.t("lang"))
        self.w["tse_frame"].configure(text=self.t("tse"))
        self.w["uk_frame"].configure(text=self.t("uk"))
        for k in ("tse_browse", "uk_browse"):
            self.w[k].configure(text=self.t("browse"))
        for k in ("laa", "shortcut", "install", "uninstall", "close", "cp_over", "rebuild"):
            self.w[k].configure(text=self.t(k))
        self.w["admin"].configure(text=self.t("as_admin"))
        self.w["console"].configure(text=self.t("open_console"))
        self.refresh()

    def switch_lang(self):
        self.lang = "en" if self.lang == "ru" else "ru"
        self.texts()

    def pick(self, var):
        from tkinter import filedialog
        d = filedialog.askdirectory(initialdir=var.get() or None)
        if d:
            var.set(str(Path(d)))

    def refresh(self):
        tse, uk = self.v_tse.get().strip(), self.v_uk.get().strip()
        ok_tse, ok_uk = is_tse(Path(tse)) if tse else False, is_uk(Path(uk)) if uk else False
        if not tse:
            s = self.t("not_found")
        elif not ok_tse:
            s = self.t("bad_tse")
        else:
            how = self.games["tse"][1] if self.games["tse"][0] and Path(tse) == self.games["tse"][0] else "✓"
            s = self.t("found", how=how)
        self.w["tse_state"].configure(text=s)
        if not uk:
            s = self.t("not_found")
        elif not ok_uk:
            s = self.t("bad_uk")
        else:
            b = looked(uk_build, "", Path(uk))
            s = self.t("uk_depot") if b == "depot" else self.t("uk_checked", b=b) if b in UK_CHECKED \
                else self.t("uk_other", b=b or "?")
        self.w["uk_state"].configure(text=s)
        self.w["cp_over"].pack_forget()
        if ok_tse:
            cp = looked(classics_patch, "?", Path(tse), self.payload)
            self.w["cp_state"].configure(text=self.t("cp_ok") if cp == "ok" else self.t("cp_missing") if cp == "missing"
                                         else self.t("cp_old", old=cp) if cp != "?" else self.t("cp_other"))
            if cp == "?":
                self.w["cp_over"].pack(anchor="w", after=self.w["cp_state"])
        else:
            self.w["cp_state"].configure(text="")
        # (UltraSam there already: an update - said so, the button "Update", the files from ULTRAKILL made again if asked)
        self.inst = installed(Path(tse)) if ok_tse else None
        self.w["inst_state"].pack_forget()
        self.w["rebuild"].pack_forget()
        if self.inst is not None:
            old = self.inst.get("version")
            self.w["inst_state"].configure(text=self.t("installed", old=old) if old else self.t("installed_any"))
            self.w["inst_state"].pack(anchor="w", before=self.w["cp_state"])
            self.w["rebuild"].pack(anchor="w", after=self.w["shortcut"])
        state = "normal" if ok_tse and ok_uk and not self.busy else "disabled"
        self.w["install"].configure(state=state, text=self.t("update" if self.inst is not None else "install"))
        self.w["uninstall"].configure(state="normal" if ok_tse and not self.busy else "disabled")
        self.w["close"].configure(state="disabled" if self.busy else "normal")

    def add_log(self, text):
        self.logbox.configure(state="normal")
        self.logbox.insert("end", text + "\n")
        self.logbox.see("end")
        self.logbox.configure(state="disabled")

    def post(self, *msg):
        self.q.put(msg)

    def poll(self):
        try:
            while True:
                msg = self.q.get_nowait()
                kind = msg[0]
                if kind == "log":
                    self.add_log(msg[1])
                elif kind == "stage":
                    key, frac = msg[1], msg[2]
                    self.bar["value"] = int(frac * 1000)
                    if key in TEXTS[self.lang]:
                        extra = "  " + self.t("minutes") if key == "s_assets" else ""
                        self.w["stage"].configure(text=self.t(key) + extra)
                elif kind == "gone":
                    self.root.after(1500, self.root.destroy)
                    return
                elif kind == "end":
                    self.end(*msg[1:])
        except queue.Empty:
            pass
        self.root.after(100, self.poll)

    def end(self, ok, text, extra=None):
        from tkinter import messagebox
        self.busy = False
        self.refresh()
        self.w["stage"].configure(text=text.split("\n")[0])
        if extra == "admin":
            self.w["admin"].pack(side="left")
        if extra == "console":
            self.w["console"].pack(side="left")
            try:
                self.root.clipboard_clear()
                self.root.clipboard_append("download_depot " + " ".join(UK_DEPOT))
            except Exception:
                pass
        (messagebox.showinfo if ok else messagebox.showerror)(self.t("title"), text)

    def run(self, job):
        def worker():
            inst = None
            try:
                inst = Installer(self.payload, self.post)
                text = job(inst)
                self.post("end", True, text)
            except Abort as e:
                extra = "admin" if e.key == "no_write" else "console" if e.key == "uk_failed" else None
                if inst:
                    inst.log(f"stopped: {e.key} {e.kw}")
                self.post("end", False, self.t(e.key, **e.kw), extra)
            except Exception as e:
                tb = traceback.format_exc()
                if inst:
                    inst.log(tb)
                self.post("end", False, self.t("failed", e=e, log=inst.log_path if inst else "?"))
        self.busy = True
        self.refresh()
        self.w["admin"].pack_forget()
        self.w["console"].pack_forget()
        threading.Thread(target=worker, daemon=True).start()

    def do_install(self):
        tse, uk = Path(self.v_tse.get().strip()), Path(self.v_uk.get().strip())
        opts = {"laa": self.v_laa.get(), "shortcut": self.v_link.get(), "cp_over": self.v_cp.get(),
                "rebuild": self.inst is not None and self.v_rebuild.get()}
        update = self.inst is not None

        def job(inst):
            inst.install(tse, uk, opts)
            return self.t("updated" if update else "done")
        self.run(job)

    def do_uninstall(self):
        from tkinter import messagebox
        tse = Path(self.v_tse.get().strip())
        if not messagebox.askyesno(self.t("title"), self.t("confirm_uninstall", d=tse)):
            return
        keep = messagebox.askyesno(self.t("title"), self.t("keep_records"))

        def job(inst):
            inst.uninstall(tse, keep)
            return self.t("uninstalled")
        self.run(job)

    def as_admin(self):
        args = " ".join(f'"{a}"' for a in sys.argv[1:])
        exe = sys.executable
        if not FROZEN:
            args = f'-I "{Path(__file__).resolve()}" ' + args
        ctypes.windll.shell32.ShellExecuteW(None, "runas", exe, args, None, 1)
        self.root.destroy()

    def open_console(self):
        os.startfile("steam://open/console")

    def close(self):
        if not self.busy:
            self.root.destroy()


def update_args(argv):
    """--update <the game's folder> --wait <its process> --start <its exe>, or None. Every version out there since 1.1 starts the next
    one's setup by this very line (plugin/Source/Update/Update.cpp: Go): what these mean never changes; one not known is passed by"""
    def after(name):
        i = argv.index(name) + 1 if name in argv else 0
        return argv[i] if 0 < i < len(argv) else ""
    if not after("--update"):
        return None
    return {"tse": Path(after("--update")), "pid": int(after("--wait") or 0), "start": after("--start")}


def cli(argv, payload):
    """the same work without the window - for tests: its log on stdout.
    --install <TSE folder> [--uk <ULTRAKILL folder>] [--no-laa] [--no-shortcut] [--cp-over] [--rebuild-assets]
    --uninstall <TSE folder> [--keep-records]"""
    import argparse
    ap = argparse.ArgumentParser(prog="UltraSamSetup")
    ap.add_argument("--install", default="")
    ap.add_argument("--uninstall", default="")
    ap.add_argument("--uk", default="")
    ap.add_argument("--payload", default="")
    ap.add_argument("--no-laa", action="store_true")
    ap.add_argument("--no-shortcut", action="store_true")
    ap.add_argument("--cp-over", action="store_true")
    ap.add_argument("--keep-records", action="store_true")
    ap.add_argument("--rebuild-assets", action="store_true")
    a = ap.parse_args(argv)

    def post(kind, *rest):
        if kind == "log":
            print(rest[0], flush=True)
        elif kind == "stage":
            print(f"[{int(rest[1] * 100):3d} %] {rest[0]}", flush=True)
    inst = Installer(payload, post)
    try:
        if a.uninstall:
            inst.uninstall(Path(a.uninstall), a.keep_records)
        else:
            uk = Path(a.uk) if a.uk else find_games()["uk"][0]
            inst.install(Path(a.install), uk, {"laa": not a.no_laa, "shortcut": not a.no_shortcut, "cp_over": a.cp_over,
                                               "rebuild": a.rebuild_assets})
    except Abort as e:
        print("STOPPED: " + say("en", e.key, **e.kw), flush=True)
        return 1
    return 0


def main():
    argv = sys.argv[1:]
    import build_assets
    build_assets.utf8_out()
    if "--step" in argv:
        # (one asset step: the build's own process for it)
        return build_assets.main(argv)
    payload = HERE / "payload"
    if "--payload" in argv:
        payload = Path(argv[argv.index("--payload") + 1])
    if not (payload / "ClassicsPatch" / CP_ZIP).is_file():
        print(f"no payload in {payload}", file=sys.stderr)
        if "--install" not in argv and "--uninstall" not in argv:
            # (the exe taken out of the archive alone: no window would come up, nothing said)
            ctypes.windll.user32.MessageBoxW(None, TEXTS[system_lang()]["no_payload"], f"UltraSam {VERSION}", 0x10)
        return 2
    if "--install" in argv or "--uninstall" in argv:
        return cli(argv, payload)
    try:
        ctypes.windll.shcore.SetProcessDpiAwareness(1)
    except Exception:
        pass
    w = Window(payload, update_args(argv), argv[argv.index("--steam") + 1] if "--steam" in argv else None)
    if "--lang" in argv:
        w.lang = argv[argv.index("--lang") + 1]
        w.texts()
    if "--tse" in argv:
        # (the game's folder chosen beforehand - a copy, for tests and pictures)
        w.v_tse.set(argv[argv.index("--tse") + 1])
    if "--shot" in argv:
        # (a picture of the window, then gone - for the owner and the docs)
        shot = argv[argv.index("--shot") + 1]

        def grab():
            from PIL import ImageGrab
            r = w.root
            r.update()
            x, y = r.winfo_rootx(), r.winfo_rooty()
            ImageGrab.grab(bbox=(x, y, x + r.winfo_width(), y + r.winfo_height()), all_screens=True).save(shot)
            r.destroy()
        # (over every other window while it's taken: the grab is of the screen)
        w.root.attributes("-topmost", True)
        w.root.after(1500, grab)
    w.root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
