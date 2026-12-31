#!/usr/bin/env python3
"""Take ULTRAKILL's music out of the player's own copy (D-002: never into git or a release) for our levels' tracks.

    python tools/extract_ultrakill_music.py [--game "<ULTRAKILL folder>"] [--out assets_build/Sounds/UltraSam/Music]

Each track is a pair from one ULTRAKILL level, as its MusicManager plays them: the battle version (<id>.ogg) and the
calm one (<id>_Clean.ogg) - one length, started together, only their volumes crossing (plugin/Source/Feel/Music.h).
A few have no calm one (a boss's, a last phase): the battle version alone. The menu's theme: Menu.ogg.

The clips are read with UnityPy (its FMOD decodes Unity's audio) to assets_src/ultrakill/Music/*.wav, then made
Ogg Vorbis (ffmpeg, q5, 44.1 kHz stereo; MONO's mono) - Sam streams his own music as .ogg, a few MB a track instead
of 30.
Which clip is which song: ULTRAKILL's own soundtrack list (its SoundtrackSong assets: level, song name, clips).
"""
import argparse
import os
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"

# our id -> (bundle, battle clip, calm clip or None, ULTRAKILL's song name)
TRACKS = {
    "0-1": ("music_assets_layer0", "0-1", "0-1 Clean", "Into the Fire"),
    "0-2": ("music_assets_layer0", "0-2", "0-2 Clean", "Unstoppable Force"),
    "0-E_Cold": ("music_assets_", "0-E Cold", "layere:0-E Cold Clean", "A Heart of Cold"),
    "0-E_Hot": ("music_assets_layere", "0-E Hot", "0-E Hot Clean", "Dead Heat Pulse (A Heart of Cold)"),
    "1-1": ("music_assets_layer1", "1-1", "1-1 Clean", "A Shattered Illusion"),
    "1-2_Noise": ("music_assets_layer1", "1-2 Noise Battle", "1-2 Noise Clean",
                  "A Complete and Utter Destruction of the Senses"),
    # (1-2's dark part left out: its two clips' Vorbis - 22050 Hz, one block size - has a setup libvorbis didn't give us in any
    # of its modes (tools/fsb5.py); no level of ours plays it)
    "1-3": ("music_assets_layer1", "1-3", "1-3 Clean", "Castle Vein"),
    "1-E_Jazz": ("music_assets_layere", "1-E Jazz", "1-E Jazz Clean", "A Part Falling"),
    "1-E_Ambiance": ("music_assets_layere", "1-E Ambiance", "1-E Ambiance Clean", "An Absence"),
    "2-1": ("music_assets_layer2", "2-1", "2-1 Clean", "Cold Winds"),
    "2-2": ("music_assets_layer2", "2-2", "2-2 Clean", "Requiem"),
    "2-3": ("music_assets_layer2", "2-3", "2-3 Clean", "Panic Betrayer"),
    "3-1_Guts": ("music_assets_layer3", "3-1 Guts", "3-1 Guts Clean", "Guts"),
    "3-1_Glory": ("music_assets_layer3", "3-1 Glory", "3-1 Glory Clean", "Glory"),
    # Greed (layer 4): its desert, its pyramid - the Egyptian ones (the owner: on the First Encounter's levels)
    "4-1": ("campaign_scenes_level4-1", "4-1", "layer4:4-1 Clean", "Dune Eternal"),
    "4-2": ("music_assets_layer4", "4-2", "4-2 Clean", "Sands of Tide"),
    "4-3_Phase1": ("music_assets_layer4", "4-3 Phase 1", "4-3 Phase 1 Clean", "Dancer in the Darkness (phase 1)"),
    "4-3_Phase2": ("music_assets_layer4", "4-3 Phase 2", "4-3 Phase 2 Clean", "Dancer in the Darkness (phase 2)"),
    "4-3_Phase3": ("music_assets_layer4", "4-3 Phase 3", None, "Dancer in the Darkness (phase 3)"),
    "4-4": ("campaign_scenes_level4-4", "V2 4-4", None, "Duel (Versus Reprise)"),
    "5-1": ("music_assets_layer5", "5-1", None, "Deep Blue"),
    "5-3": ("music_assets_layer5", "5-3", "5-3 Clean", "Death Odyssey"),
    "5-3_Aftermath": ("music_assets_layer5", "5-3 Aftermath", "5-3 Aftermath Clean", "Death Odyssey Aftermath"),
    "6-1": ("music_assets_layer6", "6-1", "6-1 Clean", "Altars of Apostasy"),
    "7-1": ("music_assets_layer7", "7-1", "7-1 Clean", "The World Looks Red"),
    "7-2": ("music_assets_layer7", "7-2", "7-2 Clean", "Hear! The Siren Song Call of Death"),
    "7-2_Intro": ("music_assets_layer7", "7-2 Intro Battle", "7-2 Intro Clean", "Do Robots Dream of Eternal Sleep?"),
    "7-3": ("music_assets_layer7", "7-3", "7-3 Clean", "Danse Macabre"),
    "8-1": ("music_assets_layer8", "8-1", "8-1 Clean", "Spiral Out (Keep Going)"),
    "8-1_Intro": ("music_assets_layer8", "8-1 Intro", "8-1 Intro Clean", "In Absentia"),
    "8-2": ("music_assets_layer8", "8-2", "8-2 Clean", "No Devil Lived On"),
    "8-2_Shopping": ("music_assets_layer8", "8-2 Shopping", "8-2 Shopping Clean", "No Devil Lived On (Shopping Ver.)"),
    "8-3": ("music_assets_layer8", "8-3", "8-3 Clean", "The Shattering Circle"),
    "8-3_Intro": ("music_assets_layer8", "8-3 Intro", "8-3 Intro Clean", "The Break (Crimson Glass deComposition)"),
    "P-2": ("music_assets_layerp", "P-2", "P-2 Clean", "Tenebre Rosso Sangue"),
    "Menu": ("specialscenes_scenes_mainmenu", "Theme on Piano and Horns", None, "Theme on Piano and Horns (main menu)"),
    # its bosses' (the owner, 2026-10-20: Sam's boss bars get boss tracks - Music.txt's boss: lines): battle only
    "1-4_Versus": ("campaign_scenes_level1-4", "V2 1-4", None, "Versus (V2, 1-4)"),
    "2-4_Minos": ("campaign_scenes_level2-4", "Minos Corpse A", None, "Minos's corpse (2-4)"),
    "3-2_Gabriel": ("campaign_scenes_level3-2", "Gabriel 3-2", None, "Gabriel (3-2)"),
    "5-4_Leviathan": ("campaign_scenes_level5-4", "Leviathan A", None, "Leviathan (5-4)"),
    "6-2_Gabriel": ("campaign_scenes_level6-2", "Gabriel 6-2", None, "Gabriel (6-2)"),
    "P-1_MinosPrime": ("campaign_scenes_levelp-1", "Minos Prime", None, "Minos Prime (P-1)"),
    "P-2_Sisyphus": ("campaign_scenes_levelp-2", "Sisyphus Prime", None, "Sisyphus Prime (P-2)"),
    # (the owner, 2026-11-29: "Mirror Rim - somewhere"; its loop, the Mirror Reaper's fight in 8-2)
    "8-2_MirrorReaper": ("campaign_scenes_level8-2", "Mirror Reaper", None, "Mirror Rim (the Mirror Reaper, 8-2)"),
    # the shop's own (the owner, 2026-11-29: its ScreenZone's "Music" source in every level's FirstRoom - played in its
    # zone, not by Music.txt: plugin/Source/Weapons/Shop.cpp)
    "Shop": ("campaign_scenes_level0-1", "shopmusic", None, "the shop's music (shopmusic)"),
}

# Mono ones: played off their own speed (the shop's: its pitch from 0 to 1 and back). Sam's mixer can't take a stereo
# stream so: a step that isn't whole asks its decoder for half a stereo frame now and then, Vorbis gives none of it, and a
# looped sound's "decode it again and again" never ends (SoundMixer.cpp - the game hung as the shop's music came on,
# 2026-11-29). A mono one is always asked whole frames. (ULTRAKILL's shop music is a 3D source: one point - mono anyway)
MONO = {"Shop"}


def bundle_of(default: str, clip: str) -> tuple[str, str]:
    """A clip in another bundle than the track's: "layer4:<clip>" (music_assets_layer4)."""
    if ":" in clip:
        layer, name = clip.split(":", 1)
        return f"music_assets_{layer}", name
    return default, clip


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--wav", default="assets_src/ultrakill/Music")
    ap.add_argument("--out", default="assets_build/Sounds/UltraSam/Music")
    ap.add_argument("--only", nargs="*", help="track ids")
    args = ap.parse_args()
    import UnityPy

    import fsb5

    aa = Path(args.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    wav, out = Path(args.wav), Path(args.out)
    wav.mkdir(parents=True, exist_ok=True)
    out.mkdir(parents=True, exist_ok=True)
    # what's wanted from each bundle: clip name -> our file names
    want: dict[str, dict[str, list[str]]] = {}
    for tid, (bundle, battle, calm, _song) in TRACKS.items():
        if args.only and tid not in args.only:
            continue
        for clip, name in ((battle, tid), (calm, tid + "_Clean")):
            if clip is None:
                continue
            b, c = bundle_of(bundle, clip)
            want.setdefault(b, {}).setdefault(c, []).append(name)
    missing = []
    # (the encoding - a minute of one core a track - several at once, as the clips come out)
    pool = ThreadPoolExecutor(max_workers=max(2, min(4, (os.cpu_count() or 2) // 2)))
    jobs = []
    for b, clips in want.items():
        env = UnityPy.load(str(aa / (b + ".bundle")))
        found = set()
        for o in env.objects:
            if o.type.name != "AudioClip":
                continue
            d = o.read()
            if d.m_Name not in clips or d.m_Name in found:
                continue
            found.add(d.m_Name)
            data = fsb5.wav(d)
            for name in clips[d.m_Name]:
                (wav / f"{name}.wav").write_bytes(data)
                jobs.append(pool.submit(ffmpeg, ["-i", str(wav / f"{name}.wav"), "-ar", "44100",
                                                 "-ac", "1" if name in MONO else "2", "-c:a",
                                                 "libvorbis", "-q:a", "5", str(out / f"{name}.ogg")],
                                        f"{name}.ogg <- {b}: {d.m_Name}"))
        missing += [f"{b}: {c}" for c in clips if c not in found]
    for j in jobs:
        j.result()
    # a pair one length to the sample (a few are a few samples apart - looped, they'd drift): the calm one to the battle's
    for tid, (_b, _battle, calm, _song) in TRACKS.items():
        if calm is None or (args.only and tid not in args.only):
            continue
        n, n2 = samples(out / f"{tid}.ogg"), samples(out / f"{tid}_Clean.ogg")
        if n == n2:
            continue
        ffmpeg(["-i", str(wav / f"{tid}_Clean.wav"), "-af", f"aresample=44100,apad=whole_len={n},atrim=end_sample={n}",
                "-ac", "2", "-c:a", "libvorbis", "-q:a", "5", str(out / f"{tid}_Clean.ogg")], "")
        print(f"{tid}_Clean.ogg: {n2} -> {samples(out / f'{tid}_Clean.ogg')} samples (its battle one's {n})")
    pool.shutdown()
    for m in missing:
        print("MISSING", m)
    return 1 if missing else 0


def ffmpeg(args, done):
    # (no console of its own: the installer runs this with none - a window would flash up for each track)
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"] + args, check=True,
                   creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if done:
        print(done, flush=True)


def samples(path: Path) -> int:
    """an Ogg Vorbis file's length in samples: its last page's granule position (what ffprobe's duration_ts says - the
    installer carries no ffprobe)"""
    b = path.read_bytes()
    i = b.rfind(b"OggS")
    while i >= 0:
        g, = struct.unpack_from("<q", b, i + 6)
        if g >= 0:
            return g
        i = b.rfind(b"OggS", 0, i)
    raise ValueError(f"{path}: no Ogg page with a granule position")


if __name__ == "__main__":
    sys.exit(main())
