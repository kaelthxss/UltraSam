/* UltraSam - ULTRAKILL's gun in V1's hand. See Viewmodel.h. */
#include "StdH.h"
#include "Aim.h"
#include "Perf.h"
#include "Tga.h"
#include "Viewmodel.h"
#include "DualWield.h"
#include "Clock.h"
#include "Rockets.h"
#include "Cannon.h"
#include "Flamer.h"
#include "VmDraw.h"
#include "Player.h"
#include "Physics.h"
#include "UsMove.h"
#include "Beams.h"
#include "Saw.h"
#include "Feel.h"
#include "Hud.h"
#include "SBridge.h"
#include "Feel.h"
#include "Particles.h"
#include "GameTime.h"
#include "Helper.h"
#include "Finite.h"

#include <stdio.h>
#include <vector>
#include <string>

namespace viewmodel {

INDEX us_bViewmodel = TRUE;
INDEX us_bTestMatte = FALSE;   // tests: with us_fTestCannonLook, the world under it flat magenta (an icon's profile)
FLOAT us_fTestCannonLook = 0.0f;   // tests: Sam's cannon in hand shown turned this many degrees, whole, ahead (0: held)
FLOAT us_fVmFOV = 90.0f;
FLOAT us_fVmLight = 0.6f;
INDEX us_bVmLightMatch = TRUE;   // D-025: the gun lit by Sam's picture around it (0: as bright everywhere)
INDEX us_iVmClip = -1;
INDEX us_bVmSharp = TRUE;
// the Sharpshooter's twirl sprite (its splash, ULTRAKILL's size: a veil over the whole gun here - no depth for it): off
// till the owner's seen it
INDEX us_bTwirlSprite = TRUE;
FLOAT us_fVmBob = 0.08f;       // (code: WalkingBob - its side positions +-0.08, 0.025 lower; D-024)
FLOAT us_fVmBobRate = 1.4f;     // (from its speed: ~0.5 u/s at full walk over ~0.34 u a full swing)
FLOAT us_fVmTime = 0.0f;


struct Clip {
  char strName[32];
  INDEX iFirst, ctFrames;
  FLOAT fLength;
  BOOL bLoop;
  FLOAT fExit, fBlend;   // its controller's way back to Idle: from this share of it, blended over so long (s); -1: none
  BOOL bHold;            // played out: its last frame held (the Whiplash's arm: Throw, Pull, Catch - its controller's
                         // states with no way out but the next Play)
};

// The arm's controller ("Punch"): its clips' transitions back to Idle - exit time (share), duration (s)
struct Exit { const char *strClip; FLOAT fExit, fBlend; };
static const Exit ARM_EXITS[] = { { "Hook", 0.663f, 0.335f }, { "Jab", 0.645f, 0.348f }, { "Jab2", 0.645f, 0.348f },
  { "CoinFlip", 0.588f, 0.344f } };
// The Knuckleblaster's ("PunchRed", tools: work/uk_controller.py): its Jab state plays our "Punch". Without these its
// clips played out to their last frame - the arm lowered in the middle of the screen, small, till Idle took it away;
// the owner saw it after a blast, 2026-10-22
static const Exit ARM_RED_EXITS[] = { { "Punch", 0.958f, 0.218f }, { "PunchBlast", 0.936f, 0.085f },
  { "Hook", 0.663f, 0.335f }, { "CoinFlip", 0.828f, 0.174f }, { "Equip", 0.991f, 0.005f } };

enum MeshKind { MK_PART = 0, MK_BATTERY = 1, MK_CHARGE = 2, MK_HEAT = 3, MK_METER = 4, MK_SAW = 5, MK_TWIRL = 6, MK_SCREEN = 7 };
static FLOAT _fTwirlAlpha = 0.0f;   // the Sharpshooter's twirl sprite now (its twirlSprite's alpha)
static BOOL _bSawShown = FALSE;   // Sawed-On's saw on its gun (its charge full)

struct Mesh {
  INDEX iKind;
  INDEX iEmissive, aiAlt[2];   // the glow added over it; the battery's mid and low
  INDEX iTexture;
  INDEX ctBones, ctVerts;
  std::vector<float> afSkin;              // [frame][bone][12]
  std::vector<float> afPos, afNrm, afUV;  // 3, 3, 2 a vertex
  std::vector<UBYTE> aubBone;             // its one bone
  std::vector<UBYTE> aubSpins;            // per bone: 1 - it turns with the cylinder
  std::vector<UBYTE> aubTwirls;           // per bone: 1 - it spins with the twirl (the Sharpshooter's)
  std::vector<UBYTE> aubDrives;           // per bone: the bone the gun's code moves it with (1 the first...), 0 none
  std::vector<unsigned int> auIdx;
  // this frame's
  std::vector<float> afPosNow;
  std::vector<UBYTE> aubColorNow;
};

struct Texture {
  std::string strFile;
  INDEX w, h;
  std::vector<UBYTE> aubRGBA;   // rows top-down
  unsigned int uGL;
};


// the guns' models (ULTRAKILL's revolver variants): the Piercer's and the Marksman's, the one in hand drawn; the arm;
// the shotgun (Core Eject's, its prefab Shotgun Grenade); the Sharpshooter's (Revolver Twirl); Pump Charge's (Shotgun Pump)
static const INDEX GUNS = 24;
static const char *_astrFile[GUNS] = { "Mods\\UltraSam\\Viewmodels\\Revolver_Pierce.usvm",
  "Mods\\UltraSam\\Viewmodels\\Revolver_Ricochet.usvm", "Mods\\UltraSam\\Viewmodels\\Arm_Blue.usvm",
  "Mods\\UltraSam\\Viewmodels\\Shotgun_Grenade.usvm", "Mods\\UltraSam\\Viewmodels\\Revolver_Twirl.usvm",
  "Mods\\UltraSam\\Viewmodels\\Shotgun_Pump.usvm", "Mods\\UltraSam\\Viewmodels\\Shotgun_Saw.usvm",
  // (the alternative revolvers - the Piercer, the Marksman, the Sharpshooter: their own model and clips)
  "Mods\\UltraSam\\Viewmodels\\Alternative_Revolver_Pierce.usvm", "Mods\\UltraSam\\Viewmodels\\Alternative_Revolver_Ricochet.usvm",
  "Mods\\UltraSam\\Viewmodels\\Alternative_Revolver_Twirl.usvm",
  // (the nailguns - the Attractor, the Overheat, the JumpStart: one model, their screens their own)
  "Mods\\UltraSam\\Viewmodels\\Nailgun_Magnet.usvm", "Mods\\UltraSam\\Viewmodels\\Nailgun_Overheat.usvm",
  "Mods\\UltraSam\\Viewmodels\\Nailgun_Zapper.usvm",
  // (the shotguns' Jackhammers: Hammer Grenade, Hammer Pump, Hammer Saw)
  "Mods\\UltraSam\\Viewmodels\\Hammer_Grenade.usvm", "Mods\\UltraSam\\Viewmodels\\Hammer_Pump.usvm",
  "Mods\\UltraSam\\Viewmodels\\Hammer_Saw.usvm",
  // (the nailguns' sawblade launchers)
  "Mods\\UltraSam\\Viewmodels\\Sawblade_Launcher_Magnet.usvm", "Mods\\UltraSam\\Viewmodels\\Sawblade_Launcher_Overheat.usvm",
  "Mods\\UltraSam\\Viewmodels\\Sawblade_Launcher_Zapper.usvm",
  // (the railcannons - the Electric, the Screwdriver, the Malicious: one model, the Electric's texture tinted)
  "Mods\\UltraSam\\Viewmodels\\Railcannon_Electric.usvm", "Mods\\UltraSam\\Viewmodels\\Railcannon_Harpoon.usvm",
  "Mods\\UltraSam\\Viewmodels\\Railcannon_Malicious.usvm",
  // (the Knuckleblaster's arm: Arm Red)
  "Mods\\UltraSam\\Viewmodels\\Arm_Red.usvm",
  // (the Whiplash's arm: Hook Arm - V1's left one, green; shown while the hook's out, the fist's arm put away)
  "Mods\\UltraSam\\Viewmodels\\Hook_Arm.usvm" };
// the glow over each one's parts: its variant's colour (its WeaponIcon puts ColorBlindSettings.variationColors in its
// renderers' _EmissiveColor - the Piercer blue, the Marksman green, the Sharpshooter red; the revolvers' emissive map is
// grey); the arm and the shotgun have none
static const UBYTE _aubGlowTint[GUNS][3] = { { 64, 231, 255 }, { 68, 255, 69 }, { 255, 255, 255 }, { 64, 231, 255 },
  { 255, 60, 60 }, { 255, 255, 255 }, { 255, 255, 255 }, { 64, 231, 255 }, { 68, 255, 69 }, { 255, 60, 60 },
  { 64, 231, 255 }, { 68, 255, 69 }, { 255, 60, 60 }, { 64, 231, 255 }, { 68, 255, 69 }, { 255, 60, 60 },
  { 64, 231, 255 }, { 68, 255, 69 }, { 255, 60, 60 }, { 64, 231, 255 }, { 68, 255, 69 }, { 255, 60, 60 },
  { 255, 255, 255 }, { 255, 255, 255 } };
// the railcannons' (SetRailCharge): their meshes BigPip, Pips_1..4, Railcannon - each one's glow now (0..1)
static const INDEX RAIL0 = 19;
static BOOL RailNow(INDEX iGun) { return iGun >= RAIL0 && iGun < RAIL0 + 3; };
static FLOAT _fRailCharge = 5.0f;
static FLOAT _fZoom = 1.0f;
static FLOAT _fZoomPrev = 1.0f, _tmZoomSet = -1.0f;   // its zoom as the tick began, the tick it was last set
// a bone the gun's code moves over its clips (DRV1 - the Jackhammer's): turned about its axis (0) or slid along it (1),
// its own space; every frame its matrix
struct Drive {
  INDEX iKind;
  FLOAT3D vAxis;
  std::vector<float> afNode;
};
static const INDEX DRIVES = 12;
static FLOAT _afDrive[DRIVES] = { 0 }, _afDriveRate[DRIVES] = { 0 };
// (a railcannon's pips - kind 10 + its level, its push along its axis: RailCannonPip.LateUpdate - under its level out
// to its push, at it back in and turned about its own up at -2400 a second; out and in by its distance x 50 a second)
static FLOAT _afPipOut[DRIVES] = { 0 }, _afPipSpin[DRIVES] = { 0 };
// (the frame times our drawing goes by - gametime::Drawn, in double: Sam's float lerped tick steps by ~1 ms hours into
// a game, and the gun moved by its steps)
static DOUBLE _tmDriveLast = -1.0;
struct Gun {
  BOOL bTried, bLoaded;
  FLOAT fFPS;
  INDEX ctFrames;
  std::vector<Clip> aClips;
  std::vector<Mesh> aMeshes;
  std::vector<Texture> aTextures;
  CTString strProblem;
  INDEX iClip, iIdle;
  DOUBLE tmClipStart;
  FLOAT fSpeed;   // the clip's speed now (its animator state's - the shotgun's Fire 1.1, its core's 1.5)
  // (a clip blended in - Unity's transition into it: the one it came from, its time and speed, the blend's start and
  // length; fBlendIn 0: none)
  INDEX iFrom;
  DOUBLE tmFromStart, tmBlendIn;
  FLOAT fFromSpeed, fBlendIn;
  // the cylinder (ULTRAKILL's RevolverCylinder): its axis (its own space), chambers, the speed it turns to one; every
  // frame its matrix (3x4, the gun camera's space); its angle now and the chamber it goes to
  BOOL bCylinder;
  FLOAT3D vCylAxis;
  FLOAT fCylSpeed;
  INDEX ctChambers;
  std::vector<float> afCyl;
  FLOAT fCylAngle;
  INDEX iCylTarget;
  BOOL bCylFree;
  // the twirl (the Sharpshooter's Revolver.twirlBone): its axis (its bone's own space); every frame its bone's matrix
  BOOL bTwirl;
  FLOAT3D vTwirlAxis;
  std::vector<float> afTwirl;
  std::vector<Drive> aDrives;
  // the Whiplash's wire (PNT1 - Hook Arm's): every frame its start in the gun camera's space; its texture (WhiplashWire)
  std::vector<float> afWire;
  INDEX iWireTex;
  // the JumpStart's zapper (ZAP1 - its Nailgun's zapperAttachTransform): every frame its cable's start, the same space
  std::vector<float> afZap;
  // the Piercer's screen's pictures while it charges (its Revolver.batteryCharges: batterycharging1..3, in the file's list
  // of textures by their names alone); -1: a file without them
  INDEX aiCharging[3];
  ULONG ulTextures;   // the GL context generation its textures were made in (0: none)
  Gun() : bTried(FALSE), bLoaded(FALSE), fFPS(60.0f), ctFrames(0), strProblem(""), iClip(-1), iIdle(-1),
    tmClipStart(0.0f), fSpeed(1.0f), iFrom(-1), tmFromStart(0.0), tmBlendIn(0.0), fFromSpeed(1.0f), fBlendIn(0.0f), bCylinder(FALSE), vCylAxis(0, -1, 0), fCylSpeed(240.0f), ctChambers(3), fCylAngle(0.0f),
    iCylTarget(0), bCylFree(FALSE), bTwirl(FALSE), vTwirlAxis(0, 0, -1), iWireTex(-1), ulTextures(0) {
    aiCharging[0] = aiCharging[1] = aiCharging[2] = -1;
  }
};
static Gun _agun[GUNS];
static INDEX _iGun = 0;   // 0 the Piercer's, 1 the Marksman's, 3 the shotgun, 4 the Sharpshooter's (2: the arm, while it's drawn)
static FLOAT _fTwirlAngle = 0.0f;   // degrees: the Sharpshooter's spin this frame (its latestTwirlRotation)
static FLOAT _fTwirlAt = 0.0f, _fTwirlRate = 0.0f, _tmTwirlSet = 0.0f;   // ...at its tick, degrees a second from it
static BOOL _bTwirlToRest = FALSE;   // ...slowing: it stops as it comes round to 0
// (the last ticks' twirls kept: a Dual Wield copy, drawn a twentieth of a second behind each, takes its angle from the
// tick its own time is in - from the latest one alone it stood still through most of a tick and jumped: the tester,
// 2026-11-21, "with two or more guns the red revolver spins too jerky")
struct TwirlSeg { FLOAT tm, fAt, fRate; BOOL bToRest; };
static TwirlSeg _atws[8];
static INDEX _iTwsNext = 0, _ctTws = 0;
// the arm drawn: the Feedbacker's (Arm Blue) or the Knuckleblaster's (Arm Red) - SetArm
static const INDEX ARM_BLUE = 2, ARM_RED = 22, ARM_HOOK = 23;
static INDEX ARM = ARM_BLUE, _iArmWant = ARM_BLUE;
// the Whiplash's arm out (SetHook): drawn in the fist's place; its hook mesh hidden while the hook flies (ours in the world)
static BOOL _bHookArm = FALSE, _bHookOut = FALSE;
static BOOL _bFist = FALSE;   // the Feedbacker's arm drawn
// the arm's Shop Layer (its Punch: the layer's weight towards 1 in the shop by dt/10 + 5 dt (1 - w), back to 0 by
// dt/10 + 5 dt w; ShopIdle looped, ShopTap on fire) - its pose over the base layer's by the weight, this frame's
static BOOL _bShop = FALSE;
// V1 not activated yet (the tube's fall - TubeFall.h: ULTRAKILL's GunControl.NoWeapon, FistControl.NoFist): nothing drawn
static BOOL _bOff = FALSE;
static FLOAT _fShopW = 0.0f;
static DOUBLE _tmShopLast = -1.0, _tmShopIdle = 0.0, _tmShopTap = -100.0;
static INDEX _iShop0 = 0, _iShop1 = 0;
// the arm drawn over the HUD (ULTRAKILL's: the owner saw its arm over the HUD's panel in the shop) - after it, by
// DrawArmLate, with this frame's projection
static BOOL _bArmLate = FALSE;
static float _afProjLate[16];
static FLOAT _fShopT = 0.0f, _fShopDrawW = 0.0f;
// (the gun's second layer - the nailgun's Shoot: its clip, its start, its weight, the gun it was set for)
static char _achLayer[32] = "";
static FLOAT _tmLayer = -100.0f, _fLayerW = 0.0f;
// (its starts to come: a tick's shots each start it at its own moment - the frame drawn takes the last one passed)
static const INDEX LAYER_STARTS = 8;
static FLOAT _atmLayerStart[LAYER_STARTS] = { -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -100.0f };
static INDEX _iLayerStart = 0;
static ULONG _ctLayerStarts = 0;
static FLOAT _fLayerCap = 0.0f;   // (its clip no further in than this - 0 as it plays)
static FLOAT _fLayerAgeMax = 0.0f;   // (its clip's oldest age drawn since the last status - a check)
static INDEX _iLayerGun = -1;
static FLOAT3D _vMoveNow(0, 0, 0);   // the model being skinned moved by this (its bob, shake, lag)
static FLOAT _afLight[3] = { 1, 1, 1 };   // D-025: the light of Sam's picture where the guns hang (eased)
#define G (_agun[_iGun])
// (the alternative revolvers' slots; ULTRAKILL's Revolver2 animator: its shots at speed 1 (the standard's 1.2), its
// PickUp at 0.85, its cylinder not turned by a shot)
static const INDEX ALT_PIERCER = 7, ALT_MARKSMAN = 8, ALT_SHARP = 9;
// (the nailguns - 10..12 - and the sawblade launchers - 16..18: their screens the Nailgun's)
static BOOL SawGun(INDEX iGun) { return iGun >= 16 && iGun <= 18; };
static BOOL NailGun(INDEX iGun) { return (iGun >= 10 && iGun <= 12) || SawGun(iGun); };
static BOOL NailNow(void) { return NailGun(_iGun); };
// (the Jackhammers - 13..15: their dial's glow by tier, their second meter round its dial - SetHammer)
static BOOL HammerNow(void) { return _iGun >= 13 && _iGun <= 15; };
static INDEX _iHammerTier = 0;
static BOOL _bHammerDial = TRUE;
static FLOAT _fHammerFill = 0.0f;
static UBYTE _aubHammerFill[3] = { 255, 255, 255 };
static BOOL AltNow(void) { return _iGun >= ALT_PIERCER && _iGun <= ALT_SHARP; };
static BOOL _bInHand = FALSE;
static ULONG _ctDrawn = 0, _ctPlayed = 0;
static FLOAT3D _vBob(0, 0, 0);   // the walking bob's offset now (the gun camera's space)
static FLOAT _fBobPhase = 0.0f, _fBobWeight = 0.0f;
static DOUBLE _tmBobLast = -1.0;
// (the uk preset's: ULTRAKILL's bob path and the gun's lag behind the velocity)
static FLOAT3D _vUkBob(0, 0, 0), _vUkBobTo(0.08f, -0.025f, 0.0f), _vUkLag(0, 0, 0);
static ULONG _ctBobFixed = 0;   // (its bob's or lag's numbers found not numbers and put back at rest - Finite.h: Status)
static BOOL _bUkBobBack = FALSE;
// the cylinder (ULTRAKILL's RevolverCylinder): its axis (its own space), chambers, the speed it turns to one; every
// frame its matrix (3x4, the gun camera's space); its angle now and the chamber it goes to
static DOUBLE _tmCylLast = -1.0;
static FLOAT3D _vShake(0, 0, 0);  // the charge's shake now
static ULONG _ulShakeFrame = 0xFFFFFFFF;   // (the frame it was shaken in: once a frame - Kick's and the view's the same)
static FLOAT _fShakeOther = 0.0f;  // another gun's (the shotgun's core held: +-force/3000 u)
static FLOAT _fCharge = -1.0f;   // the Piercer's charge 0..1 as of this tick (-1: not charging)
static FLOAT _fChargeWas = 0.0f;   // ...as of the last one
static INDEX _iScreenNow = -1;   // its screen's picture as drawn last (of the gun's textures)
static FLOAT _tmChargeSet = -1.0f;
// ...this frame: between the two (ULTRAKILL's grows each frame, 175 a second; a tick's step is 8.75 of its 100 - the glow
// grew by jumps, the more so at twice the size). A shot takes it at once
FLOAT ChargeNow(void) {
  const FLOAT fNow = Max(_fCharge, 0.0f);
  if (_pTimer == NULL || _tmChargeSet != _pTimer->CurrentTick() || _fChargeWas - fNow > 0.1f) return fNow;
  return Clamp(Lerp(_fChargeWas, fNow, Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f)), 0.0f, 1.0f);
};
// the shotgun's heat sinks' glow (its HeatSinkHeat's _TintColor, 1 0.24 0): full from a shot, fading at 2.5 a second
// from its ReleaseHeat (the clip's event) - its tempColor.a; a core's throw takes them (0)
static FLOAT _tmHeatFrom = -1000.0f, _tmHeatRelease = -1000.0f;
static FLOAT _fNailHeat = 0.0f;   // the nailgun's heatUp: its barrels' heat (its SetHeat)
void SetNailHeat(FLOAT fHeat) { _fNailHeat = Clamp(fHeat, 0.0f, 1.0f); };
static BOOL NailNow(void);
static FLOAT HeatNow(void) {
  if (NailNow()) return _fNailHeat;
  const DOUBLE tm = gametime::Drawn();
  if (tm < _tmHeatFrom) return 0.0f;
  if (tm < _tmHeatRelease) return 1.0f;
  return Clamp((FLOAT)(1.0 - (tm - _tmHeatRelease) * 2.5), 0.0f, 1.0f);
};
static INDEX _iBattery = 0;      // 0 full, 1 mid, 2 low
static FLOAT _fCoins = 4.0f;     // its screen's charges: the Marksman's coins (0..4), the Sharpshooter's (0..3)

void SetCoins(FLOAT fCharges) { _fCoins = Clamp(fCharges, 0.0f, 4.0f); };

// A gun's own screen's image (MK_SCREEN, tools/convert_viewmodel.py: its canvas's Images - the Marksman's coins, the
// Sharpshooter's charges): a static one as it is; a filled one (aiAlt: its number in its Revolver's coinPanels, its fill
// method x 4 + origin) filled by charges - number - 1, red (the Marksman's) or grey (the Sharpshooter's) till full, then
// its variant's colour (ULTRAKILL's CheckCoinCharges). Its quad's corners: 0 bottom left, 1 bottom right, 2 top left, 3
// top right; a part of it at (u, v) taken between them, its UV the same way.
static void ScreenImage(const float *afProj, const Mesh &m, unsigned int uTex) {
  if (m.ctVerts < 4) return;
  const float *p = &m.afPosNow[0], *t = &m.afUV[0];
  const FLOAT3D v00(p[0], p[1], p[2]), v10(p[3], p[4], p[5]), v01(p[6], p[7], p[8]), v11(p[9], p[10], p[11]);
  #define AT(u, v, k) ((t[k] * (1 - (u)) + t[2 + (k)] * (u)) * (1 - (v)) + (t[4 + (k)] * (1 - (u)) + t[6 + (k)] * (u)) * (v))
  UBYTE r = 255, g = 255, b = 255;
  FLOAT fFill = 1.0f;
  INDEX iMethod = -1, iOrigin = 0;
  BOOL bAnti = FALSE;
  if (m.aiAlt[0] > 0 && HammerNow()) {
    // (the Jackhammer's second meter round its dial: its fill as its code maps it - full and none as they are, between
    // them 0.275 to 0.625 of its round - anticlockwise (its FillClockwise off) from its origin, the left; its colour as
    // set. Ours filled it by the Marksman's coins: the owner's "its indicator doesn't work right", 2026-10-26)
    fFill = _fHammerFill >= 1.0f ? 1.0f : _fHammerFill <= 0.0f ? 0.0f : Lerp(0.275f, 0.625f, _fHammerFill);
    iMethod = m.aiAlt[1] / 4;
    iOrigin = m.aiAlt[1] % 4;
    bAnti = TRUE;
    r = _aubHammerFill[0]; g = _aubHammerFill[1]; b = _aubHammerFill[2];
    if (fFill <= 0.0f) return;
  } else if (m.aiAlt[0] > 0) {
    fFill = Clamp(_fCoins - (m.aiAlt[0] - 1), 0.0f, 1.0f);
    // (the alternative Sharpshooter's: one shot of all three - each panel its charge / 300, CheckCoinCharges)
    if (_iGun == ALT_SHARP) fFill = Clamp(_fCoins / 3.0f, 0.0f, 1.0f);
    iMethod = m.aiAlt[1] / 4;
    iOrigin = m.aiAlt[1] % 4;
    const BOOL bMarksman = _iGun == 1 || _iGun == ALT_MARKSMAN;
    if (NailNow()) {
      // (the nailgun's magnets and heat sinks - RefreshHeatSinkFill: its variant's colour full, its emptyColor (0.33) not)
      if (fFill < 1.0f) { r = 84; g = 84; b = 84; }
      else { r = _aubGlowTint[_iGun][0]; g = _aubGlowTint[_iGun][1]; b = _aubGlowTint[_iGun][2]; }
    } else if (fFill < 1.0f) { r = bMarksman ? 255 : 128; g = bMarksman ? 0 : 128; b = bMarksman ? 0 : 128; }
    else if (bMarksman) { r = 68; g = 255; b = 69; }
    else { r = 255; g = 60; b = 60; }
    // (one just full: its screen's bell, higher by its number - 1 + i / 2; not as the gun's drawn full)
    static INDEX iGunWas = -1;
    static BOOL abFull[8] = { TRUE, TRUE, TRUE, TRUE, TRUE, TRUE, TRUE, TRUE };
    const INDEX e = Clamp(m.aiAlt[0] - 1, (INDEX)0, (INDEX)7);
    if (iGunWas != _iGun) {
      for (INDEX k = 0; k < 8; k++) abFull[k] = TRUE;
      iGunWas = _iGun;
    }
    if (fFill >= 1.0f && !abFull[e]) feel::PlayAt(feel::SND_SCREENBELL, 1.0f, 1.0f + e * 0.5f);
    abFull[e] = fFill >= 1.0f;
    if (fFill <= 0.0f) return;
  }
  // its shape: (u, v) points and the triangles between them
  FLOAT afU[34], afV[34];
  unsigned int auIdx[33 * 3];
  INDEX ctV = 0, ctI = 0;
  if (iMethod == 4) {
    // (Radial360 from its origin - Unity's Origin360: the bottom, the right, the top, the left - round clockwise, or
    // the other way: a fan from the middle out to the square's edge. Ours had the right and the left swapped - only
    // origins 0 were in use till the Jackhammer's)
    const INDEX ct = Clamp((INDEX)ceilf(32.0f * fFill), (INDEX)1, (INDEX)32);
    const FLOAT fFrom = -90.0f + iOrigin * 90.0f, fWay = bAnti ? 1.0f : -1.0f;
    afU[0] = 0.5f; afV[0] = 0.5f;
    for (INDEX i = 0; i <= ct; i++) {
      const FLOAT a = (fFrom + fWay * 360.0f * fFill * i / ct) * (3.14159265f / 180.0f);
      const FLOAT dx = cosf(a), dy = sinf(a), k = 0.5f / Max(Abs(dx), Abs(dy));
      afU[i + 1] = 0.5f + dx * k;
      afV[i + 1] = 0.5f + dy * k;
    }
    ctV = ct + 2;
    for (INDEX i = 0; i < ct; i++) {
      auIdx[ctI++] = 0;
      auIdx[ctI++] = bAnti ? i + 1 : i + 2;
      auIdx[ctI++] = bAnti ? i + 2 : i + 1;
    }
  } else {
    // (Horizontal from the left (origin 0) or right; Vertical from the bottom (0) or top - the rest a plain quad)
    FLOAT u0 = 0, u1 = 1, v0 = 0, v1 = 1;
    if (iMethod == 0) { if (iOrigin == 0) u1 = fFill; else u0 = 1.0f - fFill; }
    if (iMethod == 1) { if (iOrigin == 0) v1 = fFill; else v0 = 1.0f - fFill; }
    afU[0] = u0; afV[0] = v0; afU[1] = u1; afV[1] = v0; afU[2] = u0; afV[2] = v1; afU[3] = u1; afV[3] = v1;
    ctV = 4;
    const unsigned int aui[6] = { 0, 1, 2, 2, 1, 3 };
    for (INDEX i = 0; i < 6; i++) auIdx[ctI++] = aui[i];
  }
  float afPos[34 * 3], afUV[34 * 2];
  UBYTE aub[34 * 4];
  for (INDEX i = 0; i < ctV; i++) {
    const FLOAT3D v = Lerp(Lerp(v00, v10, afU[i]), Lerp(v01, v11, afU[i]), afV[i]);
    afPos[i * 3] = v(1); afPos[i * 3 + 1] = v(2); afPos[i * 3 + 2] = v(3);
    afUV[i * 2] = AT(afU[i], afV[i], 0);
    afUV[i * 2 + 1] = AT(afU[i], afV[i], 1);
    aub[i * 4] = r; aub[i * 4 + 1] = g; aub[i * 4 + 2] = b; aub[i * 4 + 3] = 255;
  }
  #undef AT
  vmdraw::Draw(afProj, uTex, afPos, afUV, aub, ctV, auIdx, ctI, 4);
};

// The Marksman's screen (its coinPanels): four cells in a row, each lit in the variant's green as its coin comes back
// (ULTRAKILL's ColorBlindSettings: green 0.267, 1, 0.271), dark while empty - over the screen's quad.
static void CoinPanels(const float *afProj, const Mesh &m) {
  if (m.ctVerts < 4) return;
  // the quad's corners (Unity's quad: 0 bottom left, 1 bottom right, 2 top left, 3 top right)
  const float *p = &m.afPosNow[0];
  FLOAT3D v00(p[0], p[1], p[2]), v10(p[3], p[4], p[5]), v01(p[6], p[7], p[8]), v11(p[9], p[10], p[11]);
  for (INDEX i = 0; i < 4; i++) {
    const FLOAT fFill = Clamp(_fCoins - i, 0.0f, 1.0f);
    const FLOAT x0 = 0.08f + i * 0.215f, x1 = x0 + 0.19f, y0 = 0.15f, y1 = 0.85f;
    for (INDEX part = 0; part < 2; part++) {
      // the lit part from the bottom up to its fill, the rest dark
      const FLOAT ya = part == 0 ? y0 : y0 + (y1 - y0) * fFill, yb = part == 0 ? y0 + (y1 - y0) * fFill : y1;
      if (yb - ya < 0.001f) continue;
      const FLOAT afX[4] = { x0, x1, x0, x1 }, afY[4] = { ya, ya, yb, yb };
      float afPos[12];
      for (INDEX k = 0; k < 4; k++) {
        const FLOAT3D v = Lerp(Lerp(v00, v10, afX[k]), Lerp(v01, v11, afX[k]), afY[k]);
        // (a hair in front of the screen)
        afPos[k * 3] = v(1);
        afPos[k * 3 + 1] = v(2);
        afPos[k * 3 + 2] = v(3) + 0.001f;
      }
      const float afUV[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
      const UBYTE r = part == 0 ? 68 : 10, g = part == 0 ? 255 : 26, b = part == 0 ? 69 : 12;
      const UBYTE aub[16] = { r, g, b, 255, r, g, b, 255, r, g, b, 255, r, g, b, 255 };
      const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
      vmdraw::Draw(afProj, 0, afPos, afUV, aub, 4, auIdx, 6, 0);
    }
  }
};

// Sam's own gun model (hud_bShowWeapon): hidden while ours is drawn
static CSymbolPtr _symShowWeapon;
static INDEX _iSamShowWeapon = -1;   // its value before we hid it (-1: not hidden)
static INDEX _iDrawnNow = 0;         // this frame's: SetInHand's number of the gun drawn, 100 Sam's cannon, 0 none

// --- loading
// (tga::Read: the whole file in one read - a read a pixel was 95 MB a second, 2026-10-27)
static BOOL ReadTGA(const CTString &strPath, Texture &tx) {
  if (!tga::Read(strPath, tx.w, tx.h, tx.aubRGBA)) return FALSE;
  tx.uGL = 0;
  return TRUE;
};

template<class T> static BOOL Get(FILE *f, T &t) { return fread(&t, sizeof(T), 1, f) == 1; };

static BOOL Load(void) {
  G.bTried = TRUE;
  const double dLoadFrom = perf::Now();
  const CTString strDir = _fnmApplicationPath + "Mods\\UltraSam\\Viewmodels\\";
  const CTString strPath = _fnmApplicationPath + _astrFile[_iGun];
  FILE *f = fopen(strPath.str_String, "rb");
  if (f == NULL) {
    G.strProblem = "no " + CTString(_astrFile[_iGun]) + " (tools/convert_viewmodel.py, tools/deploy.ps1)";
    return FALSE;
  }
  char achMagic[4];
  INDEX iVersion = 0, ctClips = 0, ctMeshes = 0, ctTex = 0;
  BOOL bOk = fread(achMagic, 1, 4, f) == 4 && memcmp(achMagic, "USVM", 4) == 0 && Get(f, iVersion) && iVersion == 2
    && Get(f, G.fFPS) && Get(f, G.ctFrames) && Get(f, ctClips) && Get(f, ctMeshes) && Get(f, ctTex)
    && G.ctFrames > 0 && ctClips > 0 && ctClips < 64 && ctMeshes > 0 && ctMeshes < 32 && ctTex >= 0 && ctTex < 16;
  for (INDEX i = 0; bOk && i < ctTex; i++) {
    char achName[64];
    bOk = fread(achName, 1, 64, f) == 64;
    achName[63] = 0;
    Texture tx;
    tx.strFile = achName;
    if (bOk && !ReadTGA(strDir + achName, tx)) {
      G.strProblem = CTString(0, "texture %s unreadable", achName);
      bOk = FALSE;
    }
    G.aTextures.push_back(tx);
  }
  for (INDEX i = 0; bOk && i < ctClips; i++) {
    Clip c;
    bOk = fread(c.strName, 1, 32, f) == 32 && Get(f, c.iFirst) && Get(f, c.ctFrames) && Get(f, c.fLength);
    INDEX iLoop = 0;
    bOk = bOk && Get(f, iLoop);
    c.strName[31] = 0;
    c.bLoop = iLoop != 0;
    bOk = bOk && c.iFirst >= 0 && c.ctFrames > 0 && c.iFirst + c.ctFrames <= G.ctFrames;
    c.fExit = -1.0f;
    c.fBlend = 0.0f;
    c.bHold = _iGun == ARM_HOOK && strcmp(c.strName, "Idle") != 0 && strcmp(c.strName, "Inspect") != 0;
    // (each arm by its own controller - the one loaded, whichever is the arm now)
    if (_iGun == ARM_BLUE || _iGun == ARM_RED) {
      const Exit *aex = _iGun == ARM_RED ? ARM_RED_EXITS : ARM_EXITS;
      const INDEX ctEx = _iGun == ARM_RED ? (INDEX)ARRAYCOUNT(ARM_RED_EXITS) : (INDEX)ARRAYCOUNT(ARM_EXITS);
      for (INDEX e = 0; e < ctEx; e++) {
        if (strcmp(c.strName, aex[e].strClip) == 0) { c.fExit = aex[e].fExit; c.fBlend = aex[e].fBlend; }
      }
    }
    G.aClips.push_back(c);
    if (strcmp(c.strName, "Idle") == 0) G.iIdle = i;
  }
  for (INDEX i = 0; bOk && i < ctMeshes; i++) {
    Mesh m;
    INDEX ctIdx = 0;
    bOk = Get(f, m.iKind) && Get(f, m.iTexture) && Get(f, m.iEmissive) && Get(f, m.aiAlt[0]) && Get(f, m.aiAlt[1])
      && Get(f, m.ctBones) && Get(f, m.ctVerts) && Get(f, ctIdx)
      && m.ctBones > 0 && m.ctBones < 256 && m.ctVerts > 0 && m.ctVerts < 100000 && ctIdx > 0 && ctIdx < 600000;
    if (!bOk) break;
    m.afSkin.resize(G.ctFrames * m.ctBones * 12);
    bOk = fread(&m.afSkin[0], sizeof(float), m.afSkin.size(), f) == m.afSkin.size();
    m.afPos.resize(m.ctVerts * 3);
    m.afNrm.resize(m.ctVerts * 3);
    m.afUV.resize(m.ctVerts * 2);
    m.aubBone.resize(m.ctVerts);
    for (INDEX v = 0; bOk && v < m.ctVerts; v++) {
      float af[8], afW[4];
      UBYTE aub[4];
      bOk = fread(af, sizeof(float), 8, f) == 8 && fread(aub, 1, 4, f) == 4 && fread(afW, sizeof(float), 4, f) == 4;
      memcpy(&m.afPos[v * 3], &af[0], 12);
      memcpy(&m.afNrm[v * 3], &af[3], 12);
      memcpy(&m.afUV[v * 2], &af[6], 8);
      m.aubBone[v] = aub[0] < m.ctBones ? aub[0] : 0;
    }
    m.auIdx.resize(ctIdx);
    bOk = bOk && fread(&m.auIdx[0], sizeof(unsigned int), ctIdx, f) == (size_t)ctIdx;
    for (INDEX k = 0; bOk && k < ctIdx; k++) bOk = m.auIdx[k] < (unsigned int)m.ctVerts;
    m.afPosNow.resize(m.ctVerts * 3);
    m.aubColorNow.resize(m.ctVerts * 4);
    if (m.iTexture >= ctTex) m.iTexture = -1;
    if (m.iEmissive >= ctTex) m.iEmissive = -1;
    // (its alternative textures - a screen's "alt" are its element and its fill method, not textures: the Radial360's 16
    // was taken for a texture the alternative Sharpshooter hasn't (10) and turned -1 - its charge filled from the side,
    // not round clockwise - the tester, 2026-11-21)
    if (m.iKind != MK_SCREEN) {
      for (INDEX k = 0; k < 2; k++) if (m.aiAlt[k] >= ctTex) m.aiAlt[k] = -1;
    } else if (m.aiAlt[1] < -1 || m.aiAlt[1] > 4 * 4 + 3) {
      m.aiAlt[1] = -1;
    }
    G.aMeshes.push_back(m);
  }
  // the cylinder, if the file has it
  char achSpin[4];
  BOOL bTag = bOk && fread(achSpin, 1, 4, f) == 4;
  if (bTag && memcmp(achSpin, "SPN1", 4) == 0) {
    float af[4];
    INDEX ctCh = 0;
    BOOL bSpin = fread(af, sizeof(float), 4, f) == 4 && Get(f, ctCh) && ctCh > 0 && ctCh < 16;
    for (INDEX i = 0; bSpin && i < (INDEX)G.aMeshes.size(); i++) {
      Mesh &m = G.aMeshes[i];
      m.aubSpins.resize(m.ctBones);
      bSpin = fread(&m.aubSpins[0], 1, m.ctBones, f) == (size_t)m.ctBones;
    }
    G.afCyl.resize(G.ctFrames * 12);
    bSpin = bSpin && fread(&G.afCyl[0], sizeof(float), G.afCyl.size(), f) == G.afCyl.size();
    if (bSpin) {
      G.bCylinder = TRUE;
      G.vCylAxis = FLOAT3D(af[0], af[1], af[2]);
      G.fCylSpeed = af[3];
      G.ctChambers = ctCh;
    } else {
      for (INDEX i = 0; i < (INDEX)G.aMeshes.size(); i++) G.aMeshes[i].aubSpins.clear();
    }
    bTag = bSpin && fread(achSpin, 1, 4, f) == 4;
  }
  // the twirl, if the file has it (the Sharpshooter's)
  if (bTag && memcmp(achSpin, "TWL1", 4) == 0) {
    float af[3];
    BOOL bTw = fread(af, sizeof(float), 3, f) == 3;
    for (INDEX i = 0; bTw && i < (INDEX)G.aMeshes.size(); i++) {
      Mesh &m = G.aMeshes[i];
      m.aubTwirls.resize(m.ctBones);
      bTw = fread(&m.aubTwirls[0], 1, m.ctBones, f) == (size_t)m.ctBones;
    }
    G.afTwirl.resize(G.ctFrames * 12);
    bTw = bTw && fread(&G.afTwirl[0], sizeof(float), G.afTwirl.size(), f) == G.afTwirl.size();
    if (bTw) {
      G.bTwirl = TRUE;
      G.vTwirlAxis = FLOAT3D(af[0], af[1], af[2]);
    } else {
      for (INDEX i = 0; i < (INDEX)G.aMeshes.size(); i++) G.aMeshes[i].aubTwirls.clear();
    }
    bTag = bTw && fread(achSpin, 1, 4, f) == 4;
  }
  // the bones its code moves, if the file has them (the Jackhammer's)
  if (bTag && memcmp(achSpin, "DRV1", 4) == 0) {
    INDEX ctDr = 0;
    BOOL bDr = Get(f, ctDr) && ctDr > 0 && ctDr <= DRIVES;
    std::vector<Drive> aDr(bDr ? ctDr : 0);
    for (INDEX k = 0; bDr && k < ctDr; k++) {
      float af[3];
      bDr = Get(f, aDr[k].iKind) && fread(af, sizeof(float), 3, f) == 3;
      aDr[k].vAxis = FLOAT3D(af[0], af[1], af[2]);
    }
    for (INDEX i = 0; bDr && i < (INDEX)G.aMeshes.size(); i++) {
      Mesh &m = G.aMeshes[i];
      m.aubDrives.resize(m.ctBones);
      bDr = fread(&m.aubDrives[0], 1, m.ctBones, f) == (size_t)m.ctBones;
    }
    for (INDEX k = 0; bDr && k < ctDr; k++) {
      aDr[k].afNode.resize(G.ctFrames * 12);
      bDr = fread(&aDr[k].afNode[0], sizeof(float), aDr[k].afNode.size(), f) == aDr[k].afNode.size();
    }
    if (bDr) {
      G.aDrives = aDr;
    } else {
      for (INDEX i = 0; i < (INDEX)G.aMeshes.size(); i++) G.aMeshes[i].aubDrives.clear();
    }
    bTag = bDr && fread(achSpin, 1, 4, f) == 4;
  }
  // the Whiplash's wire, if the file has it (Hook Arm's): its texture; every frame its start (HookArm.hand - the Wire Start
  // on the hand's bone) in the gun camera's space
  if (bTag && memcmp(achSpin, "PNT1", 4) == 0) {
    INDEX iTex = -1;
    std::vector<float> af(G.ctFrames * 3);
    const BOOL bPt = Get(f, iTex) && !af.empty() && fread(&af[0], sizeof(float), af.size(), f) == af.size();
    if (bPt) {
      G.afWire = af;
      G.iWireTex = iTex >= 0 && iTex < (INDEX)G.aTextures.size() ? iTex : -1;
    }
    bTag = bPt && fread(achSpin, 1, 4, f) == 4;
  }
  // the JumpStart's zapper, if the file has it (the nailgun's, the sawblade launcher's): every frame its cable's start
  // (its Nailgun's zapperAttachTransform) in the gun camera's space; Sawed-On's and its Jackhammer's: their saw's chain's
  if (bTag && memcmp(achSpin, "ZAP1", 4) == 0) {
    std::vector<float> af(G.ctFrames * 3);
    if (!af.empty() && fread(&af[0], sizeof(float), af.size(), f) == af.size()) G.afZap = af;
  }
  fclose(f);
  if (!bOk) {
    if (G.strProblem == "") G.strProblem = CTString(_astrFile[_iGun]) + " unreadable";
    G.aClips.clear();
    G.aMeshes.clear();
    G.aTextures.clear();
    return FALSE;
  }
  for (INDEX t = 0; t < (INDEX)G.aTextures.size(); t++) {
    for (INDEX k = 0; k < 3; k++) {
      if (G.aTextures[t].strFile == (const char *)CTString(0, "batterycharging%d.tga", k + 1)) G.aiCharging[k] = t;
    }
  }
  G.iClip = G.iIdle;
  G.bLoaded = TRUE;
  US_LOG(SB_TAG " viewmodel: %s - %d meshes, %d clips, %d frames at %.0f fps, %d textures (%.1f ms)\n", _astrFile[_iGun],
    (INDEX)G.aMeshes.size(), (INDEX)G.aClips.size(), G.ctFrames, G.fFPS, (INDEX)G.aTextures.size(),
    (perf::Now() - dLoadFrom) * 1000.0);
  return TRUE;
};

// (all of them, each into its own slot - the one in hand as it was; their textures made at their first draw, a few ms)
void Preload(void) {
  const INDEX iWas = _iGun;
  for (INDEX i = 0; i < GUNS; i++) {
    _iGun = i;
    if (!G.bTried) Load();
  }
  _iGun = iWas;
};

// --- the game's side
static void ShowSamWeapon(BOOL bShow) {
  if (!_symShowWeapon.Exists()) _symShowWeapon.Find("hud_bShowWeapon");
  if (!_symShowWeapon.Exists()) return;
  if (!bShow && _iSamShowWeapon < 0) {
    _iSamShowWeapon = _symShowWeapon.GetIndex();
    _symShowWeapon.GetIndex() = 0;
  } else if (bShow && _iSamShowWeapon >= 0) {
    _symShowWeapon.GetIndex() = _iSamShowWeapon;
    _iSamShowWeapon = -1;
  }
};

static BOOL _bSlowPickup = FALSE;
void SetSlowPickup(BOOL bSlow) { _bSlowPickup = bSlow; };

void CylinderClick(void) {
  if (!G.bCylinder) return;
  G.bCylFree = FALSE;
  G.iCylTarget = (G.iCylTarget + 1) % G.ctChambers;
};

void SetInHand(INDEX iGun) {
  // (another gun drawn: its PickUp)
  const BOOL bSwitched = iGun > 0 && iGun - 1 != _iGun;
  if (iGun > 0) _iGun = iGun - 1;
  if (!G.bTried && iGun > 0 && us_bViewmodel) Load();
  const BOOL bOurs = iGun > 0 && us_bViewmodel && G.bLoaded;
  // (the revolver's PickUp - an alternative one not cocked yet: PickUpWithReload; the shotgun's Equip)
  if (bOurs && (!_bInHand || bSwitched) && !(AltNow() && _bSlowPickup && Play("PickUpWithReload")) &&
    !Play("PickUp", 0.0f, AltNow() ? 0.85f : 1.0f)) Play("Equip");
  _bInHand = bOurs;
};

void Redraw(void) { _bInHand = FALSE; };

void OnFrame(void) {
  // (Sam's gun hidden only between our drawing and his HUD's: the persistent variable never saved as 0)
  ShowSamWeapon(TRUE);
};

// Dual Wield's copy being drawn (DualWield.h): its clips this much behind the gun's (s; 0 the gun itself)
static FLOAT _tmLag = 0.0f;
// (the gun's clips' time now - the copy's that much before)
static DOUBLE VmNow(void) { return gametime::Drawn() - _tmLag; };

void PlayShot(void) {
  // (its animator picks one of three at random - the RandomChance parameter)
  static const char *astr[3] = { "Shoot", "Shoot2", "Shoot3" };
  Play(astr[rand() % 3], 0.0f, AltNow() ? 1.0f : 1.2f);
  // (a shot turns the cylinder to its next chamber - not the alternative's)
  if (G.bCylinder && !AltNow()) {
    G.bCylFree = FALSE;
    G.iCylTarget = (G.iCylTarget + 1) % G.ctChambers;
  }
};

BOOL PlayChargedShot(void) {
  if (!Play("Shoot3", 0.0f, AltNow() ? 1.0f : 1.2f)) return FALSE;
  if (G.bCylinder && !AltNow()) {
    G.bCylFree = FALSE;
    G.iCylTarget = (G.iCylTarget + 1) % G.ctChambers;
  }
  return TRUE;
};

BOOL Play(const char *strClip, FLOAT fFrom, FLOAT fSpeed, FLOAT fBlendIn) {
  for (INDEX i = 0; i < (INDEX)G.aClips.size(); i++) {
    if (strcmp(G.aClips[i].strName, strClip) == 0) {
      // (blended in: the clip it leaves goes on under it, going over fBlendIn s - its controller's transition into it)
      if (fBlendIn > 0.0f && G.iClip >= 0 && G.iClip != i) {
        G.iFrom = G.iClip;
        G.tmFromStart = G.tmClipStart;
        G.fFromSpeed = G.fSpeed;
        G.tmBlendIn = gametime::Drawn();
        G.fBlendIn = fBlendIn;
      } else {
        G.fBlendIn = 0.0f;
      }
      G.iClip = i;
      G.fSpeed = Max(fSpeed, 0.01f);
      G.tmClipStart = gametime::Drawn() - fFrom * G.aClips[i].fLength / G.fSpeed;
      _ctPlayed++;
      return TRUE;
    }
  }
  return FALSE;
};

// A clip's frames at a time: two frames and the share of the second.
static void FramesAt(const Clip &c, FLOAT tm, INDEX &i0, INDEX &i1, FLOAT &fT) {
  if (c.bLoop && c.fLength > 0.0f) tm = fmodf(Max(tm, 0.0f), c.fLength);
  const FLOAT fFrame = Clamp(tm * G.fFPS, 0.0f, (FLOAT)(c.ctFrames - 1));
  const INDEX iLocal = Min((INDEX)fFrame, c.ctFrames - 1);
  i0 = c.iFirst + iLocal;
  i1 = c.iFirst + Min(iLocal + 1, c.ctFrames - 1);
  fT = fFrame - iLocal;
};

// The frame now: two frames and the share of the second; while a clip goes back into Idle by its controller's
// transition (from its exit time, over its duration - Unity's: the clip plays on under it), Idle's frames too and its
// weight (fW, 0 none).
static void FrameNow(INDEX &i0, INDEX &i1, FLOAT &fT, INDEX &j0, INDEX &j1, FLOAT &fT2, FLOAT &fW) {
  fW = 0.0f;
  j0 = j1 = 0;
  fT2 = 0.0f;
  INDEX iClip = us_iVmClip >= 0 && us_iVmClip < (INDEX)G.aClips.size() ? us_iVmClip : G.iClip;
  if (iClip < 0) iClip = 0;
  // (the clip's own time: at its state's speed)
  FLOAT tm = (FLOAT)((VmNow() - G.tmClipStart) * G.fSpeed);
  // (the time gone back - a save loaded, a checkpoint, a restart: its clip started in a time that's not come again, held
  // at its first frame till it does - the Feedbacker stuck in its punch, the tester, 2026-11-21: in its idle again. A Dual
  // Wield copy's lag, a fifth of a second at most, is no going back)
  if (us_iVmClip < 0 && _tmLag == 0.0f && tm < -0.25f) {
    if (G.iIdle >= 0) G.iClip = iClip = G.iIdle;
    G.tmClipStart = VmNow();
    G.fSpeed = 1.0f;
    tm = 0.0f;
  }
  if (us_iVmClip >= 0) tm = us_fVmTime;
  const Clip *pc = &G.aClips[iClip];
  if (!pc->bLoop && us_iVmClip < 0 && G.iIdle >= 0 && iClip != G.iIdle) {
    if (pc->fExit >= 0.0f) {
      const FLOAT tmExit = pc->fExit * pc->fLength;
      const FLOAT tIdle = tm - tmExit;
      if (tIdle >= pc->fBlend) {
        // (over: Idle, as far into it as the blend went)
        G.iClip = G.iIdle;
        G.tmClipStart += tmExit / G.fSpeed;
        G.fSpeed = 1.0f;
        tm = tIdle;
        pc = &G.aClips[G.iIdle];
      } else if (tIdle > 0.0f) {
        fW = pc->fBlend > 0.0f ? tIdle / pc->fBlend : 1.0f;
        FramesAt(G.aClips[G.iIdle], tIdle, j0, j1, fT2);
      }
    } else if (tm >= pc->fLength && pc->bHold) {
      tm = pc->fLength - 0.0001f;
    } else if (tm >= pc->fLength) {
      // played out: back to Idle
      G.iClip = G.iIdle;
      G.tmClipStart += pc->fLength / G.fSpeed;
      G.fSpeed = 1.0f;
      tm -= pc->fLength;
      pc = &G.aClips[G.iIdle];
    }
  }
  // (blended in from the clip it came from - its pose under this one's, going: Unity's transition into it)
  if (fW == 0.0f && us_iVmClip < 0 && G.fBlendIn > 0.0f && G.iFrom >= 0 && G.iFrom < (INDEX)G.aClips.size()) {
    const FLOAT tIn = (FLOAT)(VmNow() - G.tmBlendIn);
    if (tIn >= 0.0f && tIn < G.fBlendIn) {
      FramesAt(G.aClips[G.iFrom], (FLOAT)((VmNow() - G.tmFromStart) * G.fFromSpeed), j0, j1, fT2);
      fW = 1.0f - tIn / G.fBlendIn;
    }
  }
  FramesAt(*pc, tm, i0, i1, fT);
};

// The cylinder now (ULTRAKILL's RevolverCylinder): charging, it spins at 10 x the charge (of 100) degrees a second while
// that's over its turning speed; then (or after a shot: the next chamber) it turns to the chamber at that speed and
// clicks there. The charge also shakes the gun: up to 0.05 x charge/250 u each way, every frame.
static FLOAT AngleTo(FLOAT f) {
  f = fmodf(f, 360.0f);
  if (f > 180.0f) f -= 360.0f;
  if (f < -180.0f) f += 360.0f;
  return f;
};

static void Cylinder(void) {
  const DOUBLE tm = gametime::Drawn();
  const FLOAT dt = _tmCylLast < 0.0 ? 0.0f : Clamp((FLOAT)(tm - _tmCylLast), 0.0f, 0.1f);
  _tmCylLast = tm;
  const FLOAT fCharge = ChargeNow() * 100.0f;
  if (_ulShakeFrame != perf::Frame()) {
    _ulShakeFrame = perf::Frame();
    const FLOAT fRnd = 1.0f / RAND_MAX;
    _vShake = fCharge > 0.0f ? FLOAT3D(rand() * fRnd * 0.1f - 0.05f, rand() * fRnd * 0.1f - 0.05f,
      rand() * fRnd * 0.1f - 0.05f) * (fCharge / 250.0f) : FLOAT3D(0, 0, 0);
    if (_fShakeOther > 0.0f) {
      _vShake = FLOAT3D(rand() * fRnd * 2.0f - 1.0f, rand() * fRnd * 2.0f - 1.0f, rand() * fRnd * 2.0f - 1.0f) * _fShakeOther;
    }
  }
  if (!G.bCylinder) return;
  const FLOAT fStep = 360.0f / G.ctChambers;
  if (fCharge * 10.0f > G.fCylSpeed) {
    G.bCylFree = TRUE;
    G.fCylAngle = fmodf(G.fCylAngle + dt * fCharge * 10.0f, 360.0f);
  } else if (G.bCylFree) {
    G.bCylFree = FALSE;
    G.iCylTarget = ((INDEX)floorf(G.fCylAngle / fStep + 0.5f)) % G.ctChambers;
  }
  if (!G.bCylFree) {
    const FLOAT fLeft = AngleTo(G.iCylTarget * fStep - G.fCylAngle);
    if (Abs(fLeft) > 0.1f) {
      const FLOAT fMove = dt * G.fCylSpeed;
      if (Abs(fLeft) <= fMove) {
        G.fCylAngle = G.iCylTarget * fStep;
        feel::Play(feel::SND_CYLINDERCLICK);
      } else {
        G.fCylAngle += fLeft > 0.0f ? fMove : -fMove;
      }
    }
  }
};

// ---- one skinning of a gun (Skin): all it takes, in one place - so one asked of the helper thread at the frame's start is
// known to be the one its drawing wants, the same to the bit (PERF.md item 16). Skin reads nothing else that changes.
struct SkinIn {
  INDEX iGun;                     // whose meshes (its slot of _agun)
  INDEX i0, i1, j0, j1;           // the clip's two frames; Idle's, going over into it (FrameNow)
  FLOAT fT, fT2, fW;              // ...the second's share of each; Idle's weight
  FLOAT fShopW, fShopT;           // the override layer's weight (0: none) and its frames' share...
  INDEX iShop0, iShop1;           // ...its frames (0 with no layer)
  FLOAT fCylAngle, fTwirlAngle;   // the cylinder's turn, the twirl's (0 for a gun without)
  FLOAT afDrive[DRIVES], afPipOut[DRIVES], afPipSpin[DRIVES];   // its driven bones' (the gun's own; the rest 0)
  FLOAT afMove[3];                // the model moved by: its bob, shake, lag
  FLOAT afLight[3];               // D-025's light
  FLOAT fCharge, fVmLight, fTwirlAlpha, fHeat;
  INDEX iBattery;
};

// The bones flagged turned by fAngle (degrees) about vAxisOwn (the node's own space) through the node (afNode: its 3x4
// matrix a frame, the frames i0, i1 blended by fT) - the cylinder's turn, the Sharpshooter's twirl.
// A spun bones' axis node now: its frames' as the bones' pose is blended - with the override layer's over it by its
// weight (the nailgun's barrels turned about their place before the layer moved them: they flew apart, 2026-10-21)
static void NodeNow(const SkinIn &in, const std::vector<float> &afNode, INDEX i0, INDEX i1, FLOAT fT, float *C) {
  const float *c0 = &afNode[i0 * 12], *c1 = &afNode[i1 * 12];
  for (INDEX k = 0; k < 12; k++) C[k] = c0[k] + (c1[k] - c0[k]) * fT;
  if (in.fShopW <= 0.0f || (INDEX)afNode.size() < (Max(in.iShop0, in.iShop1) + 1) * 12) return;
  const float *l0 = &afNode[in.iShop0 * 12], *l1 = &afNode[in.iShop1 * 12];
  for (INDEX k = 0; k < 12; k++) C[k] += (l0[k] + (l1[k] - l0[k]) * in.fShopT - C[k]) * in.fShopW;
};

static void TurnBones(const SkinIn &in, float *afBlend, INDEX ctBones, const UBYTE *aubFlag,
  const std::vector<float> &afNode, INDEX i0, INDEX i1, FLOAT fT, const FLOAT3D &vAxisOwn, FLOAT fAngle) {
  float C[12];
  NodeNow(in, afNode, i0, i1, fT, C);
  const FLOAT3D vPivot(C[3], C[7], C[11]);
  FLOAT3D vAxis(C[0] * vAxisOwn(1) + C[1] * vAxisOwn(2) + C[2] * vAxisOwn(3),
    C[4] * vAxisOwn(1) + C[5] * vAxisOwn(2) + C[6] * vAxisOwn(3),
    C[8] * vAxisOwn(1) + C[9] * vAxisOwn(2) + C[10] * vAxisOwn(3));
  vAxis.SafeNormalize();
  // R = the rotation by the angle about the axis (Rodrigues)
  const FLOAT s = Sin(fAngle), c = Cos(fAngle), t = 1.0f - c;
  const FLOAT x = vAxis(1), y = vAxis(2), z = vAxis(3);
  const FLOAT R[9] = { t * x * x + c, t * x * y - s * z, t * x * z + s * y,
    t * x * y + s * z, t * y * y + c, t * y * z - s * x,
    t * x * z - s * y, t * y * z + s * x, t * z * z + c };
  for (INDEX b = 0; b < ctBones; b++) {
    if (!aubFlag[b]) continue;
    float *M = &afBlend[b * 12];
    float N[12];
    for (INDEX r = 0; r < 3; r++) {
      for (INDEX k = 0; k < 4; k++) N[r * 4 + k] = R[r * 3] * M[k] + R[r * 3 + 1] * M[4 + k] + R[r * 3 + 2] * M[8 + k];
    }
    // (about the pivot: p + R (q - p))
    for (INDEX r = 0; r < 3; r++) {
      N[r * 4 + 3] += vPivot(r + 1) - (R[r * 3] * vPivot(1) + R[r * 3 + 1] * vPivot(2) + R[r * 3 + 2] * vPivot(3));
    }
    memcpy(M, N, sizeof(N));
  }
};

// The bones flagged slid by fUnits along vAxisOwn (the node's own space - its scale with it) - the Jackhammer's hammer.
static void SlideBones(const SkinIn &in, float *afBlend, INDEX ctBones, const UBYTE *aubFlag,
  const std::vector<float> &afNode, INDEX i0, INDEX i1, FLOAT fT, const FLOAT3D &vAxisOwn, FLOAT fUnits) {
  float C[12];
  NodeNow(in, afNode, i0, i1, fT, C);
  const FLOAT3D vMove(C[0] * vAxisOwn(1) + C[1] * vAxisOwn(2) + C[2] * vAxisOwn(3),
    C[4] * vAxisOwn(1) + C[5] * vAxisOwn(2) + C[6] * vAxisOwn(3),
    C[8] * vAxisOwn(1) + C[9] * vAxisOwn(2) + C[10] * vAxisOwn(3));
  for (INDEX b = 0; b < ctBones; b++) {
    if (!aubFlag[b]) continue;
    float *M = &afBlend[b * 12];
    for (INDEX r = 0; r < 3; r++) M[r * 4 + 3] += vMove(r + 1) * fUnits;
  }
};

// A mesh of the gun g skinned in the pose in - its points into pfPos (3 a point), their colours into pubColor (4): the
// main thread's or the helper's (nothing written but them)
static void Skin(const SkinIn &in, const Gun &g, const Mesh &m, float *pfPos, UBYTE *pubColor) {
  // (the charge's glow grows with the charge - its ChargeEffect's localScale: the charge (0..100) x 0.02, 2 at a full one,
  // Revolver.Update; ours half of that till 2026-12-02, the owner's "the blue one's charge differs"; the battery screen
  // and the glow give their own light)
  const FLOAT fGrow = m.iKind == MK_CHARGE ? Clamp(in.fCharge, 0.0f, 1.0f) * 2.0f : 1.0f;
  const BOOL bUnlit = m.iKind != MK_PART && m.iKind != MK_SAW;
  // (a light from above, a little ahead and left, in the camera's space)
  FLOAT3D vL(-0.35f, 0.8f, 0.5f);
  vL.SafeNormalize();
  // (ULTRAKILL's gun is bright: mostly its texture, a little shading [check by eye])
  const FLOAT fAmbient = 1.0f - 0.3f * in.fVmLight, fDiffuse = 0.45f * in.fVmLight;
  float afBlend[256 * 12];
  const float *a0 = &m.afSkin[in.i0 * m.ctBones * 12], *a1 = &m.afSkin[in.i1 * m.ctBones * 12];
  for (INDEX k = 0; k < m.ctBones * 12; k++) afBlend[k] = a0[k] + (a1[k] - a0[k]) * in.fT;
  // (going over into another clip: its pose blended in by its weight)
  if (in.fW > 0.0f) {
    const float *b0 = &m.afSkin[in.j0 * m.ctBones * 12], *b1 = &m.afSkin[in.j1 * m.ctBones * 12];
    for (INDEX k = 0; k < m.ctBones * 12; k++) {
      const float fTo = b0[k] + (b1[k] - b0[k]) * in.fT2;
      afBlend[k] += (fTo - afBlend[k]) * in.fW;
    }
  }
  // (the arm's Shop Layer, the gun's second layer: over it all by its weight - an override layer)
  if (in.fShopW > 0.0f) {
    const float *s0 = &m.afSkin[in.iShop0 * m.ctBones * 12], *s1 = &m.afSkin[in.iShop1 * m.ctBones * 12];
    for (INDEX k = 0; k < m.ctBones * 12; k++) {
      const float fTo = s0[k] + (s1[k] - s0[k]) * in.fShopT;
      afBlend[k] += (fTo - afBlend[k]) * in.fShopW;
    }
  }
  // (the cylinder's bones: turned about its axis through its middle - the bone's matrix taken through it)
  if (g.bCylinder && !m.aubSpins.empty() && in.fCylAngle != 0.0f) {
    TurnBones(in, afBlend, m.ctBones, &m.aubSpins[0], g.afCyl, in.i0, in.i1, in.fT, g.vCylAxis, in.fCylAngle);
  }
  // (the Sharpshooter's twirl: its gun spun about its bone's forward axis - over the cylinder's turn, its child)
  if (g.bTwirl && !m.aubTwirls.empty() && in.fTwirlAngle != 0.0f) {
    TurnBones(in, afBlend, m.ctBones, &m.aubTwirls[0], g.afTwirl, in.i0, in.i1, in.fT, g.vTwirlAxis, in.fTwirlAngle);
  }
  // (the bones its code moves: each by its value now - the clips hold them at rest)
  if (!g.aDrives.empty() && !m.aubDrives.empty()) {
    UBYTE aubOne[256];
    for (INDEX k = 0; k < (INDEX)g.aDrives.size() && k < DRIVES; k++) {
      const Drive &d = g.aDrives[k];
      const BOOL bPip = d.iKind >= 10;
      if (bPip ? in.afPipSpin[k] == 0.0f && in.afPipOut[k] < 0.0005f : in.afDrive[k] == 0.0f) continue;
      for (INDEX b = 0; b < m.ctBones; b++) aubOne[b] = m.aubDrives[b] == k + 1;
      if (bPip) {
        // (turned about its own up - Unity's, z flipped and negated for its angle - then pushed out)
        if (in.afPipSpin[k] != 0.0f) {
          TurnBones(in, afBlend, m.ctBones, aubOne, d.afNode, in.i0, in.i1, in.fT, FLOAT3D(0, -1, 0), in.afPipSpin[k]);
        }
        if (in.afPipOut[k] >= 0.0005f) {
          SlideBones(in, afBlend, m.ctBones, aubOne, d.afNode, in.i0, in.i1, in.fT, d.vAxis, in.afPipOut[k]);
        }
      } else if (d.iKind == 1) {
        SlideBones(in, afBlend, m.ctBones, aubOne, d.afNode, in.i0, in.i1, in.fT, d.vAxis, in.afDrive[k]);
      } else {
        TurnBones(in, afBlend, m.ctBones, aubOne, d.afNode, in.i0, in.i1, in.fT, d.vAxis, in.afDrive[k]);
      }
    }
  }
  const FLOAT3D vMove(in.afMove[0], in.afMove[1], in.afMove[2]);
  const BOOL bSaw = SawGun(in.iGun), bNail = NailGun(in.iGun);
  for (INDEX v = 0; v < m.ctVerts; v++) {
    const float *M = &afBlend[m.aubBone[v] * 12];
    const float *n = &m.afNrm[v * 3];
    const float p[3] = { m.afPos[v * 3] * fGrow, m.afPos[v * 3 + 1] * fGrow, m.afPos[v * 3 + 2] * fGrow };
    float *q = &pfPos[v * 3];
    q[0] = M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3] + vMove(1);
    q[1] = M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7] + vMove(2);
    q[2] = M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11] + vMove(3);
    FLOAT3D vN(M[0] * n[0] + M[1] * n[1] + M[2] * n[2], M[4] * n[0] + M[5] * n[1] + M[6] * n[2],
      M[8] * n[0] + M[9] * n[1] + M[10] * n[2]);
    const FLOAT fLen = vN.Length();
    const FLOAT fDot = fLen > 1e-6f ? Max((vN % vL) / fLen, 0.0f) : 0.0f;
    const FLOAT fLit = fAmbient + fDiffuse * fDot;
    UBYTE *c = &pubColor[v * 4];
    // (the parts in the picture's light, D-025; the screen and the glows shine by themselves)
    for (INDEX k = 0; k < 3; k++) c[k] = bUnlit ? 255 : (UBYTE)Clamp(fLit * in.afLight[k] * 255.0f, 0.0f, 255.0f);
    c[3] = 255;
    // (the Piercer's battery screen in its colour: the variant's blue full, yellow mid, red low - Revolver's screen)
    // (the heat: its tint, as strong as it is now)
    if (m.iKind == MK_HEAT) {
      c[0] = 255; c[1] = 61; c[2] = 0;
      // (the nailgun's barrels' - its BarrelHeat's camera fade: none 0.5 u from the eye, whole 2 u on - their tips glow)
      // (and, as it shows there, a rim: its shell glows at its edges - 1 less its facing, squared - not over its face)
      // (the sawblade launcher's blade - BarrelHeat 1: no DISTANCE_FADE, the whole of it as hot as the gun; ours took the
      // barrels' fade and its blade, a hand from the eye, hardly showed it - the owner, 2026-10-26: "it heats up in
      // ULTRAKILL")
      FLOAT fFade = 1.0f;
      if (bSaw) {
        c[1] = 150; c[2] = 40;
      } else if (bNail) {
        FLOAT3D vView(-q[0], -q[1], -q[2]);
        vView.SafeNormalize();
        FLOAT3D vNn = vN;
        vNn.SafeNormalize();
        const FLOAT fRim = 1.0f - Abs(vNn % vView);
        fFade = Clamp((-q[2] - 0.5f) / 1.5f, 0.0f, 1.0f) * fRim * fRim;
        // (its own orange - its albedo, Basic Color Orange, its emissive)
        c[1] = 150; c[2] = 40;
      }
      c[3] = (UBYTE)Clamp(in.fHeat * fFade * 255.0f, 0.0f, 255.0f);
    }
    if (m.iKind == MK_TWIRL) c[3] = (UBYTE)Clamp(in.fTwirlAlpha * 255.0f, 0.0f, 255.0f);
    if (m.iKind == MK_BATTERY) {
      static const UBYTE aub[3][3] = { { 64, 231, 255 }, { 255, 235, 4 }, { 255, 0, 0 } };
      for (INDEX k = 0; k < 3; k++) c[k] = aub[in.iBattery][k];
    }
  }
};

// (the glow pass: its texture as it is)
static std::vector<UBYTE> _aubWhite;
static INDEX _iGlowFor = -1;   // the gun whose colour it's filled with

void SetShake(FLOAT fUnits) { _fShakeOther = fUnits; };

void SetZoom(FLOAT fZoom) {
  if (_pTimer->CurrentTick() != _tmZoomSet) {
    _fZoomPrev = _fZoom;
    _tmZoomSet = _pTimer->CurrentTick();
  }
  _fZoom = Clamp(fZoom, 0.1f, 1.0f);
};

void SetRailCharge(FLOAT fCharge) { _fRailCharge = Clamp(fCharge, 0.0f, 5.0f); };

// A railcannon's mesh's glow (Railcannon.SetMaterialIntensity): its pips (BigPip the fifth - pips[4]; Pips_1..4 the
// first four) lit over their level, filling before it; its body the charge / 5; full, all 1
static FLOAT RailGlow(INDEX iMesh) {
  if (_fRailCharge >= 5.0f) return 1.0f;
  if (iMesh >= 5) return _fRailCharge / 5.0f;
  const INDEX i = iMesh == 0 ? 4 : iMesh - 1;
  return _fRailCharge > i + 1.0f ? 1.0f : Clamp(_fRailCharge - i, 0.0f, 1.0f);
};

void SetSawShown(BOOL bShown) { _bSawShown = bShown; };

void SetTwirlSprite(FLOAT fAlpha) { _fTwirlAlpha = fAlpha; };

void SetHammer(INDEX iTier, BOOL bDialLit, FLOAT fFill, UBYTE r, UBYTE g, UBYTE b, FLOAT fSwirl) {
  _iHammerTier = Clamp(iTier, (INDEX)0, (INDEX)2);
  _bHammerDial = bDialLit;
  _fHammerFill = Clamp(fFill, 0.0f, 1.0f);
  _aubHammerFill[0] = r; _aubHammerFill[1] = g; _aubHammerFill[2] = b;
  _fTwirlAlpha = fSwirl;
};

void SetDrive(INDEX iDrive, FLOAT fValue, BOOL bRate) {
  if (iDrive < 0 || iDrive >= DRIVES) return;
  if (bRate) {
    _afDriveRate[iDrive] = fValue;
  } else {
    _afDriveRate[iDrive] = 0.0f;
    _afDrive[iDrive] = fValue;
  }
};

void PlayLayer(const char *strClip, FLOAT tmAhead) {
  strncpy(_achLayer, strClip, sizeof(_achLayer) - 1);
  _achLayer[sizeof(_achLayer) - 1] = 0;
  // (a shot tmAhead before the tick's end - its nail that far along by then: the tick's time its end, the frames drawn
  // after it lerped up to it)
  _atmLayerStart[_iLayerStart] = _pTimer->CurrentTick() - Max(tmAhead, 0.0f);
  _iLayerStart = (_iLayerStart + 1) % LAYER_STARTS;
  _ctLayerStarts++;
};

void SetLayerCap(FLOAT fMaxAge) { _fLayerCap = Max(fMaxAge, 0.0f); };

void SetLayerWeight(FLOAT fWeight) {
  _fLayerW = Clamp(fWeight, 0.0f, 1.0f);
  _iLayerGun = _iGun;
};

void SetIdle(const char *strClip) {
  if (!G.bLoaded) return;
  INDEX iNew = -1;
  for (INDEX i = 0; i < (INDEX)G.aClips.size(); i++) {
    if (strcmp(G.aClips[i].strName, strClip) == 0) iNew = i;
    if (iNew < 0 && strcmp(G.aClips[i].strName, "Idle") == 0) iNew = i;
  }
  if (iNew < 0 || iNew == G.iIdle) return;
  // (idling now: over into the new one from its start)
  if (G.iClip == G.iIdle) {
    G.iClip = iNew;
    G.tmClipStart = gametime::Drawn();
    G.fSpeed = 1.0f;
  }
  G.iIdle = iNew;
};

void SetHeat(FLOAT tmFrom, FLOAT tmRelease) {
  _tmHeatFrom = tmFrom;
  _tmHeatRelease = tmRelease;
};

// the charge meter's (the shotgun's slider): how full, its fill's colour
static FLOAT _fMeter = 1.0f;
static UBYTE _aubMeter[3] = { 64, 231, 255 };

static INDEX _iNailMode = 0;
static FLOAT _fNailNumber = 100.0f, _fNailBar = 0.0f, _fNailBar2 = 0.0f;
static char _achNailText[32] = "";
static UBYTE _aubNailText[3] = { 255, 255, 255 };
static INDEX _iZapX = 0;

void SetZapX(INDEX iX) { _iZapX = iX; };

void SetNailScreen(INDEX iMode, FLOAT fNumber, FLOAT fBar, FLOAT fBar2, const char *strText, UBYTE r, UBYTE g, UBYTE b) {
  _iNailMode = iMode;
  _fNailNumber = fNumber;
  _fNailBar = Clamp(fBar, 0.0f, 1.0f);
  _fNailBar2 = Clamp(fBar2, 0.0f, 1.0f);
  strncpy(_achNailText, strText != NULL ? strText : "", sizeof(_achNailText) - 1);
  _achNailText[sizeof(_achNailText) - 1] = 0;
  _aubNailText[0] = r; _aubNailText[1] = g; _aubNailText[2] = b;
};

void SetMeter(FLOAT fFull01, UBYTE r, UBYTE g, UBYTE b) {
  _fMeter = Clamp(fFull01, 0.0f, 1.0f);
  _aubMeter[0] = r; _aubMeter[1] = g; _aubMeter[2] = b;
};

// The meter (its canvas: vertices from its fill's start to its end, bottom then top): its black ground (the canvas's
// Image), its fill as full as the slider's value, its three black marks at a quarter, the middle and three quarters (2
// of its 60 wide) - each a little nearer the eye than the one under it
// The nailgun's screen (its canvas 64 x 24, its quad's corners: 0 bottom left, 1 top left, 2 bottom right, 3 top right)
// - what its Nailgun sets on it, laid out as its canvas lays them (in its units from the bottom left): the Attractor's
// nails in its variant's colour, 24 high about 4 over the middle; the Overheat's heat slider - 45 x 3 at 7.5, 14.5 -
// its fill grey to orange by the heat (its sliderBg's Lerp); the JumpStart's status (the top 7), its distance meter
// (the middle 10: dark, a red fill - its marks are its canvas's pictures) and its zap meter (1 to 6 up: red, white
// filled by the charge). Its pictures - the magnets, the heat sinks - are its canvas's own (ScreenImage).
static void NailScreen(const float *afProj, Mesh &m, unsigned int uWhite) {
  if (m.ctVerts < 4) return;
  const FLOAT3D v00(m.afPosNow[0], m.afPosNow[1], m.afPosNow[2]), v01(m.afPosNow[3], m.afPosNow[4], m.afPosNow[5]);
  const FLOAT3D v10(m.afPosNow[6], m.afPosNow[7], m.afPosNow[8]);
  const FLOAT3D vX = (v10 - v00) / 64.0f, vY = (v01 - v00) / 24.0f;
  float afPos[8 * 12], afUV[8 * 8];
  UBYTE aub[8 * 16];
  unsigned int auIdx[8 * 6];
  INDEX ct = 0;
  // (a rect of the canvas, a thousandth nearer the eye a layer)
  #define RECT(x0, y0, x1, y1, R, G_, B, A, layer) { \
    const FLOAT fN = 1.0f - 0.001f * (layer); \
    const FLOAT3D av[4] = { (v00 + vX * (x0) + vY * (y0)) * fN, (v00 + vX * (x1) + vY * (y0)) * fN, \
      (v00 + vX * (x0) + vY * (y1)) * fN, (v00 + vX * (x1) + vY * (y1)) * fN }; \
    for (INDEX k = 0; k < 4; k++) { \
      afPos[ct * 12 + k * 3] = av[k](1); afPos[ct * 12 + k * 3 + 1] = av[k](2); afPos[ct * 12 + k * 3 + 2] = av[k](3); \
      afUV[ct * 8 + k * 2] = 0.5f; afUV[ct * 8 + k * 2 + 1] = 0.5f; \
      aub[ct * 16 + k * 4] = (R); aub[ct * 16 + k * 4 + 1] = (G_); aub[ct * 16 + k * 4 + 2] = (B); aub[ct * 16 + k * 4 + 3] = (A); \
    } \
    const unsigned int n = (unsigned int)(ct * 4); \
    const unsigned int au[6] = { n, n + 1, n + 2, n + 2, n + 1, n + 3 }; \
    for (INDEX k = 0; k < 6; k++) auIdx[ct * 6 + k] = au[k]; \
    ct++; }
  // (its Image: white at 0.078 over it all)
  RECT(0, 0, 64, 24, 255, 255, 255, 20, 1);
  if (_iNailMode == 1) {
    const FLOAT h = _fNailBar;
    if (h > 0.0f || _fNailBar2 > 0.0f) {
      const UBYTE r = (UBYTE)(84 + (255 - 84) * h), g = (UBYTE)(84 + (128 - 84) * h), b = (UBYTE)(84 - 84 * h);
      RECT(7.5f, 14.5f, 7.5f + 45.0f * h, 17.5f, r, g, b, 255, 2);
    }
  } else if (_iNailMode == 2 && _iGun >= 16) {
    // (the sawblade launcher's own - its Image (2): its ZapMeter 52 x 15 and its DistanceMeter 52 x 10 from its left in
    // the middle of its height, the zap one under; the distance's fill 2.5 in from each end, a unit off top and bottom.
    // Ours had the nailgun's - the tester, 2026-11-21: "the red sawblade launcher's screen shows upside down")
    if (_fNailBar2 > 0.0f) {
      RECT(0, 4.5f, 52, 19.5f, 255, 60, 60, 255, 2);
      RECT(0, 4.5f, 52.0f * _fNailBar2, 19.5f, 255, 255, 255, 255, 3);
    }
    RECT(0, 7, 52, 17, 26, 26, 26, 255, 4);
    if (_fNailBar > 0.0f) RECT(2.5f, 8, 2.5f + 47.0f * _fNailBar, 16, 128, 31, 31, 255, 5);
  } else if (_iNailMode == 2) {
    RECT(0, 7, 64, 17, 26, 26, 26, 255, 2);
    if (_fNailBar > 0.0f) RECT(2.5f, 8, 2.5f + 59.0f * _fNailBar, 16, 128, 31, 31, 255, 3);
    if (_fNailBar2 > 0.0f) {
      RECT(0, 1, 64, 6, 255, 60, 60, 255, 2);
      RECT(0, 1, 64.0f * _fNailBar2, 6, 255, 255, 255, 255, 3);
    }
  }
  #undef RECT
  vmdraw::Draw(afProj, uWhite, afPos, afUV, aub, (int)(ct * 4), auIdx, (int)(ct * 6), 4);
  // its text: the Attractor's nails; the JumpStart's status
  static const float afGunRange[2] = { 0.0f, 0.02f };
  hud::WorldCanvas wc;
  wc.o = v00 * (1.0f - 0.005f);
  wc.ux = vX;
  wc.uy = vY;
  wc.afProj = afProj;
  wc.afRange = afGunRange;
  if (_iNailMode == 0) {
    char ach[16];
    sprintf(ach, "%d", (INDEX)floorf(_fNailNumber + 0.5f));
    const COLOR col = RGBAToColor(_aubGlowTint[_iGun][0], _aubGlowTint[_iGun][1], _aubGlowTint[_iGun][2], 255);
    if (_iGun >= 16) {
      // (the launcher's: 18 right of the middle, turned a quarter on its canvas - its lines down the canvas's y, its
      // glyphs up its x; its Text 240 x 0.25 high - 60 of the canvas -, 0.15 / 0.25 as wide)
      hud::WorldCanvas wcS = wc;
      wcS.ux = -vY * 0.6f;
      wcS.uy = vX;
      hud::WText(wcS, ach, -12.0f / 0.6f, 50.0f, 60.0f, 1, col);
    } else {
      hud::WText(wc, ach, 32.0f, 16.0f, 24.0f, 1, col);
    }
  } else if (_iNailMode == 2 && _iGun >= 16) {
    // (the launcher's: its StatusText down its right end - 12 wide, turned a quarter back on its canvas and half as wide:
    // its lines down the canvas's y, its glyphs up its x; its X 30 x 30 twice as wide over the middle; its
    // ZapperRecharge - black over all of it, its timer 32 x 20 in the middle filled round from its right the other way,
    // RECHARGING... down its right end, turned as the status, as big as fits its 24)
    hud::WorldCanvas wcT = wc;
    wcT.ux = -vY * 0.5f;
    wcT.uy = vX;
    if (_achNailText[0] != 0) {
      hud::WText(wcT, _achNailText, -24.0f, 58.0f, 6.0f, 1, RGBAToColor(_aubNailText[0], _aubNailText[1], _aubNailText[2], 255));
    }
    if (_iZapX != 0 && _fNailNumber >= 1.0f) {
      hud::WZap(wc, TRUE, 2.0f, -3.0f, 62.0f, 27.0f, 1.0f, _iZapX == 1 ? 0xFF0000FF : 0xFFFFFFFF);
    }
    if (_fNailNumber < 1.0f) {
      hud::WorldCanvas wcO = wc;
      wcO.o = v00 * (1.0f - 0.006f);
      hud::WQuad(wcO, 0.0f, 0.0f, 64.0f, 24.0f, 0x000000FF);
      wcO.o = v00 * (1.0f - 0.007f);
      hud::WZap(wcO, FALSE, 16.0f, 2.0f, 48.0f, 22.0f, _fNailNumber, 0xFFFFFFFF, 1, FALSE);
      hud::WorldCanvas wcR = wcO;
      wcR.ux = -vY;
      wcR.uy = vX;
      const FLOAT fWide = hud::WTextWidth("RECHARGING...", 6.8f);
      hud::WText(wcR, "RECHARGING...", -12.0f, 53.5f, fWide > 22.0f ? 6.8f * 22.0f / fWide : 6.8f, 1, 0xFFFFFFFF);
    }
  } else if (_iNailMode == 2) {
    if (_achNailText[0] != 0) {
      hud::WText(wc, _achNailText, 32.0f, 20.5f, 6.0f, 1, RGBAToColor(_aubNailText[0], _aubNailText[1], _aubNailText[2], 255));
    }
    // (its X: 30 x 30 over the middle, red and white in turn; its ZapperRecharge while the charge comes back - black
    // over all of it, RECHARGING... 6.8 high along its top, its timer 18 x 16 three under the middle, filled round from
    // its top the other way - its Image's fillClockwise off)
    if (_iZapX != 0 && _fNailNumber >= 1.0f) {
      hud::WZap(wc, TRUE, 17.0f, -3.0f, 47.0f, 27.0f, 1.0f, _iZapX == 1 ? 0xFF0000FF : 0xFFFFFFFF);
    }
    if (_fNailNumber < 1.0f) {
      hud::WorldCanvas wcO = wc;
      wcO.o = v00 * (1.0f - 0.006f);
      hud::WQuad(wcO, 0.0f, 0.0f, 64.0f, 24.0f, 0x000000FF);
      wcO.o = v00 * (1.0f - 0.007f);
      hud::WText(wcO, "RECHARGING...", 32.0f, 21.0f, 6.8f, 1, 0xFFFFFFFF);
      hud::WZap(wcO, FALSE, 23.0f, 1.0f, 41.0f, 17.0f, _fNailNumber, 0xFFFFFFFF, 2, FALSE);
    }
  }
};

static void DrawMeter(const float *afProj, Mesh &m, unsigned int uWhite) {
  if (m.ctVerts < 4) return;
  const FLOAT3D s0(m.afPosNow[0], m.afPosNow[1], m.afPosNow[2]), s1(m.afPosNow[3], m.afPosNow[4], m.afPosNow[5]);
  const FLOAT3D e0(m.afPosNow[6], m.afPosNow[7], m.afPosNow[8]), e1(m.afPosNow[9], m.afPosNow[10], m.afPosNow[11]);
  float afPos[5 * 12], afUV[5 * 8];
  UBYTE aubCol[5 * 16];
  unsigned int auIdx[5 * 6];
  INDEX ct = 0;
  struct Q { FLOAT f0, f1; UBYTE r, g, b; };
  const FLOAT fMark = 1.0f / 60.0f;
  const Q aq[5] = { { 0.0f, 1.0f, 0, 0, 0 }, { 0.0f, _fMeter, _aubMeter[0], _aubMeter[1], _aubMeter[2] },
    { 0.25f - fMark, 0.25f + fMark, 0, 0, 0 }, { 0.5f - fMark, 0.5f + fMark, 0, 0, 0 }, { 0.75f - fMark, 0.75f + fMark, 0, 0, 0 } };
  for (INDEX q = 0; q < 5; q++) {
    if (aq[q].f1 <= aq[q].f0) continue;
    // (nearer the eye - at the view's origin - by a thousandth a layer)
    const FLOAT fNear = 1.0f - 0.001f * (q == 0 ? 0 : q == 1 ? 1 : 2);
    const FLOAT3D av[4] = { Lerp(s0, e0, aq[q].f0) * fNear, Lerp(s1, e1, aq[q].f0) * fNear, Lerp(s0, e0, aq[q].f1) * fNear,
      Lerp(s1, e1, aq[q].f1) * fNear };
    for (INDEX k = 0; k < 4; k++) {
      afPos[ct * 12 + k * 3] = av[k](1); afPos[ct * 12 + k * 3 + 1] = av[k](2); afPos[ct * 12 + k * 3 + 2] = av[k](3);
      afUV[ct * 8 + k * 2] = 0.5f; afUV[ct * 8 + k * 2 + 1] = 0.5f;
      aubCol[ct * 16 + k * 4] = aq[q].r; aubCol[ct * 16 + k * 4 + 1] = aq[q].g; aubCol[ct * 16 + k * 4 + 2] = aq[q].b;
      aubCol[ct * 16 + k * 4 + 3] = 255;
    }
    const unsigned int n = (unsigned int)(ct * 4);
    const unsigned int au[6] = { n, n + 1, n + 2, n + 2, n + 1, n + 3 };
    for (INDEX k = 0; k < 6; k++) auIdx[ct * 6 + k] = au[k];
    ct++;
  }
  vmdraw::Draw(afProj, uWhite, afPos, afUV, aubCol, (int)(ct * 4), auIdx, (int)(ct * 6), 0);
};

void SetTwirl(FLOAT fDegrees, FLOAT fPerSecond, BOOL bToRest) {
  _fTwirlAt = fDegrees;
  _fTwirlRate = fPerSecond;
  _bTwirlToRest = bToRest;
  _tmTwirlSet = _pTimer->CurrentTick();
  // (one a tick: this tick's again - replaced)
  const INDEX iLast = (_iTwsNext + 7) % 8;
  if (_ctTws > 0 && _atws[iLast].tm == _tmTwirlSet) {
    _atws[iLast].fAt = fDegrees; _atws[iLast].fRate = fPerSecond; _atws[iLast].bToRest = bToRest;
  } else {
    TwirlSeg &s = _atws[_iTwsNext];
    s.tm = _tmTwirlSet; s.fAt = fDegrees; s.fRate = fPerSecond; s.bToRest = bToRest;
    _iTwsNext = (_iTwsNext + 1) % 8;
    _ctTws = Min(_ctTws + 1, (INDEX)8);
  }
};

// the twirl at a time (the gun's drawn one, or a copy's behind it): from the latest tick's at or before it, at its rate
static FLOAT TwirlAt(FLOAT tm) {
  FLOAT fAt = _fTwirlAt, fRate = _fTwirlRate, tmSet = _tmTwirlSet;
  BOOL bToRest = _bTwirlToRest;
  for (INDEX k = 0; k < _ctTws; k++) {
    const TwirlSeg &s = _atws[(_iTwsNext + 7 - k) % 8];
    if (s.tm > tm + 0.001f && k + 1 < _ctTws) continue;   // (later than it: an older one)
    if (s.tm > _tmTwirlSet + 0.001f) continue;            // (the time gone back - a load: stale)
    fAt = s.fAt; fRate = s.fRate; tmSet = s.tm; bToRest = s.bToRest;
    break;
  }
  const FLOAT tmIn = Clamp(tm - tmSet, 0.0f, 0.1f);
  FLOAT f = fAt + fRate * tmIn;
  if (bToRest && fAt < 0.0f && f >= 0.0f) f = 0.0f;
  return f;
};

void SetClipSpeed(FLOAT fSpeed) {
  // (the clip's time kept where it is: only its pace from now)
  const DOUBLE tmNow = gametime::Drawn();
  fSpeed = Max(fSpeed, 0.01f);
  if (fSpeed == G.fSpeed) return;
  const DOUBLE tm = (tmNow - G.tmClipStart) * G.fSpeed;
  G.fSpeed = fSpeed;
  G.tmClipStart = tmNow - tm / fSpeed;
};

void SetCharge(FLOAT fCharge01, INDEX iBattery) {
  if (_pTimer->CurrentTick() != _tmChargeSet) {
    _fChargeWas = Max(_fCharge, 0.0f);
    _tmChargeSet = _pTimer->CurrentTick();
  }
  _fCharge = fCharge01;
  _iBattery = Clamp(iBattery, (INDEX)0, (INDEX)2);
};

// The walking bob - ULTRAKILL's numbers (code: WalkingBob, D-024: the numbers, not its code): walking on the ground the
// gun swings 0.08 to each side and 0.025 down there, faster with the speed up to 15 u/s; in the air, sliding or
// standing it eases back.
static void Bob(void) {
  const DOUBLE tm = gametime::Drawn();
  const FLOAT dt = _tmBobLast < 0.0 ? 0.0f : Clamp((FLOAT)(tm - _tmBobLast), 0.0f, 0.1f);
  _tmBobLast = tm;
  const BOOL bWalking = usmove::Ground() && !usmove::Sliding() && !usmove::Dashing() && usmove::Speed() > 1.0f;
  const FLOAT fPace = Clamp(usmove::Speed() / 15.0f, 0.0f, 1.0f);
  const FLOAT fWant = bWalking ? 1.0f : 0.0f;
  _fBobWeight += (fWant - _fBobWeight) * Clamp(dt * 8.0f, 0.0f, 1.0f);
  if (bWalking) _fBobPhase += dt * us_fVmBobRate * fPace * 2.0f * PI;
  // (Finite.h: nothing kept that isn't a number - the gun drawn nowhere for good)
  if (finite::Fix(_fBobPhase) | finite::Fix(_fBobWeight)) _ctBobFixed++;
  const FLOAT fSide = Sin(_fBobPhase * 180.0f / PI);
  _vBob = FLOAT3D(fSide * us_fVmBob, -Abs(fSide) * us_fVmBob * (0.025f / 0.08f), 0.0f) * _fBobWeight;
};

static FLOAT3D Towards(const FLOAT3D &v, const FLOAT3D &vTo, FLOAT fStep) {
  const FLOAT3D d = vTo - v;
  const FLOAT f = d.Length();
  if (f <= fStep || f < 1e-6f) return vTo;
  return v + d * (fStep / f);
};

// The uk preset (D-026), as ULTRAKILL moves its guns: walking, out to one side (0.08 aside, 0.025 down), back to the
// middle, out to the other - slower near the ends, slower walking slower; not walking, back to the middle at 1 u/s.
// And the gun camera follows the velocity by 1/350 of it (to 0.2 u), closing 25 times the gap a second: the gun
// lags behind the way he moves.
static void BobUk(CEntity *penViewer) {
  const DOUBLE tm = gametime::Drawn();
  const FLOAT dt = _tmBobLast < 0.0 ? 0.0f : Clamp((FLOAT)(tm - _tmBobLast), 0.0f, 0.1f);
  _tmBobLast = tm;
  const FLOAT u = usmove::_settings.fUnit;
  FLOAT3D vVel = usmove::Velocity() / u;
  // (a velocity that isn't a number - the tester's fling in the Sacred Yards' water, 2026-11-28 - left the lag "not a
  // number" for good and the gun drawn nowhere: Finite.h. None taken)
  if (!finite::Is(vVel)) vVel = FLOAT3D(0, 0, 0);
  const FLOAT3D vRight(0.08f, -0.025f, 0.0f), vLeft(-0.08f, -0.025f, 0.0f), vMid(0, 0, 0);
  if (usmove::Walking()) {
    const FLOAT fStep = dt * (2.0f - _vUkBob.Length() * 3.0f) * (Min(vVel.Length(), 15.0f) / 15.0f) * 0.25f;
    _vUkBob = Towards(_vUkBob, _bUkBobBack ? vMid : _vUkBobTo, Max(fStep, 0.0f));
    if (_vUkBob == vMid) {
      _bUkBobBack = FALSE;
    } else if (_vUkBob == vRight) {
      _bUkBobBack = TRUE;
      _vUkBobTo = vLeft;
    } else if (_vUkBob == vLeft) {
      _bUkBobBack = TRUE;
      _vUkBobTo = vRight;
    }
  } else {
    _vUkBob = Towards(_vUkBob, vMid, dt);
  }
  // the lag: the velocity in the view's own axes (x right, y up, z back), the gun the other way
  FLOAT3D vLagTo(0, 0, 0);
  if (penViewer != NULL && IsDerivedFromClass(penViewer, "PlayerEntity")) {
    const CPlacement3D plView = aim::Seen(penViewer, TRUE);
    FLOATmatrix3D m;
    MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
    vLagTo = -(vVel * !m) / 350.0f;
    const FLOAT f = vLagTo.Length();
    if (f > 0.2f) vLagTo *= 0.2f / f;
  }
  _vUkLag = Towards(_vUkLag, vLagTo, dt * 25.0f * (vLagTo - _vUkLag).Length());
  if (finite::Fix(_vUkLag) | finite::Fix(_vUkBob) | finite::Fix(_fBobPhase) | finite::Fix(_fBobWeight)) _ctBobFixed++;
  _vBob = _vUkBob + _vUkLag;
};

// (debugging the owner's small red arm in the middle of the screen, lying in the world - 2026-10-22: an arm drawn unlike
// an arm - its middle far from the eye, or by the gun's pass, not the arm's - logged with what drew it, twice a second
// at most)
static BOOL _bArmPass = FALSE;
static FLOAT _tmArmLogged = -100.0f;
static ULONG _ctArmOdd = 0, _ctArmShots = 0;
static CTString _strArmLast = "none drawn";

static void ArmCheck(const float *afProj, INDEX i0, FLOAT fW) {
  if (G.aMeshes.empty()) return;
  const Mesh &m = G.aMeshes[0];
  if (m.ctVerts <= 0) return;
  FLOAT3D vMid(0, 0, 0);
  for (INDEX v = 0; v < m.ctVerts; v++) vMid += FLOAT3D(m.afPosNow[v * 3], m.afPosNow[v * 3 + 1], m.afPosNow[v * 3 + 2]);
  vMid /= (FLOAT)m.ctVerts;
  const DOUBLE tm = gametime::Drawn();
  const char *strClip = G.iClip >= 0 && G.iClip < (INDEX)G.aClips.size() ? G.aClips[G.iClip].strName : "-";
  _strArmLast.PrintF("model %d (arm now %d, wanted %d, hook %d, shop %d/%.2f), %s pass; its middle %.2f %.2f %.2f (%.2f "
    "from the eye); clip %s from %.3f s, speed %.2f, frame %d, idle weight %.2f; moved %.2f %.2f %.2f; projection %.3f "
    "%.3f", _iGun, ARM, _iArmWant, _bHookArm, _bShop, _fShopW, _bArmPass ? "the arm's" : "a gun's", vMid(1), vMid(2),
    vMid(3), vMid.Length(), strClip, tm - G.tmClipStart, G.fSpeed, i0, fW, _vMoveNow(1), _vMoveNow(2), _vMoveNow(3),
    afProj[0], afProj[5]);
  // (far ahead - the eye looks down -z; put away it's up and behind, near. A punch's reach is 2 at most - the Knuckleblaster's
  // Punch 1.7..2.05, the Whiplash's Throw 1.9 - the Hook that flew off was 6)
  const BOOL bOdd = vMid(3) < -3.0f || !_bArmPass || _iGun != ARM;
  if (!bOdd) return;
  _ctArmOdd++;
  if (tm - _tmArmLogged < 0.5f && tm >= _tmArmLogged) return;
  _tmArmLogged = tm;
  US_LOG(SB_TAG " viewmodel: an arm drawn oddly - %s\n", _strArmLast.str_String);
  // (its picture too: Shots/armodd_NN.tga, a few at most - our PC's build: the players' has no us_Shot, D-050)
};

void LogArm(void) {
  US_LOG(SB_TAG " viewmodel: the arm last drawn - %s; %lu drawn oddly so far\n", _strArmLast.str_String, _ctArmOdd);
};

// One model's frame skinned and drawn (the one _iGun names) - its textures made in this context if they weren't.
static ULONG _ctCopiesDrawn = 0;   // (Dual Wield's copies drawn - tests)

// The pose drawn now - the clip's frames, the arm's shop or the gun's second layer over them, the twirl, the driven bones
// gone on (by the gun's own drawing, not a copy's) - and all its skinning takes (SkinIn). The same steps again in a
// frame, no time gone, change nothing: Kick's and the view's (PERF.md item 16).
static void PoseNow(SkinIn &in) {
  INDEX i0, i1, j0, j1;
  FLOAT fT, fT2, fW;
  FrameNow(i0, i1, fT, j0, j1, fT2, fW);
  // (the arm in the shop: ShopTap while it plays, else ShopIdle from where it started)
  _fShopDrawW = 0.0f;
  if (_iGun == ARM && _fShopW > 0.0f) {
    const DOUBLE tm = VmNow();
    for (INDEX c = 0; c < (INDEX)G.aClips.size(); c++) {
      const Clip &cl = G.aClips[c];
      const BOOL bTap = strcmp(cl.strName, "ShopTap") == 0, bIdle = strcmp(cl.strName, "ShopIdle") == 0;
      if (bTap && tm - _tmShopTap < cl.fLength) {
        FramesAt(cl, (FLOAT)(tm - _tmShopTap), _iShop0, _iShop1, _fShopT);
        _fShopDrawW = _fShopW;
        break;
      }
      if (bIdle) {
        FramesAt(cl, (FLOAT)(tm - _tmShopIdle), _iShop0, _iShop1, _fShopT);
        _fShopDrawW = _fShopW;
      }
    }
  }
  // (the gun's second layer - its clip from where it was started, by its weight: drawn as the arm's shop layer)
  if (_iGun != ARM && _iGun == _iLayerGun && _fLayerW > 0.0f && _achLayer[0] != 0) {
    const DOUBLE tm = VmNow();
    for (INDEX c = 0; c < (INDEX)G.aClips.size(); c++) {
      if (strcmp(G.aClips[c].strName, _achLayer) != 0) continue;
      // (from the last start passed - none yet: not started)
      FLOAT tmFrom = -100.0f;
      for (INDEX k = 0; k < LAYER_STARTS; k++) if (_atmLayerStart[k] <= tm && _atmLayerStart[k] > tmFrom) tmFrom = _atmLayerStart[k];
      if (tmFrom < -99.0f) break;
      _tmLayer = tmFrom;
      // (played out - back to the base: held over it for good, the Equip clip was lost under it)
      if (tm - tmFrom > G.aClips[c].fLength) break;
      const FLOAT fSince = (FLOAT)(tm - tmFrom);
      const FLOAT fAge = _fLayerCap > 0.0f ? Min(fSince, _fLayerCap) : fSince;
      _fLayerAgeMax = Max(_fLayerAgeMax, fAge);
      FramesAt(G.aClips[c], fAge, _iShop0, _iShop1, _fShopT);
      _fShopDrawW = _fLayerW;
    }
  }
  // (the twirl this frame: from its tick on at its rate; slowing, it stops as it comes round to 0)
  _fTwirlAngle = TwirlAt((FLOAT)VmNow());
  // (the driven bones going on at their rates, frame by frame - by the gun's drawing, not a copy's)
  if (_tmLag == 0.0f) {
    const DOUBLE tm = gametime::Drawn();
    const FLOAT dt = _tmDriveLast < 0.0 ? 0.0f : Clamp((FLOAT)(tm - _tmDriveLast), 0.0f, 0.1f);
    _tmDriveLast = tm;
    for (INDEX k = 0; k < DRIVES; k++) {
      if (_afDriveRate[k] != 0.0f) _afDrive[k] = fmodf(_afDrive[k] + _afDriveRate[k] * dt, 360.0f);
    }
    for (INDEX k = 0; k < (INDEX)G.aDrives.size() && k < DRIVES; k++) {
      if (G.aDrives[k].iKind < 10) continue;
      const BOOL bCharged = _fRailCharge >= (FLOAT)(G.aDrives[k].iKind - 10);
      _afPipOut[k] += ((bCharged ? 0.0f : 1.0f) - _afPipOut[k]) * Min(50.0f * dt, 1.0f);
      _afPipSpin[k] = bCharged ? fmodf(_afPipSpin[k] - 2400.0f * dt, 360.0f) : 0.0f;
    }
  }
  memset(&in, 0, sizeof(in));
  in.iGun = _iGun;
  in.i0 = i0;
  in.i1 = i1;
  in.j0 = j0;
  in.j1 = j1;
  in.fT = fT;
  in.fT2 = fT2;
  in.fW = fW;
  // (what's not used left 0: a stale layer's frames, another gun's angles - none of them a difference)
  if (_fShopDrawW > 0.0f) {
    in.fShopW = _fShopDrawW;
    in.fShopT = _fShopT;
    in.iShop0 = _iShop0;
    in.iShop1 = _iShop1;
  }
  if (G.bCylinder) in.fCylAngle = G.fCylAngle;
  if (G.bTwirl) in.fTwirlAngle = _fTwirlAngle;
  for (INDEX k = 0; k < (INDEX)G.aDrives.size() && k < DRIVES; k++) {
    in.afDrive[k] = _afDrive[k];
    in.afPipOut[k] = _afPipOut[k];
    in.afPipSpin[k] = _afPipSpin[k];
  }
  for (INDEX k = 0; k < 3; k++) {
    in.afMove[k] = _vMoveNow(k + 1);
    in.afLight[k] = _afLight[k];
  }
  in.fCharge = ChargeNow();
  in.fVmLight = us_fVmLight;
  in.fTwirlAlpha = _fTwirlAlpha;
  in.fHeat = HeatNow();
  in.iBattery = _iBattery;
};

// ---- the gun skinned on the helper thread (Helper.h's second worker; PERF.md item 16 - the owner, 2026-11-27: "if moving
// the guns and the HUD helps us, we do it"). At the frame's start (Kick, Sam's OnPreDraw) the gun's frame is made as its
// view will make it, and each of its drawings' skinning (Dual Wield's copies, the gun, the arm) asked of the helper while
// Sam draws his world. In the view each drawing takes its own if its pose is the same to the bit - else it's skinned
// there, as before. The view's own steps are the same as Kick's; again with no time gone they change nothing.
// (off in the players' build till the tester's guns gone from sight in 0.3.2 - his NVIDIA - are understood: 27.11)
INDEX us_bGunThread = US_DEV_ON;
INDEX us_iTestGunThread = 0;
static const INDEX JOB_SLOTS = 8;
struct JobSlot {
  SkinIn in;
  std::vector< std::vector<float> > aafPos;
  std::vector< std::vector<UBYTE> > aaubColor;
  BOOL bTaken;
};
static JobSlot _ajs[JOB_SLOTS];
static INDEX _ctJobSlots = 0;   // asked this frame
static INDEX _iDrawSlot = 0;    // the view's drawings so far: the next one's slot
static BOOL _bJobAsked = FALSE, _bJobTimed = FALSE;
static double _dJobTime = 0.0;   // (the helper's, its last job)
static ULONG _ctJobFrames = 0, _ctTaken = 0, _ctSkinnedHere = 0, _ctChecked = 0, _ctCheckPoints = 0, _ctCheckDiffer = 0;

static void SkinJob(void *) {
  const double d0 = perf::Now();
  for (INDEX iSlot = 0; iSlot < _ctJobSlots; iSlot++) {
    JobSlot &js = _ajs[iSlot];
    const Gun &g = _agun[js.in.iGun];
    js.aafPos.resize(g.aMeshes.size());
    js.aaubColor.resize(g.aMeshes.size());
    for (INDEX i = 0; i < (INDEX)g.aMeshes.size(); i++) {
      const Mesh &m = g.aMeshes[i];
      if (m.ctVerts <= 0) continue;
      js.aafPos[i].resize(m.ctVerts * 3);
      js.aaubColor[i].resize(m.ctVerts * 4);
      Skin(js.in, g, m, &js.aafPos[i][0], &js.aaubColor[i][0]);
    }
  }
  _dJobTime = perf::Now() - d0;
};

static void JoinJob(void) {
  if (helper::Busy(helper::WORKER_GUN)) helper::Join(helper::WORKER_GUN);
};

// (a drawing's skinning the helper's, if it's this pose: its arrays swapped in - the slot gets the ones there to write
// over next time)
static BOOL TakeSkinned(const SkinIn &in) {
  const INDEX iSlot = _iDrawSlot++;
  if (!_bJobAsked || iSlot >= _ctJobSlots) return FALSE;
  JobSlot &js = _ajs[iSlot];
  if (js.bTaken || memcmp(&js.in, &in, sizeof(in)) != 0) {
    _ctSkinnedHere++;
    return FALSE;
  }
  JoinJob();
  js.bTaken = TRUE;
  Gun &g = _agun[in.iGun];
  for (INDEX i = 0; i < (INDEX)g.aMeshes.size() && i < (INDEX)js.aafPos.size(); i++) {
    Mesh &m = g.aMeshes[i];
    if (m.ctVerts <= 0) continue;
    m.afPosNow.swap(js.aafPos[i]);
    m.aubColorNow.swap(js.aaubColor[i]);
  }
  _ctTaken++;
  if (!_bJobTimed) {
    _bJobTimed = TRUE;
    perf::Add(perf::VM_HELPER, _dJobTime);
  }
  // (tests: skinned here too - the same to the bit?)
  if (us_iTestGunThread == 1) {
    static std::vector<float> afPos;
    static std::vector<UBYTE> aubColor;
    BOOL bDiffer = FALSE;
    for (INDEX i = 0; i < (INDEX)g.aMeshes.size(); i++) {
      const Mesh &m = g.aMeshes[i];
      if (m.ctVerts <= 0) continue;
      afPos.resize(m.ctVerts * 3);
      aubColor.resize(m.ctVerts * 4);
      Skin(in, g, m, &afPos[0], &aubColor[0]);
      bDiffer |= memcmp(&afPos[0], &m.afPosNow[0], m.ctVerts * 3 * sizeof(float)) != 0 ||
        memcmp(&aubColor[0], &m.aubColorNow[0], m.ctVerts * 4) != 0;
      _ctCheckPoints += m.ctVerts;
    }
    _ctChecked++;
    if (bDiffer) _ctCheckDiffer++;
  }
  return TRUE;
};

// The Piercer's ChargeEffect's particles (its ParticleSystem: 10 a second, each 1 s, from a unit sphere's shell in to its
// middle at 1 u a second, its size 0.1 and its alpha 0.49 both growing from none over its life, its own localScale alone
// for a scale - the glow's, the charge x 0.02: from 2 u about the muzzle at a full charge), the glow's own picture, blended
// as it, facing the view. Which is which by its number alone: the same at any frame rate, Dual Wield's copies each their own
static void ChargeSpecks(const float *afProj, FLOAT fCharge) {
  const FLOAT fScale = Clamp(fCharge, 0.0f, 1.0f) * 2.0f;
  if (fScale <= 0.01f) return;
  for (INDEX i = 0; i < (INDEX)G.aMeshes.size(); i++) {
    const Mesh &m = G.aMeshes[i];
    if (m.iKind != MK_CHARGE || m.iTexture < 0 || m.ctVerts < 3) continue;
    // (the glow's middle - where the muzzle is)
    FLOAT3D vMid(0, 0, 0);
    for (INDEX v = 0; v < m.ctVerts; v++) vMid += FLOAT3D(m.afPosNow[v * 3], m.afPosNow[v * 3 + 1], m.afPosNow[v * 3 + 2]);
    vMid /= (FLOAT)m.ctVerts;
    const DOUBLE tm = gametime::Drawn();
    std::vector<float> afPos, afUV;
    std::vector<UBYTE> aubCol;
    std::vector<unsigned int> auIdx;
    const INDEX iLast = (INDEX)floor(tm * 10.0);
    for (INDEX k = 0; k < 10; k++) {
      const INDEX iNo = iLast - k;
      const FLOAT fAge = (FLOAT)(tm - iNo / 10.0);
      if (fAge < 0.0f || fAge >= 1.0f) continue;
      // (its way: a unit vector out of its number)
      const ULONG ulH = (ULONG)iNo * 2654435761UL;
      const FLOAT fZ = ((ulH >> 8) & 0xFFFF) / 65535.0f * 2.0f - 1.0f;
      const FLOAT fA = ((ulH >> 3) & 0xFFF) / 4096.0f * 6.2831853f;
      const FLOAT fR = Sqrt(Max(1.0f - fZ * fZ, 0.0f));
      const FLOAT3D vDir(fR * cos(fA), fR * sin(fA), fZ);
      const FLOAT3D vAt = vMid + vDir * ((1.0f - fAge) * fScale);
      if (vAt(3) > -0.05f) continue;   // (behind the eye: not drawn)
      const FLOAT r = 0.05f * fAge * fScale;
      const unsigned int n = (unsigned int)(afPos.size() / 3);
      const FLOAT3D av[4] = { FLOAT3D(-r, -r, 0), FLOAT3D(r, -r, 0), FLOAT3D(-r, r, 0), FLOAT3D(r, r, 0) };
      static const float afU[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
      const UBYTE ubA = (UBYTE)Clamp(0.4902f * fAge * 255.0f, 0.0f, 255.0f);
      for (INDEX v = 0; v < 4; v++) {
        const FLOAT3D vP = vAt + av[v];
        afPos.push_back(vP(1)); afPos.push_back(vP(2)); afPos.push_back(vP(3));
        afUV.push_back(afU[v * 2]); afUV.push_back(afU[v * 2 + 1]);
        aubCol.push_back(255); aubCol.push_back(255); aubCol.push_back(255); aubCol.push_back(ubA);
      }
      auIdx.push_back(n); auIdx.push_back(n + 1); auIdx.push_back(n + 2);
      auIdx.push_back(n + 2); auIdx.push_back(n + 1); auIdx.push_back(n + 3);
    }
    if (!auIdx.empty()) {
      vmdraw::Draw(afProj, G.aTextures[m.iTexture].uGL, &afPos[0], &afUV[0], &aubCol[0], (int)afPos.size() / 3, &auIdx[0],
        (int)auIdx.size(), 7);
    }
  }
};

static void DrawModel(const float *afProj) {
  SkinIn in;
  PoseNow(in);
  const double dSkin0 = perf::Now();
  // (the helper's, skinned while Sam drew his world - if it's this pose; else here, as before)
  if (!TakeSkinned(in)) {
    for (INDEX i = 0; i < (INDEX)G.aMeshes.size(); i++) {
      Mesh &m = G.aMeshes[i];
      if (m.ctVerts > 0) Skin(in, G, m, &m.afPosNow[0], &m.aubColorNow[0]);
    }
  }
  for (INDEX i = 0; i < (INDEX)G.aMeshes.size(); i++) {
    if ((INDEX)_aubWhite.size() < G.aMeshes[i].ctVerts * 4) {
      _aubWhite.resize(G.aMeshes[i].ctVerts * 4, 255);
      _iGlowFor = -1;
    }
  }
  perf::AddSub(perf::SUB_VM_SKIN, perf::Now() - dSkin0);
  if (_iGun == ARM_BLUE || _iGun == ARM_RED || _iGun == ARM_HOOK) ArmCheck(afProj, in.i0, in.fW);
  // (the glow's colour: the variant's - refilled only when another gun's drawn)
  if (_iGlowFor != _iGun) {
    for (size_t v = 0; v + 3 < _aubWhite.size(); v += 4) {
      for (INDEX k = 0; k < 3; k++) _aubWhite[v + k] = _aubGlowTint[_iGun][k];
      _aubWhite[v + 3] = 255;
    }
    _iGlowFor = _iGun;
  }
  if (G.ulTextures != vmdraw::Generation()) {
    for (INDEX t = 0; t < (INDEX)G.aTextures.size(); t++) {
      Texture &tx = G.aTextures[t];
      tx.uGL = vmdraw::MakeTexture(tx.w, tx.h, &tx.aubRGBA[0], us_bVmSharp != 0);
    }
    G.ulTextures = vmdraw::Generation();
  }
  // (its own screen's canvas brought over: ULTRAKILL's coins and charges drawn by it, not ours over the battery)
  BOOL bScreen = FALSE;
  for (INDEX i = 0; i < (INDEX)G.aMeshes.size(); i++) bScreen |= G.aMeshes[i].iKind == MK_SCREEN;
  // the parts and the battery screen (its picture by the charge left), then the glows added over them
  perf::SubScope ssGL(perf::SUB_VM_GL);
  for (INDEX iPass = 0; iPass < 2; iPass++) {
    for (INDEX i = 0; i < (INDEX)G.aMeshes.size(); i++) {
      Mesh &m = G.aMeshes[i];
      INDEX iTex = -1;
      // (the Whiplash's hook, its second mesh: in the world while it's out - drawn there by Hook.cpp)
      if (_iGun == ARM_HOOK && i == 1 && _bHookOut) continue;
      if (iPass == 0 && m.iKind == MK_PART) iTex = m.iTexture;
      if (iPass == 0 && m.iKind == MK_SAW && _bSawShown) iTex = m.iTexture;
      if (iPass == 1 && m.iKind == MK_TWIRL && _fTwirlAlpha > 0.0f && us_bTwirlSprite) iTex = m.iTexture;
      if (iPass == 0 && m.iKind == MK_BATTERY) {
        iTex = _iBattery > 0 && m.aiAlt[_iBattery - 1] >= 0 ? m.aiAlt[_iBattery - 1] : m.iTexture;
        // (charging or falling: its batteryCharges - under half, under full, full - in the full one's blue)
        if (_iBattery == 0 && _fCharge > 0.0f) {
          const INDEX iC = G.aiCharging[_fCharge < 0.5f ? 0 : _fCharge < 0.9999f ? 1 : 2];
          if (iC >= 0) iTex = iC;
        }
        _iScreenNow = iTex;
      }
      if (iPass == 1 && m.iKind == MK_PART) iTex = m.iEmissive;
      // (the Jackhammer's dial: its glow by the speed's tier - its meterEmissives - none while dark; ours lit its first
      // always: the owner, 2026-10-26, "its indicator doesn't work right")
      if (iPass == 1 && m.iKind == MK_PART && HammerNow() && m.aiAlt[0] >= 0) {
        iTex = !_bHammerDial ? -1 : _iHammerTier == 0 ? m.iEmissive : m.aiAlt[_iHammerTier - 1];
      }
      // (the charge's glow: its material is Sprites/Default - blended by its alpha, behind the gun's parts nearer the eye
      // (7, as the twirl's). Ours was added by it (6, "its additive particle shader" - it isn't): nothing of its blue on a
      // bright sky, a white-green ball on grass - 2026-12-02)
      if (iPass == 1 && m.iKind == MK_CHARGE && in.fCharge > 0.0f) iTex = m.iTexture;
      // (the heat added over the sinks, by its alpha)
      if (iPass == 1 && m.iKind == MK_HEAT && HeatNow() > 0.0f) iTex = m.iTexture;
      // (the shotgun's charge meter)
      if (iPass == 0 && m.iKind == MK_METER) {
        if (m.iTexture >= 0 && NailNow()) NailScreen(afProj, m, G.aTextures[m.iTexture].uGL);
        else if (m.iTexture >= 0) DrawMeter(afProj, m, G.aTextures[m.iTexture].uGL);
        continue;
      }
      // (the Marksman's screen: its coins, not a battery - ours, for a file without its canvas)
      if (iPass == 0 && m.iKind == MK_BATTERY && (_iGun == 1 || _iGun == ALT_MARKSMAN) && !bScreen) {
        CoinPanels(afProj, m);
        continue;
      }
      if (m.iKind == MK_SCREEN) {
        // (the JumpStart's ZapperRecharge over all of its screen while its charge comes back: its pictures under it)
        const BOOL bUnder = NailNow() && _iNailMode == 2 && _fNailNumber < 1.0f;
        if (iPass == 0 && m.iTexture >= 0 && !bUnder) ScreenImage(afProj, m, G.aTextures[m.iTexture].uGL);
        continue;
      }
      // (Sawed-On's blade while its throw's held: its motion material - blurred - scrolled across by the force / 6 a
      // second, its ScrollingTexture's; still otherwise)
      if (iPass == 0 && m.iKind == MK_SAW && _bSawShown && m.aiAlt[0] >= 0) {
        static FLOAT fScroll = 0.0f;
        static DOUBLE tmScrollWas = -1.0;
        const DOUBLE tmNow = gametime::Drawn();
        const FLOAT fForce = saw::Force();
        if (_tmLag == 0.0f) {
          if (tmScrollWas >= 0.0 && tmNow > tmScrollWas) {
            fScroll = fmodf(fScroll + fForce / 6.0f * (FLOAT)(tmNow - tmScrollWas), 1.0f);
          }
          tmScrollWas = tmNow;
        }
        if (fForce > 0.0f) {
          static std::vector<float> afUV;
          afUV.assign(m.afUV.begin(), m.afUV.end());
          for (size_t k = 0; k < afUV.size(); k += 2) afUV[k] += fScroll;
          vmdraw::Draw(afProj, G.aTextures[m.aiAlt[0]].uGL, &m.afPosNow[0], &afUV[0], &m.aubColorNow[0], m.ctVerts,
            &m.auIdx[0], (int)m.auIdx.size(), 0);
          continue;
        }
      }
      // (under its own screen's canvas the battery's picture is none of its: black - its edge showed under the panel)
      if (iPass == 0 && m.iKind == MK_BATTERY && bScreen && iTex >= 0) {
        static std::vector<UBYTE> aubBlack;
        aubBlack.assign(m.ctVerts * 4, 0);
        for (INDEX k = 0; k < m.ctVerts; k++) aubBlack[k * 4 + 3] = 255;
        vmdraw::Draw(afProj, G.aTextures[iTex].uGL, &m.afPosNow[0], &m.afUV[0], &aubBlack[0], m.ctVerts, &m.auIdx[0],
          (int)m.auIdx.size(), 0);
        continue;
      }
      if (iTex < 0) continue;
      // (a railcannon's glow by its charge: its variant's colour times it, mesh by mesh)
      const UBYTE *pubColor = m.iKind == MK_PART && iPass == 1 ? &_aubWhite[0] : &m.aubColorNow[0];
      static std::vector<UBYTE> aubRail;
      if (m.iKind == MK_PART && iPass == 1 && RailNow(_iGun)) {
        const FLOAT f = RailGlow(i);
        if (f <= 0.0f) continue;
        aubRail.assign(_aubWhite.begin(), _aubWhite.begin() + m.ctVerts * 4);
        for (INDEX k = 0; k < m.ctVerts; k++) {
          for (INDEX c = 0; c < 3; c++) aubRail[k * 4 + c] = (UBYTE)(aubRail[k * 4 + c] * f);
        }
        pubColor = &aubRail[0];
      }
      // (the Sharpshooter's twirl sprite and the Jackhammer's motor swirl - SpriteRenderers, Sprites-Default: blended by
      // their alpha behind the gun's parts nearer the eye, its depth tested; ours went over all of it - the owner,
      // 2026-11-20: "drawn over the whole model; in ULTRAKILL it hides behind some of its parts")
      vmdraw::Draw(afProj, G.aTextures[iTex].uGL, &m.afPosNow[0], &m.afUV[0],
        pubColor, m.ctVerts, &m.auIdx[0],
        (int)m.auIdx.size(), m.iKind == MK_HEAT ? 6 : m.iKind == MK_CHARGE || m.iKind == MK_TWIRL ? 7 : iPass);
    }
  }
  if (in.fCharge > 0.0f) ChargeSpecks(afProj, in.fCharge);
};

// (Sam's weapons entity holding the cannon, by its id - its model looked up each frame: a save loaded, it's gone)
static ULONG _ulCannonWeapons = 0;
// D-033 (the owner): Sam's guns we draw (the cannon; the rocket launcher, the flamethrower) a little to the right of
// where he holds them - room on the left for the fist (only the look)
FLOAT us_fVmSamRight = 0.06f;
static CModelObject *_pmoCannon = NULL;
// Sam's guns of ours drawn where he holds them (his WeaponPositions.h: m right, up, ahead; heading and pitch, degrees;
// his FOV for it): 1 the cannon, 2 the rocket launcher, 3 the flamer
struct SamHold { FLOAT x, y, z, h, p, fFOV; };
static const SamHold _ahold[4] = { { 0, 0, 0, 0, 0, 50 }, { 0.17f, -0.3f, -0.625f, 2.5f, 6.0f, 50.0f },
  { 0.17f, -0.325f, -0.24f, 2.0f, 1.0f, 66.0f }, { 0.204f, -0.306f, -0.57f, 4.6f, 2.8f, 50.0f } };
static INDEX _iSamGun = 0;

void SetCannon(ULONG ulWeapons, INDEX iKind) {
  _ulCannonWeapons = ulWeapons;
  _iSamGun = ulWeapons != 0 ? Clamp(iKind, (INDEX)1, (INDEX)3) : 0;
};

static CModelObject *CannonModel(void) {
  if (_ulCannonWeapons == 0) return NULL;
  CEntity *pw = physics::FindEntity(_ulCannonWeapons);
  if (pw == NULL || (pw->GetFlags() & ENF_DELETED)) { _ulCannonWeapons = 0; return NULL; }
  return (CModelObject *)player::Prop(pw, (402UL << 8) | 25);
};

// Sam's cannon in hand drawn as he draws it (RenderWeaponModel: its own projection - FOV 50, its depth over the world),
// where he holds it (0.17, -0.3, -0.625 m; 2.5, 6 degrees) moved by ULTRAKILL's bob (u, its gun camera's axes) and the
// charge's shake (+-force / 100 u: its RocketLauncher's), lit by the picture around (D-025)
static void DrawSamCannon(CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (_pmoCannon == NULL || _pmoCannon->GetData() == NULL) return;
  const FLOAT u = usmove::_settings.fUnit;
  const CPlacement3D plView = aim::Seen(penViewer, TRUE);
  CPerspectiveProjection3D pr = (CPerspectiveProjection3D &)*apr;
  pr.ViewerPlacementL() = plView;
  pr.FrontClipDistanceL() = 0.1f;
  pr.DepthBufferNearL() = 0.0f;
  pr.DepthBufferFarL() = 0.1f;
  const SamHold &hold = _ahold[_iSamGun];
  pr.FOVL() = hold.fFOV;
  CAnyProjection3D aprW;
  aprW = pr;
  FLOAT3D vShake(0, 0, 0);
  const FLOAT fHeld = _iSamGun == 1 ? cannon::Holding() : 0.0f;
  if (fHeld > 0.0f) {
    const FLOAT f = fHeld / 100.0f;
    vShake = FLOAT3D((rand() / (FLOAT)RAND_MAX * 2 - 1) * f, (rand() / (FLOAT)RAND_MAX * 2 - 1) * f,
      (rand() / (FLOAT)RAND_MAX * 2 - 1) * f);
  }
  // (the flamer overheated - Flamer.h: lowered, its barrel down, as the Jackhammer cools)
  const FLOAT fLow = _iSamGun == 3 ? flamer::Lowered() : 0.0f;
  const FLOAT fDown = fLow * flamer::us_fFlamerLowerDown, fPitchDown = fLow * flamer::us_fFlamerLowerPitch;
  CPlacement3D plWeapon(FLOAT3D(hold.x + us_fVmSamRight, hold.y - fDown, hold.z) + (_vBob + vShake) * u,
    ANGLE3D(hold.h, hold.p - fPitchDown, 0.0f));
  if (us_fTestCannonLook != 0.0f) {
    // (looked at whole: turned, its middle 1.6 m ahead - its profile for its icon)
    FLOATaabbox3D box;
    _pmoCannon->GetCurrentFrameBBox(box);
    const ANGLE3D a(us_fTestCannonLook, 0.0f, 0.0f);
    FLOATmatrix3D m;
    MakeRotationMatrixFast(m, a);
    const FLOAT fAhead = Max(box.Size().Length() * 2.4f, 0.5f);
    static FLOAT _fLookWas = 0.0f;
    if (_fLookWas != us_fTestCannonLook) US_LOG(SB_TAG " cannon looked at: %.2f x %.2f x %.2f m, %.2f m ahead\n", box.Size()(1), box.Size()(2), box.Size()(3), fAhead);
    _fLookWas = us_fTestCannonLook;
    plWeapon = CPlacement3D(FLOAT3D(0.0f, 0.0f, -fAhead) - box.Center() * m, a);
  }
  plWeapon.RelativeToAbsoluteSmooth(plView);
  BeginModelRenderingView(aprW, pdp);
  CRenderModel rm;
  rm.SetObjectPlacement(plWeapon);
  rm.rm_colLight = RGBToColor((UBYTE)Clamp(_afLight[0] * 170.0f, 0.0f, 255.0f), (UBYTE)Clamp(_afLight[1] * 170.0f, 0.0f, 255.0f),
    (UBYTE)Clamp(_afLight[2] * 170.0f, 0.0f, 255.0f));
  rm.rm_colAmbient = RGBToColor((UBYTE)Clamp(_afLight[0] * 100.0f, 0.0f, 255.0f), (UBYTE)Clamp(_afLight[1] * 100.0f, 0.0f, 255.0f),
    (UBYTE)Clamp(_afLight[2] * 100.0f, 0.0f, 255.0f));
  FLOATmatrix3D mView;
  MakeRotationMatrixFast(mView, plView.pl_OrientationAngle);
  rm.rm_vLightDirection = (FLOAT3D(-0.35f, -0.8f, -0.5f) * mView).SafeNormalize();
  rm.rm_ulFlags |= RMF_WEAPON;
  _pmoCannon->SetupModelRendering(rm);
  _pmoCannon->RenderModel(rm);
  EndModelRenderingView();
  // Dual Wield's copies (DualWield.h): his gun again out by its step - a mirrored one through the plane of the view's
  // up and ahead (the engine's mirror, its culling turned over by it), on the left
  for (INDEX c = 0; c < dualwield::Copies() && us_fTestCannonLook == 0.0f; c++) {
    CPlacement3D plCopy(FLOAT3D(hold.x + us_fVmSamRight + dualwield::Out(c) * u, hold.y - fDown, hold.z) +
      (_vBob + vShake) * u, ANGLE3D(hold.h, hold.p - fPitchDown, 0.0f));
    plCopy.RelativeToAbsoluteSmooth(plView);
    CPerspectiveProjection3D prCopy = pr;
    if (dualwield::Mirrored(c)) {
      FLOATmatrix3D mV;
      MakeRotationMatrixFast(mV, plView.pl_OrientationAngle);
      prCopy.MirrorPlaneL() = FLOATplane3D(FLOAT3D(1.0f, 0.0f, 0.0f) * mV, plView.pl_PositionVector);
    }
    CAnyProjection3D aprCopy;
    aprCopy = prCopy;
    BeginModelRenderingView(aprCopy, pdp);
    CRenderModel rmCopy;
    rmCopy.SetObjectPlacement(plCopy);
    rmCopy.rm_colLight = rm.rm_colLight;
    rmCopy.rm_colAmbient = rm.rm_colAmbient;
    rmCopy.rm_vLightDirection = rm.rm_vLightDirection;
    rmCopy.rm_ulFlags |= RMF_WEAPON;
    _pmoCannon->SetupModelRendering(rmCopy);
    _pmoCannon->RenderModel(rmCopy);
    EndModelRenderingView();
    _ctCopiesDrawn++;
  }
  // (the rocket launcher: ULTRAKILL's clock on its body - Clock.h)
  if (_iSamGun == 2) rclock::Draw(aprW, pdp, plWeapon, _pmoCannon, rockets::FreezeLeft() / 5.0f);
};

// The view's own steps before its drawing - OnRenderView's, and Kick's at the frame's start (the same: in the view again,
// with no time gone, they change nothing): the shop's weight, a gun in hand's bob and cylinder, the arm wanted (loaded
// the first time). bGun, bArm: a gun in hand to draw, the arm.
static void Prepare(CEntity *penViewer, BOOL &bGun, BOOL &bArm) {
  {
    const DOUBLE tm = gametime::Drawn();
    const FLOAT dt = _tmShopLast < 0.0 ? 0.0f : Clamp((FLOAT)(tm - _tmShopLast), 0.0f, 0.1f);
    _tmShopLast = tm;
    if (_bShop) _fShopW = Min(1.0f, _fShopW + dt / 10.0f + 5.0f * dt * (1.0f - _fShopW));
    else _fShopW = Max(0.0f, _fShopW - dt / 10.0f - 5.0f * dt * _fShopW);
  }
  bGun = _bInHand && G.bLoaded && !_bShop;
  if (bGun) {
    if (usmove::Uk()) BobUk(penViewer);
    else Bob();
    Cylinder();
  }
  // the arm: loaded the first time it's wanted
  const INDEX iGunWas = _iGun;
  bArm = FALSE;
  ARM = (_bShop || _fShopW > 0.0f) ? ARM_BLUE : _bHookArm ? ARM_HOOK : _iArmWant;
  if ((_bFist || _bHookArm || _fShopW > 0.0f) && us_bViewmodel) {
    _iGun = ARM;
    if (!G.bTried) Load();
    bArm = G.bLoaded;
    _iGun = iGunWas;
  }
};

// D-025: the light where the guns hang - three patches of Sam's picture low on the screen (left, middle, right), read
// before anything of ours is over it; a gain of clamp(brightness / 0.40, 0.22, 1.25) and half its tint (SeriousBridge
// GlDraw's way), eased so a flash doesn't flicker it. Without the stall: the three asked in a view, their answers a frame
// or two later - the light they make kept till the next ones come. Taken once a frame (LightTake): in the view, or at the
// frame's start when the gun's skinned on the helper (its answers those come by the view before); asked in the view,
// Sam's world drawn (LightAsk).
static const int LIGHT_SIDE = 24;
static ULONG _aulLightAsk[3] = { 0, 0, 0 };
static FLOAT _afLightCome[3] = { 1, 1, 1 };
static BOOL _bLightAskDue = FALSE;
static ULONG _ulLightFrame = 0xFFFFFFFF;

static void LightPatch(const int *aiVp, INDEX i, int &x, int &y) {
  x = aiVp[0] + (int)(aiVp[2] * (0.25f + 0.25f * i)) - LIGHT_SIDE / 2;
  y = aiVp[1] + aiVp[3] / 4 - LIGHT_SIDE / 2;
};

// (aiVp: the view's - NULL at the frame's start: its answers only, nothing of the frame drawn to read yet)
static void LightTake(const int *aiVp) {
  if (_ulLightFrame == perf::Frame()) return;
  _ulLightFrame = perf::Frame();
  _bLightAskDue = FALSE;
  FLOAT afWant[3] = { 1, 1, 1 };
  if (us_bVmLightMatch) {
    unsigned char aub[LIGHT_SIDE * LIGHT_SIDE * 4];
    FLOAT af[3] = { 0, 0, 0 };
    INDEX ct = 0;
    const BOOL bAsync = particles::Async();
    BOOL bAllCome = TRUE;
    for (INDEX i = 0; i < 3; i++) {
      if (bAsync) {
        if (_aulLightAsk[i] == 0) continue;
        const int iAnswer = vmdraw::AsyncResult(_aulLightAsk[i], aub, sizeof(aub));
        if (iAnswer == 0) {
          bAllCome = FALSE;
          continue;
        }
        _aulLightAsk[i] = 0;
        if (iAnswer < 0) continue;
      } else {
        int x = 0, y = 0;
        if (aiVp == NULL) continue;
        LightPatch(aiVp, i, x, y);
        if (!vmdraw::ReadRGBA(x, y, LIGHT_SIDE, LIGHT_SIDE, aub)) continue;
      }
      for (INDEX p = 0; p < LIGHT_SIDE * LIGHT_SIDE; p++) for (INDEX k = 0; k < 3; k++) af[k] += aub[p * 4 + k];
      ct += LIGHT_SIDE * LIGHT_SIDE;
    }
    _bLightAskDue = bAsync && bAllCome;
    if (ct > 0) {
      for (INDEX k = 0; k < 3; k++) af[k] /= 255.0f * ct;
      const FLOAT fLum = (af[0] + af[1] + af[2]) / 3.0f;
      const FLOAT fGain = Clamp(fLum / 0.40f, 0.22f, 1.25f);
      for (INDEX k = 0; k < 3; k++) afWant[k] = fGain * (0.5f + 0.5f * (fLum > 0.001f ? Clamp(af[k] / fLum, 0.0f, 2.0f) : 1.0f));
      for (INDEX k = 0; k < 3; k++) _afLightCome[k] = afWant[k];
    } else if (bAsync) {
      for (INDEX k = 0; k < 3; k++) afWant[k] = _afLightCome[k];
    }
  }
  for (INDEX k = 0; k < 3; k++) _afLight[k] += (afWant[k] - _afLight[k]) * 0.2f;
};

static void LightAsk(const int *aiVp) {
  if (!_bLightAskDue) return;
  _bLightAskDue = FALSE;
  for (INDEX i = 0; i < 3; i++) {
    int x = 0, y = 0;
    LightPatch(aiVp, i, x, y);
    _aulLightAsk[i] = vmdraw::AsyncRead(x, y, LIGHT_SIDE, LIGHT_SIDE);
  }
};

void Kick(void) {
  const double d0 = perf::Now();
  JoinJob();
  _bJobAsked = FALSE;
  _bJobTimed = FALSE;
  _ctJobSlots = 0;
  _iDrawSlot = 0;
  CEntity *pen = player::Local();
  BOOL bGun = FALSE, bArm = FALSE;
  // (only where its view will skin it as asked here: no cannon of Sam's in hand, the light's answers without the stall -
  // a read waiting for the card is the view's own; no more of Dual Wield's copies than there are slots)
  if (us_bGunThread && particles::us_bEffectsThread && pen != NULL && !_bOff && us_bViewmodel && particles::Async() &&
    vmdraw::Ready() && _pGfx != NULL && _pGfx->GetCurrentAPI() == GAT_OGL && CannonModel() == NULL &&
    dualwield::Copies() <= JOB_SLOTS - 2) {
    Prepare(pen, bGun, bArm);
  }
  if (bGun || bArm) {
    LightTake(NULL);
    // (its drawings in the view's order: Dual Wield's copies, the outermost first, the gun; the arm after the HUD)
    INDEX n = 0;
    if (bGun) {
      _vMoveNow = _vBob + _vShake;
      for (INDEX c = dualwield::Copies() - 1; c >= 0; c--) {
        _tmLag = dualwield::Delay(c);
        PoseNow(_ajs[n++].in);
        _tmLag = 0.0f;
      }
      PoseNow(_ajs[n++].in);
    }
    if (bArm) {
      const INDEX iGunWas = _iGun;
      _vMoveNow = usmove::Uk() ? _vUkLag : FLOAT3D(0, 0, 0);
      _iGun = ARM;
      PoseNow(_ajs[n++].in);
      _iGun = iGunWas;
    }
    for (INDEX iSlot = 0; iSlot < n; iSlot++) _ajs[iSlot].bTaken = FALSE;
    _ctJobSlots = n;
    helper::Start(&SkinJob, NULL, helper::WORKER_GUN);
    _bJobAsked = TRUE;
    _ctJobFrames++;
  }
  const double d = perf::Now() - d0;
  perf::Add(perf::RV_VIEWMODEL, d);
  perf::InWorldSpan(d);
};

void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  _iDrawnNow = 0;
  // (V1 not activated - the tube's fall: no gun, no arm; Sam's own gun hidden all the same, till his HUD as ever)
  if (_bOff) {
    if (penViewer != NULL && penViewer == player::Local()) ShowSamWeapon(FALSE);
    return;
  }
  // Sam's cannon (ours to draw: his hidden till his HUD)
  _pmoCannon = CannonModel();
  if (_pmoCannon != NULL && us_bViewmodel && pdp != NULL && penViewer != NULL && penViewer == player::Local() &&
    apr.IsPerspective()) {
    // (in the shop's zone the gun's put away - its GunControl.NoWeapon: Sam's guns of ours too, his own hidden all the
    // same. Ours stayed up over the shop - the tester, 2026-11-21: "at the terminal Sam's guns aren't put away")
    if (!_bShop) {
      if (usmove::Uk()) BobUk(penViewer);
      else Bob();
      // (tests: its icon's profile - on a flat magenta)
      if (us_fTestCannonLook != 0.0f && us_bTestMatte) pdp->Fill(0xFF00FFFF);
      DrawSamCannon(penViewer, apr, pdp);
      _iDrawnNow = 99 + _iSamGun;
    }
    ShowSamWeapon(FALSE);
  }
  BOOL bGun = FALSE, bArm = FALSE;
  Prepare(penViewer, bGun, bArm);
  if ((!bGun && !bArm) || pdp == NULL || penViewer == NULL || penViewer != player::Local()) return;
  if (_pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  if (!vmdraw::Ready()) return;
  vmdraw::Begin();
  // textures: made once in a context (again if Sam made a new one) - each model its own
  if (!vmdraw::SameContext()) vmdraw::Forget();
  int aiVp[4];
  vmdraw::GetViewport(aiVp);
  const FLOAT fAspect = aiVp[3] > 0 ? (FLOAT)aiVp[2] / aiVp[3] : 1.0f;
  const FLOAT fNear = 0.05f, fFar = 100.0f;
  // (the zoom drawn between its tick's start and now, as the view's - Feel's SetZoom)
  const FLOAT fZoomNow = _pTimer->CurrentTick() == _tmZoomSet ?
    Lerp(_fZoomPrev, _fZoom, Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f)) : _fZoom;
  const FLOAT fF = 1.0f / Tan(Clamp(us_fVmFOV * fZoomNow, 10.0f, 150.0f) * 0.5f);
  const float afProj[16] = { fF / fAspect, 0, 0, 0,  0, fF, 0, 0,  0, 0, (fFar + fNear) / (fNear - fFar), -1,
    0, 0, 2.0f * fFar * fNear / (fNear - fFar), 0 };
  // D-025: the light where the guns hang (LightTake: taken once a frame - at its start when the gun's skinned on the
  // helper; the patches asked in the view)
  {
    perf::SubScope ssLight(perf::SUB_VM_LIGHT);
    LightTake(aiVp);
    LightAsk(aiVp);
  }
  // the beams first: over the world, under the gun
  beams::Draw(apr, aiVp[2], aiVp[3]);
  // (over the world in a sliver of its depth of its own - not cleared: the owner saw Sam's lights' flares through walls)
  vmdraw::GunDepth(true);
  // (the view's drawings counted from here: each its slot of the helper's)
  _iDrawSlot = 0;
  // the gun: its bob and the charge's shake; the arm (the fist's own object, not under the guns): only the gun camera's
  // lag behind the velocity
  if (bGun) {
    _vMoveNow = _vBob + _vShake;
    // Dual Wield's copies (DualWield.h): the gun again, each its delay behind - mirrored on the left (the view's x turned
    // over, by its projection) or not, out from the gun's place by its step (ULTRAKILL's units, as the gun's). Drawn
    // before the gun, the outermost first: their screens (over all, no depth - their canvases' pictures) under the gun's
    // body where it's before them, as ULTRAKILL's world-space canvases are behind it (the tester, 2026-11-21: "the
    // Jackhammers' ammeters lie over each other with Dual Wield - in ULTRAKILL one behind the other")
    for (INDEX c = dualwield::Copies() - 1; c >= 0; c--) {
      float afCopy[16];
      memcpy(afCopy, afProj, sizeof(afCopy));
      const BOOL bMirror = dualwield::Mirrored(c);
      if (bMirror) afCopy[0] = -afCopy[0];
      afCopy[12] = afProj[0] * (bMirror ? -dualwield::Out(c) : dualwield::Out(c));
      _tmLag = dualwield::Delay(c);
      DrawModel(afCopy);
      _tmLag = 0.0f;
      _ctCopiesDrawn++;
    }
    DrawModel(afProj);
    _iDrawnNow = _iGun + 1;
  }
  if (bArm) {
    _bArmLate = TRUE;
    memcpy(_afProjLate, afProj, sizeof(_afProjLate));
  }
  vmdraw::GunDepth(false);
  vmdraw::End();
  _ctDrawn++;
  // Sam's own gun: not over ours (his HUD comes after this view)
  if (bGun || _bShop) ShowSamWeapon(FALSE);
};

void SetFist(BOOL bShown) { _bFist = bShown; };

void SetHook(BOOL bArm, BOOL bOut) {
  _bHookArm = bArm;
  _bHookOut = bOut;
};

void PlayHook(const char *strClip, FLOAT fFrom) {
  const INDEX iGunWas = _iGun;
  _iGun = ARM_HOOK;
  if (!G.bTried && us_bViewmodel) Load();
  if (G.bLoaded) Play(strClip, fFrom);
  _iGun = iGunWas;
};

static FLOAT3D WireAt(const Gun &g, INDEX i) {
  return FLOAT3D(g.afWire[i * 3], g.afWire[i * 3 + 1], g.afWire[i * 3 + 2]);
};

BOOL WireStart(FLOAT fAspect, FLOAT &fX, FLOAT &fY, FLOAT &fDepth) {
  const INDEX iGunWas = _iGun;
  _iGun = ARM_HOOK;
  BOOL bOk = G.bLoaded && G.ctFrames > 0 && (INDEX)G.afWire.size() >= G.ctFrames * 3 && !G.aClips.empty() &&
    fAspect > 0.0f && _tmLag == 0.0f;
  if (bOk) {
    // (its frame now, blended into Idle as its bones are; moved as DrawArmLate moves the arm - ULTRAKILL's lag)
    INDEX i0, i1, j0, j1;
    FLOAT fT, fT2, fW;
    FrameNow(i0, i1, fT, j0, j1, fT2, fW);
    FLOAT3D v = Lerp(WireAt(G, i0), WireAt(G, i1), fT);
    if (fW > 0.0f) v = Lerp(v, Lerp(WireAt(G, j0), WireAt(G, j1), fT2), fW);
    if (usmove::Uk()) v += _vUkLag;
    // (the arm's projection: OnRenderView's)
    const FLOAT fZoomNow = _pTimer->CurrentTick() == _tmZoomSet ?
      Lerp(_fZoomPrev, _fZoom, Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f)) : _fZoom;
    const FLOAT fF = 1.0f / Tan(Clamp(us_fVmFOV * fZoomNow, 10.0f, 150.0f) * 0.5f);
    const FLOAT fAhead = -v(3);
    bOk = fAhead > 0.01f;
    if (bOk) {
      fX = fF / fAspect * v(1) / fAhead;
      fY = fF * v(2) / fAhead;
      fDepth = fAhead;
    }
  }
  _iGun = iGunWas;
  return bOk;
};

BOOL CableStart(FLOAT3D &vAt) {
  // (the gun in hand drawn now - a file with the node, ours drawn over Sam's; not a Dual Wield copy's moment)
  if (!us_bViewmodel || _iGun < 0 || _iGun >= GUNS || _tmLag != 0.0f) return FALSE;
  if (!G.bLoaded || G.ctFrames <= 0 || (INDEX)G.afZap.size() < G.ctFrames * 3 || G.aClips.empty()) return FALSE;
  // (its frame now, blended as its bones are; moved as the gun is drawn - its bob, its lag, the charge's shake)
  INDEX i0, i1, j0, j1;
  FLOAT fT, fT2, fW;
  FrameNow(i0, i1, fT, j0, j1, fT2, fW);
  const std::vector<float> &af = G.afZap;
  FLOAT3D v = Lerp(FLOAT3D(af[i0 * 3], af[i0 * 3 + 1], af[i0 * 3 + 2]), FLOAT3D(af[i1 * 3], af[i1 * 3 + 1], af[i1 * 3 + 2]), fT);
  if (fW > 0.0f) {
    v = Lerp(v, Lerp(FLOAT3D(af[j0 * 3], af[j0 * 3 + 1], af[j0 * 3 + 2]),
      FLOAT3D(af[j1 * 3], af[j1 * 3 + 1], af[j1 * 3 + 2]), fT2), fW);
  }
  vAt = v + _vBob + _vShake;
  return TRUE;
};

unsigned int WireTexture(void) {
  Gun &h = _agun[ARM_HOOK];
  if (!h.bLoaded || h.iWireTex < 0 || h.iWireTex >= (INDEX)h.aTextures.size()) return 0;
  if (h.ulTextures != vmdraw::Generation()) {
    for (INDEX t = 0; t < (INDEX)h.aTextures.size(); t++) {
      Texture &tx = h.aTextures[t];
      tx.uGL = vmdraw::MakeTexture(tx.w, tx.h, &tx.aubRGBA[0], us_bVmSharp != 0);
    }
    h.ulTextures = vmdraw::Generation();
  }
  return h.aTextures[h.iWireTex].uGL;
};

void Light(FLOAT afLight[3]) {
  for (INDEX k = 0; k < 3; k++) afLight[k] = _afLight[k];
};

void SetArm(INDEX iArm) {
  _iArmWant = iArm == 1 ? ARM_RED : ARM_BLUE;
  // (the shop's finger is the Feedbacker's: its ShopIdle and ShopTap)
  if (!_bShop && _fShopW <= 0.0f) ARM = _bHookArm ? ARM_HOOK : _iArmWant;
};

void DrawArmLate(CDrawPort *pdp) {
  if (!_bArmLate) return;
  _bArmLate = FALSE;
  if (pdp == NULL || !vmdraw::Ready()) return;
  vmdraw::Begin();
  vmdraw::GunDepth(true);
  const INDEX iGunWas = _iGun;
  _vMoveNow = usmove::Uk() ? _vUkLag : FLOAT3D(0, 0, 0);
  _iGun = ARM;
  _bArmPass = TRUE;
  DrawModel(_afProjLate);
  _bArmPass = FALSE;
  _iGun = iGunWas;
  vmdraw::GunDepth(false);
  vmdraw::End();
};

void SetShop(BOOL bIn) {
  if (bIn == _bShop) return;
  _bShop = bIn;
  if (bIn) {
    _tmShopIdle = gametime::Drawn();
  } else if (_bInHand && G.bLoaded && !Play("PickUp", 0.0f, AltNow() ? 0.85f : 1.0f)) {
    // (out of it: the gun drawn again - its weapon's object on again, its PickUp; the shotgun's Equip)
    Play("Equip");
  }
};

void SetOff(BOOL bOff) {
  if (bOff == _bOff) return;
  _bOff = bOff;
  // (on again: the gun drawn - its PickUp, as out of the shop; the shotgun's Equip)
  if (!bOff && _bInHand && G.bLoaded && !_bShop && !Play("PickUp", 0.0f, AltNow() ? 0.85f : 1.0f)) Play("Equip");
};

BOOL Off(void) { return _bOff; };

void ShopTap(void) { if (_bShop) _tmShopTap = gametime::Drawn(); };

FLOAT ShopWeight(void) { return _fShopW; };

BOOL SamWeaponHidden(void) { return _iSamShowWeapon >= 0; };

INDEX DrawnNow(void) { return _iDrawnNow; };



void PlayFist(const char *strClip) {
  // (the arm as it is now, not as last drawn: a punch out of the Whiplash's pull cancels it just before - Punch's
  // HookArm.Cancel - and its clip goes to the fist, not to the hook's arm; the owner saw no fist, only its sound, 2026-10-22)
  if (!_bShop && _fShopW <= 0.0f) ARM = _bHookArm ? ARM_HOOK : _iArmWant;
  // (the Knuckleblaster's controller's Hook state holds the Feedbacker's clip - its bones not the red arm's: played on it
  // the whole arm flew off ahead, small in the middle; ULTRAKILL never plays it on that arm)
  if (ARM == ARM_RED && strcmp(strClip, "Hook") == 0) return;
  const INDEX iGunWas = _iGun;
  _iGun = ARM;
  if (!G.bTried && us_bViewmodel) Load();
  // (its parry's Hook from 6.5% in - its Punch's anim.Play("Hook", 0, 0.065f))
  if (G.bLoaded) Play(strClip, strcmp(strClip, "Hook") == 0 ? 0.065f : 0.0f);
  _iGun = iGunWas;
};

CTString GunClip(void) {
  const Gun &a = G;
  return a.bLoaded && a.iClip >= 0 ? CTString(a.aClips[a.iClip].strName) : CTString("-");
};

FLOAT GunClipShare(void) {
  const Gun &a = G;
  if (!a.bLoaded || a.iClip < 0) return 0.0f;
  const Clip &c = a.aClips[a.iClip];
  if (c.fLength <= 0.0f) return 0.0f;
  return (FLOAT)((gametime::Drawn() - a.tmClipStart) * a.fSpeed) / c.fLength;
};

CTString FistClip(void) {
  const Gun &a = _agun[ARM];
  return a.bLoaded && a.iClip >= 0 ? CTString(a.aClips[a.iClip].strName) : CTString("-");
};

unsigned int TextureGL(const char *strFile) {
  for (INDEX t = 0; t < (INDEX)G.aTextures.size(); t++) {
    if (G.aTextures[t].strFile == strFile) return G.aTextures[t].uGL;
  }
  return 0;
};

void Shutdown(void) {
  JoinJob();
  ShowSamWeapon(TRUE);
};

CTString LayerStatus(void) {
  const CTString str(0, "viewmodel layer %s, weight %.2f: %u starts, its clip at most %.3f s in", _achLayer, _fLayerW,
    _ctLayerStarts, _fLayerAgeMax);
  _fLayerAgeMax = 0.0f;
  return str;
};

CTString Status(void) {
  if (!G.bLoaded) {
    return CTString(0, "viewmodel %s%s", us_bViewmodel ? "on" : "off (us_bViewmodel 0)",
      G.bTried ? CTString(": " + G.strProblem).str_String : " (not loaded yet)");
  }
  return CTString(0, "viewmodel %s, %s; clip %s (%.2f s in), %u played; bob %.3f (weight %.2f), lag %.3f %.3f %.3f (not a number %u times, put back); drawn %u times; Sam's gun %s; cylinder %s (%d chambers, at %.1f deg, to chamber %d%s), shake %.4f; light %.2f %.2f %.2f; dual wield's copies drawn %u; the gun skinned on the helper thread %s: asked %u frames, %u drawings taken, %u skinned here again (another pose), checked %u (%u points): %u differ, its last %.3f ms; charge %.2f, its screen %s",
    us_bViewmodel ? "on" : "off", _bInHand ? "in hand" : "not in hand", G.iClip >= 0 ? G.aClips[G.iClip].strName : "-",
    gametime::Drawn() - G.tmClipStart, _ctPlayed, _vBob.Length(), _fBobWeight, _vUkLag(1), _vUkLag(2), _vUkLag(3),
    _ctBobFixed, _ctDrawn,
    _symShowWeapon.Exists() ? "hidden under it" : "(hud_bShowWeapon not found)", G.bCylinder ? "on" : "none", G.ctChambers,
    G.fCylAngle, G.iCylTarget, G.bCylFree ? ", spinning" : "", _vShake.Length(), _afLight[0], _afLight[1], _afLight[2],
    _ctCopiesDrawn, us_bGunThread && particles::us_bEffectsThread ? "on" : "off", _ctJobFrames, _ctTaken, _ctSkinnedHere,
    _ctChecked, _ctCheckPoints, _ctCheckDiffer, _dJobTime * 1000.0, ChargeNow(),
    _iScreenNow >= 0 && _iScreenNow < (INDEX)G.aTextures.size() ? G.aTextures[_iScreenNow].strFile.c_str() : "-");
};

void TestPoison(void) {
  const FLOAT f = finite::NotANumber();
  _vUkLag = _vUkBob = FLOAT3D(f, f, f);
  _fBobPhase = _fBobWeight = f;
};

}; // namespace
