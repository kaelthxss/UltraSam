#!/usr/bin/env python3
"""ULTRAKILL's HUD pictures and font out of the player's own copy, for UltraSam's HUD (D-002: never into git or a release;
drawn by the plugin, Hud/Hud.cpp and Hud/Style.cpp).

    <ukvenv>\\Scripts\\python.exe -I tools/extract_hud.py [--game "<ULTRAKILL folder>"] [--out assets_build/Mods/UltraSam/Hud]

Reads ULTRAKILL's Addressables bundles read-only with UnityPy. Writes, as 32-bit TGAs (rows top-down):
  Rank0.tga .. Rank7.tga - the style ranks' sprites RankD .. RankU (its StyleHUD's), each on its whole sprite rect
                           (300 x 100, the picture where the sprite has it);
  Icon_Piercer.tga, Icon_PiercerGlow.tga, Icon_Marksman.tga, Icon_MarksmanGlow.tga - the revolvers' weapon icons
                           (its WeaponDescriptors Revolver Pierce / Revolver Ricochet: SingleRevolver, RevolverSpecial and
                           their glows), white - tinted by the plugin with the variant's colour;
  Icon_Feedbacker.tga    - the Feedbacker's arm icon (its HudController's fistIcons: ArmFeedbacker); Icon_Knuckleblaster,
                           Icon_Whiplash - the Knuckleblaster's and the Whiplash's (ArmKnuckleblaster, ArmWhiplash);
  Ring.tga               - the crosshair HUD's ring (its Crosshair's circles: circlemedium, crossHairHud 2 - its default);
  Round_Large.tga, Round_Small.tga, Round_Meter.tga, Round_MeterLeft.tga, Round_MeterRight.tga, Round_Anti.tga - its
                           panels' and bars' rounded sprites (Round_FillLarge, Round_FillSmall, Round_Meter, Round_MeterLeft,
                           Round_MeterRight, Round_AntiHealth), white - drawn 9-sliced by the plugin (the audit, 2026-10-20);
  Font.tga, Font.txt     - its HUD font, TextMeshPro's VCR_OSD_MONO_1: the atlas as plain coverage (white, the alpha
                           from its signed distance: the edge at 0.5, soft over 1.5 atlas pixels), and "usfn 1",
                           "face <point size> <line height> <ascent> <descent> <atlas w> <atlas h>", one line a character:
                           "c <unicode> <x> <y> <w> <h> <bearing x> <bearing y> <advance>" (its rectangle from the atlas's
                           top; the rest in the font's points).
  Tahoma.tga, Tahoma.txt - the same of its SmileOS's font (the shop's screens): fs-tahoma-8px SDF.
  Zap_Timer.tga, Zap_X.tga - the JumpStart's screen: its recharge timer (ZapperTimer, filled round) and its cable's
                           warning X (pixelx).
"""
import argparse
import sys
from pathlib import Path

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"
RANKS = ["RankD", "RankC", "RankB", "RankA", "RankS", "RankSS", "RankSSS", "RankU"]
ICONS = {"SingleRevolver": "Icon_Piercer", "SingleRevolverGlow": "Icon_PiercerGlow", "RevolverSpecial": "Icon_Marksman",
         "RevolverSpecialGlow": "Icon_MarksmanGlow", "ArmFeedbacker": "Icon_Feedbacker", "circlemedium": "Ring",
         "ArmKnuckleblaster": "Icon_Knuckleblaster", "ArmWhiplash": "Icon_Whiplash",
         "Shotgun": "Icon_Shotgun", "ShotgunGlow": "Icon_ShotgunGlow",
         "RevolverSharp": "Icon_Sharpshooter", "RevolverSharpGlow": "Icon_SharpshooterGlow",
         "Shotgun1": "Icon_Pump", "Shotgun1Glow": "Icon_PumpGlow",
         "ShotgunSaw": "Icon_Saw", "ShotgunSawGlow": "Icon_SawGlow",
         # (the alternative revolvers' - their WeaponDescriptors')
         "RevolverAltSingle": "Icon_AltPiercer", "RevolverAltSingleGlow": "Icon_AltPiercerGlow",
         "RevolverAltSpecial": "Icon_AltMarksman", "RevolverAltSpecialGlow": "Icon_AltMarksmanGlow",
         "RevolverAltSharp": "Icon_AltSharpshooter", "RevolverAltSharpGlow": "Icon_AltSharpshooterGlow",
         # the nailguns' (Attractor, Overheat, JumpStart), their sawblade launchers', the Jackhammer's three
         "Nailgun": "Icon_NailMagnet", "NailgunGlow": "Icon_NailMagnetGlow", "NailgunOverheat": "Icon_NailHeat",
         "NailgunOverheatGlow": "Icon_NailHeatGlow", "NailgunZapper": "Icon_NailZap", "NailgunZapperGlow": "Icon_NailZapGlow",
         "SawbladeLauncher": "Icon_SawMagnet", "SawbladeLauncherGlow": "Icon_SawMagnetGlow",
         "SawbladeLauncherOverheat": "Icon_SawHeat", "SawbladeLauncherOverheatGlow": "Icon_SawHeatGlow",
         "SawbladeLauncherZapper": "Icon_SawZap", "SawbladeLauncherZapperGlow": "Icon_SawZapGlow",
         "Hammer": "Icon_Hammer", "HammerGlow": "Icon_HammerGlow", "HammerPump": "Icon_HammerPump",
         "HammerPumpGlow": "Icon_HammerPumpGlow", "HammerSaw": "Icon_HammerSaw", "HammerSawGlow": "Icon_HammerSawGlow",
         # the rocket launcher's clock (Rocket Launcher Freeze's HologramDisplay - drawn on Sam's rocket launcher)
         "RageEffectWhite": "Clock_Ring", "ShockwaveFilled": "Clock_Fill", "dot": "Clock_Dot",
         "fadetowhite": "Clock_Fade", "verticalgradient": "Clock_Marker", "verticalgradientslowfalloff": "Clock_Arm",
         # its panels and bars: rounded, 9-sliced (Image type Sliced, borders 37/25/31 px, pixelsPerUnitMultiplier 5.4)
         "Round_FillLarge": "Round_Large", "Round_FillSmall": "Round_Small", "Round_Meter": "Round_Meter",
         "Round_MeterLeft": "Round_MeterLeft", "Round_MeterRight": "Round_MeterRight", "Round_AntiHealth": "Round_Anti",
         # the JumpStart's screen: its ZapperRecharge's timer (filled round as its charge comes back) and its warning X
         "ZapperTimer": "Zap_Timer", "pixelx": "Zap_X",
         # the railcannons' (Electric, Screwdriver, Malicious) and its charge meter's bolt (RailcannonChargePanel)
         "Railcannon": "Icon_Railcannon", "RailcannonGlow": "Icon_RailcannonGlow", "railcannonscrew": "Icon_RailScrew",
         "railcannonscrewglow": "Icon_RailScrewGlow", "railcannonmalicious": "Icon_RailMalice",
         "railcannonmaliciousglow": "Icon_RailMaliceGlow", "lightningboltbigvector": "Rail_Bolt"}
FONT = "VCR_OSD_MONO_1"
EDGE = 1.5   # atlas pixels the font's edge spreads over (its distance: 0..1 for -padding..+padding pixels, the edge at 0.5)


def write_tga(path, img):
    img = img.convert("RGBA")
    w, h = img.size
    data = img.tobytes()
    px = bytearray(len(data))
    px[0::4], px[1::4], px[2::4], px[3::4] = data[2::4], data[1::4], data[0::4], data[3::4]
    with open(path, "wb") as f:
        # (uncompressed true colour, 32 bits, origin top-left)
        f.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, w & 255, w >> 8, h & 255, h >> 8, 32, 0x28]))
        f.write(px)


def whole_sprite(s):
    """the sprite's picture on its whole rect (Unity trims it to its texture rect; its offset from the rect's bottom left)"""
    from PIL import Image
    img = s.image.convert("RGBA")
    rw, rh = int(round(s.m_Rect.width)), int(round(s.m_Rect.height))
    try:
        off = s.m_RD.textureRectOffset
        ox, oy = int(round(off.x)), int(round(off.y))
    except Exception:
        ox, oy = (rw - img.width) // 2, (rh - img.height) // 2
    if (img.width, img.height) == (rw, rh):
        return img
    full = Image.new("RGBA", (rw, rh), (0, 0, 0, 0))
    full.alpha_composite(img, (ox, rh - oy - img.height))
    return full


def font(env, out, name=None, stem="Font"):
    name = name or FONT
    fa = None
    for o in env.objects:
        if o.type.name != "MonoBehaviour":
            continue
        try:
            if o.read().m_Script.read().m_ClassName != "TMP_FontAsset":
                continue
        except Exception:
            continue
        tree = o.read_typetree()
        if tree.get("m_Name") == name:
            fa = tree
            break
    if fa is None:
        print(f"no {name}", file=sys.stderr)
        return False
    fi = fa["m_FaceInfo"]
    aw, ah = fa["m_AtlasWidth"], fa["m_AtlasHeight"]
    padding = fa.get("m_AtlasPadding", 9)
    ref = fa["m_AtlasTextures"][0]["m_PathID"]
    atlas = next((o.read() for o in env.objects if o.type.name == "Texture2D" and o.path_id == ref), None)
    if atlas is None:
        print("no font atlas", file=sys.stderr)
        return False
    al = atlas.image.getchannel("A")
    lut = [max(0, min(255, int(round(((v / 255.0 - 0.5) * 2.0 * padding / EDGE + 0.5) * 255)))) for v in range(256)]
    from PIL import Image
    white = Image.new("L", al.size, 255)
    write_tga(out / f"{stem}.tga", Image.merge("RGBA", (white, white, white, al.point(lut))))
    glyphs = {g["m_Index"]: g for g in fa["m_GlyphTable"]}
    lines = ["usfn 1", f"face {fi['m_PointSize']} {fi['m_LineHeight']} {fi['m_AscentLine']} {fi['m_DescentLine']} {aw} {ah}"]
    for c in fa["m_CharacterTable"]:
        g = glyphs.get(c["m_GlyphIndex"])
        if g is None:
            continue
        m, r = g["m_Metrics"], g["m_GlyphRect"]
        lines.append(f"c {c['m_Unicode']} {r['m_X']} {ah - (r['m_Y'] + r['m_Height'])} {r['m_Width']} {r['m_Height']} "
                     f"{m['m_HorizontalBearingX']} {m['m_HorizontalBearingY']} {m['m_HorizontalAdvance']}")
    (out / f"{stem}.txt").write_text("\n".join(lines) + "\n", encoding="ascii")
    print(f"{stem}.tga {al.size[0]}x{al.size[1]}, {stem}.txt {len(lines) - 2} characters")
    return True


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_build/Mods/UltraSam/Hud")
    a = ap.parse_args()
    try:
        import UnityPy
    except ImportError:
        print("UnityPy missing", file=sys.stderr)
        return 2
    aa = Path(a.game) / "ULTRAKILL_Data" / "StreamingAssets" / "aa" / "StandaloneWindows64"
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    env = UnityPy.load(str(aa / "assets_assets_assets" / "textures.bundle"))
    found = {}
    for o in env.objects:
        if o.type.name != "Sprite":
            continue
        try:
            s = o.read()
        except Exception:
            continue
        if (s.m_Name in RANKS or s.m_Name in ICONS) and s.m_Name not in found:
            found[s.m_Name] = s
    for i, name in enumerate(RANKS):
        if name not in found:
            print(f"missing {name}", file=sys.stderr)
            return 1
        img = whole_sprite(found[name])
        write_tga(out / f"Rank{i}.tga", img)
        print(f"Rank{i}.tga  {name}  {img.width}x{img.height}")
    for name, file in ICONS.items():
        if name not in found:
            print(f"missing {name}", file=sys.stderr)
            return 1
        img = whole_sprite(found[name])
        # (its pictures keep only the alpha - Alpha8: white, tinted by the variant's colour)
        from PIL import Image
        img = Image.merge("RGBA", (Image.new("L", img.size, 255),) * 3 + (img.getchannel("A"),))
        write_tga(out / f"{file}.tga", img)
        print(f"{file}.tga  {name}  {img.width}x{img.height}")
    env = UnityPy.load(str(aa / "assets_assets_assets" / "fonts.bundle"), str(aa / "monoscript_monoscripts.bundle"))
    return 0 if font(env, out) and font(env, out, "fs-tahoma-8px SDF", "Tahoma") else 1


if __name__ == "__main__":
    sys.exit(main())
