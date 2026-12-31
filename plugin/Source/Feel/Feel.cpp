/* UltraSam - how V1's movement feels. See Feel.h. */
#include "StdH.h"
#include "Aim.h"
#include "Feel.h"
#include "Particles.h"
#include "Chunks.h"
#include "SBridge.h"
#include "Player.h"
#include "SamGame.h"
#include "Finite.h"
#include <Engine/Sound/SoundData.h>
#include <Engine/Templates/Stock_CSoundData.h>
#include <vector>

namespace feel {

INDEX us_bSounds = TRUE;
FLOAT us_fSoundVolume = 1.0f;
INDEX us_bCamera = TRUE;
FLOAT us_fSlideCamDrop = 1.0f;
FLOAT us_fSlamShake = 3.0f;
FLOAT us_fStepTime = 0.3f;
INDEX us_bCameraTilt = TRUE;
FLOAT us_fScreenShake = 1.0f;
INDEX us_bCameraAtRest = TRUE;
// the mouse in a zoom (SetZoom): Sam's own sensitivity while it's slowed (0: not slowed) - kept so a game quit zoomed
// gets it back
FLOAT us_fZoomSensBase = 0.0f;
INDEX us_bZoomMouse = TRUE;
FLOAT us_fStrafeTilt = 1.5f;
FLOAT us_fDashTilt = 4.0f;
FLOAT us_fDashCamDrop = 0.4f;
FLOAT us_fLandDip = 0.012f;
FLOAT us_fLandDipMax = 0.6f;
FLOAT us_fWalkBob = 0.1f;
// (the beta's: what the owner played the campaign with - his game's saved 0.757576, the steps at 0.25 - not 5, his first
// choice of 2026-10-18; 2026-11-03, D-050: the players' build has no console for it)
FLOAT us_fStepVolume = 0.757576f;
INDEX us_bEffects = TRUE;
// the slide's slideParticle (its trails along the sides): off from 2026-10-19 (the owner: "no white lines in the slide" -
// they were white wedges, an empty gradient), on again from 2026-10-26 drawn as ULTRAKILL's (his: "keep them on")
INDEX us_bSlideLines = TRUE;
// the slide's and the wall's scrape sparks over ULTRAKILL's: size, brightness, how many (1 - its own: the sparks were
// hard to see because their trails were left in the world, not because they're small)
FLOAT us_fScrapeSize = 1.0f, us_fScrapeBright = 1.0f, us_fScrapeRate = 1.0f;
// the slide's sparks this far ahead of his feet along his way, u (ULTRAKILL's: 1 u from the body's middle)
FLOAT us_fScrapeAhead = 2.5f;   // (ULTRAKILL's 1 u was too near the screen for the owner: they fly back at the camera)
INDEX us_bUkFeel = FALSE;

struct SoundDef {
  const char *strFile;
  FLOAT fVolume, fPitch;   // ULTRAKILL's AudioSource where its data has it, else 1
  BOOL bLoop;
};
// (the same order as Sound)
static const SoundDef _asd[SND_COUNT] = {
  { "Jump", 1.0f, 1.0f, FALSE },          // NewMovement.jumpSound
  { "Land", 1.0f, 1.0f, FALSE },          // GroundCheck's source: Landing, volume 1
  { "SlamLand", 0.9f, 1.0f, FALSE },      // DustBig: LandingHeavy, volume 0.9
  { "Dash", 1.0f, 1.0f, FALSE },          // NewMovement.dodgeSound
  { "DashJump", 1.0f, 1.5f, FALSE },      // DashJumpSound: Dodge, pitch 1.5
  { "SlideStop", 0.5f, 1.5f, FALSE },     // SlideStopSound: Ricochet, volume 0.5, pitch 1.5
  { "SlideLoop", 1.0f, 1.0f, TRUE },      // SlideScrape: wallcling, volume 1, looping
  { "WallCling", 0.7f, 1.0f, TRUE },      // WallScrape: wallcling, volume 0.7, looping
  { "WallJumpLast", 1.0f, 1.0f, FALSE },  // NewMovement.finalWallJump
  { "StaminaFail", 0.6f, 1.0f, FALSE },   // the StaminaFail prefab: its source's volume 0.6
  { "Step1", 0.33f, 1.0f, FALSE },        // the Agent's footsteps (footstep_heavy1..4), its source's volume 0.33
  { "Step2", 0.33f, 1.0f, FALSE },
  { "Step3", 0.33f, 1.0f, FALSE },
  { "Step4", 0.33f, 1.0f, FALSE },
  { "Hurt", 1.0f, 1.0f, FALSE },          // the HurtScreen's source: Impacts_PROCESSED_002, volume 1
  { "Death", 0.66f, 1.0f, FALSE },        // the DeathSequence's source, volume 0.66
  { "Splash", 1.0f, 1.0f, FALSE },        // DefaultReferenceManager.splash: WaterSplash, volume 1
  { "SplashSmall", 0.3f, 1.0f, FALSE },   // .smallSplash: WaterSmallSplash, volume 0.3
  // the death screen (Death.h)
  { "DiagError", 0.75f, 1.0f, FALSE },    // the DeathSequence's typewriter (its source 0.75): an ERROR line
  { "DiagWarning", 0.75f, 1.0f, FALSE },  // ...a WARNING one
  { "DeathBuzz", 1.0f, 1.0f, TRUE },      // the BlackScreen's loop: TVScreenBuzz
  { "TVOff", 1.0f, 1.0f, FALSE },         // its Flash: TV Off
  { "Laugh", 0.8f, 1.0f, FALSE },         // its LaughingSkull: 8bitAhh (its source 0.5 - the owner: a bit louder)
  // the Revolver (prefab Revolver Pierce; UsWeapons.h) [check by ear: its sources' volumes]
  { "RevolverShot", 0.55f, 1.0f, FALSE }, // Revolver.gunShots: Shoot1c4 - its Shoot sets the gun's source to 0.55, pitch 0.9..1.1
  { "RevolverSuper", 0.5f, 1.0f, FALSE }, // .superGunSound: RevolverChargeBeamSound, Shoot2b3 (volume 0.5)
  { "RevolverCharging", 0.55f, 1.0f, TRUE }, // .chargingSound: Charging - its screen's loop while its battery fills (0.55)
  { "RevolverCharged", 0.35f, 1.0f, FALSE }, // .chargedSound: BeepBeep_high - the battery full (0.35, pitch 1..1.1)
  { "PierceChargeLoop", 1.0f, 1.0f, TRUE },  // the ChargeEffect's loop: PierceCharge - by its charge: 0.25 + c x 0.005, pitch c x 0.005
  { "RevolverHit", 0.35f, 1.0f, FALSE },  // RevolverBeam.enemyHitSound: RevolverHit (volume 0.35)
  { "WeaponSwitch", 0.35f, 3.0f, FALSE }, // the Guns object's source (GunControl's): Impacts_SIMPLE_003, 0.35, pitch 3
  { "Woosh", 1.0f, 1.0f, TRUE },        // the WallCheck's source: Whoosh, looping - its volume and pitch by the fall
  { "CylinderClick", 0.2f, 1.0f, FALSE }, // the revolver's Cylinder_Bone source: click (volume 0.2) - a chamber reached
  { "TwirlShot", 0.75f, 1.0f, FALSE },    // the Sharpshooter's twirlShotSound: RevolverTwirlShot (0.75, pitch 0.9..1.1)
  // the Marksman's coin (prefab Coin and what it makes)
  { "CoinFlip", 1.0f, 1.0f, FALSE },      // the coin's own source: coinflip (volume 1; its RandomPitch)
  { "CoinSpin", 0.1f, 1.0f, TRUE },       // its second source: coinspin, looping (volume 0.1)
  { "CoinHit", 0.35f, 0.65f, FALSE },     // its coinHitSound: CoinHit's Ricochet (0.35, pitch 0.65)
  { "CoinBreak", 0.5f, 1.0f, FALSE },     // its coinBreak: 319630__vehicle__coinflip-01 (0.5)
  { "CoinCharge", 0.25f, 2.0f, TRUE },    // its chargeEffect: coinflashloop (0.25, pitch 2), looping
  // the Feedbacker (prefab Arm Blue and what it makes)
  { "Punch", 0.5f, 1.0f, FALSE },         // the arm's own source: PunchSwoosh (0.5; pitch 0.9..1.1, a parry 0.7..0.8)
  { "PunchHit", 0.8f, 1.0f, FALSE },      // its heavyHit: PunchHeavy's punch_heavy (0.8)
  { "Parry", 0.6f, 1.0f, FALSE },         // the TimeController's parryLight: Ricochet (0.6)
  { "ParryHit", 0.6f, 1.0f, FALSE },      // ...and its second source: punch_projectile (0.6)
  { "StaminaCharged", 0.5f, 1.0f, FALSE }, // the StaminaMeter's source: BatteryCharged (0.5; pitch by the charge: Hud.cpp)
  { "ShotgunShot", 0.45f, 1.0f, FALSE },  // the shotgun's shootSound (0.45; pitch 0.95..1.05)
  { "ShotgunClick", 1.0f, 1.0f, FALSE },  // its clickSound, at its reload's ClickSound event
  { "ShotgunHiss", 0.25f, 1.0f, FALSE },  // its heat sinks' source, at its ReleaseHeat (0.25)
  { "ShotgunThrow", 0.45f, 1.0f, FALSE }, // its grenadeSoundBubble: a core thrown (0.45 x the force's rest)
  { "ShotgunCharge", 0.5f, 1.0f, FALSE }, // its chargeSoundBubble: held (0.5, looping, pitch force / 60)
  { "Pump1", 1.0f, 1.0f, FALSE },         // Pump Charge's pump1sound (1, pitch 0.95..1.05): its Pump1Sound event
  { "Pump2", 1.0f, 1.0f, FALSE },         // ...pump2sound: its Pump2Sound event
  { "PumpCharge", 0.45f, 1.0f, FALSE },   // ...pumpChargeSound: PumpChargeSound (0.45, pitch 1 + its charge / 5)
  { "DiagError", 0.25f, 1.0f, FALSE },    // ...its warningBeep at a charge of 3: WarningBeep (CSFX-2_Mechanics_45, 0.25)
  // Sawed-On (prefabs Shotgun Saw, ChainsawProjectile)
  { "ChainsawLoop", 0.5f, 1.0f, TRUE },   // its chargeSoundBubble: ChainsawChargeSound (0.5, pitch (force / 2 + 30) / 60)
  { "ChainsawLoop", 0.75f, 1.0f, TRUE },  // a thrown saw's StoppedAudio (0.75, looping; flying 0.5 at 0.85)
  { "ChainsawIdle", 0.35f, 1.0f, TRUE },  // the saw on the gun (0.35, looping)
  { "ChainsawIdleStart", 0.65f, 1.0f, FALSE }, // ...as it's there again (0.65)
  { "ChainsawSparkLoop", 0.75f, 1.5f, TRUE },  // ChainsawSparksContinuous: sawing a wall (0.75, pitch 1.5)
  { "SawBreak", 0.25f, 1.0f, FALSE },     // its hit on an enemy (BreakParticleChainSaw: sawBreak, 0.25)
  { "Explosion", 1.0f, 1.0f, FALSE },    // the explosions' source: Explosion 1 (the big one's at pitch 0.8)
  { "ExplosionSuper", 1.0f, 1.0f, FALSE }, // the super one's: Explosion 2
  { "RocketFire", 0.85f, 1.0f, FALSE },   // the rocket launcher's shot (pitch 0.9..1.1)
  { "RocketLoop", 0.2f, 0.5f, TRUE },     // a rocket flying (by the nearest's distance, to 40 u)
  { "RocketFreeze", 1.0f, 1.0f, FALSE },  // its rockets frozen
  { "RocketUnfreeze", 1.0f, 1.0f, FALSE }, // ...let go
  { "RocketTick", 0.5f, 1.0f, TRUE },     // its clock while they're frozen (pitch 0.75..1 by the time left)
  { "RocketWind", 0.5f, 1.0f, FALSE },    // its clock wound back a quarter
  { "RocketRide", 0.75f, 0.5f, FALSE },   // a rocket mounted
  { "RocketLevelUp", 0.33f, 3.0f, FALSE }, // one frozen a second: levelled up (its LevelUpEffect's source)
  { "GasStart", 1.0f, 1.0f, FALSE },      // the gasoline's spray started
  { "GasLoop", 0.75f, 1.0f, TRUE },       // ...spraying
  { "GasStop", 0.66f, 1.0f, FALSE },      // ...let go
  { "GasEmpty", 0.66f, 0.5f, FALSE },     // ...no fuel to start
  { "Fire", 0.3f, 1.0f, TRUE },           // a fire (the nearest burning: louder nearer, to 100 u)
  { "Twirling", 0.25f, 1.0f, TRUE },      // the Sharpshooter's twirl (its ChargeEffect: 0.25 + charge x 0.005, pitch 0.5 + level / 2)
  { "ScreenBell", 0.15f, 1.0f, FALSE },   // the Marksman's and Sharpshooter's screens: a charge full (pitch 1 + its number / 2)
  { "DoorAlarm", 0.65f, 0.2f, FALSE },    // the first room's FinalDoor: Open() - a second before its halves move
  { "DoorOpen", 0.45f, 0.5f, FALSE },     // ...its halves' Door.openSound (pitch 0.5, the other 0.6)
  { "DoorDrone", 0.5f, 0.1f, FALSE },     // ...their Audio Sources as they move (pitch 0.1, the other 0.15)
  { "ShopJingle", 0.5f, 1.0f, FALSE },    // the shop's Jingle Music: its zone entered the first time (smileOS2Startup)
  { "NailShot", 0.65f, 1.0f, FALSE },     // the nailgun's NailgunMuzzleFlash (MachineGun3B)
  { "NailSpin", 0.2f, 1.0f, TRUE },       // ...its barrels' spin (pitch the spin / 750, its spin 250 + heat x 2250)
  { "NailSteam", 0.75f, 2.0f, TRUE },     // ...its heat's steam: burning out (steamLoop3)
  { "NailLast", 0.5f, 1.25f, FALSE },     // ...the Attractor's last nail (NailgunLastShot: harpoonStop)
  { "CylinderClick", 0.5f, 3.0f, FALSE }, // ...no nails (NailgunNoAmmo: click, pitch 3)
  { "SawShot", 0.45f, 1.5f, FALSE },      // ...the sawblade launchers' shot (NailgunMuzzleFlash 3 / 4: PlasmaFire, 1.5 +-0.1)
  { "HammerPull", 0.6f, 1.0f, TRUE },     // the Jackhammer's swing charging (its volume the charge x 0.6)
  { "HammerMotor", 0.5f, 1.0f, TRUE },    // ...its motor (volume the speed / 2, pitch the speed)
  { "HammerImpact", 1.0f, 1.0f, FALSE },  // ...an enemy hit (its hitSound)
  { "HammerHit1", 1.0f, 1.0f, FALSE },    // ...its impact, green
  { "HammerHit2", 1.0f, 1.0f, FALSE },    // ...yellow
  { "HammerHit3", 1.0f, 1.0f, FALSE },    // ...red
  { "HammerNadeReady", 1.0f, 1.0f, FALSE }, // ...its core back
  { "NailSteam", 0.75f, 0.75f, TRUE },    // ...overheated (its overheatAud: steamLoop3, pitch 0.75)
  { "MagnetBeep", 0.2f, 0.65f, FALSE },   // the nailgun's magnet counting down (its TimeBomb's Beeper: Beep_high)
  { "MagnetBreak", 1.0f, 1.0f, FALSE },   // ...its end (BreakParticleMetal: metal debris - its source's pitch 2 set
                                          // again by its RandomPitch, 0.9..1.1; ours kept the 2)
  { "MarksmanShot", 0.55f, 1.0f, FALSE }, // the Marksman's own shot (its gunShots: Shoot1c3)
  { "AltRevolverShot", 0.55f, 1.0f, FALSE }, // the alternative revolvers' shot (AltRevolverShoot1D)
  { "AltRevolverSuper", 0.5f, 1.0f, FALSE }, // ...their charged shot (RevolverChargeBeamSoundAlt: AltRevolverShoot2D)
  { "RevolverClick", 0.5f, 1.5f, FALSE }, // ...their cocking (RevolverAnimationReceiver.click: RevolverClick)
  { "ZapShoot", 0.35f, 1.5f, FALSE },     // the JumpStart's zapper shot (its magnetShotSound, HarpoonShoot: harpoonShoot, +-0.1)
  { "ZapAttach", 0.66f, 2.5f, FALSE },    // ...caught in an enemy (its attachSound: harpoonPierce, +-0.1)
  { "ZapCharge", 0.75f, 1.0f, TRUE },     // ...charging on him (its own source: ElectricitySurgeContinuous, pitch 1 + charge / 5)
  { "ZapPulse", 1.0f, 2.0f, TRUE },       // ...its LightningPulseOrb running down the cable (pitch 2)
  { "ZapTighten", 1.0f, 1.0f, TRUE },     // ...its cable too long or out of sight (CableTighten: RopeTighten; out of sight pitch 2)
  { "ZapWarning", 0.85f, 1.0f, TRUE },    // ...with it (ZapperWarning; its code's pitch 1, out of sight 2)
  { "ZapSnap", 1.0f, 1.0f, FALSE },       // ...its cable broken while caught (its cableSnap: RopeSnap)
  { "ZapZap", 0.5f, 1.0f, FALSE },        // ...its zap (its zapParticle SparksNail: nailZap, +-0.2)
  { "ZapReady", 0.2f, 3.0f, FALSE },      // ...its charge back (Nailgun Zapper's own source: Bell_10_b, pitch 3)
  { "ZapBoost", 0.85f, 1.0f, FALSE },     // ...a saw through the one it's on (its boostSound: ZapperBoost, +-0.2)
  { "ZapLine", 1.0f, 1.0f, FALSE },       // ...with it, its electricLine's own source (Zap, +-0.1)
  { "RailFire", 0.65f, 1.0f, FALSE },     // the railcannon's shot (its fireSound RailcannonFire: RailcannonFire4)
  { "RailFull", 0.35f, 1.0f, TRUE },      // ...the Electric's full charge (its FullCharge: RailcannonFull)
  { "RailFullHarpoon", 0.35f, 1.0f, TRUE }, // ...the Screwdriver's (HarpoonCharged)
  { "RailFullMalice", 0.45f, 2.0f, TRUE }, // ...the Malicious' (Throat Drone Stereo, pitch 2 - rising to it from 0 at 4 a second)
  { "RailPipClick", 0.35f, 1.0f, FALSE }, // ...a pip lit (its RailCannonPips' click: pitch 1, 1.5, 2, 2.5)
  { "RailReady", 1.0f, 1.0f, FALSE },     // ...its charge full (WeaponCharges' railCannonFullChargeSound) [check: the clip, volume]
  { "RailMaliceFire", 1.0f, 3.0f, FALSE }, // ...the Malicious' shot (RailcannonMaliciousFire: pitch 3; Explosion 1 at 1 and 2)
  { "RailDrill", 0.5f, 1.0f, TRUE },     // ...the Screwdriver's drill drilling (its drillSound: Drill; pitch 1 to 1.5)
  { "ZapAttach", 0.4f, 1.0f, FALSE },    // ...its drill into an enemy (its enemyHitSound: harpoonPierce, 0.4, 0.9..1.1)
  { "LevelNameClick", 0.5f, 0.75f, TRUE }, // the level's name typed (its Level Name Popup's source: countingClick)
  { "WeaponSwitch", 0.35f, 2.0f, FALSE },  // the arm changed (FistControl's own source: Impacts_SIMPLE_003, pitch 2)
  { "PunchHeavySwoosh", 0.5f, 1.0f, FALSE }, // the Knuckleblaster's punch (Arm Red's source: PunchSwooshHeavy, 0.9..1.1)
  { "PunchVeryHeavy", 0.8f, 1.0f, FALSE }, // ...its hit on an enemy (its heavyHit PunchVeryHeavy: punch_heavy 1)
  { "FistReload", 0.5f, 1.0f, FALSE },    // ...its reload after the blast (its ShellEjector's source: fistReload)
  { "HookThrow", 1.0f, 1.0f, FALSE },     // the Whiplash thrown (HookArmThrow: Whiplash Throw Start)
  { "HookHit", 0.65f, 1.5f, FALSE },      // ...caught (HookArmHit: harpoonPierce, pitch 1.5)
  { "HookPull", 0.75f, 1.0f, FALSE },     // ...the pull, or its way back (HookArmPull: Whiplash Pull Start)
  { "HookPullDone", 1.0f, 2.0f, FALSE },  // ...the pull over (HookArmPullDone: Whiplash Catch, pitch 2)
  { "HookCatch", 0.65f, 1.0f, FALSE },    // ...back in the hand (HookArmCatch: Whiplash Catch)
  { "HookWoosh", 0.5f, 1.0f, FALSE },     // ...pulled through the air (HookArmWoosh: Whiplash Whoosh)
  { "HookThrowLoop", 0.35f, 1.0f, TRUE }, // ...flying out (its own source, 0.35: Whiplash Throw Loop, 0.9..1.1)
  { "HookPullLoop", 0.35f, 1.0f, TRUE },  // ...pulling, or coming back (Whiplash Pull Loop)
  { "ItemPickup", 0.5f, 1.5f, FALSE },    // a story's item taken - a skull (its ItemPickUpBubble: 0.5, pitch 1.5 +-0.2)
  { "DualGet", 0.85f, 0.5f, FALSE },     // Dual Wield taken (PowerUpDualGet: BlackHoleLaunch, 0.85, pitch 0.5)
  { "DualEnd", 1.0f, 1.0f, FALSE },      // ...over (PowerUpEnd: EnrageEnd)
  { "SlamWave", 0.5f, 0.75f, FALSE },    // the slam's shockwave: its PhysicalShockwave's soundEffect, SlamSound
                                         // (Impacts_PROCESSED_001, 0.5, pitch 0.75; 3D, heard to 500 u - at him)
  // the slide's scrape by the floor (its FootstepSet's slideParticles): over its wallcling (0.5 there, 1 on the generic)
  // each its own layer, looping
  { "SlideGrass", 0.5f, 1.0f, TRUE },     // SlideScrapeGrass: slide_Grass (0.5)
  { "SlideWood", 0.3f, 1.0f, TRUE },      // SlideScrapeWood: slide_Wood (0.3)
  { "SlideCarpet", 0.35f, 0.45f, TRUE },  // SlideScrapeDust: slide_Carpet (0.35, pitch 0.45)
  { "SlideSnow", 0.5f, 1.0f, TRUE },      // SlideScrapeSnow: slide_Snow (0.5)
  // the Overheat's super saw (NailAltHeated) flying: its loop, by the nearest one's distance (1 to 50 u)
  { "SawHum", 0.25f, 1.0f, TRUE },       // chainsawThrown (0.25)
  // a checkpoint reached: its activateEffect's own source (CheckpointActivate: 0.5, 2D)
  { "CheckpointActivate", 0.5f, 1.0f, FALSE },
  // the level's end window (FinalRank: each of its parts' own source as it comes up)
  { "MenuWindow", 0.6f, 2.0f, FALSE },    // a panel (dark-ui power on off dark 01: 0.6, pitch 2)
  { "MenuWindow", 0.6f, 3.0f, FALSE },    // ...the title's texts - the level's name, its difficulty (pitch 3)
  { "EndCount", 0.4f, 3.0f, TRUE },       // a number counting up (countingClickOrig: 0.4, pitch 3, looping)
  { "Hurt", 0.6f, 1.0f, FALSE },          // a rank's letter (Impacts_PROCESSED_002: 0.6)
  { "ParryHit", 0.6f, 1.5f, FALSE },      // the total's letter (punch_projectile: 0.6, pitch 1.5)...
  { "EndTotal", 0.6f, 1.5f, FALSE },      // ...and its child's source with it (HeadBreak: 0.6, pitch 1.5)
  { "WeaponSwitch", 0.6f, 1.0f, FALSE },  // a secret lit (Impacts_SIMPLE_003: 0.6, played for each)
  // a cannonball broken (its breakEffect BreakParticleBig: its own source and its Dust's, both
  // boulder_impact_on_stones_14 - 1, pitch 0.75 +-0.1 by its RandomPitch; 1, pitch 0.5; 3D, 1 to 50 u, falling straight)
  { "BoulderImpact", 1.0f, 0.75f, FALSE },
  { "BoulderImpact", 1.0f, 0.5f, FALSE },
  // a rocket's harmless explosion (into anything not an enemy - Explosion Rocket Harmless' own source: Explosion
  // Harmless, 1, pitch 1 +-0.25 by its RandomPitch; heard to 75 u)
  { "ExplosionHarmless", 1.0f, 1.0f, FALSE },
  // the HUD coming on piece by piece out of the tube's fall (TubeFall.h, Hud.cpp Boot): its pieces' own sources, heard
  // by the probe at its Sandbox's start (2026-11-26)
  { "MenuStartup", 0.1f, 1.0f, FALSE },      // the stats panel and the gun's: UI Startup (0.1)
  { "MenuWindow", 0.2f, 1.0f, FALSE },       // the stamina's (Panel (3)): dark-ui power on off dark 01 (0.2)
  { "HudPower2", 0.2f, 1.0f, FALSE },        // the health's (Panel (2)): dark-ui power on off dark 02 (0.2)
  { "RevolverCharged", 0.05f, 1.0f, FALSE }, // the crosshair's: BeepBeep_high (0.05)
  // Sam's own rocket launcher shot in ours (the owner, 2026-11-26) - his file in his .gro, as his PlayerWeapons plays it
  // (SOUND_ROCKETLAUNCHER_FIRE on his weapon's sound object: volume 1, its own pitch); Rockets.h us_bSamRocketShot
  { "Models\\Weapons\\RocketLauncher\\Sounds\\_Fire.wav", 1.0f, 1.0f, FALSE },
};

static CSoundObject *_apso[SND_COUNT];
// (a sound played faster than it lasts - the nailgun's shot, 25 a second, 0.14 s long: ULTRAKILL's each its own
// source, overlapping - several objects taken in turn; one object restarted cut it off, a stutter - the owner's,
// 2026-10-21 "brrr, a pause, brrr")
static const INDEX POLY = 4;
static CSoundObject *_apsoPoly[SND_COUNT][POLY - 1];
static INDEX _aiPolyNext[SND_COUNT];
// (and the explosions: the Malicious railcannon's shot is two at once, its blast a third)
// (and the end window's: skipped, its panels come 0.01 s apart, each its own source)
// (the pump's charge: each pump its own instance - Pump's Instantiate(pumpChargeSound): one pump on the next cut it
// short - the tester, 2026-11-21: "the alternative green shotgun's charging sound plays not all of it")
static BOOL Poly(Sound s) {
  return s == SND_NAILSHOT || s == SND_SAWSHOT || s == SND_EXPLOSION || s == SND_ENDPANEL || s == SND_ENDTEXT ||
    s == SND_ENDSECRET || s == SND_BOULDER || s == SND_BOULDERLOW || s == SND_EXPLOSIONHARMLESS || s == SND_PUMPCHARGE;
};

// The player's own gear heard through a TrueStop: ULTRAKILL's sources on its UnfreezeableAudio mixer - the Player's
// own (NewMovement's), his guns' prefabs, the arms and their punches, the ParryLight, the Jackhammer's hitSound, the
// Guns' switch (its data, 2026-10-23). The world's stand still with the game: explosions, coins, rockets in flight,
// a thrown saw, the hook, beams' hits, enemies. (The owner, 2026-10-23: three frozen rockets hammered - ULTRAKILL's
// "ding ding ding", ours a silent film: the hammer's hit paused with the rest.)
static BOOL ThroughStops(Sound s) {
  switch (s) {
    case SND_JUMP: case SND_DASH: case SND_WALLJUMPLAST:
    case SND_REVOLVERSHOT: case SND_REVOLVERSUPER: case SND_REVOLVERCHARGING: case SND_REVOLVERCHARGED:
    case SND_PIERCECHARGE: case SND_WEAPONSWITCH: case SND_CYLINDERCLICK: case SND_TWIRLSHOT: case SND_TWIRLING:
    case SND_MARKSMANSHOT: case SND_ALTREVSHOT: case SND_ALTREVSUPER: case SND_REVOLVERCLICK:
    case SND_PUNCH: case SND_PUNCHHIT: case SND_PARRY: case SND_PARRYHIT:
    case SND_ARMSWITCH: case SND_PUNCHHEAVY: case SND_PUNCHVERYHEAVY:
    case SND_SHOTGUNSHOT: case SND_SHOTGUNCLICK: case SND_SHOTGUNHISS: case SND_PUMP1: case SND_PUMP2: case SND_PUMPCHARGE:
    case SND_SAWCHARGE: case SND_SAWIDLE: case SND_SAWIDLESTART:
    case SND_ROCKETFIRE: case SND_ROCKETFREEZE: case SND_ROCKETUNFREEZE: case SND_ROCKETTICK: case SND_ROCKETWIND:
    case SND_ROCKETFIRESAM:
    case SND_GASSTART: case SND_GASLOOP: case SND_GASSTOP: case SND_GASEMPTY:
    case SND_NAILSHOT: case SND_NAILSPIN: case SND_NAILSTEAM: case SND_SAWSHOT:
    case SND_HAMMERPULL: case SND_HAMMERMOTOR: case SND_HAMMERIMPACT: case SND_HAMMERNADEREADY: case SND_HAMMERSTEAM:
    case SND_ZAPSHOOT: case SND_ZAPREADY: case SND_ZAPSNAP:
    case SND_RAILFULL: case SND_RAILFULLHARPOON: case SND_RAILFULLMALICE: case SND_RAILPIPCLICK:
    // (the end window's: it holds the game in a stop of its own)
    case SND_ENDPANEL: case SND_ENDTEXT: case SND_ENDCOUNT: case SND_ENDRANK: case SND_ENDTOTAL: case SND_ENDTOTALBREAK:
    case SND_ENDSECRET:
      return TRUE;
    default:
      return FALSE;
  }
};

BOOL GoesThroughStops(const CSoundObject *pso) {
  if (pso == NULL) return FALSE;
  for (INDEX s = 0; s < SND_COUNT; s++) {
    if (!ThroughStops((Sound)s)) continue;
    if (_apso[s] == pso) return TRUE;
    for (INDEX k = 0; k < POLY - 1; k++) if (_apsoPoly[s][k] == pso) return TRUE;
  }
  return FALSE;
};

static INDEX _aiHave[SND_COUNT];   // -1: not looked for yet, 0: no file, 1: there
static BOOL _abLooping[SND_COUNT];
static ULONG _ctPlayed = 0;

// the camera
static FLOAT _fDrop = 0.0f;        // m the view is lowered by now
static BOOL _bViewTouched = FALSE; // the view's height is ours to put back
static FLOAT _fViewBase = 0.0f;
void ShakeUk(FLOAT fAmount);
static FLOAT _fShake = 0.0f;       // degrees, decaying
static BOOL _bViewXTouched = FALSE; // the view's side is ours to put back (ULTRAKILL's shake moves it)
static FLOAT _fViewBaseX = 0.0f;
static FLOAT _fDip = 0.0f;         // m a landing has the view down, springing back
static FLOAT _fBob = 0.0f;         // m the walking bob has it down
static FLOAT _fBobPhase = 0.0f;    // degrees: a step each 180
static FLOAT _fTilt = 0.0f;        // degrees of roll into the side keys or a dash
static CSymbolPtr _symViewHeight;

// the steps
static FLOAT _fStepLeft = 0.0f;   // s to the next one while walking
static INDEX _iLastStep = -1;
static ULONG _ulFeetMuted = 0;    // the player whose feet (Sam's sound objects) are silenced (his entity ID; 0: none)
static ULONG _ctSteps = 0;

// the particles
static ULONG _ctEffects = 0;
static BOOL _bEffectsBroken = FALSE;  // the class wouldn't load: none tried again until the next level
static INDEX _iSlideTicks = 0;        // ticks slid on the ground so far
static INDEX _iStoredTicks = 0;       // ticks a stored slam has ridden along

// (ours: Sounds\UltraSam\<name>.wav; a path - Sam's own sound in his .gro - as it is)
static CTFileName File(Sound s) {
  const char *str = _asd[s].strFile;
  if (strchr(str, '\\') != NULL) return CTFileName(CTString(str));
  return CTString("Sounds\\UltraSam\\") + str + ".wav";
};

BOOL Has(Sound s) {
  if (!us_bSounds) return FALSE;
  if (_aiHave[s] == 0) return FALSE;
  if (_aiHave[s] < 0) _aiHave[s] = FileExists(File(s)) ? 1 : 0;
  return _aiHave[s] == 1;
};

static CSoundObject *Start(Sound s, SLONG slFlags) {
  if (!Has(s)) return NULL;
  INDEX iObj = 0;
  if (Poly(s)) {
    iObj = _aiPolyNext[s];
    _aiPolyNext[s] = (iObj + 1) % POLY;
  }
  CSoundObject *&pso = iObj == 0 ? _apso[s] : _apsoPoly[s][iObj - 1];
  if (pso == NULL) pso = new CSoundObject;
  // (the engine takes up to SL_VOLUME_MAX, 4)
  const BOOL bStep = s >= SND_STEP1 && s <= SND_STEP4;
  const FLOAT fVol = Clamp(_asd[s].fVolume * us_fSoundVolume * (bStep ? us_fStepVolume : 1.0f), 0.0f, 4.0f);
  try {
    pso->Play_t(File(s), slFlags);
    pso->SetVolume(fVol, fVol);
    pso->SetPitch(_asd[s].fPitch);
    _ctPlayed++;
    if (us_bTraceSamSounds) US_LOG(SB_TAG " our sound: %s at %.2f\n", File(s).str_String, _pTimer->CurrentTick());
  } catch (char *strError) {
    CPrintF(SB_TAG " sound %s: %s\n", _asd[s].strFile, strError);
    _aiHave[s] = 0;
  }
  return pso;
};

void Play(Sound s) { Start(s, SOF_NONE); };

// (held till the game's end - its stock goes with it)
static CSoundData *_apsdHeld[SND_COUNT];
void Preload(void) {
  for (INDEX s = 0; s < SND_COUNT; s++) {
    if (_apsdHeld[s] != NULL || !Has((Sound)s)) continue;
    try {
      _apsdHeld[s] = _pSoundStock->Obtain_t(File((Sound)s));
    } catch (char *strError) {
      CPrintF(SB_TAG " sound %s: %s\n", _asd[s].strFile, strError);
    }
  }
};

void Loop(Sound s, BOOL bOn) {
  if (bOn == _abLooping[s]) return;
  _abLooping[s] = bOn;
  if (bOn) {
    Start(s, SOF_LOOP);
  } else if (_apso[s] != NULL) {
    _apso[s]->Stop();
  }
};

void PlayAt(Sound s, FLOAT fVolume, FLOAT fPitch) {
  CSoundObject *pso = Start(s, SOF_NONE);
  if (pso == NULL || !Has(s)) return;
  const BOOL bStep = s >= SND_STEP1 && s <= SND_STEP4;
  const FLOAT fVol = Clamp(_asd[s].fVolume * us_fSoundVolume * (bStep ? us_fStepVolume : 1.0f) * fVolume, 0.0f, 4.0f);
  pso->SetVolume(fVol, fVol);
  pso->SetPitch(_asd[s].fPitch * fPitch);
};

void Tune(Sound s, FLOAT fVolume, FLOAT fPitch) {
  CSoundObject *pso = _apso[s];
  if (pso == NULL || !_abLooping[s]) return;
  const FLOAT fVol = Clamp(_asd[s].fVolume * us_fSoundVolume * fVolume, 0.0f, 4.0f);
  pso->SetVolume(fVol, fVol);
  // (the engine's pitch can't be 0: ULTRAKILL's silence there is the volume's)
  pso->SetPitch(Max(_asd[s].fPitch * fPitch, 0.01f));
};

void Volume(Sound s, FLOAT fVolume) {
  CSoundObject *pso = _apso[s];
  if (pso == NULL || !pso->IsPlaying()) return;
  const FLOAT fVol = Clamp(_asd[s].fVolume * us_fSoundVolume * fVolume, 0.0f, 4.0f);
  pso->SetVolume(fVol, fVol);
};

void Stop(Sound s) {
  if (_apso[s] != NULL) _apso[s]->Stop();
  for (INDEX k = 0; k < POLY - 1; k++) {
    if (_apsoPoly[s][k] != NULL) _apsoPoly[s][k]->Stop();
  }
  _abLooping[s] = FALSE;
};

// --- Sam's particles: his BasicEffect entity, as his weapons and monsters spawn it

// Entities' ESpawnEffect (BasicEffects.es), the same layout; built here and handed straight to Initialize (nothing
// copies it)
struct SpawnEffect : public CEntityEvent {
  INDEX betType;
  FLOAT3D vNormal, vDirection, vStretch;
  COLOR colMultiplier;
  SpawnEffect(INDEX iType) : CEntityEvent(game::EVENTCODE_SPAWNEFFECT), betType(iType), vNormal(0, 1, 0),
    vDirection(0, 0, 0), vStretch(1, 1, 1), colMultiplier(C_WHITE | CT_OPAQUE) {};
};

static void Spawn(CEntity *penPlayer, const FLOAT3D &vPos, const SpawnEffect &ee) {
  if (ee.betType < 0 || _bEffectsBroken) return;
  static const CTFileName fnmClass = CTFILENAME("Classes\\BasicEffect.ecl");
  CEntity *penFx = NULL;
  try {
    penFx = penPlayer->GetWorld()->CreateEntity_t(CPlacement3D(vPos, ANGLE3D(0, 0, 0)), fnmClass);
  } catch (char *strError) {
    CPrintF(SB_TAG " effects: %s\n", strError);
    _bEffectsBroken = TRUE;
    return;
  }
  penFx->Initialize(ee);
  _ctEffects++;
};

// The spray Sam's bullets kick up from the floor he's on (none on water).
static INDEX _iFloorNow = -1;   // its surface (OnTick's)
static INDEX FloorHit(void) {
  switch (_iFloorNow) {
    case game::SURFACE_SAND: return game::BET_HIT_SAND;
    case game::SURFACE_RED_SAND: return game::BET_HIT_REDSAND;
    case game::SURFACE_GRASS: case game::SURFACE_GRASS_SLIDING: case game::SURFACE_GRASS_NOIMPACT: return game::BET_HIT_GRASS;
    case game::SURFACE_WOOD: return game::BET_HIT_WOOD;
    case game::SURFACE_SNOW: return game::BET_HIT_SNOW;
    case game::SURFACE_WATER: return -1;
  }
  return game::BET_HIT_STONE;
};

// A bullet hit's spray flying vDir (a hit's "stretch" is the way its spray goes); put 0.5 u off the floor, so it leaves
// no hole (BasicEffects only stains a polygon within 0.3 u)
static void Spray(CEntity *pen, const FLOAT3D &vAt, const FLOAT3D &vDir) {
  SpawnEffect ee(FloorHit());
  ee.vStretch = vDir;
  Spawn(pen, vAt, ee);
};

static void Dust(CEntity *pen, const FLOAT3D &vAt, FLOAT fSize) {
  SpawnEffect ee(game::BET_DUST_FALL);
  ee.vStretch = FLOAT3D(fSize, fSize, fSize);
  Spawn(pen, vAt, ee);
};

// ULTRAKILL's own movement effects (Particles.h), as its NewMovement spawns them - where the player's settings have
// them: the dash's speed lines 10 u ahead looking back; the slide's, 10 u ahead of him all along it (its trails'
// colour the invincible one while a dash's invulnerability rides on); the slam's fall on him; the landing's dust at
// his feet on a hard landing (50 u/s or more down - its LandingImpact). Their centre: the eyes 1.4 u down (its Main
// Camera over its body).
static INDEX _hSlide = 0, _hFall = 0;
static BOOL _bWasSliding = FALSE, _bWasSlamming = FALSE;

// Its slide and wall scrapes by the surface (its FootstepSet's: sparks on the generic; dust, grass, wood, snow), Sam's
// surfaces taken for its - water and the rest: its generic sparks, as its Wet has none of its own
static CTString Scrape(const char *strKind, INDEX iSurface) {
  const char *strOn = "";
  switch (iSurface) {
    case game::SURFACE_SAND: case game::SURFACE_RED_SAND: strOn = "Dust"; break;
    case game::SURFACE_GRASS: case game::SURFACE_GRASS_SLIDING: case game::SURFACE_GRASS_NOIMPACT: strOn = "Grass"; break;
    case game::SURFACE_WOOD: strOn = "Wood"; break;
    case game::SURFACE_SNOW: strOn = "Snow"; break;
  }
  CTString str = CTString(strKind) + strOn;
  if (strOn[0] != 0 && !particles::Have(str.str_String)) str = strKind;
  return str;
};

// The surface's colour on the tinted ones (its SetParticlesColors): its materials' _EnviroParticleColor beside their
// texture's - grass 0.8, wood 1, sand 1.04 of it; stone's and snow's are white: theirs left as they are
static void Tint(INDEX iHandle, INDEX iSurface, const CBrushPolygon *pbpo) {
  FLOAT f = 0.0f;
  switch (iSurface) {
    case game::SURFACE_GRASS: case game::SURFACE_GRASS_SLIDING: case game::SURFACE_GRASS_NOIMPACT: f = 0.8f; break;
    case game::SURFACE_WOOD: f = 1.0f; break;
    case game::SURFACE_SAND: case game::SURFACE_RED_SAND: f = 1.04f; break;
  }
  if (f > 0.0f) particles::TintBy(iHandle, pbpo, f);
};

// Its slide scrape: made as the slide starts 2 u ahead, then 1 u ahead along the way facing back while on the ground
// or a wall (out of sight - 5000 u off - in the air), made anew when the floor's surface changes; its wall scrape: while
// clinging, at the wall 1 u up from where it's touched, facing out of it, anew by the surface. Done: they stop
// emitting (what's out lives on - its DetachScrape)
static INDEX _hSlideScrape = 0, _hWallScrape = 0;
static CTString _strSlideScrape = "", _strWallScrape = "";

static void Scrapes(CEntity *pen, const Events &ev, const FLOAT3D &vBodyIn, const FLOAT3D &vDir) {
  const FLOAT u = 1.9f / 2.9f;
  const FLOAT3D &vUp = ev.vUp;
  // (sliding, its camera is 0.625 u lower over the body: the body that much nearer the eyes)
  const FLOAT3D vBody = ev.bSliding ? vBodyIn + vUp * (0.625f * u) : vBodyIn;
  if (ev.bSliding) {
    const FLOAT3D vAhead = pen->GetPlacement().pl_PositionVector + vDir * (us_fScrapeAhead * u) + vUp * (0.1f * u);
    const CTString str = ev.bGround ? Scrape("SlideScrape", ev.iFloorSurface) : _strSlideScrape;
    if (_hSlideScrape == 0 || (str != _strSlideScrape && str != "")) {
      particles::Stop(_hSlideScrape);
      _hSlideScrape = particles::Spawn((str != "" ? str : CTString("SlideScrape")).str_String, vAhead, -vDir, vUp);
      particles::Boost(_hSlideScrape, us_fScrapeSize, us_fScrapeBright, us_fScrapeRate);
      if (ev.bGround) Tint(_hSlideScrape, ev.iFloorSurface, ev.pbpoFloor);
      _strSlideScrape = str != "" ? str : CTString("SlideScrape");
    } else if (ev.bGround || ev.iWallSurface >= 0) {
      particles::Move(_hSlideScrape, vAhead, -vDir, vUp);
    } else {
      particles::Move(_hSlideScrape, FLOAT3D(5000, 5000, 5000) * u, -vDir, vUp);
    }
  } else if (_hSlideScrape != 0) {
    particles::Stop(_hSlideScrape);
    _hSlideScrape = 0;
    _strSlideScrape = "";
  }
  if (ev.bClinging && ev.iWallSurface >= 0) {
    const CTString str = Scrape("WallScrape", ev.iWallSurface);
    const FLOAT3D vAt = ev.vWallHit + vUp * u;
    FLOAT3D vSide = vUp * ev.vWallNormal;
    if (vSide.Length() < 0.01f) vSide = FLOAT3D(1, 0, 0);
    if (_hWallScrape == 0 || str != _strWallScrape) {
      particles::Stop(_hWallScrape);
      _hWallScrape = particles::Spawn(str.str_String, vAt, ev.vWallNormal, vUp);
      particles::Boost(_hWallScrape, us_fScrapeSize, us_fScrapeBright, us_fScrapeRate);
      Tint(_hWallScrape, ev.iWallSurface, ev.pbpoWall);
      _strWallScrape = str;
    } else {
      particles::Move(_hWallScrape, vAt, ev.vWallNormal, vUp);
    }
  } else if (_hWallScrape != 0) {
    particles::Stop(_hWallScrape);
    _hWallScrape = 0;
    _strWallScrape = "";
  }
};

static void UkEffects(CEntity *pen, const Events &ev, BOOL &bDash, BOOL &bSlide, BOOL &bDust, BOOL &bFall) {
  bDash = particles::Have("Dash");
  bFall = particles::Have("Fall");
  bSlide = particles::Have("Slide");
  bDust = particles::Have("ImpactDust");
  const FLOAT u = 1.9f / 2.9f;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  const FLOAT3D &vUp = ev.vUp;
  const FLOAT3D vBody = plView.pl_PositionVector - vUp * (1.4f * u);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  FLOAT3D vLook = FLOAT3D(0, 0, -1) * m;
  FLOAT3D vLookFlat = vLook - vUp * (vLook % vUp);
  if (vLookFlat.Length() < 0.01f) vLookFlat = FLOAT3D(0, 0, -1) * m - vUp;
  vLookFlat.SafeNormalize();
  FLOAT3D vFlat = ev.vVelocity - vUp * (ev.vVelocity % vUp);
  const FLOAT3D vDir = vFlat.Length() > 0.5f ? vFlat.SafeNormalize() : vLookFlat;
  // the dash: its dodgeParticle
  if (bDash && ev.bDashed) particles::Spawn("Dash", vBody + vDir * (10.0f * u), -vDir, vUp);
  // the slide: its slideParticle, following (its white trails off by the owner's word: us_bSlideLines; Sam's own then
  // still not drawn - ULTRAKILL's scrapes are the slide's)
  if (bSlide && !us_bSlideLines && _hSlide != 0) {
    particles::Kill(_hSlide);
    _hSlide = 0;
  }
  if (bSlide && us_bSlideLines) {
    if (ev.bSliding && !_bWasSliding) {
      particles::Kill(_hSlide);
      _hSlide = particles::Spawn("Slide", vBody + vDir * (10.0f * u), -vDir, vUp);
      particles::SetTrailGradient(_hSlide, ev.bDashing ? "invincibleSlideGradient" : "normalSlideGradient");
    } else if (ev.bSliding) {
      particles::Move(_hSlide, vBody + vDir * (10.0f * u), -vDir, vUp);
      // (its gradient each frame: the invincible one while a dash's invulnerability rides on - its HandleSlideState)
      particles::SetTrailGradient(_hSlide, ev.bDashing ? "invincibleSlideGradient" : "normalSlideGradient");
    } else if (_bWasSliding) {
      particles::Kill(_hSlide);
      _hSlide = 0;
    }
  }
  _bWasSliding = ev.bSliding;
  // the slide's and the wall's scrapes (by the surface)
  if (particles::Have("SlideScrape")) Scrapes(pen, ev, vBody, vDir);
  // the slam: its fallParticle on him - and while a slam is stored, riding along (the owner: "in the slam storage the
  // old particles - the yellow lines of the slam in their place")
  const BOOL bFallOn = ev.bSlamming || ev.bSlamStored || ev.bSlamStoredNow;
  if (bFall) {
    if (bFallOn && !_bWasSlamming) {
      particles::Kill(_hFall);
      _hFall = particles::SpawnOn("Fall", vBody, vLookFlat, vUp);
    } else if (bFallOn) {
      particles::Move(_hFall, vBody, vLookFlat, vUp);
    } else if (_bWasSlamming) {
      particles::Kill(_hFall);
      _hFall = 0;
    }
  }
  _bWasSlamming = bFallOn;
  // a hard landing: its impactDust, facing up
  if (bDust && ev.fLandFall >= 50.0f) particles::Spawn("ImpactDust", pen->GetPlacement().pl_PositionVector, vUp, vLookFlat);
  // (...and its CreateEnviroGibs: bits of the floor under him - 3, up to 5 as its fall nears 100 u/s - from his middle
  // down 5 u)
  if (ev.fLandFall >= 50.0f) {
    const INDEX ctGibs = (INDEX)floorf(Lerp(3.0f, 5.0f, Clamp((ev.fLandFall - 50.0f) / 50.0f, 0.0f, 1.0f)) + 0.5f);
    chunks::Burst(pen, pen->GetPlacement().pl_PositionVector + vUp * u, -vUp, ctGibs);
  }
  // the slam's shockwave (the slide key held through its landing): its GroundCheck's shockwave, a ring growing on the floor
  // - and 10 bits of the floor knocked out with it (its CreateEnviroGibs from the feet, down 5 u)
  if (ev.bShockwave) {
    particles::Spawn("SlamWave", pen->GetPlacement().pl_PositionVector, vLookFlat, vUp);
    chunks::Burst(pen, pen->GetPlacement().pl_PositionVector + vUp * u, -vUp, 10);
  }
};

static void Effects(CEntity *pen, const Events &ev) {
  if (!us_bEffects || pen->IsPredictor()) {
    _iSlideTicks = 0;
    return;
  }
  BOOL bUkDash = FALSE, bUkSlide = FALSE, bUkDust = FALSE, bUkFall = FALSE;
  UkEffects(pen, ev, bUkDash, bUkSlide, bUkDust, bUkFall);
  const FLOAT3D vFeet = pen->GetPlacement().pl_PositionVector;
  const FLOAT3D &vUp = ev.vUp;
  FLOAT3D vFlat = ev.vVelocity - vUp * (ev.vVelocity % vUp);
  const FLOAT fFlat = vFlat.Length();
  const FLOAT3D vDir = fFlat > 0.01f ? vFlat / fFlat : FLOAT3D(0, 0, 0);

  // the slide: sparks (or sand, grass...) ahead of him, about where he'll be in 0.1 s, so they're on screen as he
  // slides into them; dust left behind [check: ULTRAKILL's own are its particles, not taken - D-002]
  if (ev.bSliding && ev.bGround && fFlat > 2.0f && !bUkSlide) {
    _iSlideTicks++;
    if (_iSlideTicks & 1) {
      Spray(pen, vFeet + vDir * (fFlat * 0.1f) + vUp * 0.5f, (vUp * 0.7f - vDir).SafeNormalize());
    }
    if ((_iSlideTicks % 4) == 1) Dust(pen, vFeet + vUp * 0.3f, 0.3f);
  } else {
    _iSlideTicks = 0;
  }

  // the dash: pale streaks along his way, beside and around the view, a tick long (Sam's bullet trails)
  if (ev.bDashing && ev.vVelocity.Length() > 1.0f && !bUkDash) {
    const FLOAT fSpeed = ev.vVelocity.Length();
    const FLOAT3D vWay = ev.vVelocity / fSpeed;
    FLOAT3D vSide = vWay * vUp;
    if (vSide.Length() < 0.01f) vSide = FLOAT3D(1, 0, 0);
    vSide.SafeNormalize();
    const FLOAT fLen = Clamp(fSpeed * _pTimer->TickQuantum * 1.5f, 1.0f, 6.0f);
    for (INDEX i = 0; i < 4; i++) {
      const FLOAT fSide = ((i & 1) ? 1.0f : -1.0f) * (0.7f + pen->FRnd() * 0.8f);
      const FLOAT fHeight = 0.2f + pen->FRnd() * 1.8f;
      SpawnEffect ee(game::BET_BULLETTRAIL);
      ee.vNormal = vWay;
      ee.vStretch = FLOAT3D(0.1f, fLen, 1.0f);
      ee.colMultiplier = 0xC8E6FF00 | UBYTE(96 + pen->FRnd() * 96);
      Spawn(pen, vFeet + vWay * (fSpeed * _pTimer->TickQuantum * pen->FRnd()) + vSide * fSide + vUp * fHeight, ee);
    }
  }

  // slam storage: ULTRAKILL shows a stored slam with sparks going up (the owner, 2026-10-18) - a ring of them flying up
  // as the wall jump stores it, then sparks up from his feet every other tick while it rides along [check: how dense]
  if ((ev.bSlamStoredNow || ev.bSlamStored) && !bUkFall) {
    FLOAT3D vA = FLOAT3D(1, 0, 0) * vUp;
    if (vA.Length() < 0.01f) vA = FLOAT3D(0, 0, 1) * vUp;
    vA.SafeNormalize();
    const FLOAT3D vB = vUp * vA;
    if (ev.bSlamStoredNow) {
      for (INDEX i = 0; i < 6; i++) {
        const FLOAT fAngle = i * 60.0f;
        const FLOAT3D vOut = vA * Cos(fAngle) + vB * Sin(fAngle);
        SpawnEffect ee(game::BET_HIT_STONE);
        ee.vStretch = (vUp * 2.0f + vOut).SafeNormalize();
        Spawn(pen, vFeet + vOut * 0.5f + vUp * 0.3f, ee);
      }
      _iStoredTicks = 0;
    } else if ((++_iStoredTicks & 1) == 0) {
      const FLOAT fAngle = pen->FRnd() * 360.0f;
      SpawnEffect ee(game::BET_HIT_STONE);
      ee.vStretch = vUp;
      Spawn(pen, vFeet + (vA * Cos(fAngle) + vB * Sin(fAngle)) * 0.4f, ee);
    }
  }

  // the slam: a shockwave on the floor (the iron cannon's: 4 is its ball's), dust, and sprays all round - by how far
  // he fell [check: sizes]; none with ULTRAKILL's own (its impact dust and ring, D-029)
  if (ev.bSlamLanded && !bUkDust) {
    const FLOAT fSize = Clamp(ev.fSlamFall / 6.0f, 1.0f, 4.0f);
    SpawnEffect eeWave(game::BET_CANNONSHOCKWAVE);
    eeWave.vNormal = vUp;
    eeWave.vStretch = FLOAT3D(fSize, fSize, fSize);
    Spawn(pen, vFeet + vUp * 0.1f, eeWave);
    Dust(pen, vFeet + vUp * 0.3f, fSize * 0.6f);
    FLOAT3D vA = FLOAT3D(1, 0, 0) * vUp;
    if (vA.Length() < 0.01f) vA = FLOAT3D(0, 0, 1) * vUp;
    vA.SafeNormalize();
    const FLOAT3D vB = vUp * vA;
    for (INDEX i = 0; i < 8; i++) {
      const FLOAT fAngle = i * 45.0f;
      const FLOAT3D vOut = vA * Cos(fAngle) + vB * Sin(fAngle);
      Spray(pen, vFeet + vOut * 0.6f + vUp * 0.5f, (vOut + vUp * 0.8f).SafeNormalize());
    }
  }
};

// --- the steps: ULTRAKILL's walking on the ground (not sliding, dashing or in the air); Sam's feet silenced while
// ours are there - his steps (Sounds\Player\Walk*.wav) and his landing (Land.wav) play through them (Player.es)
static void MuteSamsFeet(CEntity *pen, BOOL bMute) {
  if (pen == NULL) return;
  if (bMute == (_ulFeetMuted == pen->en_ulID)) return;
  const ULONG aulFeet[] = { game::PROP_SO_FOOTL, game::PROP_SO_FOOTR };
  for (INDEX i = 0; i < 2; i++) {
    CSoundObject *pso = (CSoundObject *)player::Prop(pen, aulFeet[i]);
    // (Sam's own parameters for them, Player.es: falloff 20, hot spot 2, volume 1)
    if (pso != NULL) pso->Set3DParameters(20.0f, 2.0f, bMute ? 0.0f : 1.0f, 1.0f);
  }
  _ulFeetMuted = bMute ? pen->en_ulID : 0;
};

static void Steps(CEntity *pen, const Events &ev) {
  const BOOL bOurs = Has(SND_STEP1);
  MuteSamsFeet(pen, bOurs);
  const FLOAT3D vFlat = ev.vVelocity - ev.vUp * (ev.vVelocity % ev.vUp);
  const BOOL bWalking = bOurs && ev.bGround && !ev.bSliding && !ev.bDashing && vFlat.Length() > 2.0f * (1.9f / 2.9f);
  if (!bWalking) {
    // (the first step half a step after he sets off)
    _fStepLeft = us_fStepTime * 0.5f;
    return;
  }
  _fStepLeft -= _pTimer->TickQuantum;
  if (_fStepLeft > 0.0f) return;
  _fStepLeft += Max(us_fStepTime, 0.05f);
  // one of the four, never the same twice running
  INDEX iStep = rand() % 3;
  if (iStep >= _iLastStep && _iLastStep >= 0) iStep++;
  _iLastStep = iStep;
  Play((Sound)(SND_STEP1 + iStep));
  _ctSteps++;
};

// --- debugging: which of Sam's own sounds start (us_bTraceSamSounds 1 - the log names each new one)
INDEX us_bTraceSamSounds = FALSE;
static const ULONG _aulSamSounds[] = { game::PROP_SO_MOUTH, game::PROP_SO_FOOTL, game::PROP_SO_FOOTR, game::PROP_SO_BODY };
static const char *_astrSamSounds[] = { "mouth", "left foot", "right foot", "body" };
static CSoundData *_apsdLast[4];
static FLOAT _afOffsetLast[4];

static void TraceSamSounds(CEntity *pen) {
  for (INDEX i = 0; i < 4; i++) {
    CSoundObject *pso = (CSoundObject *)player::Prop(pen, _aulSamSounds[i]);
    if (pso == NULL) continue;
    // (a silenced one isn't heard: Sam's feet with ours there)
    CSoundData *psd = pso->IsPlaying() && pso->so_sp3.sp3_fMaxVolume > 0.0f ? pso->so_pCsdLink : NULL;
    // a new sound: another one linked, or the same one from its start again
    if (psd != NULL && (psd != _apsdLast[i] || pso->so_fLeftOffset < _afOffsetLast[i])) {
      US_LOG(SB_TAG " Sam's sound (%s): %s at %.2f\n", _astrSamSounds[i], psd->GetName().str_String, _pTimer->CurrentTick());
    }
    _apsdLast[i] = psd;
    _afOffsetLast[i] = psd != NULL ? pso->so_fLeftOffset : 0.0f;
  }
};

// --- the camera (OWNER_IDEAS 11: as ULTRAKILL's; its numbers aren't in its data - CameraController keeps only run-time
// state - so all of them [check] by eye). The view only (D-005).
static void Camera(const Events &ev) {
  const FLOAT u = 1.9f / 2.9f;
  const FLOAT fEase = 0.4f;
  // down: sliding the most, dashing a little (eased in and out) [check: how far, how fast]
  FLOAT fWant = 0.0f;
  if (us_bCamera && ev.bSliding) fWant = us_fSlideCamDrop * u;
  else if (us_bCamera && ev.bDashing) fWant = us_fDashCamDrop * u;
  _fDrop += (fWant - _fDrop) * fEase;
  if (Abs(_fDrop) < 0.005f && fWant == 0.0f) _fDrop = 0.0f;
  // a landing's dip: the faster the fall, the deeper (to a limit), springing back
  if (us_bCamera && ev.fLanding > 2.0f) _fDip = Max(_fDip, Min(ev.fLanding * us_fLandDip, us_fLandDipMax) * u);
  else _fDip *= 0.65f;
  if (_fDip < 0.005f) _fDip = 0.0f;
  // the walking bob: a dip with each step (in time with them)
  const FLOAT3D vFlat = ev.vVelocity - ev.vUp * (ev.vVelocity % ev.vUp);
  const BOOL bWalking = us_bCamera && ev.bGround && !ev.bSliding && !ev.bDashing && vFlat.Length() > 2.0f * u;
  if (bWalking) {
    _fBobPhase += 180.0f * _pTimer->TickQuantum / Max(us_fStepTime, 0.05f);
    _fBob = Abs(Sin(_fBobPhase)) * us_fWalkBob * u;
  } else {
    _fBobPhase = 0.0f;
    _fBob *= 0.5f;
    if (_fBob < 0.002f) _fBob = 0.0f;
  }
  // the tilt (a roll): into the side keys while strafing, more into a dash across the view (eased) - off like
  // ULTRAKILL's "camera tilt" option [check: the angles, the sign]
  FLOAT fTilt = 0.0f;
  if (us_bCamera && us_bCameraTilt) {
    fTilt = ev.bDashing ? ev.fDashSide * us_fDashTilt : ev.fSide * us_fStrafeTilt;
    if (ev.bSliding) fTilt = ev.fSide * us_fStrafeTilt;
  }
  _fTilt += (fTilt - _fTilt) * 0.3f;
  if (Abs(_fTilt) < 0.02f && fTilt == 0.0f) _fTilt = 0.0f;
  // the shake dies away
  _fShake *= 0.6f;
  if (_fShake < 0.05f) _fShake = 0.0f;
};


// --- ULTRAKILL's camera, steps, landings and wind, as its code has them (us_bUkFeel; the uk preset, D-026; MECHANICS
// 1.5d). Its camera works every frame: here the tick is cut into frames of 1/120 s. u: its units (eyes 2.9 u over the
// feet, D-013).
static const FLOAT UK_U = 1.9f / 2.9f;
static FLOAT _fUkBody = 0.0f;     // u the body is lower sliding (its collider shorter: at once)
static FLOAT _fUkDrop = 0.0f;     // u the view goes down sliding (eased)
static FLOAT _fUkBob = 0.0f;      // u the walking bob has it down
static BOOL _bUkBobUp = FALSE;    // the bob on its way back up
static FLOAT _fUkTilt = 0.0f;     // degrees
static FLOAT _fUkTiltSpeed = 0.0f;// degrees a second (its spring back to level)
static FLOAT _fUkShake = 0.0f;    // u
static FLOAT _fUkShakeX = 0.0f, _fUkShakeY = 0.0f;  // u the shake has the view aside and up now
static FLOAT _fUkStepTimer = 1.0f;
static FLOAT _fUkFovMul = 1.0f;   // of the player's FOV now
static FLOAT _fZoomMul = 1.0f;    // ...and a zoom's (SetZoom)
static FLOAT _fZoomPrev = 1.0f, _tmZoomSet = -1.0f;   // ...as its tick began, the tick it was last set
static INDEX _iUkFovView = -1;    // the heading's view the FOV was set for (-1: none)
static CSymbolPtr _symFov;
static BOOL _bFovTouched = FALSE;
static FLOAT _fFovBase = 90.0f;

// a spring to a target in about fTime s, never overshooting (for the tilt's way back to level)
static FLOAT SpringTo(FLOAT f, FLOAT fTarget, FLOAT &fSpeed, FLOAT fTime, FLOAT dt) {
  const FLOAT w = 2.0f / fTime;
  const FLOAT x = w * dt;
  const FLOAT e = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
  const FLOAT d = f - fTarget;
  const FLOAT t = (fSpeed + w * d) * dt;
  fSpeed = (fSpeed - w * t) * e;
  FLOAT fNew = fTarget + (d + t) * e;
  if ((fTarget - f > 0.0f) == (fNew > fTarget)) {
    fNew = fTarget;
    fSpeed = 0.0f;
  }
  return fNew;
};

static FLOAT Towards(FLOAT f, FLOAT fTarget, FLOAT fStep) {
  if (Abs(fTarget - f) <= fStep) return fTarget;
  return f + (fTarget > f ? fStep : -fStep);
};

void ShakeUk(FLOAT fAmount) {
  const FLOAT f = fAmount * Max(us_fScreenShake, 0.0f);
  if (f > 0.0f && _fUkShake < f) _fUkShake = f;
};

// (its CameraShake called each frame it draws - a slide's, a ride on a rocket, a saw in a wall: ours once a tick, so held
// at least this every frame till the next tick - through a stop too, its Update going on with the time stopped. Its shake
// now dying by the frames' real time, a tick's once died in a frame or two: it blinked at 20 a second)
static FLOAT _fUkShakeHeld = 0.0f;
static FLOAT _tmUkShakeHeld = -1.0f;   // the tick it was held for

void ShakeHold(FLOAT fAmount) {
  ShakeUk(fAmount);
  const FLOAT f = fAmount * Max(us_fScreenShake, 0.0f);
  const FLOAT tmNow = _pTimer->CurrentTick();
  if (Abs(tmNow - _tmUkShakeHeld) > 0.001f) _fUkShakeHeld = 0.0f;
  _tmUkShakeHeld = tmNow;
  _fUkShakeHeld = Max(_fUkShakeHeld, f);
};

static void StepsUk(CEntity *pen, const Events &ev) {
  const BOOL bOurs = Has(SND_STEP1);
  MuteSamsFeet(pen, bOurs);
  if (!bOurs) return;
  // a step each time its timer of 1 runs down: 3 a second at full speed (15 u/s and over), slower slower
  if (ev.bWalking) {
    const FLOAT fSpeed = Min(ev.vVelocity.Length() / UK_U, 15.0f) / 15.0f;
    _fUkStepTimer -= fSpeed * _pTimer->TickQuantum * 3.0f;
  }
  if (_fUkStepTimer <= 0.0f) {
    _fUkStepTimer = 1.0f;
    INDEX iStep = rand() % 3;
    if (iStep >= _iLastStep && _iLastStep >= 0) iStep++;
    _iLastStep = iStep;
    PlayAt((Sound)(SND_STEP1 + iStep), 1.0f, 0.9f + (rand() % 1000) * 0.0002f);
    _ctSteps++;
  }
};

// a step's sound at a volume of ULTRAKILL's (its walking step is 0.25)
static void StepAt(FLOAT fVolume) {
  if (!Has(SND_STEP1)) return;
  INDEX iStep = rand() % 3;
  if (iStep >= _iLastStep && _iLastStep >= 0) iStep++;
  _iLastStep = iStep;
  PlayAt((Sound)(SND_STEP1 + iStep), fVolume / 0.25f, 0.9f + (rand() % 1000) * 0.0002f);
};

// Its slide's scrape by the floor (its FootstepSet's slideParticles, Sam's surfaces taken as Scrape() takes them): the
// generic - its wallcling alone, at 1; sand, grass, wood, snow - its wallcling at 0.5 and that floor's own layer (the
// owner, 2026-10-26: "ULTRAKILL's slide sound has another tone"). Its wall's: wallcling 0.7 on the generic, 0.35 on those.
static INDEX SlideLayer(INDEX iSurface) {
  switch (iSurface) {
    case game::SURFACE_SAND: case game::SURFACE_RED_SAND: return SND_SLIDECARPET;
    case game::SURFACE_GRASS: case game::SURFACE_GRASS_SLIDING: case game::SURFACE_GRASS_NOIMPACT: return SND_SLIDEGRASS;
    case game::SURFACE_WOOD: return SND_SLIDEWOOD;
    case game::SURFACE_SNOW: return SND_SLIDESNOW;
  }
  return -1;
};
static INDEX _iLastLayer = -1;   // the last slide's (the status')

// the tube's fall (TubeFall.h): its wind (a volume under 0 - none) and its landing due on the next tick (u/s; 0 none)
static FLOAT _fTubeWindVol = -1.0f, _fTubeWindPitch = 0.0f, _fTubeLand = 0.0f;

static void SoundsUk(CEntity *pen, const Events &ev) {
  StepsUk(pen, ev);
  if (ev.bDashed) Play(SND_DASH);
  if (ev.bDashRefused) Play(SND_STAMINAFAIL);
  // the jump's sound at 0.75; a bounce in the slam's first window higher (0.85, pitch 2); a wall jump higher each time,
  // the last one with its own on top
  if (ev.bWallJumped) {
    PlayAt(SND_JUMP, 0.75f, 1.0f + 0.25f * ev.iWallJumpsDone);
    if (ev.iWallJumpsDone == 3) PlayAt(SND_WALLJUMPLAST, 0.75f, 1.0f);
  }
  if (ev.bJumped) {
    if (ev.bDashJumped && Has(SND_DASHJUMP)) Play(SND_DASHJUMP);
    if (ev.bSuperBounce) PlayAt(SND_JUMP, 0.85f, 2.0f);
    else PlayAt(SND_JUMP, 0.75f, 1.0f);
  }
  // a landing: up to 50 u/s its own sound, louder the faster, and two soft steps; faster, two hard steps (the impact)
  if (ev.fLandFall > 0.0f) {
    if (ev.fLandFall <= 50.0f) {
      PlayAt(SND_LAND, 0.5f + ev.fLandFall * 0.01f, 0.9f + (rand() % 1000) * 0.0002f);
      StepAt(0.5f);
    } else {
      // (its LandingImpact: hard steps, and its impactDust - DustBig, whose own source is LandingHeavy, 0.9; a slam's
      // landing has it below already. The probe heard it out of the Sandbox's fall, 2026-11-26)
      StepAt(1.0f);
      if (!ev.bSlamLanded) Play(SND_SLAMLAND);
    }
  }
  if (ev.bSlamLanded) Play(SND_SLAMLAND);
  // (the shockwave's own on top of the landing's - the owner: "with ctrl held the slam has another sound")
  if (ev.bShockwave) {
    Play(SND_SLAMWAVE);
    ShakeUk(0.75f);
  }
  const BOOL bSlideLoop = ev.bSliding && ev.bGround;
  if (_abLooping[SND_SLIDELOOP] && !ev.bSliding) Play(SND_SLIDESTOP);
  // (the floor's layer anew as its surface changes - its scrape made anew; none of it read: its wallcling alone, at 1)
  INDEX iLayer = -1;
  if (bSlideLoop) {
    iLayer = SlideLayer(ev.iFloorSurface);
    if (iLayer >= 0 && !Has((Sound)iLayer)) iLayer = -1;
    _iLastLayer = iLayer;
  }
  for (INDEX s = SND_SLIDEGRASS; s <= SND_SLIDESNOW; s++) Loop((Sound)s, s == iLayer);
  Loop(SND_SLIDELOOP, bSlideLoop);
  if (bSlideLoop) Tune(SND_SLIDELOOP, iLayer >= 0 ? 0.5f : 1.0f, 1.0f);
  Loop(SND_WALLCLING, ev.bClinging);
  if (ev.bClinging) Tune(SND_WALLCLING, SlideLayer(ev.iWallSurface) >= 0 ? 0.5f : 1.0f, 1.0f);
  // the wind past him: falling faster than 20 u/s, louder and higher the faster (or the wind state's, plainly)
  const FLOAT fDown = -(ev.vVelocity % ev.vUp) / UK_U;
  FLOAT fVol = 0.0f, fPitch = 0.0f;
  if (!ev.bGround) {
    if (fDown > 20.0f) {
      fVol = fDown / 80.0f;
      fPitch = fDown / 120.0f;
    }
    if (ev.fWind > 0.0f) {
      fVol = Min(ev.fWind, 1.0f);
      fPitch = 1.0f;
    }
  }
  // (the tube's fall: its wind - he stands, the picture falls)
  if (_fTubeWindVol >= 0.0f) {
    fVol = _fTubeWindVol;
    fPitch = _fTubeWindPitch;
  }
  Loop(SND_WOOSH, fVol > 0.0f);
  if (fVol > 0.0f) Tune(SND_WOOSH, fVol, fPitch);
};

static void CameraUk(const Events &ev) {
  const INDEX ctFrames = 6;
  const FLOAT dt = _pTimer->TickQuantum / ctFrames;
  const FLOAT fSpeed = ev.vVelocity.Length() / UK_U;
  // the shake: a slide on the ground or a wall shakes it 0.1 each frame (its HandleSlideState, in its Update - the owner:
  // "the slide shakes in ULTRAKILL"); thrown about and dying each frame drawn, by real time (ShakeFrameOn)
  if (ev.bSliding && (ev.bGround || ev.iWallSurface >= 0)) ShakeHold(0.1f);
  for (INDEX i = 0; i < ctFrames; i++) {
    // the tilt: springs back to level (half a second) while it leans into the side keys - 1 degree, 5 in a dash or a
    // slide, faster then; the "camera tilt" option off: back to level only
    _fUkTilt = SpringTo(_fUkTilt, 0.0f, _fUkTiltSpeed, 0.5f, dt);
    if (us_bCamera && us_bCameraTilt) {
      const FLOAT fTarget = ev.fSide * (ev.bBoost ? 5.0f : 1.0f);
      const FLOAT fRate = ev.bBoost ? 100.0f : 25.0f;
      _fUkTilt = Towards(_fUkTilt, fTarget, dt * fRate * (Abs(_fUkTilt - fTarget) + 0.01f));
    } else {
      _fUkTilt = Towards(_fUkTilt, 0.0f, dt * 25.0f * (Abs(_fUkTilt) + 0.01f));
    }
    // sliding: the body shorter at once (1.125 u), the view lower besides (0.625 u), eased
    const BOOL bLow = ev.bSliding || ev.bDucked;
    _fUkBody = bLow ? 1.125f : 0.0f;
    const FLOAT fDropTo = bLow ? 0.625f : 0.0f;
    if (_fUkDrop != fDropTo) _fUkDrop = Towards(_fUkDrop, fDropTo, (Abs(fDropTo - _fUkDrop) + 0.5f) * 10.0f * dt);
    // the walking bob: down 0.1 u and back at 0.5 u/s (slower walking slower) - not while shaking or the view settling
    if (_fUkShake <= 0.0f) {
      if (ev.bWalking && !ev.bSliding && _fUkDrop == fDropTo) {
        const FLOAT fStep = 0.5f * dt * Min(fSpeed, 15.0f) / 15.0f;
        _fUkBob = Towards(_fUkBob, _bUkBobUp ? 0.0f : 0.1f, fStep);
        if (_fUkBob >= 0.1f) _bUkBobUp = TRUE;
        else if (_fUkBob <= 0.0f) _bUkBobUp = FALSE;
      } else {
        _fUkBob = 0.0f;
        _bUkBobUp = FALSE;
      }
    }
    // the FOV: a dash or slide straight ahead narrows it by a twentieth, straight back widens it by a tenth - at once;
    // back at 300 degrees a second
    if (ev.bBoost && ev.iHeadingView == 0) _fUkFovMul = 0.95f;
    else if (ev.bBoost && ev.iHeadingView == 1) _fUkFovMul = 1.1f;
    else if (!ev.bBoost) _fUkFovMul = Towards(_fUkFovMul, 1.0f, 300.0f * dt / Max(_fFovBase, 1.0f));
  }
  if (!us_bCamera) {
    _fUkBody = _fUkDrop = _fUkBob = _fUkTilt = _fUkShake = 0.0f;
    _fUkFovMul = 1.0f;
  }
};

void OnFrame(void) {
  // the FOV: Sam's own (plr_fFOV) changed only while ours differs, put back as it comes back
  if (!_symFov.Exists()) _symFov.Find("plr_fFOV");
  if (!_symFov.Exists()) return;
  const FLOAT fZoom = _pTimer->CurrentTick() == _tmZoomSet ?
    Lerp(_fZoomPrev, _fZoomMul, Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f)) : _fZoomMul;
  const FLOAT fMul = (us_bUkFeel ? _fUkFovMul : 1.0f) * fZoom;
  const BOOL bOurs = Abs(fMul - 1.0f) > 0.0001f;
  if (bOurs) {
    if (!_bFovTouched) {
      _fFovBase = _symFov.GetFloat();
      _bFovTouched = TRUE;
    }
    _symFov.GetFloat() = _fFovBase * fMul;
  } else if (_bFovTouched) {
    _symFov.GetFloat() = _fFovBase;
    _bFovTouched = FALSE;
  }
};

void KickFov(FLOAT fShare) {
  // (on top of what a dash or slide has it at; back to 1 as the camera's way is)
  _fUkFovMul += fShare;
  OnFrame();
};

// (the mouse: ULTRAKILL's look x the FOV now / its default while zooming - Sam's sensitivity x the zoom)
static void ZoomMouse(FLOAT fMul) {
  static CSymbolPtr symSens;
  if (!symSens.Exists()) symSens.Find("inp_fMouseSensitivity");
  if (!symSens.Exists()) return;
  const BOOL bSlow = us_bZoomMouse && fMul < 1.0f;
  if (bSlow) {
    if (us_fZoomSensBase <= 0.0f) us_fZoomSensBase = symSens.GetFloat();
    symSens.GetFloat() = us_fZoomSensBase * fMul;
  } else if (us_fZoomSensBase > 0.0f) {
    symSens.GetFloat() = us_fZoomSensBase;
    us_fZoomSensBase = 0.0f;
  }
};

void SetZoom(FLOAT fMul) {
  fMul = Clamp(fMul, 0.1f, 1.0f);
  // (a game quit zoomed: its own sensitivity back the first time here)
  static BOOL bChecked = FALSE;
  if (!bChecked) {
    bChecked = TRUE;
    if (us_fZoomSensBase > 0.0f && _fZoomMul >= 1.0f) ZoomMouse(1.0f);
  }
  // (the zoom the tick began with kept: each frame drawn between the two - ours jumped a tick at a time, 15 degrees, the
  // owner's "the zoom isn't smooth")
  if (_pTimer->CurrentTick() != _tmZoomSet) {
    _fZoomPrev = _fZoomMul;
    _tmZoomSet = _pTimer->CurrentTick();
  }
  if (fMul == _fZoomMul) return;
  _fZoomMul = fMul;
  ZoomMouse(fMul);
  OnFrame();
};

void ApplyPreset(BOOL bUk) {
  us_bUkFeel = bUk;
  _fUkFovMul = 1.0f;
  OnFrame();
};

static FLOAT _tmRulesTick = -1.0f;   // the last tick our movement's rules gave the camera its events (OnTick)

void TubeWind(FLOAT fVolume, FLOAT fPitch) {
  _fTubeWindVol = fVolume;
  _fTubeWindPitch = fPitch;
};

void TubeLanding(FLOAT fFall) { _fTubeLand = fFall; };

void OnTick(CEntity *pen, const Events &evRules) {
  // (the tube's landing, given as his own - a hard one past 50 u/s)
  Events ev = evRules;
  if (_fTubeLand > 0.0f) {
    ev.bLanded = TRUE;
    ev.fLanding = Max(ev.fLanding, _fTubeLand);
    ev.fLandFall = Max(ev.fLandFall, _fTubeLand);
    _fTubeLand = 0.0f;
  }
  _tmRulesTick = _pTimer->CurrentTick();
  _iFloorNow = ev.iFloorSurface;
  if (us_bTraceSamSounds) {
    TraceSamSounds(pen);
    if (ev.bJumped) US_LOG(SB_TAG " V1 jumped at %.2f\n", _pTimer->CurrentTick());
    if (ev.bLanded || ev.bSlamLanded) US_LOG(SB_TAG " V1 landed at %.2f\n", _pTimer->CurrentTick());
  }
  Effects(pen, ev);
  if (us_bUkFeel) {
    SoundsUk(pen, ev);
    CameraUk(ev);
    return;
  }
  Loop(SND_WOOSH, FALSE);
  Steps(pen, ev);
  if (ev.bDashed) Play(SND_DASH);
  if (ev.bDashRefused) Play(SND_STAMINAFAIL);
  // ULTRAKILL's last wall jump has its own sound ("Error"), the others the jump's
  if (ev.bWallJumped) Play(ev.bLastWallJump && Has(SND_WALLJUMPLAST) ? SND_WALLJUMPLAST : SND_JUMP);
  // a dash jump has its own (DashJumpSound: Dodge, pitch 1.5)
  if (ev.bJumped) Play(ev.bDashJumped && Has(SND_DASHJUMP) ? SND_DASHJUMP : SND_JUMP);
  if (ev.bSlamLanded) {
    Play(SND_SLAMLAND);
    _fShake = us_fSlamShake;
  } else if (ev.bLanded) {
    Play(SND_LAND);
  }
  // the slide's loop while sliding on the ground; its stop sound as it ends
  const BOOL bSlideLoop = ev.bSliding && ev.bGround;
  if (_abLooping[SND_SLIDELOOP] && !ev.bSliding) Play(SND_SLIDESTOP);
  Loop(SND_SLIDELOOP, bSlideLoop);
  Loop(SND_WALLCLING, ev.bClinging);
  Camera(ev);
};

void CameraAtRest(CEntity *pen) {
  if (!us_bCameraAtRest || pen == NULL || _tmRulesTick >= _pTimer->CurrentTick() - _pTimer->TickQuantum * 1.5f) return;
  Events ev;
  memset(&ev, 0, sizeof(ev));
  ev.vUp = FLOAT3D(0.0f, 1.0f, 0.0f);
  ev.iWallSurface = ev.iFloorSurface = -1;
  if (us_bUkFeel) CameraUk(ev);
  else Camera(ev);
  // (the view his own again: the roll level, the height back - not a dead one's, Sam's death has its own)
  if (pen->GetFlags() & ENF_ALIVE) ApplyView(pen);
};

// (Finite.h: the camera's own numbers - its drops, bob, tilt, shake - and his view's place: none kept that isn't a number;
// a view placed "nowhere" shows only the level's background - a tester's, 2026-11-28 - and stays so till a save's load)
static ULONG _ctViewFixed = 0;
static void KeepViewNumbers(CEntity *pen) {
  BOOL b = FALSE;
  b |= finite::Fix(_fDrop);
  b |= finite::Fix(_fShake);
  b |= finite::Fix(_fDip);
  b |= finite::Fix(_fBob);
  b |= finite::Fix(_fBobPhase);
  b |= finite::Fix(_fTilt);
  b |= finite::Fix(_fUkBody);
  b |= finite::Fix(_fUkDrop);
  b |= finite::Fix(_fUkBob);
  b |= finite::Fix(_fUkTilt);
  b |= finite::Fix(_fUkTiltSpeed);
  b |= finite::Fix(_fUkShake);
  b |= finite::Fix(_fUkShakeX);
  b |= finite::Fix(_fUkShakeY);
  b |= finite::Fix(_fUkStepTimer, 1.0f);
  b |= finite::Fix(_fUkFovMul, 1.0f);
  CPlayerEntity *ppl = (CPlayerEntity *)pen;
  CPlacement3D *apl[2] = { &ppl->en_plViewpoint, &ppl->en_plLastViewpoint };
  for (INDEX i = 0; i < 2; i++) {
    if (!finite::Is(apl[i]->pl_PositionVector)) {
      apl[i]->pl_PositionVector = FLOAT3D(0, _pShell->GetFLOAT("plr_fViewHeightStand"), 0);
      b = TRUE;
    }
    FLOAT3D vAngle(apl[i]->pl_OrientationAngle(1), apl[i]->pl_OrientationAngle(2), apl[i]->pl_OrientationAngle(3));
    if (finite::Fix(vAngle)) {
      apl[i]->pl_OrientationAngle = ANGLE3D(0, 0, 0);
      b = TRUE;
    }
  }
  if (b) {
    _ctViewFixed++;
    if (_ctViewFixed <= 10) US_LOG(SB_TAG " feel: the camera's numbers not numbers - put back at rest\n");
  }
};

void ApplyView(CEntity *pen) {
  if (pen == NULL) return;
  KeepViewNumbers(pen);
  CPlacement3D &plView = ((CPlayerEntity *)pen)->en_plViewpoint;
  if (!us_bCamera) {
    _fDrop = _fShake = _fDip = _fBob = _fTilt = 0.0f;
  }
  // (ULTRAKILL's camera: its drops and bob in u; its shake is the frame's: ShakeFrameOn)
  const BOOL bUk = us_bUkFeel != 0;
  const FLOAT fDown = bUk ? (_fUkBody + _fUkDrop + _fUkBob) * UK_U : _fDrop + _fDip + _fBob;
  // the height: lowered from the standing view while ours; given back to Sam's code at once when it's zero again
  if (fDown != 0.0f) {
    if (!_bViewTouched) {
      if (!_symViewHeight.Exists()) _symViewHeight.Find("plr_fViewHeightStand");
      _fViewBase = _symViewHeight.Exists() ? _symViewHeight.GetFloat() : 1.9f;
      _bViewTouched = TRUE;
    }
    plView.pl_PositionVector(2) = _fViewBase - fDown;
  } else if (_bViewTouched) {
    plView.pl_PositionVector(2) = _fViewBase;
    _bViewTouched = FALSE;
  }
  // the roll: the tilt, and the shake - dying away, alternating - over it (us_fScreenShake: ULTRAKILL's "screen shake")
  static BOOL _bSide = FALSE;
  _bSide = !_bSide;
  // (paused: none - as the UK shake's, ShakeFrameOn)
  const BOOL bPaused = _pNetwork->IsPaused() || GetGameAPI()->IsMenuOn();
  const FLOAT fShake = bPaused ? 0.0f : _fShake * Max(us_fScreenShake, 0.0f);
  if (bUk) plView.pl_OrientationAngle(3) = -_fUkTilt;
  else plView.pl_OrientationAngle(3) = -_fTilt + (fShake > 0.0f ? (_bSide ? fShake : -fShake) : 0.0f);
};

void Reset(CEntity *pen) {
  for (INDEX i = 0; i < SND_COUNT; i++) Loop((Sound)i, FALSE);
  _fDrop = _fShake = _fDip = _fBob = _fTilt = 0.0f;
  _fBobPhase = 0.0f;
  _fUkBody = _fUkDrop = _fUkBob = _fUkTilt = _fUkTiltSpeed = _fUkShake = _fUkShakeHeld = 0.0f;
  _tmUkShakeHeld = -1.0f;
  _fUkFovMul = 1.0f;
  OnFrame();
  if (pen != NULL) ApplyView(pen);
  // Sam's feet sound again
  MuteSamsFeet(pen, FALSE);
  if (pen == NULL) _ulFeetMuted = 0;
  _bViewTouched = FALSE;
  _iSlideTicks = 0;
  _bEffectsBroken = FALSE;
  // (files may have come or gone: looked for again)
  for (INDEX i = 0; i < SND_COUNT; i++) _aiHave[i] = -1;
};

void Free(void) {
  for (INDEX i = 0; i < SND_COUNT; i++) {
    if (_apso[i] != NULL) {
      _apso[i]->Stop();
      delete _apso[i];
      _apso[i] = NULL;
    }
    for (INDEX k = 0; k < POLY - 1; k++) {
      if (_apsoPoly[i][k] == NULL) continue;
      _apsoPoly[i][k]->Stop();
      delete _apsoPoly[i][k];
      _apsoPoly[i][k] = NULL;
    }
    _abLooping[i] = FALSE;
  }
};

// --- Sam's quotes spoken by SAM: the classic Software Automatic Mouth (1982) - V1's voice in the fans' dubs, the one
// ULTRAKILL's Swordsmachine screams with (the owner's pick, 2026-10-26: "КЛАССИЧЕСКИЙ СЭМ 1 В 1"). The same line,
// rendered by tools/render_sam_quotes.py into Sounds\UltraSam\Quotes under its file's own name, put on his speech
// object in place of Sam's as it starts - its 3D place and loudness kept (Player.es SetSpeakMouthPitch).
INDEX us_bRoboSam = TRUE;
static const char *QUOTES_DIR = "Sounds\\UltraSam\\Quotes\\";
static ULONG _ctRobo = 0;
static CTString _strLastRobo;
static CTFileName _fnmNoRobo;   // the last line with no SAM version (Sam's own stays; not looked for each tick again)

// (a line of his just started on this object - his speech's, a level's speaker's: SAM's in its place, the object's own
// way of playing it kept)
static BOOL RoboOn(CSoundObject *pso, SLONG slFlags, const char *strWhose) {
  if (pso == NULL || !pso->IsPlaying() || pso->so_pCsdLink == NULL) return FALSE;
  CTFileName fnm = pso->so_pCsdLink->GetName();
  if (fnm.FindSubstr(CTString(QUOTES_DIR)) == 0 || fnm == _fnmNoRobo) return FALSE;
  const CTFileName fnmSam = CTString(QUOTES_DIR) + fnm.FileName() + fnm.FileExt();
  if (!FileExists(fnmSam)) {
    _fnmNoRobo = fnm;
    if (us_bTraceSamSounds) US_LOG(SB_TAG " Sam's quote with no SAM version: %s\n", fnm.str_String);
    return FALSE;
  }
  try {
    pso->Play_t(fnmSam, slFlags);
    _ctRobo++;
    _strLastRobo = fnm.FileName();
    if (us_bTraceSamSounds) {
      US_LOG(SB_TAG " Sam's quote by SAM%s: %s at %.2f\n", strWhose, fnmSam.str_String, _pTimer->CurrentTick());
    }
    return TRUE;
  } catch (char *strError) {
    CPrintF(SB_TAG " quote %s: %s\n", fnmSam.str_String, strError);
    _fnmNoRobo = fnm;
  }
  return FALSE;
};

static void RoboQuote(CEntity *pen) {
  RoboOn((CSoundObject *)player::Prop(pen, game::PROP_SO_SPEECH), SOF_3D | SOF_VOLUMETRIC, "");
};

// the tube's fall (TubeFall.h): Sam's quotes held - his speech stopped as a line starts, the line kept for its end
static BOOL _bHoldQuotes = FALSE;
static CTFileName _fnmHeldQuote;

static void HoldQuote(CEntity *pen) {
  CSoundObject *pso = (CSoundObject *)player::Prop(pen, game::PROP_SO_SPEECH);
  if (pso == NULL || !pso->IsPlaying() || pso->so_pCsdLink == NULL) return;
  _fnmHeldQuote = pso->so_pCsdLink->GetName();
  pso->Stop();
  US_LOG(SB_TAG " Sam's quote held till the tube's landing: %s\n", _fnmHeldQuote.str_String);
};

void HoldQuotes(CEntity *pen, BOOL bHold) {
  if (!bHold && _bHoldQuotes && pen != NULL && _fnmHeldQuote != "") {
    CSoundObject *pso = (CSoundObject *)player::Prop(pen, game::PROP_SO_SPEECH);
    // (his own file - or SAM's in its place, RoboOn's way)
    CTFileName fnm = _fnmHeldQuote;
    if (us_bRoboSam && fnm.FindSubstr(CTString(QUOTES_DIR)) != 0) {
      const CTFileName fnmSam = CTString(QUOTES_DIR) + fnm.FileName() + fnm.FileExt();
      if (FileExists(fnmSam)) fnm = fnmSam;
    }
    if (pso != NULL) {
      try {
        pso->Play_t(fnm, SOF_3D | SOF_VOLUMETRIC);
        US_LOG(SB_TAG " Sam's quote said at the tube's landing: %s\n", fnm.str_String);
      } catch (char *strError) {
        CPrintF(SB_TAG " quote %s: %s\n", fnm.str_String, strError);
      }
    }
  }
  if (!bHold) _fnmHeldQuote = "";
  _bHoldQuotes = bHold;
};

void TestQuote(CEntity *pen, const CTFileName &fnmQuote) {
  CSoundObject *pso = (CSoundObject *)player::Prop(pen, game::PROP_SO_SPEECH);
  if (pso == NULL) return;
  try {
    pso->Set3DParameters(50.0f, 10.0f, 2.0f, 1.0f);
    pso->Play_t(fnmQuote, SOF_3D | SOF_VOLUMETRIC);
    US_LOG(SB_TAG " test quote: %s\n", fnmQuote.str_String);
  } catch (char *strError) {
    CPrintF(SB_TAG " test quote %s: %s\n", fnmQuote.str_String, strError);
  }
};

// --- Sam's voice and body: stopped as they start (his feet are silenced by their volume instead: Player.es sets the
// mouth's own parameters again before each sound, so the mouth can't be)
static ULONG _ctSilenced = 0;
static CTString _strLastSilenced;
static FLOAT _fLastHealth = -1.0f;
static BOOL _bWasDead = FALSE;
static ULONG _ulHealthOf = 0;      // the player whose health that is (his entity ID)

// his splash in and out of water (Player.es m_soBody: Sounds\Player\WaterEnter, WaterLeave) - ULTRAKILL's in its place;
// SND_COUNT: not his splash
static Sound SplashFor(CTString strName) {
  if (strName.FindSubstr("WaterEnter") >= 0 || strName.FindSubstr("WaterIn") >= 0) return SND_SPLASH;
  if (strName.FindSubstr("WaterLeave") >= 0 || strName.FindSubstr("WaterOut") >= 0) return SND_SPLASHSMALL;
  return SND_COUNT;
};

// --- Sam's voice from a level's own speaker: a SoundHolder playing a sound of his where the level put it (the Sewers'
// start: his cry as he falls and his splash - played by the level, not by him, so they stayed Sam's: two voices; the
// owner, 2026-11-04). His lines there SAM's, his splash V1's, as from his own mouth and body. A world's are found as it
// loads, each kept by its ID (Pickups.cpp's Item says why).
static const ULONG SH_SOUND = (204UL << 8) | 1;      // CSoundHolder::m_fnSound (SoundHolder.es: the same in TFE and TSE)
static const ULONG SH_PLAYTYPE = (204UL << 8) | 12;  // ...m_iPlayType
static const ULONG SH_SO = (204UL << 8) | 13;        // ...m_soSound
struct Speaker { ULONG ulID; CEntity *penSeen; Sound sndSplash; };   // (sndSplash SND_COUNT: a line of his)
static std::vector<Speaker> _aSpeakers;
static std::vector<CEntity *> _apenSpeakersNow;
static ULONG _ctSpeakerSounds = 0;

void FindSpeakers(CWorld *pwo) {
  _aSpeakers.clear();
  if (pwo == NULL) return;
  CTString strNames = "";
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *pen = &*iten;
    if ((pen->GetFlags() & ENF_DELETED) || !IsOfClass(pen, "SoundHolder")) continue;
    const CTFileName *pfnm = (const CTFileName *)player::Prop(pen, SH_SOUND);
    if (pfnm == NULL) continue;
    // (his own: TFE's Sounds\Player, TSE's SoundsMP\Player - a line with a SAM version, or his splash)
    const char *strFile = pfnm->str_String;
    if (strnicmp(strFile, "Sounds\\Player\\", 14) != 0 && strnicmp(strFile, "SoundsMP\\Player\\", 16) != 0) continue;
    const Sound sndSplash = SplashFor(pfnm->FileName());
    if (sndSplash == SND_COUNT && !FileExists(CTString(QUOTES_DIR) + pfnm->FileName() + pfnm->FileExt())) continue;
    const Speaker sp = { pen->en_ulID, pen, sndSplash };
    _aSpeakers.push_back(sp);
    strNames += CTString(0, "%s%s", strNames != "" ? ", " : "", pfnm->FileName().str_String);
  }
  if (!_aSpeakers.empty()) {
    US_LOG(SB_TAG " Sam's sounds in the level's own speakers: %d (%s)\n", (INDEX)_aSpeakers.size(), strNames.str_String);
  }
};

// (each speaker's pointer as found looked for among the world's - none read before it's found there - then its ID
// checked; its sound just started his: his line SAM's, his splash V1's)
static void RoboSpeakers(CWorld &wo) {
  if (_aSpeakers.empty()) return;
  _apenSpeakersNow.assign(_aSpeakers.size(), (CEntity *)NULL);
  INDEX ctLeft = (INDEX)_aSpeakers.size();
  const INDEX ct = wo.wo_cenEntities.Count();
  for (INDEX e = 0; e < ct && ctLeft > 0; e++) {
    CEntity *pen = wo.wo_cenEntities.Pointer(e);
    for (size_t i = 0; i < _aSpeakers.size(); i++) {
      if (_aSpeakers[i].penSeen != pen || _apenSpeakersNow[i] != NULL) continue;
      ctLeft--;
      if (!(pen->GetFlags() & ENF_DELETED) && pen->en_ulID == _aSpeakers[i].ulID) _apenSpeakersNow[i] = pen;
      break;
    }
  }
  for (size_t i = 0; i < _aSpeakers.size(); i++) {
    CEntity *pen = _apenSpeakersNow[i];
    if (pen == NULL) continue;
    CSoundObject *pso = (CSoundObject *)player::Prop(pen, SH_SO);
    if (pso == NULL || !pso->IsPlaying() || pso->so_pCsdLink == NULL) continue;
    if (_aSpeakers[i].sndSplash == SND_COUNT) {
      if (us_bRoboSam && RoboOn(pso, player::PropIndex(pen, SH_PLAYTYPE, SOF_3D), " (the level's speaker)")) {
        _ctSpeakerSounds++;
      }
      continue;
    }
    const CTString strName = pso->so_pCsdLink->GetName().FileName();
    pso->Stop();
    _ctSilenced++;
    _ctSpeakerSounds++;
    _strLastSilenced = strName;
    if (us_bTraceSamSounds) {
      US_LOG(SB_TAG " Sam's sound silenced (the level's speaker): %s at %.2f\n", strName.str_String,
        _pTimer->CurrentTick());
    }
    Play(_aSpeakers[i].sndSplash);
  }
};

void NoteHealth(CEntity *pen) {
  if (pen != NULL && pen->en_ulID == _ulHealthOf) _fLastHealth = ((CLiveEntity *)pen)->en_fHealth;
};

void SilenceSam(CEntity *pen, BOOL bOn) {
  if (pen == NULL) return;
  // hurt and death: V1's, by his health (ULTRAKILL plays its impact on each hit)
  const FLOAT fHealth = ((CLiveEntity *)pen)->en_fHealth;
  // (a player new to us - another world, a load: his health only noted - the last one's was carried over, and his
  // first moment at 0 made a death sound as every level started)
  if (pen->en_ulID != _ulHealthOf) {
    _ulHealthOf = pen->en_ulID;
    _fLastHealth = fHealth;
    _bWasDead = fHealth <= 0.0f;
  }
  if (bOn && us_bSounds) {
    const BOOL bDead = fHealth <= 0.0f;
    // (a death from alive only: a player coming into a world - the game's start, a level's, Netricsa's - is at 0 for a
    // moment, and its death sound went off then; the owner, 2026-10-19)
    if (bDead && !_bWasDead && _fLastHealth > 0.0f) Play(SND_DEATH);
    else if (!bDead && _fLastHealth > 0.0f && fHealth < _fLastHealth - 0.01f) {
      Play(SND_HURT);
      // (ULTRAKILL's: the camera shaken by the damage over 20, whole)
      if (us_bUkFeel) ShakeUk((FLOAT)(INDEX)((_fLastHealth - fHealth) / 20.0f));
    }
    _bWasDead = bDead;
  }
  _fLastHealth = fHealth;
  if (!bOn || !us_bSounds) return;
  const ULONG aul[2] = { game::PROP_SO_MOUTH, game::PROP_SO_BODY };
  for (INDEX i = 0; i < 2; i++) {
    CSoundObject *pso = (CSoundObject *)player::Prop(pen, aul[i]);
    if (pso == NULL || !pso->IsPlaying() || pso->so_pCsdLink == NULL) continue;
    CTString strName = pso->so_pCsdLink->GetName().FileName();
    pso->Stop();
    _ctSilenced++;
    _strLastSilenced = strName;
    if (us_bTraceSamSounds) US_LOG(SB_TAG " Sam's sound silenced: %s at %.2f\n", strName.str_String, _pTimer->CurrentTick());
    // his water's in and out: ULTRAKILL's splashes in their place
    const Sound sndSplash = SplashFor(strName);
    if (sndSplash != SND_COUNT) Play(sndSplash);
  }
  // (the tube's fall: his line held till he lands - TubeFall.h)
  if (_bHoldQuotes) HoldQuote(pen);
  else if (us_bRoboSam) RoboQuote(pen);
  if (pen->GetWorld() != NULL) RoboSpeakers(*pen->GetWorld());
};

void ForgetHealth(void) {
  _ulHealthOf = 0;
  _fLastHealth = -1.0f;
};

CTString SilencedStatus(void) {
  return CTString(0, "%u of Sam's voice and body sounds silenced (last %s); %u of his quotes spoken by SAM (last %s); "
    "%u of his sounds from the level's %d speakers taken over",
    _ctSilenced, _strLastSilenced == "" ? "-" : _strLastSilenced.str_String,
    _ctRobo, _strLastRobo == "" ? "-" : _strLastRobo.str_String, _ctSpeakerSounds, (INDEX)_aSpeakers.size());
};

FLOAT ViewDown(void) { return us_bUkFeel ? (_fUkBody + _fUkDrop + _fUkBob) * UK_U : _fDrop + _fDip + _fBob; };

// ULTRAKILL's shake (its CameraController.LateUpdate): its camera thrown about at random each frame it draws - a whole u
// each way while over 1, under that up to the shake each way - along the camera's own side and up (its transform.right
// and .up: the view's pitch in them); kept off walls (a ray 0.4 u past it: one met, the camera at its point less 0.5 u -
// a wall nearer than that throws it back past its place); then less by 3 a second of the frame's real time (its
// unscaledDeltaTime): dying through a parry's or a hit's stop too, the game's ticks standing. Ours died by the ticks -
// the whole of it stood through a stop - and went along the body's axes, stopped at its place by a wall (2026-11-25,
// from its code; the owner: "all the shakes we have in it to be fixed"). Put on Sam's view
// only for a frame's drawing and taken off after it: thrown once a tick (as it was), lerped between the ticks, it
// swayed - five lurches a slam where ULTRAKILL's buzzes (the owner, 2026-10-26: "short, barely seen, small").
static CEntity *_penShaken = NULL;
static FLOAT3D _vShaken(0, 0, 0);   // m on the view for this frame, in the body's axes
static CTimerValue _tvShakeLast((__int64)0);   // the real moment of the frame before

void ShakeFrameOn(CEntity *pen) {
  _penShaken = NULL;
  const CTimerValue tvNow = _pTimer->GetHighPrecisionTimer();
  const FLOAT dt = _tvShakeLast.tv_llValue == 0 ? 0.0f : Clamp((FLOAT)(tvNow - _tvShakeLast).GetSeconds(), 0.0f, 0.25f);
  _tvShakeLast = tvNow;
  // (paused - the game's or the menu over it: the view at its place, the shake kept for after - CameraController's
  // OptionsManager.paused. Ours shook on through the pause - the tester, 2026-11-21: "the screen shake goes on in the
  // pause")
  if (_pNetwork->IsPaused() || GetGameAPI()->IsMenuOn()) return;
  // (one its source makes each frame - ShakeHold: while the tick that made it is the last one)
  if (_fUkShake < _fUkShakeHeld && Abs(_pTimer->CurrentTick() - _tmUkShakeHeld) < 0.001f) _fUkShake = _fUkShakeHeld;
  if (_fUkShake <= 0.0f) return;
  const FLOAT fShake = _fUkShake;
  _fUkShake = Max(_fUkShake - 3.0f * dt, 0.0f);
  if (pen == NULL || !us_bUkFeel || !us_bCamera) return;
  FLOAT x, y;
  if (fShake > 1.0f) {
    x = (FLOAT)(rand() % 3 - 1);
    y = (FLOAT)(rand() % 3 - 1);
  } else {
    x = fShake * (rand() * 2.0f / RAND_MAX - 1.0f);
    y = fShake * (rand() * 2.0f / RAND_MAX - 1.0f);
  }
  x *= UK_U;
  y *= UK_U;
  const FLOAT fLen = sqrtf(x * x + y * y);
  if (fLen < 0.0001f) return;
  // (from the eyes as drawn, along the camera's side and up)
  const CPlacement3D plEyes = aim::Seen(pen, TRUE);
  FLOATmatrix3D mView;
  MakeRotationMatrixFast(mView, plEyes.pl_OrientationAngle);
  FLOAT3D vOff = FLOAT3D(1, 0, 0) * mView * x + FLOAT3D(0, 1, 0) * mView * y;
  CWorld *pwo = pen->GetWorld();
  if (pwo != NULL) {
    const FLOAT3D vDir = vOff / fLen;
    CCastRay cr(pen, plEyes.pl_PositionVector, plEyes.pl_PositionVector + vDir * (fLen + 0.4f * UK_U));
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitTranslucentPortals = FALSE;
    pwo->CastRay(cr);
    if (cr.cr_penHit != NULL) vOff = vDir * (cr.cr_fHitDistance - 0.5f * UK_U);
  }
  // (the view's place is the body's: into its axes; both ends of the lerp - the frame's view moved by it, whatever the
  // lerp)
  FLOATmatrix3D mBody;
  MakeRotationMatrixFast(mBody, pen->GetLerpedPlacement().pl_OrientationAngle);
  const FLOAT3D vLocal = vOff * !mBody;
  // (Finite.h: one that isn't a number would stay in his view's place for good - taken off again it's still not one)
  if (!finite::Is(vLocal)) return;
  CPlayerEntity *ppl = (CPlayerEntity *)pen;
  ppl->en_plViewpoint.pl_PositionVector += vLocal;
  ppl->en_plLastViewpoint.pl_PositionVector += vLocal;
  _penShaken = pen;
  _vShaken = vLocal;
};

void ShakeFrameOff(CEntity *pen) {
  if (_penShaken == NULL) return;
  if (pen == _penShaken) {
    CPlayerEntity *ppl = (CPlayerEntity *)pen;
    ppl->en_plViewpoint.pl_PositionVector -= _vShaken;
    ppl->en_plLastViewpoint.pl_PositionVector -= _vShaken;
  }
  _penShaken = NULL;
};
FLOAT ViewRoll(void) { return us_bUkFeel ? -_fUkTilt : -_fTilt; };

CTString Status(void) {
  CTString str;
  INDEX ctHave = 0;
  for (INDEX i = 0; i < SND_COUNT; i++) ctHave += Has((Sound)i) ? 1 : 0;
  str.PrintF("feel: sounds %s (%d of %d files, %u played, %u steps), camera %s (drop %.2f m, shake %.1f, dip %.2f m, bob %.3f m, tilt %.2f), effects %s (%u spawned)",
    us_bSounds ? "on" : "off", ctHave, (INDEX)SND_COUNT, _ctPlayed, _ctSteps, us_bCamera ? "on" : "off", _fDrop, _fShake, _fDip, _fBob, _fTilt,
    !us_bEffects ? "off" : _bEffectsBroken ? "BROKEN" : "on", _ctEffects);
  str += CTString(0, "; ULTRAKILL's shake %.2f u, tilt %.2f; the movement's last tick for the camera %.2f s ago (at rest %s)",
    _fUkShake, _fUkTilt, _pTimer->CurrentTick() - _tmRulesTick, us_bCameraAtRest ? "on" : "off");
  str += CTString(0, "; its numbers not numbers and put back %u times; the slide's last layer %s", _ctViewFixed,
    _iLastLayer < 0 ? "none" : _asd[_iLastLayer].strFile);
  return str;
};

static struct Init { Init() { for (INDEX i = 0; i < SND_COUNT; i++) { _apso[i] = NULL; _aiHave[i] = -1; _abLooping[i] = FALSE;
  _aiPolyNext[i] = 0; for (INDEX k = 0; k < POLY - 1; k++) _apsoPoly[i][k] = NULL; } } } _init;

}; // namespace
