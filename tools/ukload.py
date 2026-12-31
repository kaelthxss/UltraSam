#!/usr/bin/env python3
"""ULTRAKILL's biggest bundles read from their unpacked files when the build asks (tools/build_assets.py sets US_RAW: the
folder they're unpacked into by tools/unbundle.py). UnityPy loads a bundle by unpacking all of it into memory, twice
over: the models' bundle is 1 GB unpacked, and a step loading it with the textures' took 4 GB - several steps at once
ran out of memory, and a player's PC may have 8 GB. A serialized file opened from the disk UnityPy reads as it needs it:
the same step, 0.8 GB, the same files out to the byte.
Imported by the build before a step runs: it swaps UnityPy.load for one that turns those bundles' paths into their
files' (unpacked there the first time - one process at a time - if the build hasn't yet). Without US_RAW nothing changes.
And UnityPy without FMOD: its converters' package imports FMOD's toolkit for the sound as soon as any of them is used - a
texture's too. The sound is read by our fsb5.py, and the setup carries no FMOD (D-052): an empty module in its place.
"""
import os
import sys
import time
import types
from pathlib import Path

sys.modules.setdefault("fmod_toolkit", types.ModuleType("fmod_toolkit"))
import UnityPy  # noqa: E402

import unbundle  # noqa: E402

# (the ones worth it: the rest are small enough whole - or mostly sound the steps don't read, other_assets_all's)
UNPACK = ("models.bundle", "textures.bundle", "shaders.bundle")
_load = UnityPy.load


def raw_dir(bundle: Path) -> Path:
    return Path(os.environ["US_RAW"]) / bundle.name.replace(".bundle", "")


def unpacked(bundle: Path) -> list:
    """the bundle's files, unpacked into US_RAW if they aren't yet"""
    d = raw_dir(bundle)
    done = d / ".done"
    if not done.exists():
        d.parent.mkdir(parents=True, exist_ok=True)
        lock = d.parent / (d.name + ".lock")
        while True:
            try:
                os.close(os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY))
                break
            except FileExistsError:
                if done.exists():
                    break
                # (a process that died unpacking: its lock taken over)
                try:
                    if time.time() - lock.stat().st_mtime > 300:
                        lock.unlink()
                except OSError:
                    pass
                time.sleep(0.25)
        try:
            if not done.exists():
                unbundle.unbundle(bundle, d)
                done.write_text("unpacked from " + str(bundle), encoding="utf-8")
        finally:
            try:
                lock.unlink()
            except OSError:
                pass
    return [str(p) for p in sorted(d.iterdir()) if p.name != ".done"]


def load(*args, **kw):
    files = []
    for a in args:
        p = Path(a) if isinstance(a, (str, os.PathLike)) else None
        if p is not None and p.name in UNPACK and p.is_file():
            files += unpacked(p)
        else:
            files.append(a)
    return _load(*files, **kw)


if os.environ.get("US_RAW"):
    UnityPy.load = load
