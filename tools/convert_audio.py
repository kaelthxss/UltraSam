#!/usr/bin/env python3
"""Batch-convert extracted ULTRAKILL audio to WAV files Serious Engine 1 can load.

Usage:
    python tools/convert_audio.py assets_src/ultrakill/Audio assets_build/Sounds
    python tools/convert_audio.py IN OUT --rate 22050 --stereo

Defaults: PCM 16-bit, 44100 Hz, mono (mono is required for positional 3D sounds).
Requires ffmpeg on PATH. Output folder layout mirrors the input. Every output is cleaned to the plain RIFF/fmt/data
layout Serious Engine accepts (no LIST/INFO chunk).
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

AUDIO_EXT = {".wav", ".ogg", ".mp3", ".flac", ".aiff", ".aif", ".m4a"}


def clean_wave(path: Path) -> bool:
    """Rewrite a WAV as Serious Engine reads it: RIFF, WAVE, a 16-byte "fmt ", "data" - nothing else. ffmpeg adds a
    LIST/INFO chunk (its encoder tag) and SE1 refuses the file: "Chunk ID validation failed" (found 2026-10-17; SeriousHL's
    installer cleans Half-Life's waves the same way, Write-CleanWave)."""
    b = path.read_bytes()
    if len(b) < 12 or b[:4] != b"RIFF" or b[8:12] != b"WAVE":
        return False
    fmt = data = None
    i = 12
    while i + 8 <= len(b):
        cid = b[i:i + 4]
        size = int.from_bytes(b[i + 4:i + 8], "little")
        body = b[i + 8:i + 8 + size]
        if cid == b"fmt " and size >= 16:
            fmt = body[:16]
        elif cid == b"data":
            data = body
        i += 8 + size + (size & 1)
    if fmt is None or data is None or int.from_bytes(fmt[:2], "little") != 1:  # PCM only
        return False
    pad = b"\0" if len(data) & 1 else b""
    out = (b"RIFF" + (4 + 8 + 16 + 8 + len(data) + len(pad)).to_bytes(4, "little") + b"WAVE"
           + b"fmt " + (16).to_bytes(4, "little") + fmt + b"data" + len(data).to_bytes(4, "little") + data + pad)
    path.write_bytes(out)
    return True


def convert(src: Path, dst: Path, rate: int, channels: int) -> bool:
    dst.parent.mkdir(parents=True, exist_ok=True)
    cmd = [
        "ffmpeg", "-y", "-loglevel", "error", "-i", str(src),
        "-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact",
        "-acodec", "pcm_s16le", "-ar", str(rate), "-ac", str(channels),
        str(dst),
    ]
    # (no console of its own: the installer runs this with none - a window would flash up for each sound. ffmpeg writes in UTF-8 whatever
    # the Windows: read as the system's code page, its word on a file in "C:\Users\Иван" ended in a decoding error of ours instead)
    result = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace",
                            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if result.returncode != 0:
        print(f"FAIL {src}: {result.stderr.strip()}", file=sys.stderr)
        return False
    if not clean_wave(dst):
        print(f"FAIL {dst}: not a PCM wave to clean", file=sys.stderr)
        return False
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("input", type=Path, help="folder with extracted audio")
    parser.add_argument("output", type=Path, help="destination folder for .wav files")
    parser.add_argument("--rate", type=int, default=44100, choices=[11025, 22050, 44100])
    parser.add_argument("--stereo", action="store_true", help="keep 2 channels (not for 3D sounds)")
    args = parser.parse_args()

    if shutil.which("ffmpeg") is None:
        print("ffmpeg not found on PATH", file=sys.stderr)
        return 2
    if not args.input.is_dir():
        print(f"input folder not found: {args.input}", file=sys.stderr)
        return 2

    channels = 2 if args.stereo else 1
    files = [p for p in args.input.rglob("*") if p.suffix.lower() in AUDIO_EXT]
    ok = 0
    for src in files:
        dst = args.output / src.relative_to(args.input).with_suffix(".wav")
        if convert(src, dst, args.rate, channels):
            ok += 1
    print(f"converted {ok}/{len(files)} files -> {args.output}")
    return 0 if ok == len(files) else 1


if __name__ == "__main__":
    sys.exit(main())
