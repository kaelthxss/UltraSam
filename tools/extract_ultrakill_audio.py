#!/usr/bin/env python3
"""Take V1's movement sounds out of the player's own ULTRAKILL (D-002: never into git or a release).

    uv run --with UnityPy python tools/extract_ultrakill_audio.py [--game "<ULTRAKILL folder>"] [--out assets_src/ultrakill/Audio]

Reads the game's Addressables bundles read-only with UnityPy (Unity's audio decoded by our fsb5.py) and writes each clip the
table below names as <our name>.wav, plus SOURCE.txt (game folder, Unity version, UnityPy version, clip -> file).
Then: python tools/convert_audio.py assets_src/ultrakill/Audio assets_build/Sounds/UltraSam --stereo
and tools/deploy.ps1 copies assets_build/Sounds/UltraSam into the game's Sounds/UltraSam.

Which clip is which: the player's NewMovement fields and prefabs in ULTRAKILL's data (docs/ASSET_PIPELINE.md §3.2).
"""
import argparse
import sys
from pathlib import Path

# our name -> ULTRAKILL clip name (and what refers to it there)
CLIPS = {
    "Jump": "Bluezone-Autobots-footstep-013",   # NewMovement.jumpSound
    "Land": "Landing",                          # NewMovement.landingSound
    "SlamLand": "LandingHeavy",                 # NewMovement.impactDust (DustBig) - a heavy landing / the slam's
    "SlamWave": "Impacts_PROCESSED_001",        # the slam's shockwave: PhysicalShockwavePlayer.soundEffect, SlamSound
                                                # (0.5, pitch 0.75)
    "Dash": "Dodge3",                           # NewMovement.dodgeSound
    "DashJump": "Dodge",                        # NewMovement.dashJumpSound (DashJumpSound, pitch 1.5)
    "SlideStop": "Ricochet",                    # NewMovement.slideStopSound (SlideStopSound, pitch 1.5, volume 0.5)
    "SlideLoop": "wallcling",                   # the SlideScrape prefab's loop (slide_<surface> only adds to it on some floors)
    "SlideGrass": "slide_Grass",                # ...SlideScrapeGrass's layer over it (0.5; its wallcling 0.5)
    "SlideWood": "slide_Wood",                  # ...SlideScrapeWood's (0.3)
    "SlideCarpet": "slide_Carpet",              # ...SlideScrapeDust's (0.35, pitch 0.45)
    "SlideSnow": "slide_Snow",                  # ...SlideScrapeSnow's (0.5)
    "WallCling": "wallcling",                   # the WallScrape prefab's loop
    "WallJumpLast": "Error",                    # NewMovement.finalWallJump
    "StaminaFail": "G4F SFX11 - ExoInterface - Cursor Click 25",  # NewMovement.staminaFailSound
    "Hurt": "Impacts_PROCESSED_002",            # the HurtScreen's source (V1 has no voice: no pain, no death cry)
    "Death": "DeathSequence",                   # the DeathSequence's source (volume 0.66)
    "DiagError": "CSFX-2_Mechanics_45",         # the death screen's typewriter: a line of ERROR (its source 0.75)
    "DiagWarning": "Beep,Buzz,Clean,Tight,Mid,x3",  # ...a line of WARNING (orange)
    "DeathBuzz": "TVScreenBuzz",                # the BlackScreen's loop
    "TVOff": "TV Off",                          # its Flash (the screen going off)
    "Laugh": "8bitAhh",                         # its LaughingSkull (volume 0.5)
    "Splash": "WaterSplash",                    # DefaultReferenceManager.splash
    "SplashSmall": "WaterSmallSplash",          # DefaultReferenceManager.smallSplash (volume 0.3)
    "Step1": "footstep_heavy1", "Step2": "footstep_heavy2",       # PlayerFootsteps.footsteps
    "Step3": "footstep_heavy3", "Step4": "footstep_heavy4",
    # the Revolver (prefab Revolver Pierce, M2)
    "RevolverShot": "Shoot1c4",                 # Revolver.gunShots (the Piercer's), on its own source (volume 0.35)
    "RevolverSuper": "Shoot2b3",                # Revolver.superGunSound: RevolverChargeBeamSound (volume 0.5)
    "RevolverCharging": "Charging",             # Revolver.chargingSound
    "RevolverCharged": "BeepBeep_high",         # Revolver.chargedSound (its Monitor, volume 0.2)
    "PierceChargeLoop": "PierceCharge",         # the ChargeEffect's loop (pitch 0.5, its volume raised while charging)
    "Twirling": "Twirling",                     # the Sharpshooter's ChargeEffect: its twirl's loop (0.25 + charge x 0.005,
                                                # pitch 0.5 + level / 2) - the Piercer's was played for it (the owner:
                                                # "an elephant's moan", 2026-10-20)
    "ScreenBell": "Bell_10_b",                  # the Marksman's and Sharpshooter's screens: a charge full (0.15, 1 + i / 2)
    "RevolverHit": "Melee_Deep_Wound_05 – kopio",  # RevolverBeam.enemyHitSound: RevolverHit (volume 0.35)
    "WeaponSwitch": "Impacts_SIMPLE_003",       # the Guns object's source (GunControl's): volume 0.35, pitch 3
    "CylinderClick": "click",                   # the revolver Cylinder_Bone's source (volume 0.2): a chamber reached
    "TwirlShot": "TwirlShot",                   # the Sharpshooter's twirlShotSound: RevolverTwirlShot (0.75, pitch 0.9..1.1)
    "MarksmanShot": "Shoot1c3",                 # the Marksman's own gunShots (Revolver Ricochet)
    "AltRevolverShot": "AltRevolverShoot1D",    # the alternative revolvers' gunShots (all three)
    "AltRevolverSuper": "AltRevolverShoot2D",   # ...their superGunSound: RevolverChargeBeamSoundAlt (0.5)
    "RevolverClick": "RevolverClick",           # ...their RevolverAnimationReceiver.click: its cocking (0.5, pitch 1.5 +-0.05)
    # the Marksman's coin (prefab Coin)
    "CoinFlip": "coinflip",                     # the coin's source (and its flash's, its hit's second one)
    "CoinSpin": "coinspin",                     # its looping source (volume 0.1)
    "CoinHit": "Ricochet",                      # its coinHitSound (0.35, pitch 0.65)
    "CoinBreak": "319630__vehicle__coinflip-01",  # its coinBreak (0.5)
    "CoinCharge": "coinflashloop",              # its chargeEffect (0.25, pitch 2, looping)
    # the Feedbacker (prefab Arm Blue)
    "Punch": "PunchSwoosh",                     # the arm's source (0.5)
    "PunchHit": "punch_heavy",                  # its heavyHit (0.8)
    "Parry": "Ricochet",                        # the TimeController's parryLight (0.6)
    "ParryHit": "punch_projectile",             # ...its second source (0.6)
    "StaminaCharged": "BatteryCharged",         # the StaminaMeter's source: a dash charge full (0.5; pitch 1.5/1.6/1.7)
    # the shotgun (prefab Shotgun Grenade, Core Eject)
    "ShotgunShot": "Steampunk Weapons - Shotgun 2 - Shot - 03",   # Shotgun.shootSound (0.45; pitch 0.95..1.05)
    "ShotgunClick": "Mechanism -  Designed Mega Steam Lever-004b",   # its clickSound: the reload's ClickSound event
    "ShotgunHiss": "Mechanism -  Designed Mega Steam Lever-002",   # its heat sinks' source: the heat let go (0.25)
    "ShotgunThrow": "Steampunk Weapons - Shotgun 2 - Shot - 05",   # its grenadeSoundBubble: a core thrown (0.45)
    "ShotgunCharge": "electricCharge",          # its chargeSoundBubble: the core held (0.5, looping, pitch force/60)
    # Pump Charge (prefab Shotgun Pump)
    "Pump1": "shotgunpump1",                    # Shotgun.pump1sound (1, pitch 0.95..1.05; its Pump1Sound event)
    "Pump2": "shotgunpump2",                    # Shotgun.pump2sound (its Pump2Sound event)
    "PumpCharge": "pumpCharge",                 # its pumpChargeSound: PumpChargeSound (0.45, pitch 1 + charge / 5)
    # Sawed-On (prefabs Shotgun Saw, ChainsawProjectile)
    "ChainsawLoop": "ChainsawLoop",             # ChainsawChargeSound (0.5) and the thrown saw's StoppedAudio (0.75)
    "ChainsawIdle": "ChainsawIdle",             # the saw on the gun (0.35, looping)
    "ChainsawIdleStart": "ChainsawIdleStart",   # ...its Audio Source as it's there (0.65)
    "ChainsawSparkLoop": "ChainsawSparkLoop",   # ChainsawSparksContinuous: sawing a wall (0.75, pitch 1.5)
    "SawBreak": "sawBreak",                     # BreakParticleChainSaw / BreakParticleMetalSaw (0.25 / 0.45)
    # the explosions (their prefabs' sources: 3D, heard to 75 u)
    "Explosion": "Explosion 1",                 # Explosion, Explosion Big (pitch 0.8)
    "ExplosionSuper": "Explosion 2",            # Explosion Super
    # the rocket launcher (Rocket Launcher Freeze, its rocket - D-033)
    "RocketFire": "RocketFire5",                # its AudioSource: a shot (0.85; pitch 0.9..1.1)
    "RocketLoop": "RocketLoop",                 # the rocket's own (0.2, pitch 0.5, looping, heard to 40 u)
    "RocketFreeze": "ClockStart",               # its timerFreezeSound
    "RocketUnfreeze": "ClockStop",              # its timerUnfreezeSound
    "RocketTick": "ClockTickTock",              # its timerTickSound (0.5, looping, pitch 0.75..1 by the time left)
    "RocketWind": "ClockWindup",                # its timerWindupSound (0.5, pitch 0.6 + 0.1 a quarter back)
    "RocketRide": "Mechanism - AssaultRifle_PickUp_004",  # the rocket's playerRideSound (0.75, pitch 0.5)
    "RocketLevelUp": "scifi_glit_fx_007",       # its LevelUpEffect's source: frozen a second (0.33, pitch 3)
    # the gasoline (Rocket Launcher Napalm's napalmMuzzleFlashSounds, napalmStopSound, napalmNoAmmoSound; the fire's)
    "GasStart": "RocketSprayStart",             # a spray started (1)
    "GasLoop": "RocketSprayLoop",               # spraying (0.75, looping)
    "GasStop": "RocketSprayStop",               # let go (0.66)
    "GasEmpty": "Click1b",                      # no fuel to start (0.66, pitch 0.5)
    "Fire": "FireBig",                          # a fire (FireSimple's: 0.3, looping, heard to 100 u)
    "Woosh": "Whoosh",                          # the WallCheck's source: the wind of a fall (volume, pitch by its speed)
    # the menu (its main menu's scene, docs/notes/ultrakill-menu.md)
    "MenuClick": "Click1",                      # its LeftSide's source: each of its buttons appearing - Sam's "select"
    "MenuPress": "Key Press In",                # the cheats' on sound - Sam's "press"
    "MenuStartup": "UI Startup",                # its V1's source: the main menu coming up
    "MenuWindow": "dark-ui power on off dark 01",  # its windows' sources (17 of them): a screen of the menu opening
    "HudPower2": "dark-ui power on off dark 02",   # the HUD's health panel coming on at a level's start (Panel (2), 0.2)
    # the first room (prefab FirstRoom): its final door and its shop
    "DoorAlarm": "Bluezone-BC0196-weapon-machine-gun-main-03-004",  # FinalDoor's source: Open() (0.65, pitch 0.2)
    "DoorOpen": "Door 1 Open",                  # each half's Door.openSound (0.45, pitch 0.5 / 0.6)
    "DoorDrone": "8bitAhh",                     # each half's Audio Source as it moves (0.5, pitch 0.1 / 0.15)
    "ShopJingle": "smileOS2Startup",            # the Shop's Jingle Music: the zone entered the first time (0.5)
    # the nailgun (prefabs Nailgun Magnet / Overheat / Zapper)
    "NailShot": "MachineGun3B",                 # its NailgunMuzzleFlash's source (0.65; no heat sinks 0.25, pitch 0.75; burning 2)
    "NailSpin": "MachineGunSpin",               # Barrel_L's looping source (0.2, pitch the spin / 750)
    "NailSteam": "steamLoop3",                  # its heat's Particle System's loop (0.75, pitch 2): burning out
    "NailLast": "harpoonStop",                  # NailgunLastShot (0.5, pitch 1.25): the Attractor's last nail
    "SawShot": "PlasmaFire",                    # the sawblade launchers' NailgunMuzzleFlash 3 / 4 (0.45, pitch 1.5 +-0.1)
    "SawHum": "chainsawThrown",                 # the Overheat's super saw (NailAltHeated) flying: its loop (0.25,
                                                # 1 to 50 u)
    # the arms (Punch on Arm Red, FistControl, HookArm - their sources and sound prefabs)
    "PunchHeavySwoosh": "PunchSwooshHeavy",     # Arm Red's own source (0.5)
    "PunchVeryHeavy": "punch_heavy 1",          # its heavyHit PunchVeryHeavy (0.8)
    "FistReload": "fistReload",                 # its ShellEjector's source (0.5): Punch.Eject, PunchBlast's event at 0.783 s
    "HookThrow": "Whiplash Throw Start",        # HookArm.throwSound
    "HookPull": "Whiplash Pull Start",          # .pullSound
    "HookCatch": "Whiplash Catch",              # .catchSound (and .pullDoneSound at pitch 2)
    "HookPullDone": "Whiplash Catch",
    "HookWoosh": "Whiplash Whoosh",             # .wooshSound
    "HookThrowLoop": "Whiplash Throw Loop",     # .throwLoop
    "HookPullLoop": "Whiplash Pull Loop",       # .pullLoop
    "ItemPickup": "Mechanism - AssaultRifle_PickUp_004",  # a skull's pickUpSound: ItemPickUpBubble (0.5, pitch 1.5)
    "DualGet": "BlackHoleLaunch",               # Dual Wield's pickUpEffect: PowerUpDualGet (0.85, pitch 0.5)
    "DualEnd": "EnrageEnd",                     # ...its end: PowerUpMeter.endEffect, PowerUpEnd (1.0)
    "HookHit": "harpoonPierce",                 # .hitSound (HookArmHit, pitch 1.5)
    "MagnetBeep": "Beep_high",                  # its magnet's (Harpoon) TimeBomb Beeper (0.2, pitch 0.65): its countdown
    "MagnetBreak": "Bluezone_BC0236_metal_debris_097",  # ...its end, BreakParticleMetal (1, pitch 2 +-0.1)
    "BoulderImpact": "boulder_impact_on_stones_14",  # a cannonball broken: BreakParticleBig's own source (1, pitch 0.75
                                                # +-0.1) and its Dust's (1, pitch 0.5)
    "ExplosionHarmless": "Explosion Harmless",  # a rocket's into anything not an enemy: Explosion Rocket Harmless' own
                                                # source (1, pitch 1 +-0.25, to 75 u)
    # the JumpStart's zapper (prefab Zapper; Nailgun Zapper's magnetShotSound)
    "ZapShoot": "harpoonShoot",                 # HarpoonShoot: its shot (0.35, pitch 1.5 +-0.1)
    "ZapAttach": "harpoonPierce",               # its attachSound, ZapperAttachSound (0.66, pitch 2.5 +-0.1)
    "ZapCharge": "ElectricitySurgeContinuous",  # its own source while attached (0.75, pitch 1 + charge / 5)
    "ZapPulse": "Electromagnetic Device, Moving File Data, Glitch, Click, Squeal",  # its LightningPulseOrb's (1, pitch 2)
    "ZapTighten": "RopeTighten",                # its distanceWarningSounds: CableTighten (1; pitch 1, out of sight 2)
    "ZapWarning": "ZapperWarning",              # ...ZapperWarning (0.85; its pitch 1.5 set by its code to 1, out of sight 2)
    "ZapSnap": "RopeSnap",                      # its cableSnap: broken while attached (1)
    "ZapZap": "nailZap",                        # its zapParticle, SparksNail: the zap on each limb (0.5, pitch 1 +-0.2)
    "ZapReady": "Bell_10_b",                    # Nailgun Zapper's own source: its zapper's charge back (0.2, pitch 3)
    "ZapBoost": "ZapperBoost",                  # its boostSound: a saw through the one it's on (0.85, pitch 1 +-0.2)
    "ZapLine": "Zap",                           # ...with it, the electricLine's own source (1, pitch 1 +-0.1)
    # the Jackhammer (prefabs Hammer Grenade / Pump / Saw)
    "HammerPull": "HammerPull",                 # its hammerPullSound: the swing charging (its volume the charge x 0.6)
    "HammerMotor": "HammerMotorLoop",           # its motorSound (volume the speed / 2, pitch the speed)
    "HammerImpact": "HammerImpact",             # its hitSound: an enemy hit
    "HammerHit1": "HammerExplosion1",           # its hitImpactParticle by tier: green
    "HammerHit2": "HammerExplosion2",           # ...yellow
    "HammerHit3": "HammerExplosion3",           # ...red
    "HammerNadeReady": "HammerNadeReady",       # its nadeReadySound: its core back
    # the railcannon (prefabs Railcannon Electric / Harpoon / Malicious and their beams)
    "RailFire": "RailcannonFire4",              # its fireSound, RailcannonFire (0.65)
    "RailFull": "RailcannonFull",               # the Electric's FullCharge (0.35, looping)
    "RailFullHarpoon": "HarpoonCharged",        # the Screwdriver's FullCharge (0.35, looping)
    "RailFullMalice": "Throat Drone Stereo",    # the Malicious' FullCharge (0.45, looping; pitch up to 2 at 4 a second)
    "RailPipClick": "RailcannonPipClick",       # its RailCannonPips' click, each lit (0.35; pitch 1, 1.5, 2, 2.5)
    "RailReady": "RailcannonFullClickAndCharge",  # WeaponCharges.railCannonFullChargeSound [check: the scene's own]
    "RailDrill": "Drill",                       # the Screwdriver's drill's drillSound (0.5, looping; pitch 1 to 1.5)
    "RailMaliceFire": "Bluezone-Autobots-shutdown-003",  # RailcannonMaliciousFire (1, pitch 3; Explosion 1 at 1 and 2 with it)
    # the level's name at its start (the HUD's Level Name Popup)
    "LevelNameClick": "countingClick",          # its source while its letters come (0.5, pitch 0.75, looping)
    # the checkpoints (CheckPoint's activateEffect, CheckpointActivate: its own source as one's reached - 0.5, 2D)
    "CheckpointActivate": "CheckpointActivate",
    # the level's end window (FinalRank's panel: its parts' sources as each comes up; the rest are ours already -
    # MenuWindow its panels', Hurt its ranks', ParryHit with this its total's, WeaponSwitch its secrets')
    "EndCount": "countingClickOrig",            # a number counting up (0.4, pitch 3, looping)
    "EndTotal": "HeadBreak",                    # the total rank's slam, with punch_projectile (0.6, pitch 1.5)
}
GAME = r"C:\Program Files (x86)\Steam\steamapps\common\ULTRAKILL"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=GAME)
    ap.add_argument("--out", default="assets_src/ultrakill/Audio")
    a = ap.parse_args()
    try:
        import UnityPy
    except ImportError:
        print("UnityPy missing: uv run --with UnityPy python tools/extract_ultrakill_audio.py", file=sys.stderr)
        return 2
    import fsb5
    data = Path(a.game) / "ULTRAKILL_Data"
    # (where they are first - the sounds' bundle has all but one, the prefabs' that one; the rest only if one is missing:
    # each of 70 bundles loaded whole is minutes and gigabytes)
    first = ("sounds.bundle", "gameprefabs_assets_all.bundle")
    bundles = sorted((data / "StreamingAssets" / "aa").rglob("*.bundle"),
                     key=lambda b: (first.index(b.name) if b.name in first else len(first), str(b)))
    if not bundles:
        print(f"no ULTRAKILL bundles under {data}", file=sys.stderr)
        return 2
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    want = {}  # clip -> our names (one clip can be two of ours)
    for k, v in CLIPS.items():
        want.setdefault(v, []).append(k)
    found = {}
    unity = "?"
    # (a bundle at a time: all of them at once runs out of memory)
    for bundle in bundles:
        if len(found) == len(CLIPS):
            break
        try:
            env = UnityPy.load(str(bundle))
        except Exception as e:  # (a bundle UnityPy can't read has no clip of ours as far as known)
            print(f"skip {bundle.name}: {type(e).__name__}", file=sys.stderr)
            continue
        for obj in env.objects:
            if obj.type.name != "AudioClip":
                continue
            unity = getattr(obj.assets_file, "unity_version", unity)
            clip = obj.read()
            ours = [n for n in want.get(clip.m_Name, []) if n not in found]
            if not ours:
                continue
            try:
                wav = fsb5.wav(clip)
            except (ValueError, RuntimeError) as e:
                print(f"FAIL {clip.m_Name}: {e}", file=sys.stderr)
                continue
            for name in ours:
                (out / f"{name}.wav").write_bytes(wav)
                found[name] = clip.m_Name
                print(f"{name}.wav <- {clip.m_Name}")
        del env
    missing = sorted(set(CLIPS) - set(found))
    (out / "SOURCE.txt").write_text(
        f"ULTRAKILL: {a.game} (Unity {unity})\nUnityPy: {UnityPy.__version__}\n"
        + "".join(f"{k}.wav <- {v}\n" for k, v in sorted(found.items()))
        + (f"missing: {', '.join(missing)}\n" if missing else ""), encoding="utf-8")
    print(f"{len(found)}/{len(CLIPS)} clips -> {out}" + (f"; missing {missing}" if missing else ""))
    return 0 if not missing else 1


if __name__ == "__main__":
    sys.exit(main())
