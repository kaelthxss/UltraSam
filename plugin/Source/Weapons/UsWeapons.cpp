/* UltraSam - ULTRAKILL's guns on Sam's. See UsWeapons.h. */
#include "StdH.h"
#include "GameTime.h"
#include "Aim.h"
#include "HitLog.h"
#include "TimeStop.h"
#include <vector>
#include <ctype.h>
#include <string.h>
#include "UsWeapons.h"
#include "DualWield.h"
#include "UsMove.h"
#include "GunRules.h"
#include "Movement.h"
#include "Player.h"
#include "Physics.h"
#include "SBridge.h"
#include "Feel.h"
#include "Keys.h"
#include "SamGame.h"
#include "Viewmodel.h"
#include "Coins.h"
#include "Shotgun.h"
#include "Rockets.h"
#include "Gasoline.h"
#include "Shop.h"
#include "Nailgun.h"
#include "Rail.h"
#include "Hammer.h"
#include "Flamer.h"
#include "Sharp.h"
#include "Saw.h"
#include "Sweep.h"
#include "Blast.h"
#include "Fist.h"
#include "Style.h"
#include "Beams.h"
#include "Particles.h"
#include "Lights.h"
#include "Cannon.h"
#include "Crit.h"
#include "Knockback.h"
#include "Switches.h"

#include <Extras/XGizmo/Objects/StructPtr.h>
#include <stdio.h>

namespace weapons {

INDEX us_bWeapons = TRUE;
INDEX us_bShotgun = TRUE;
FLOAT us_fDamageScale = 20.0f;   // 10 till 2026-10-23, 15 till 2026-10-26; the owner: Sam's arenas hold three of ULTRAKILL's worth of enemies - then "make it 20 by default"
INDEX us_iKeyAlt = VK_RBUTTON;
INDEX us_iTestAlt = 0;

// --- Player.es (class 401) and PlayerWeapons.es (class 402), the same in TFE and TSE for these (SeriousHL's)
static const ULONG PROP_WEAPONS = (401UL << 8) | 16;   // m_penWeapons
static const ULONG PROP_SOUND0 = (401UL << 8) | 60;    // m_soWeapon0
static const ULONG PW_CURRENT = (402UL << 8) | 4;      // m_iCurrentWeapon
static const ULONG PW_WANTED = (402UL << 8) | 5;       // m_iWantedWeapon
static const ULONG PW_MODEL = (402UL << 8) | 25;       // m_moWeapon
enum { SND_COLT_FIRE = 37 };                            // PlayerWeapons.es sound component
static const INDEX FLARE_ADD = 2;
static const ULONG PLACT_FIRE = 1UL << 0, PLACT_RELOAD = 1UL << 1, PLACT_USE = 1UL << 5, PLACT_COMPUTER = 1UL << 6;
// Sam's weapons (WeaponType): the colts are the same in both games
// (TFE has no flamer: -1)
#if SE1_GAME == SS_TFE
enum { W_COLT = 2, W_DOUBLECOLT = 3, W_SINGLESHOTGUN = 4, W_DOUBLESHOTGUN = 5, W_ROCKETLAUNCHER = 8, W_FLAMER = -1,
  W_IRONCANNON = 16, W_LASER = 14, W_SNIPER = -2, W_KNIFE = 1, W_GRENADELAUNCHER = 9, W_CHAINSAW = -3 };
enum { LASER_GROUP = 8, SNIPER_GROUP = 0 };   // (his selection's numbers for them)
#else
enum { W_COLT = 2, W_DOUBLECOLT = 3, W_SINGLESHOTGUN = 4, W_DOUBLESHOTGUN = 5, W_ROCKETLAUNCHER = 8, W_FLAMER = 11,
  W_IRONCANNON = 14, W_LASER = 12, W_SNIPER = 13, W_KNIFE = 1, W_GRENADELAUNCHER = 9, W_CHAINSAW = 10 };
enum { LASER_GROUP = 7, SNIPER_GROUP = 6 };   // (his selection's numbers for them: the sniper's 6 the flamer's too)
#endif

// --- Sam's weapon functions (CPlayerWeapons, Entities library)
typedef void (CEntity::*FFireMachineBullet)(FLOAT fX, FLOAT fY, FLOAT fRange, FLOAT fDamage, FLOAT fJitter, FLOAT fBulletSize);
typedef void (CEntity::*FVoid)(void);
typedef void (CEntity::*FFloat)(FLOAT f);
typedef void (CEntity::*FFlare)(INDEX iFlare, INDEX iState);
static FFireMachineBullet _pFireMachineBullet = NULL;
static FVoid _pDoRecoil = NULL;
static FVoid _pSetWeaponModel = NULL;   // his SetCurrentWeaponModel: the model of m_iCurrentWeapon on m_moWeapon
static FVoid _pPlayDefaultAnim = NULL;  // his PlayDefaultAnim: its idle
static FFloat _pSpawnRangeSound = NULL;
static FFlare _pSetFlare = NULL;
static BOOL _bReady = FALSE;
static const FLOAT ROCKET_RATE = 1.0f;   // s: the rocket launcher's rateOfFire
static const INDEX ROCKETLAUNCHER_ANIM_FIRE = 3;   // Sam's rocket launcher model's
static FLOAT _tmRocketReady = 0.0f;
static const FLOAT HIT_STOP = 0.05f;   // s: RevolverBeam's HitStop at a hit on a live enemy (a coin's ricochet too)
// u: its beam's own radius - RevolverBeam.Shoot's SphereCast (hitAmount 1) or SphereCastAll (piercing)
static const FLOAT PLAIN_RADIUS = 0.4f, PIERCE_RADIUS = 0.6f;

static const FLOAT RANGE = 1000.0f * 1.9f / 2.9f;   // m: the beam's reach - RevolverBeam.Shoot's 1000 u (ours was 500 m)

// --- ULTRAKILL's guns
// (the Revolver's variants on Sam's two colts: the colt the Piercer, the double colt the Marksman - Sam's 2 key goes
// from one to the other, as ULTRAKILL's slot key goes through its variants)
// (the Sharpshooter - D-033, Sharp.h: the revolver's third, on Q after the Marksman)
// (Pump Charge - D-033: the shotgun's second, on Q from Core Eject)
// (Sawed-On - D-033: its third, on Q after Pump Charge)
// (the railcannon - Rail.h: slot X, on Sam's laser or sniper; the Electric, the Screwdriver, the Malicious)
enum Gun { G_NONE, G_REVOLVER, G_MARKSMAN, G_CANNON, G_SHOTGUN, G_ROCKET, G_FLAMER, G_SHARP, G_PUMP, G_SAW, G_NAILMAG,
  G_NAILHEAT, G_NAILZAP, G_RAILE, G_RAILS, G_RAILM, G_COUNT };
static const char *_astrGun[G_COUNT] = { "-", "revolver", "marksman", "cannon", "shotgun", "rocket", "flamethrower",
  "sharpshooter", "pump", "saw", "attractor", "overheat", "jumpstart", "electric", "screwdriver", "malicious" };
// a shotgun's variant (Sam's shotgun in hand)
static BOOL IsShotgun(INDEX g) { return g == G_SHOTGUN || g == G_PUMP || g == G_SAW; };
// a revolver's variant (Sam's colt in hand)
static BOOL IsColt(INDEX g) { return g == G_REVOLVER || g == G_MARKSMAN || g == G_SHARP; };
// a nailgun's (Sam's tommygun or minigun in hand - Nailgun.h)
static BOOL IsNail(INDEX g) { return g == G_NAILMAG || g == G_NAILHEAT || g == G_NAILZAP; };
// a railcannon's (Sam's laser or sniper in hand - Rail.h)
static BOOL IsRail(INDEX g) { return g == G_RAILE || g == G_RAILS || g == G_RAILM; };
enum { W_TOMMYGUN = 6, W_MINIGUN = 7 };   // (both games)
static BOOL _bAltOld = FALSE;   // the alternate fire's key last action (the Marksman throws on a press)
static gunrules::Trigger _atr[G_COUNT];
static gunrules::Charge _ch;   // the Piercer's alternate fire
static INDEX _iLastSam = -1;
static INDEX _iLastWanted = -1;   // the gun wanted last tick (a switch: its sound)

// ULTRAKILL's slots on our keys (Keys.h): the gun asked for, Sam's selection sent for it every other tick (his own
// takes a new press only) till he wants it; the revolver's variant last held (its slot key brings it back)
INDEX us_iTestSlot = 0;   // tests: 1 the revolver's key, 4 slot 4's (D-033), 9 the variant key ('Q')
INDEX us_iTestSlotWait = 0;   // tests: us_iTestSlot taken this many ticks on
// The alternative revolvers (ULTRAKILL's Alternative Revolver - the shop's choice, D-019): 1 the Piercer, 2 the Marksman,
// 4 the Sharpshooter
INDEX us_iRevolverAlt = 0;
// The shotguns' alternatives (ULTRAKILL's Jackhammer - Hammer.h): 1 Core Eject's (Hammer Grenade), 2 Pump Charge's
// (Hammer Pump), 4 Sawed-On's (Hammer Saw)
INDEX us_iShotgunAlt = 0;
// The nailguns' alternatives (their sawblade launchers - Nailgun.h): 1 the Attractor's, 2 the Overheat's, 4 the JumpStart's
INDEX us_iNailgunAlt = 0;
INDEX us_iRevolverOrder = 213;
INDEX us_iShotgunOrder = 123;
INDEX us_iNailgunOrder = 123;
INDEX us_iRailOrder = 123;
INDEX us_iRocketsOrder = 123;
INDEX us_iGunsOff = 0;
static BOOL _bTestSelect = FALSE;
void TestSelects(void) { _bTestSelect = TRUE; };
static Gun _gAsked = G_NONE;
static INDEX _ctAsked = 0;
static BOOL _bSlotSent = FALSE;
static Gun _gLastRevolver = G_REVOLVER;
static Gun _gLastOurs = G_NONE;   // the last of ours in his hand (one of his own wanted: back to it)
static CTString _strSlot = "none";
static INDEX _iWantedWas = -1;
static const ULONG PW_AVAILABLE_ = (402UL << 8) | 11;   // m_iAvailableWeapons

// The revolvers' readiness (Revolver.cs): their shootReady - the trigger's charge back at 200 a second after a charged or
// sharp beam, 0.5 s (a plain shot's in its own trigger, _atr); their gunReady - their clips' ReadyGun: drawn, PickUp's
// (0.3642 s; the alternatives' 0.3303 s at x0.85, their slow PickUpWithReload 1.1534 s), after a charged or sharp beam
// ChargeShoot's 0.3329 s at x1.2. Both off at every draw - a swap takes the last gun's waits with it (OnDisable, OnEnable:
// shootCharge 100). No wait of the switch's own any more: ours was 0.3 s after any swap (the owner, 2026-10-19: "a short
// delay before firing after a switch") - D-074, 2026-12-01: "all pauses as ULTRAKILL, no exceptions"
static FLOAT _tmFireReady = 0.0f, _tmGunReady = 0.0f;
static const FLOAT REV_DRAW_READY = 0.3642f, ALT_DRAW_READY = 0.3303f / 0.85f, REV_BEAM_READY = 0.3329f / 1.2f;
static Gun _gHeldWas = G_NONE;
// The draw's moment and the keys held through it: a right button (the shotguns' core and saw) or our cannon's left one
// held from before the draw waits 0.25 s, a fresh press doesn't (Shotgun, RocketLauncher: sinceEquipped < 0.25 and
// sinceAltFirePressed > 0.025 - the audit's B5)
static FLOAT _tmDrawn = -1000.0f;
static BOOL _bAltThroughDraw = FALSE, _bFireThroughDraw = FALSE;
static BOOL HeldThroughDraw(BOOL &bThrough, BOOL bHeld, FLOAT fNow) {
  if (!bHeld) bThrough = FALSE;
  return bThrough && gametime::Since(fNow, _tmDrawn) + 0.001f < 0.25f;
};
static FLOAT _tmSwitchAsked = -1.0f;   // a slot key's ask (the switch's time logged)
static BOOL _bRedraw = FALSE;          // a variant key on the gun in hand: drawn again (Redraw)
static ULONG _ctRedraws = 0;

// Sam's own weapon change plays his put-down and bring-up animations through (PlayerWeapons.es PutDown, BringUp wait their
// length) before the new gun is in his hand - his gun is hidden under ours, so they're sped up (the owner: "switch faster,
// for mere mortals"; ULTRAKILL's switch is near at once): each of his weapon models' animations named *activate* (his
// Activate, Deactivate) at us_fSwitchAnim of their frame time, once a model. The engine's COneAnim (Anim.cpp: its name,
// its frame time, its frames) read only where its own GetAnimInfo agrees with it.
FLOAT us_fSwitchAnim = 0.35f;
// (his put-down - Deactivate - at this: near at once - the owner, 2026-10-20: "the bring-up as it is, the switch away
// instant")
FLOAT us_fSwitchAwayAnim = 0.01f;
struct OneAnim { NAME oa_Name; TIME oa_SecsPerFrame; INDEX oa_NumberOfFrames; INDEX *oa_FrameIndices; };
struct SwitchPatch { CAnimData *pad; INDEX iAnim; TIME tmOrig; };
static std::vector<SwitchPatch> _asp;
static FLOAT _fSwitchApplied = 1.0f, _fSwitchAwayApplied = 1.0f;
static ULONG _ctSwitchAnims = 0;

static void SwitchAnimsBack(void) {
  for (size_t i = 0; i < _asp.size(); i++) {
    if (_asp[i].iAnim >= 0) ((OneAnim *)_asp[i].pad->ad_Anims)[_asp[i].iAnim].oa_SecsPerFrame = _asp[i].tmOrig;
  }
  _asp.clear();
  _ctSwitchAnims = 0;
};

static void SpeedUpSwitch(CModelObject *pmo) {
  if (pmo == NULL || pmo->GetData() == NULL) return;
  const FLOAT k = Clamp(us_fSwitchAnim, 0.05f, 1.0f);
  const FLOAT kAway = Clamp(us_fSwitchAwayAnim, 0.01f, 1.0f);
  if (k != _fSwitchApplied || kAway != _fSwitchAwayApplied) {
    SwitchAnimsBack();
    _fSwitchApplied = k;
    _fSwitchAwayApplied = kAway;
  }
  CAnimData *pad = pmo->GetData();
  for (size_t i = 0; i < _asp.size(); i++) if (_asp[i].pad == pad) return;
  SwitchPatch none = { pad, -1, 0.0f };
  _asp.push_back(none);
  if (k >= 1.0f && kAway >= 1.0f) return;
  OneAnim *aoa = (OneAnim *)pad->ad_Anims;
  for (INDEX i = 0; i < pad->ad_NumberOfAnims; i++) {
    CAnimInfo ai;
    pad->GetAnimInfo(i, ai);
    if (strncmp(ai.ai_AnimName, aoa[i].oa_Name, NAME_SIZE) != 0) return;   // (not the layout known: left alone)
    char strLow[NAME_SIZE + 1];
    for (INDEX c = 0; c <= NAME_SIZE; c++) {
      strLow[c] = c < NAME_SIZE ? (char)tolower((UBYTE)ai.ai_AnimName[c]) : 0;
      if (strLow[c] == 0) break;
    }
    if (strstr(strLow, "activ") == NULL) continue;
    SwitchPatch sp = { pad, i, aoa[i].oa_SecsPerFrame };
    _asp.push_back(sp);
    aoa[i].oa_SecsPerFrame *= strstr(strLow, "deactiv") != NULL ? kAway : k;
    _ctSwitchAnims++;
  }
};

static void FireNotBefore(FLOAT tm) {
  _tmFireReady = Max(_tmFireReady, tm);
};

// what the last shot did
static ULONG _ctShots = 0, _ctHeads = 0, _ctPierces = 0, _ctCancelled = 0;
static CTString _strLast = "none";

// ULTRAKILL's beam's hit (RevolverBeam.hitParticle) where it met something: on an enemy facing the beam's way, on the
// world out of the polygon it hit (its normal)
static void HitEffect(const char *strFx, const CCastRay &cr, const FLOAT3D &vDir, BOOL bEnemy) {
  if (cr.cr_penHit == NULL) return;
  FLOAT3D vFwd = vDir;
  if (!bEnemy && cr.cr_pbpoBrushPolygon != NULL) {
    vFwd = FLOAT3D(cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute);
    vFwd.SafeNormalize();
    if ((vFwd % vDir) > 0.0f) vFwd = -vFwd;
  } else if (!bEnemy) {
    vFwd = -vDir;
  }
  particles::Spawn(strFx, cr.cr_vHit, vFwd, FLOAT3D(0, 1, 0));
};

// the Revolver's variant while Sam holds a colt (either): ours - a variant swap is ULTRAKILL's, at once, not Sam's weapon
// change (the owner: "I can't get the blue revolver out in time to shoot the coin"); Sam's own 2 key still sets it
static Gun _gColt = G_REVOLVER;
static BOOL Alt(Gun g) {
  return (g == G_REVOLVER && (us_iRevolverAlt & 1)) || (g == G_MARKSMAN && (us_iRevolverAlt & 2)) ||
    (g == G_SHARP && (us_iRevolverAlt & 4));
};
// (a nailgun's its sawblade launcher)
static BOOL NailAlt(Gun g) {
  return (g == G_NAILMAG && (us_iNailgunAlt & 1)) || (g == G_NAILHEAT && (us_iNailgunAlt & 2)) ||
    (g == G_NAILZAP && (us_iNailgunAlt & 4));
};
// (a shotgun's variant its Jackhammer)
static BOOL ShotAlt(Gun g) {
  return (g == G_SHOTGUN && (us_iShotgunAlt & 1)) || (g == G_PUMP && (us_iShotgunAlt & 2)) ||
    (g == G_SAW && (us_iShotgunAlt & 4));
};
static const gunrules::Fire &RevolverRules(Gun g) { return Alt(g) ? gunrules::REVOLVER_ALT : gunrules::REVOLVER; };
static const gunrules::ChargedFire &PiercerRules(void) { return Alt(G_REVOLVER) ? gunrules::PIERCER_ALT : gunrules::PIERCER; };
static Gun _gShotgun = G_SHOTGUN;   // ...and the shotgun's while Sam holds either of his shotguns (Q: the other, at once)
static Gun _gNail = G_NAILMAG;      // ...and the nailgun's while he holds his tommygun or minigun
static Gun _gRail = G_RAILE;        // ...and the railcannon's while he holds his laser or sniper

static Gun GunFor(INDEX iSam) {
  switch (iSam) {
    case W_COLT: case W_DOUBLECOLT: return _gColt;
    // (Sam's SBC Cannon by ULTRAKILL's cannonball's rules - D-031)
    case W_IRONCANNON: return cannon::us_bCannon ? G_CANNON : G_NONE;
    // (Sam's shotguns, either: ULTRAKILL's, its Core Eject - MECHANICS 3.2; the double one his "give all" gives)
    case W_SINGLESHOTGUN: case W_DOUBLESHOTGUN: return us_bShotgun ? _gShotgun : G_NONE;
    // (D-033: Sam's rocket launcher and flamer, ULTRAKILL's rocket launcher's two other variants - to come; his own till
    // then, on our slot 4)
    case W_ROCKETLAUNCHER: return rockets::us_bRockets ? G_ROCKET : G_NONE;
    // (slot 2 - the owner's: Sam's tommygun and minigun, either, ULTRAKILL's nailgun)
    case W_TOMMYGUN: case W_MINIGUN: return nailgun::us_bNailgun ? _gNail : G_NONE;
  }
  if (iSam == W_FLAMER && W_FLAMER > 0) return G_FLAMER;
  // (slot X - the owner's: Sam's laser or sniper, either, ULTRAKILL's railcannon)
  if ((iSam == W_LASER || (iSam == W_SNIPER && W_SNIPER > 0)) && rail::us_bRail) return _gRail;
  return G_NONE;
};

static void Eyes(CEntity *pen, FLOAT3D &vEyes, FLOAT3D &vDir) {
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  vEyes = plView.pl_PositionVector;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
};

static const char *ClassName(CEntity *pen) {
  return pen != NULL ? pen->GetClass()->ec_pdecDLLClass->dec_strName : "nothing";
};

// a monster (alive, not a brush): what a crit point is looked for on
static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && (pen->GetFlags() & ENF_ALIVE) && UsBody(pen)
    && UsEnemy(pen);
};
// ...one dead (its corpse still there)
static BOOL IsCorpse(CEntity *pen) {
  return pen != NULL && !(pen->GetFlags() & ENF_ALIVE) && pen->GetRenderType() == CEntity::RT_MODEL
    && UsEnemy(pen);
};

// A beam's thickness (D-074, the owner 2026-12-01: "as ULTRAKILL, no exceptions" - RevolverBeam.Shoot casts a sphere:
// 0.4 u for single beams - the plain shots, the Malicious, the Grenade Beam -, 0.6 u for the revolvers' piercing ones -
// the alternative's plain beam, the charged ones, the Sharpshooter's -, 1.2 u the railgun's). Walls, and Sam's solid
// things that aren't enemies (ULTRAKILL's environment layers), stay the thin line's - the caller's ray, its cap; enemies
// and their corpses (its Limb and BigCorpse layers) by the sphere up to it: the engine's model test with its radius
// (cr_fTestR - its brushes never read it), a non-enemy met through the radius alone passed by. The nearest within fR of
// the line before fCap - its point on the line, its distance; NULL: none (the thin line's own hit stands).
static const FLOAT BEAM_U = 1.9f / 2.9f;
CEntity *BeamThick(CWorld *pwo, CEntity *penFrom, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fCap, FLOAT fR,
  FLOAT3D &vHit, FLOAT &fDist) {
  if (pwo == NULL || fR <= 0.0f || fCap <= 0.001f) return NULL;
  // (from none - a ricochet's, a coin's copy away from him: the sector holding its start, Sweep.h)
  CEntity *penO = penFrom != NULL ? penFrom : sweep::CastFrom(vFrom);
  CEntity *penIgnore = NULL;
  for (INDEX k = 0; k < 3; k++) {
    CCastRay crT(penO, vFrom, vFrom + vDir * fCap);
    crT.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
    crT.cr_bHitTranslucentPortals = FALSE;
    crT.cr_fTestR = fR;
    crT.cr_penIgnore = penIgnore;
    sweep::Cast(pwo, crT);
    if (crT.cr_penHit == NULL || sweep::IsWorld(crT.cr_penHit) || crT.cr_fHitDistance >= fCap - 0.001f) return NULL;
    if (IsMonster(crT.cr_penHit) || IsCorpse(crT.cr_penHit)) {
      // (its point: the sphere's centre as it touches him is a radius short of him - the touch itself a radius on, the
      // way it goes; ULTRAKILL's on the collider. Its distance the centre's, for what's nearer)
      vHit = vFrom + vDir * (crT.cr_fHitDistance + fR);
      fDist = crT.cr_fHitDistance;
      return crT.cr_penHit;
    }
    // (a thing of Sam's that isn't an enemy, met through the radius alone - the thin line passed it)
    penIgnore = crT.cr_penHit;
  }
  return NULL;
};

// Its hit on an enemy met by its thickness: the beam's particle at the point on its line
static void HitEffectAt(const char *strFx, const FLOAT3D &vAt, const FLOAT3D &vDir) {
  particles::Spawn(strFx, vAt, vDir, FLOAT3D(0, 1, 0));
};

// Sam's fire animation of the gun in hand, by name (the first of the names the model has)
static void Anim(CEntity *pw, const char *strNames) {
  CModelObject *pmo = (CModelObject *)player::Prop(pw, PW_MODEL);
  if (pmo == NULL || pmo->GetData() == NULL) return;
  char strList[128];
  strncpy(strList, strNames, sizeof(strList) - 1);
  strList[sizeof(strList) - 1] = 0;
  for (char *strName = strtok(strList, ","); strName != NULL; strName = strtok(NULL, ",")) {
    for (INDEX i = 0; i < pmo->GetAnimsCt(); i++) {
      CAnimInfo ai;
      pmo->GetAnimInfo(i, ai);
      if (stricmp(ai.ai_AnimName, strName) == 0) {
        pmo->PlayAnim(i, 0);
        return;
      }
    }
  }
};

// (an alternative revolver's piercing beam - strongAlt - into a coin in its window of two hits: its InstaClick, as
// RevolverBeam's coin hit - the charged one's and the Sharpshooter's too, ours the plain one's alone; below)
static void InstaClick(INDEX iVariant);
static INDEX AltVariant(Gun g);
// the alternative revolvers' gun ready again (their Revolver2 clips' ReadyGun): drawn again before their cocking - its
// PickUpWithReload's 1.1534 s; after an InstaClick - its ShootTwirl's 0.4667 s; and a shot's own shootCharge (200 a
// second to 100) - 0.5 s
static const FLOAT ALT_SLOW_READY = 1.1534f, ALT_TWIRL_READY = 0.4667f, ALT_SHOOT_CHARGE = 0.5f;
void CoinInsta(INDEX iCoin) {
  const Gun g = GunFor(_iLastSam);
  if (!Alt(g) || AltVariant(g) < 0 || coins::HitsNow(iCoin) <= 1) return;
  InstaClick(AltVariant(g));
  // (ready again by its ShootTwirl's ReadyGun, 0.4667 s on - its Shoot's 1.19 cut short; not before its shootCharge's
  // 0.5 s from the shot, 200 a second to 100)
  const FLOAT fShot = _atr[g].fNext - gametime::Span(_atr[g].fNext, gunrules::REVOLVER_ALT.fCooldown);
  _atr[g].fNext = Min(_atr[g].fNext, Max(gametime::After(fShot, ALT_SHOOT_CHARGE), gametime::After(_pTimer->CurrentTick(), ALT_TWIRL_READY)));
};

// The alternative revolvers' cocking (their RevolverAnimationReceiver.Click - their Shoot clips' event 0.89 s in,
// PickUpWithReload's 0.8985, ShootTwirl's 0.1235): its RevolverClick, the cylinder a chamber on, the pick-up charge
// gone. A shot leaves it 2 s (revaltpickupcharges, down 1 a second): drawn again before its cocking - PickUpWithReload.
static FLOAT _afAltPickup[3] = { 0, 0, 0 };
static FLOAT _tmAltClick = -1.0f;
static INDEX _iAltClick = -1;
static ULONG _ctAltClicks = 0, _ctInstaClicks = 0, _ctSlowPickups = 0;
static INDEX AltVariant(Gun g) { return g == G_REVOLVER ? 0 : g == G_MARKSMAN ? 1 : g == G_SHARP ? 2 : -1; };

void AltShot(INDEX iVariant) {
  if (iVariant < 0 || iVariant > 2) return;
  _afAltPickup[iVariant] = 2.0f;
  _tmAltClick = gametime::After(_pTimer->CurrentTick(), 0.89f);
  _iAltClick = iVariant;
};

// (its InstaClick: an alternative revolver's beam on a coin in its window of two hits - cocked at once, every pick-up
// charge gone, its ShootTwirl played)
static void InstaClick(INDEX iVariant) {
  for (INDEX i = 0; i < 3; i++) _afAltPickup[i] = 0.0f;
  viewmodel::Play("ShootTwirl");
  _tmAltClick = gametime::After(_pTimer->CurrentTick(), 0.1235f);
  _iAltClick = iVariant;
  _ctInstaClicks++;
};

// (its cocking due - put away before it, ShowGun has it none: drawn again, its slow pick-up cocks it)
static void AltCocking(void) {
  const FLOAT dt = _pTimer->TickQuantum;
  static FLOAT tmLast = -1.0f;
  const FLOAT tmNow = _pTimer->CurrentTick();
  if (tmNow != tmLast) {
    for (INDEX i = 0; i < 3; i++) _afAltPickup[i] = Max(_afAltPickup[i] - dt, 0.0f);
    tmLast = tmNow;
  }
  if (_tmAltClick < 0.0f || tmNow < _tmAltClick) return;
  _tmAltClick = -1.0f;
  _afAltPickup[_iAltClick] = 0.0f;
  feel::PlayAt(feel::SND_REVOLVERCLICK, 1.0f, 1.0f + ((rand() % 1001) / 500.0f - 1.0f) * (0.05f / 1.5f));
  viewmodel::CylinderClick();
  _ctAltClicks++;
};

// ULTRAKILL's revolver shot (Sam's colt's if its file isn't there) - the Marksman's its own, the alternatives' theirs;
// Sam's colt's look for now [check: the beam]
static void Dress(CEntity *pen, CEntity *pw, INDEX iSam) {
  CSoundObject *pso = (CSoundObject *)player::Prop(pen, PROP_SOUND0);
  const Gun g = GunFor(iSam);
  const feel::Sound sShot = Alt(g) ? feel::SND_ALTREVSHOT : g == G_MARKSMAN ? feel::SND_MARKSMANSHOT : feel::SND_REVOLVERSHOT;
  if (Alt(g)) AltShot(AltVariant(g));
  if (feel::Has(sShot)) {
    // (ULTRAKILL's: 0.55 on the gun's source, pitch 0.9..1.1; the view widened by a 40th)
    feel::PlayAt(sShot, 1.0f, 0.9f + (rand() % 1000) * 0.0002f);
  } else if (pso != NULL) {
    pso->Set3DParameters(25.0f, 1.0f, 1.0f, 1.0f);
    pw->PlaySound(*pso, (402L << 8) | SND_COLT_FIRE, SOF_3D | SOF_VOLUMETRIC);
  }
  Anim(pw, iSam == W_DOUBLECOLT ? "FireRight,Fire1,Fire" : "Fire1,Fire");
  if (_pSetFlare != NULL) (pw->*_pSetFlare)(0, FLARE_ADD);
  if (_pDoRecoil != NULL) (pw->*_pDoRecoil)();
  if (_pSpawnRangeSound != NULL) (pw->*_pSpawnRangeSound)(50.0f);
};

// (a shot's dress: the gun's own - its sound, Sam's look of it, its clip, the view widened; a Dual Wield copy's - its
// sound alone: the copy's clip is the gun's, a delay behind - Viewmodel)
static void Fired(CEntity *pen, CEntity *pw, INDEX iSam) {
  if (dualwield::CopyNow() >= 0) {
    const Gun g = GunFor(iSam);
    const feel::Sound sShot = Alt(g) ? feel::SND_ALTREVSHOT : g == G_MARKSMAN ? feel::SND_MARKSMANSHOT : feel::SND_REVOLVERSHOT;
    if (feel::Has(sShot)) feel::PlayAt(sShot, 1.0f, 0.9f + (rand() % 1000) * 0.0002f);
    return;
  }
  Dress(pen, pw, iSam);
  viewmodel::PlayShot();
  feel::KickFov(1.0f / 40.0f);
};

// One hitscan: our ray says what it hits and whether through the crit point; Sam's bullet carries the damage.
// fired while the gun's being drawn (its PickUp): ULTRAKILL's quickdraw
static BOOL Quickdraw(void) { return viewmodel::GunClip() == "PickUp"; };
static BOOL _bQuickBeam = FALSE;   // the charged beam being dealt is a quickdraw (its first live enemy scores it)
static BOOL _bPierceAlt = FALSE;   // ...and the alternative Piercer's
static BOOL _bPiercePlain = FALSE; // ...the alternative's plain beam's, going on from a coin (a coin it meets: ShootAlt)
void SetPierceAlt(BOOL bAlt, BOOL bPlain) {
  _bPierceAlt = bAlt;
  _bPiercePlain = bAlt && bPlain;
};
static ULONG _ctAltPierced = 0;    // the alternative's plain beams on through to a second enemy
static ULONG _ctAltTwice = 0;      // ...its second hit on the one it met (alive after the first)

static void Shoot(CEntity *pen, CEntity *pw, INDEX iSam, const gunrules::Fire &fi) {
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  const BOOL bQuick = Quickdraw();
  CCastRay cr(pen, vEyes, vEyes + vDir * RANGE);
  cr.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
  cr.cr_bHitTranslucentPortals = FALSE;
  sweep::Cast(pen->GetWorld(), cr);
  CEntity *penHit = cr.cr_penHit;
  FLOAT fHit = penHit != NULL ? cr.cr_fHitDistance : RANGE;
  // its thickness: an enemy within its sphere of the line before what the thin line met - 0.4 u, the alternative's
  // piercing beam 0.6 (Thick)
  const FLOAT fBeamR = (Alt(GunFor(iSam)) ? PIERCE_RADIUS : PLAIN_RADIUS) * BEAM_U;
  FLOAT3D vThick = cr.cr_vHit;
  FLOAT fThick = fHit;
  CEntity *penThick = BeamThick(pen->GetWorld(), pen, vEyes, vDir, fHit, fBeamR, vThick, fThick);
  if (penThick != NULL) {
    penHit = penThick;
    fHit = fThick;
  }
  // a coin on the way (its sphere of 1 u): the beam stops there and goes on from it 0.1 s later (Coins.h)
  FLOAT fCoin;
  const INDEX iCoin = coins::HitTest(vEyes, vDir, fHit, fCoin, Alt(GunFor(iSam)) ? PIERCE_RADIUS : PLAIN_RADIUS);
  if (iCoin >= 0) {
    const FLOAT3D vAt = vEyes + vDir * fCoin;
    const BOOL bInsta = Alt(GunFor(iSam)) && coins::HitsNow(iCoin) > 1;
    // (the alternative's beam pierces - its hitAmount 2: the coin sends a copy of it on, as the charged one's; a plain
    // beam's coin hits with its own power)
    if (Alt(GunFor(iSam))) coins::ShootAlt(iCoin, vAt, bQuick);
    else coins::Shoot(iCoin, vAt, bQuick);
    if (bInsta) InstaClick(AltVariant(GunFor(iSam)));
    beams::Fire(pen, vAt, FALSE);
    Fired(pen, pw, iSam);
    _ctShots++;
    _strLast.PrintF("%s into a coin at %.2f m", _astrGun[GunFor(iSam)], fCoin);
    US_LOG(SB_TAG " shot: %s\n", _strLast.str_String);
    return;
  }

  // its head colliders: a head on the way before what the ray met (a head sticks out of Sam's boxes); else the enemy hit,
  // through its head or not (anywhere in its box)
  // its cannonball on the way: blown up (ULTRAKILL's RevolverBeam - the ball's Explode), the beam stops there
  {
    FLOAT fBall;
    const INDEX iBall = cannon::BeamHit(vEyes, vDir, fHit, fBall, Alt(GunFor(iSam)) ? PIERCE_RADIUS : PLAIN_RADIUS);
    if (iBall >= 0) {
      cannon::Explode(pen, iBall);
      beams::Fire(pen, vEyes + vDir * fBall, FALSE);
      Fired(pen, pw, iSam);
      _ctShots++;
      _strLast.PrintF("%s into a cannonball at %.2f m: blown up", _astrGun[GunFor(iSam)], fBall);
      US_LOG(SB_TAG " shot: %s\n", _strLast.str_String);
      return;
    }
  }
  // a rocket on the way: blown up, half again as big (RevolverBeam on a Grenade: ParryFlash, Explode big)
  {
    FLOAT fRocket;
    const INDEX iRocket = rockets::BeamHit(vEyes, vDir, fHit, fRocket, Alt(GunFor(iSam)) ? PIERCE_RADIUS : PLAIN_RADIUS);
    if (iRocket >= 0) {
      rockets::ShotByBeam(iRocket);
      beams::Fire(pen, vEyes + vDir * fRocket, FALSE);
      Fired(pen, pw, iSam);
      _ctShots++;
      _strLast.PrintF("%s into a rocket at %.2f m: blown up", _astrGun[GunFor(iSam)], fRocket);
      US_LOG(SB_TAG " shot: %s\n", _strLast.str_String);
      return;
    }
  }
  // the shotgun's core on the way: its super explosion (its Grenade's - RevolverBeam: ParryFlash, Explode super)
  {
    FLOAT fCore;
    const INDEX iCore = shotgun::CoreBeamHit(vEyes, vDir, fHit, fCore, Alt(GunFor(iSam)) ? PIERCE_RADIUS : PLAIN_RADIUS);
    if (iCore >= 0) {
      shotgun::ExplodeCore(iCore, TRUE);
      beams::Fire(pen, vEyes + vDir * fCore, FALSE);
      Fired(pen, pw, iSam);
      _ctShots++;
      _strLast.PrintF("%s into a core at %.2f m: its super explosion", _astrGun[GunFor(iSam)], fCore);
      US_LOG(SB_TAG " shot: %s\n", _strLast.str_String);
      return;
    }
  }
  BOOL bHead = FALSE;
  FLOAT3D vHitAt = penThick != NULL ? vThick : cr.cr_vHit;
  FLOAT fHead;
  FLOAT3D vHead;
  CEntity *penHead = crit::HeadAlong(pen->GetWorld(), vEyes, vDir, fHit, NULL, 0, fHead, vHead, fBeamR);
  if (penHead != NULL) {
    penHit = penHead;
    fHit = fHead;
    vHitAt = vHead;
    bHead = TRUE;
  }
  const BOOL bEnemy = IsMonster(penHit);
  if (bEnemy && !bHead) {
    FLOATaabbox3D box;
    penHit->GetBoundingBox(box);
    FLOAT3D vCrit;
    FLOAT fRadius;
    crit::Point(penHit, vCrit, fRadius);
    bHead = gunrules::Through(vEyes, vDir, fHit + box.Size().Length(), vCrit, fRadius + fBeamR);
  }
  const FLOAT fDamage = fi.fDamage * (bHead ? fi.fHeadMul : 1.0f) * us_fDamageScale;
  const BOOL bLive = UsAlive(penHit);
  const FLOAT fBefore = bLive ? ((CLiveEntity *)penHit)->en_fHealth : 0.0f;
  const ULONG ulHit = penHit != NULL ? penHit->en_ulID : 0;

  // (ULTRAKILL's hits where we have them: the damage dealt by us, no bullet of Sam's - its sparks, holes and blood
  // spills are his; else Sam's bullet)
  if (particles::Have("LaserHitParticle")) {
    if (penHit != NULL) {
      // (its knockback: its beam's bulletForce - the Revolver Beam's 5000, the alternative's 10000)
      hitlog::From from(&fi == &gunrules::REVOLVER_ALT ? "alt beam" : "beam");
      knockback::Next kb(&fi == &gunrules::REVOLVER_ALT ? 10000.0f : 5000.0f);
      pen->InflictDirectDamage(penHit, pen, DMT_BULLET, fDamage, vHitAt, vDir);
    }
    if (penHead != NULL || (penThick != NULL && penThick == penHit)) HitEffectAt("LaserHitParticle", vHitAt, vDir);
    else HitEffect("LaserHitParticle", cr, vDir, bEnemy);
  } else {
    (pw->*_pFireMachineBullet)(0.0f, 0.0f, RANGE, fDamage, 0.0f, 0.0f);
  }
  // (the alternative's beam - its hitAmount 2, maxHitsPerTarget 2: him again while he lives, its PiercingShotCheck 0.05 s
  // on; dead of the first, through to the next one - the beam drawn on to it. Ours went through to a second always)
  CEntity *penAgain = ulHit != 0 ? physics::FindEntity(ulHit) : NULL;
  // (him again while he lives - by his health: Sam's ENF_ALIVE comes off later, UsAlive. Ours read the flag: the dead
  // one hit again, none through - 2026-12-01)
  if (&fi == &gunrules::REVOLVER_ALT && bEnemy && bLive && UsAlive(penAgain)) {
    // (its second a tick on - after the first one's stop, FlushHits)
    hitlog::From from("alt beam");
    QueueHits(NewBeam(_pTimer->TickQuantum), penAgain, 1, fDamage / us_fDamageScale, vHitAt, vDir, bHead, FALSE, InHand(),
      10000.0f);
    _ctAltTwice++;
  } else if (&fi == &gunrules::REVOLVER_ALT && bEnemy && penHit != NULL) {
    const FLOAT3D vOn = vHitAt + vDir * 0.01f;
    CCastRay cr2(penHit, vOn, vEyes + vDir * RANGE);
    cr2.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
    cr2.cr_bHitTranslucentPortals = FALSE;
    sweep::Cast(pen->GetWorld(), cr2);
    // (on through - its sphere as thick, 0.6 u)
    CEntity *pen2 = cr2.cr_penHit;
    FLOAT3D v2 = cr2.cr_vHit;
    FLOAT3D vT2;
    FLOAT fT2;
    CEntity *penT2 = BeamThick(pen->GetWorld(), penHit, vOn, vDir,
      cr2.cr_penHit != NULL ? cr2.cr_fHitDistance : RANGE - ((vOn - vEyes) % vDir), fBeamR, vT2, fT2);
    if (penT2 != NULL && penT2 != penHit) {
      pen2 = penT2;
      v2 = vT2;
    }
    if (pen2 != NULL && IsMonster(pen2) && pen2 != penHit) {
      hitlog::From from("alt beam through");
      knockback::Next kb(10000.0f);
      pen->InflictDirectDamage(pen2, pen, DMT_BULLET, fi.fDamage * us_fDamageScale, v2, vDir);
      if (pen2 == penT2) HitEffectAt("LaserHitParticle", v2, vDir);
      else HitEffect("LaserHitParticle", cr2, vDir, TRUE);
      fHit = (v2 - vEyes) % vDir;
      _ctAltPierced++;
    }
  }
  beams::Fire(pen, vEyes + vDir * fHit, FALSE);
  Fired(pen, pw, iSam);
  // ULTRAKILL's beam sounds its hit on an enemy (RevolverBeam.enemyHitSound)
  if (bEnemy) feel::Play(feel::SND_REVOLVERHIT);
  // (the camera shaken: the alternative's shot 0.25 - its strongAlt, RevolverBeam.Shoot; its beam on an enemy 0.5, the
  // alternative's 1 - its hitAmount 2, over 1: ExecuteHits)
  if (&fi == &gunrules::REVOLVER_ALT) feel::ShakeUk(0.25f);
  if (bEnemy) feel::ShakeUk(&fi == &gunrules::REVOLVER_ALT ? 1.0f : 0.5f);
  if (bEnemy && bLive) style::OnRevolverHit(bHead, bQuick, InHand());
  // (on the world - a miss: the headshot combo over, its ExecuteHits there; ours kept it through misses)
  else if (penHit != NULL && !bEnemy) style::OnRevolverHit(FALSE, FALSE, InHand());
  // (its HitStop 0.05 on a live one: the alternative's alone - a piercing beam's, PiercingShotCheck; a plain one -
  // hitAmount 1, Revolver Beam - has none in its HitSomething or ExecuteHits: ours stopped the game on every hit)
  if (bEnemy && bLive && &fi == &gunrules::REVOLVER_ALT) timestop::HitStop(HIT_STOP);

  _ctShots++;
  if (bHead) _ctHeads++;
  // (it may have died of it: its health read only while it's still there)
  CEntity *penAfter = ulHit != 0 ? physics::FindEntity(ulHit) : NULL;
  const FLOAT fAfter = (penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE)) ? ((CLiveEntity *)penAfter)->en_fHealth : 0.0f;
  _strLast.PrintF("%s %s (%u) at %.2f m, %s, damage %.2f, health %.2f -> %.2f", _astrGun[G_REVOLVER], ClassName(penHit),
    ulHit, fHit, bHead ? "HEAD" : "body", fDamage, fBefore, fAfter);
  US_LOG(SB_TAG " shot: %s\n", _strLast.str_String);
};

// A piercing beam's hits, one a tick (ULTRAKILL's PiercingShotCheck: a hit, its 0.05 s HitStop, 0.05 s of the game's
// time, the next one - on to the next enemy the same way; Sam's tick is 0.05 s). Ours dealt them all at once, the game
// stopped once as long as all their stops: the damage came at once, the pause half ULTRAKILL's. Each beam its targets in
// turn; beams side by side.
struct Series { ULONG ulTarget; INDEX ctHits, ctDone; FLOAT fDamage, fUk; FLOAT3D vHit, vDir; BOOL bHead, bQuick; INDEX iGun;
  FLOAT fBefore; CTString strClass; BOOL bComboOver; FLOAT fForce; const char *strFrom; };
struct PiercingBeam { INDEX iBeam; FLOAT tmDue; std::vector<Series> ase; };
static std::vector<PiercingBeam> _abm;
static INDEX _iBeamNext = 1;
static FLOAT _tmBeamsLast = -1.0f;
static ULONG _ctBeamHits = 0;

INDEX NewBeam(FLOAT fDelay) {
  PiercingBeam bm;
  bm.iBeam = _iBeamNext++;
  bm.tmDue = gametime::After(_pTimer->CurrentTick(), fDelay);
  _abm.push_back(bm);
  return bm.iBeam;
};

void QueueHits(INDEX iBeam, CEntity *penT, INDEX ctHits, FLOAT fUk, const FLOAT3D &vHit, const FLOAT3D &vDir, BOOL bHead,
  BOOL bQuick, INDEX iGun, FLOAT fForce) {
  if (penT == NULL || ctHits <= 0) return;
  for (size_t b = 0; b < _abm.size(); b++) {
    if (_abm[b].iBeam != iBeam) continue;
    Series s;
    s.ulTarget = penT->en_ulID;
    s.ctHits = ctHits;
    s.ctDone = 0;
    s.fUk = fUk;
    s.fForce = fForce;
    s.strFrom = hitlog::Current("beam");   // (the hit journal's: its source, named as it's queued)
    s.fDamage = fUk * us_fDamageScale;
    s.vHit = vHit;
    s.vDir = vDir;
    s.bHead = bHead;
    s.bQuick = bQuick;
    s.iGun = iGun;
    s.fBefore = (penT->GetFlags() & ENF_ALIVE) ? ((CLiveEntity *)penT)->en_fHealth : 0.0f;
    s.strClass = ClassName(penT);
    s.bComboOver = FALSE;
    _abm[b].ase.push_back(s);
    return;
  }
};

void QueueComboOver(INDEX iBeam, INDEX iGun) {
  for (size_t b = 0; b < _abm.size(); b++) {
    if (_abm[b].iBeam != iBeam) continue;
    Series s;
    s.ulTarget = 0;
    s.ctHits = s.ctDone = 0;
    s.fDamage = s.fUk = s.fBefore = 0.0f;
    s.vHit = s.vDir = FLOAT3D(0, 0, 0);
    s.bHead = s.bQuick = FALSE;
    s.iGun = iGun;
    s.fForce = 0.0f;
    s.strFrom = "-";
    s.bComboOver = TRUE;
    _abm[b].ase.push_back(s);
    return;
  }
};

// (its hits over - he's dead, or gone: what they did)
static void SeriesDone(const Series &s) {
  CEntity *penAfter = physics::FindEntity(s.ulTarget);
  const FLOAT fAfter = (penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE)) ? ((CLiveEntity *)penAfter)->en_fHealth : 0.0f;
  US_LOG(SB_TAG " beam hit: %s (%u) %s x%d of %.2f, health %.2f -> %.2f\n", s.strClass.str_String, s.ulTarget,
    s.bHead ? "HEAD" : "body", s.ctDone, s.fDamage, s.fBefore, fAfter);
};

void FlushHits(CEntity *pen) {
  const FLOAT tmNow = _pTimer->CurrentTick();
  // (the time gone back - a save loaded: the hits from before it gone)
  if (_tmBeamsLast > tmNow + 0.001f) _abm.clear();
  _tmBeamsLast = tmNow;
  if (pen == NULL) return;
  for (size_t b = 0; b < _abm.size();) {
    PiercingBeam &bm = _abm[b];
    if (tmNow + 0.001f >= bm.tmDue) {
      // its next hit: on the first target still standing (one gone - on to the next at once, as there)
      while (!bm.ase.empty()) {
        Series &s = bm.ase.front();
        if (s.bComboOver) {
          // (its end on the world, its hits before it dealt: the headshot combo over - RevolverBeam.ExecuteHits there)
          style::OnRevolverHit(FALSE, FALSE, s.iGun);
          bm.ase.erase(bm.ase.begin());
          continue;
        }
        CEntity *penT = physics::FindEntity(s.ulTarget);
        if (penT == NULL || !(penT->GetFlags() & ENF_ALIVE)) {
          SeriesDone(s);
          bm.ase.erase(bm.ase.begin());
          continue;
        }
        hitlog::From from(s.strFrom);
        knockback::Next kb(s.fForce);
        pen->InflictDirectDamage(penT, pen, DMT_BULLET, s.fDamage, s.vHit, s.vDir);
        if (s.ctDone > 0) particles::Spawn("SuperLaserHitParticle", s.vHit, s.vDir, FLOAT3D(0, 1, 0));
        s.ctDone++;
        _ctBeamHits++;
        feel::Play(feel::SND_REVOLVERHIT);
        style::OnRevolverHit(s.bHead, s.bQuick && s.ctDone == 1, s.iGun);
        timestop::HitStop(HIT_STOP);
        // (each hit the camera shaken 1: these beams' hitAmount over 1 - the alternative's second, a charged one's, the
        // Sharpshooter's - its ExecuteHits on an enemy, each hit of its PiercingShotCheck)
        feel::ShakeUk(1.0f);
        if (s.ctDone >= s.ctHits) {
          SeriesDone(s);
          bm.ase.erase(bm.ase.begin());
        }
        bm.tmDue = tmNow + _pTimer->TickQuantum;
        break;
      }
    }
    if (bm.ase.empty()) _abm.erase(_abm.begin() + b);
    else b++;
  }
};

// A piercing beam from vEyes along vDir (the Piercer's charged one, or one going on from a coin): each monster it meets
// and whether through its crit point, on to the first wall; its hits handed out (GunRules Pierce) and dealt by us (Sam's
// bullet stops at the first).
void PierceAlong(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, FLOAT fDamage, INDEX ctHits, FLOAT &fEnd,
  CTString &strLog, FLOAT fReachAsked, BOOL bCoins) {
  const FLOAT fReach = fReachAsked > 0.0f ? Min(fReachAsked, RANGE) : RANGE;
  // (the alternative Piercer's: 6 hits, 4 on one at most, no crit bonus - its beam strongAlt: the camera shaken 0.25 as
  // it's shot, RevolverBeam.Shoot)
  if (_bPierceAlt) feel::ShakeUk(0.25f);
  gunrules::ChargedFire cf = _bPierceAlt ? gunrules::PIERCER_ALT : gunrules::PIERCER;
  cf.fDamage = fDamage;
  cf.ctHits = Clamp(ctHits, (INDEX)1, (INDEX)8);
  // (the Piercer's as many on one as it has; the alternative's 4 - but in a coin's windows its hits one more, and as many
  // on one: Coin.ReflectRevolver's hitAmount++, maxHitsPerTarget = hitAmount)
  if (!_bPierceAlt || cf.ctHits > gunrules::PIERCER_ALT.ctHits) cf.ctPerTarget = Max(cf.ctPerTarget, cf.ctHits);
  // What it meets, in turn (ULTRAKILL's PiercingShotOrder - all its sphere's hits sorted, and its PiercingShotCheck down
  // them): a monster takes its hits, as many as it gets while the beam has some left (its bodiesPierced against its
  // hitAmount); an explosive on the way - a cannonball, a core, a rocket (their spheres tagged Breakable: ExecuteHits) -
  // is blown up as a beam does it (its flash, the core's super, the rocket's big) and the beam goes on, none of its hits
  // spent (ours ended at the first one); a coin takes the beam on, the end; the world - the end. Its hits all spent:
  // nothing more is touched.
  CEntity *apen[8];
  FLOAT afHealth[8], afPerHit[8];
  FLOAT3D avHit[8];
  BOOL abHead[8];
  INDEX aiHits[8];
  INDEX ct = 0, ctLeft = cf.ctHits, ctBlown = 0;
  BOOL bWorld = FALSE;
  CEntity *penFrom = pen;
  FLOAT3D vFrom = vEyes;
  fEnd = fReach;
  for (INDEX iStep = 0; iStep < 24 && ctLeft > 0 && ct < 8; iStep++) {
    CCastRay cr(penFrom, vFrom, vEyes + vDir * fReach);
    cr.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
    cr.cr_bHitTranslucentPortals = FALSE;
    sweep::Cast(pen->GetWorld(), cr);
    // (its thickness, 0.6 u - an enemy or a corpse within it of the line before what the thin line met: BeamThick)
    CEntity *penStep = cr.cr_penHit;
    FLOAT3D vStep = cr.cr_vHit;
    BOOL bStepThick = FALSE;
    {
      FLOAT3D vT;
      FLOAT fT;
      CEntity *penT = BeamThick(pen->GetWorld(), penFrom, vFrom, vDir,
        cr.cr_penHit != NULL ? cr.cr_fHitDistance : fReach - ((vFrom - vEyes) % vDir), PIERCE_RADIUS * BEAM_U, vT, fT);
      if (penT != NULL) {
        penStep = penT;
        vStep = vT;
        bStepThick = TRUE;
      }
    }
    const FLOAT fTo = penStep != NULL ? (vStep - vFrom) % vDir : fReach - ((vFrom - vEyes) % vDir);
    // (the nearest of them before what the ray met: an explosive, a coin, a head none already hit)
    FLOAT fNear = fTo, f;
    INDEX iKind = 0, iWhich = -1;   // 1 a cannonball, 2 a core, 3 a rocket, 4 a coin, 5 a head
    INDEX i = cannon::BeamHit(vFrom, vDir, fNear, f, PIERCE_RADIUS);
    if (i >= 0 && f < fNear) { fNear = f; iKind = 1; iWhich = i; }
    i = shotgun::CoreBeamHit(vFrom, vDir, fNear, f, PIERCE_RADIUS);
    if (i >= 0 && f < fNear) { fNear = f; iKind = 2; iWhich = i; }
    i = rockets::BeamHit(vFrom, vDir, fNear, f, PIERCE_RADIUS);
    if (i >= 0 && f < fNear) { fNear = f; iKind = 3; iWhich = i; }
    if (bCoins) {
      // (a coin behind the enemies it went through - the speedrunners' coin behind an enemy - takes the beam on)
      i = coins::HitTest(vFrom, vDir, fNear, f, PIERCE_RADIUS);
      if (i >= 0 && f < fNear) { fNear = f; iKind = 4; iWhich = i; }
    }
    ULONG aulHit[8];
    for (INDEX k = 0; k < ct; k++) aulHit[k] = apen[k]->en_ulID;
    FLOAT fHead;
    FLOAT3D vHead;
    CEntity *penHead = crit::HeadAlong(pen->GetWorld(), vFrom, vDir, fNear, aulHit, ct, fHead, vHead,
      PIERCE_RADIUS * BEAM_U);
    if (penHead != NULL && fHead <= fNear) { fNear = fHead; iKind = 5; }
    if (iKind >= 1 && iKind <= 3) {
      if (iKind == 1) cannon::Explode(pen, iWhich);
      else if (iKind == 2) shotgun::ExplodeCore(iWhich, TRUE);
      else rockets::ShotByBeam(iWhich);
      ctBlown++;
      vFrom = vFrom + vDir * (fNear + 0.01f);
      continue;
    }
    if (iKind == 4) {
      if (_bPierceAlt) CoinInsta(iWhich);
      if (_bPiercePlain) coins::ShootAlt(iWhich, vFrom + vDir * fNear, _bQuickBeam);
      else coins::ShootSuper(iWhich, vFrom + vDir * fNear, _bQuickBeam, _bPierceAlt);
      fEnd = ((vFrom + vDir * fNear) - vEyes) % vDir;
      break;
    }
    if (iKind == 5) {
      particles::Spawn("SuperLaserHitParticle", vHead, vDir, FLOAT3D(0, 1, 0));
      abHead[ct] = TRUE;
      apen[ct] = penHead;
      afHealth[ct] = ((CLiveEntity *)penHead)->en_fHealth;
      afPerHit[ct] = cf.fDamage * cf.fHeadMul * us_fDamageScale;
      avHit[ct] = vHead;
      aiHits[ct] = gunrules::PierceHits(cf, afHealth[ct], afPerHit[ct], ctLeft);
      ct++;
      penFrom = penHead;
      vFrom = vHead + vDir * 0.01f;
      continue;
    }
    if (penStep == NULL) break;
    const FLOAT fHit = (vStep - vEyes) % vDir;
    if (IsCorpse(penStep)) {
      // (a dead one: gone through, no hit of it spent - its PiercingShotCheck on one already dead)
      penFrom = penStep;
      vFrom = vStep;
      continue;
    }
    if (!IsMonster(penStep)) {
      fEnd = fHit;
      HitEffect("SuperLaserHitParticle", cr, vDir, FALSE);
      bWorld = TRUE;
      break;
    }
    if (bStepThick) HitEffectAt("SuperLaserHitParticle", vStep, vDir);
    else HitEffect("SuperLaserHitParticle", cr, vDir, TRUE);
    FLOATaabbox3D box;
    penStep->GetBoundingBox(box);
    FLOAT3D vCrit;
    FLOAT fRadius;
    crit::Point(penStep, vCrit, fRadius);
    abHead[ct] = gunrules::Through(vEyes, vDir, fHit + box.Size().Length(), vCrit, fRadius + PIERCE_RADIUS * BEAM_U);
    apen[ct] = penStep;
    afHealth[ct] = ((CLiveEntity *)penStep)->en_fHealth;
    afPerHit[ct] = cf.fDamage * (abHead[ct] ? cf.fHeadMul : 1.0f) * us_fDamageScale;
    avHit[ct] = vStep;
    aiHits[ct] = gunrules::PierceHits(cf, afHealth[ct], afPerHit[ct], ctLeft);
    ct++;
    // on through it
    penFrom = penStep;
    vFrom = vStep;
  }
  // (its hits all spent: the beam ends in the last one it hit - drawn to him, not on to its reach; the owner saw it go
  // on through him, 2026-10-22)
  if (ctLeft <= 0 && ct > 0) fEnd = (avHit[ct - 1] - vEyes) % vDir;
  strLog = "";
  // (its hits one a tick, each with its stop - FlushHits; the first now. "beam hit:" lines tell what they did)
  const INDEX iBeam = NewBeam();
  for (INDEX i = 0; i < ct; i++) {
    strLog += CTString(0, "%s%s (%u) %s, %d hits x %.2f, health %.2f", i > 0 ? "; " : "", ClassName(apen[i]),
      apen[i]->en_ulID, abHead[i] ? "HEAD" : "body", aiHits[i], afPerHit[i], afHealth[i]);
    if (aiHits[i] > 0 && abHead[i]) _ctHeads++;
    if (aiHits[i] > 0 && afHealth[i] > 0.0f) {
      hitlog::From from(hitlog::Current(_bPierceAlt ? "charged alt beam" : "charged beam"));
      QueueHits(iBeam, apen[i], aiHits[i], afPerHit[i] / us_fDamageScale, avHit[i], vDir, abHead[i], _bQuickBeam, InHand(),
        _bPierceAlt ? 20000.0f : 10000.0f);  // (its prefab's bulletForce: 20000 the alternative's, strongAlt)
      _bQuickBeam = FALSE;
    }
  }
  // (on the world with hits left: its ExecuteHits there - the headshot combo over, after its hits)
  if (bWorld && ctLeft > 0) QueueComboOver(iBeam, InHand());
  FlushHits(pen);
  if (ct == 0) strLog = "no monster";
  if (ctBlown > 0) strLog += CTString(0, "; %d explosives blown up on its way", ctBlown);
};

// The Piercer's charged beam along the view - or into a coin before anything else (it goes on from the coin, Coins.h).
static void ShootPierce(CEntity *pen, CEntity *pw) {
  const gunrules::ChargedFire &cf = PiercerRules();
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  const BOOL bQuick = Quickdraw();
  // (what it meets first)
  CCastRay crFirst(pen, vEyes, vEyes + vDir * RANGE);
  crFirst.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
  crFirst.cr_bHitTranslucentPortals = FALSE;
  sweep::Cast(pen->GetWorld(), crFirst);
  FLOAT fCoin;
  const INDEX iCoin = coins::HitTest(vEyes, vDir, crFirst.cr_penHit != NULL ? crFirst.cr_fHitDistance : RANGE, fCoin,
    PIERCE_RADIUS);
  FLOAT fEnd = RANGE;
  CTString strLog;
  if (iCoin >= 0) {
    fEnd = fCoin;
    CoinInsta(iCoin);
    coins::ShootSuper(iCoin, vEyes + vDir * fCoin, bQuick, Alt(G_REVOLVER));
    strLog = "into a coin";
  } else {
    _bQuickBeam = bQuick;
    _bPierceAlt = Alt(G_REVOLVER);
    PierceAlong(pen, vEyes, vDir, cf.fDamage, cf.ctHits, fEnd, strLog);
    _bPierceAlt = FALSE;
    _bQuickBeam = FALSE;
  }
  beams::Fire(pen, vEyes + vDir * fEnd, TRUE);
  feel::Play(Alt(G_REVOLVER) ? feel::SND_ALTREVSUPER : feel::SND_REVOLVERSUPER);
  // (the gun's own - not a Dual Wield copy's: Fired)
  if (dualwield::CopyNow() < 0) {
    if (Alt(G_REVOLVER)) AltShot(0);
    viewmodel::PlayShot();
    // (a charged shot widens it by a 20th)
    feel::KickFov(1.0f / 20.0f);
    if (_pSetFlare != NULL) (pw->*_pSetFlare)(0, FLARE_ADD);
    if (_pDoRecoil != NULL) (pw->*_pDoRecoil)();
    if (_pSpawnRangeSound != NULL) (pw->*_pSpawnRangeSound)(50.0f);
  }
  _ctShots++;
  _ctPierces++;
  _strLast.PrintF("piercer beam to %.2f m: %s", fEnd, strLog.str_String);
  US_LOG(SB_TAG " shot: %s\n", _strLast.str_String);
};

// (the gun in hand now: its Sam's weapon's variant)
static Gun GunNow(CEntity *pen) {
  CEntity *pw = player::PropEntity(pen, PROP_WEAPONS);
  return pw != NULL ? GunFor(player::PropIndex(pw, PW_CURRENT, 0)) : G_NONE;
};

// (Pump Charge's shots by its pumps: 0, 1, 2 and its overpump - pellets, their spread, its sound's pitch)
static const INDEX PUMP_PELLETS[4] = { 10, 16, 24, 0 };
static const FLOAT PUMP_SPREAD[4] = { 1.0f / 1.5f, 1.0f, 2.0f, 1.0f };
static const FLOAT PUMP_PITCH[4][2] = { { 1.15f, 1.25f }, { 0.95f, 1.05f }, { 0.75f, 0.85f }, { 0.75f, 0.85f } };

// (Dual Wield's copies' shotgun shots: Core Eject's - iPumps -1 - or Pump Charge's by its pumps, again while it's in hand;
// its overpump too - each copy pumped with the gun (its own Pump, Invoked its delay on), so its own explosion at the
// muzzle as well: ULTRAKILL's Shoot has no copy's guard on it)
static void EchoShotgun(CEntity *pen, INDEX iPumps, INDEX iGun) {
  if (GunNow(pen) != (Gun)iGun) return;
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  if (iPumps < 0) shotgun::Fire(pen, vEyes, vDir, FALSE);
  else shotgun::Fire(pen, vEyes, vDir, FALSE, PUMP_PELLETS[iPumps], PUMP_SPREAD[iPumps], PUMP_PITCH[iPumps][0],
    PUMP_PITCH[iPumps][1]);
  if (iPumps == 3) blast::Start(shotgun::Muzzle(pen, vEyes, vDir), blast::PUMP);
};

// (...and Core Eject's cores: each copy's own throw as the gun's let go, with its force (its ShootSinks Invoked its delay
// on) - free, as all the copies' alternate fires)
static void EchoCore(CEntity *pen, INDEX iForce, INDEX iGun) {
  if (GunNow(pen) != (Gun)iGun) return;
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  shotgun::ThrowCore(pen, vEyes, vDir, iForce / 1000.0f);
};

// (Dual Wield's copies' flames: Sam's flamer firing - his flame (Projectile.es PRT_FLAME, ELaunchProjectile: event
// 501 << 16) from the copy's side of where his comes out (FireFlame: his flamer's 0.204 + 0.05 right, -0.306 + 0.03,
// -0.57 - 0.15 ahead, m), each copy's flames chained to its next as his are - its newest to none (his to his pipe))
struct LaunchFlame : public CEntityEvent {
  CEntityPointer penLauncher;
  INDEX prtType;
  FLOAT fSpeed, fStretch;
  LaunchFlame() : CEntityEvent(0x01f50000), prtType(2), fSpeed(0.0f), fStretch(1.0f) {};
};
static const ULONG PRJ_PARTICLES = (501UL << 8) | 4;   // CProjectile.m_penParticles
static ULONG _aulCopyFlame[dualwield::MAX_COPIES] = { 0, 0, 0, 0, 0, 0 };

static void EchoFlame(CEntity *pen, INDEX iUnused0, INDEX iUnused1) {
  const INDEX c = dualwield::CopyNow();
  if (GunNow(pen) != G_FLAMER || c < 0 || c >= dualwield::MAX_COPIES) return;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  const FLOAT u = usmove::_settings.fUnit;
  const FLOAT3D vAt = plView.pl_PositionVector + FLOAT3D(dualwield::Right(0.254f / u) * u, -0.276f, -0.72f) * m;
  CEntity *penF = NULL;
  try {
    penF = pen->GetWorld()->CreateEntity_t(CPlacement3D(vAt, plView.pl_OrientationAngle), CTString("Classes\\Projectile.ecl"));
  } catch (char *strError) {
    CPrintF(SB_TAG " dual wield: no flame - %s\n", strError);
    return;
  }
  LaunchFlame e;
  e.penLauncher = pen;
  penF->Initialize(e);
  // (its last one's flame on to this one)
  CEntity *penLast = _aulCopyFlame[c] != 0 ? physics::FindEntity(_aulCopyFlame[c]) : NULL;
  CEntityPointer *pepLast = penLast != NULL ? (CEntityPointer *)player::Prop(penLast, PRJ_PARTICLES) : NULL;
  if (pepLast != NULL) *pepLast = penF;
  CEntityPointer *pepNew = (CEntityPointer *)player::Prop(penF, PRJ_PARTICLES);
  if (pepNew != NULL) *pepNew = (CEntity *)NULL;
  _aulCopyFlame[c] = penF->en_ulID;
};

// (Dual Wield's copies' rockets: another from the view now, the rocket launcher still in hand)
static void EchoRocket(CEntity *pen, INDEX iUnused0, INDEX iUnused1) {
  if (GunNow(pen) != G_ROCKET) return;
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  rockets::Fire(pen, vEyes, vDir);
};

// (Dual Wield's copies' shots - DualWield.h: the gun's own again, while it's still in hand)
static void EchoShoot(CEntity *pen, INDEX iSam, INDEX iGun) {
  CEntity *pw = player::PropEntity(pen, PROP_WEAPONS);
  if (pw == NULL || player::PropIndex(pw, PW_CURRENT, 0) != iSam || GunFor(iSam) != (Gun)iGun) return;
  Shoot(pen, pw, iSam, RevolverRules((Gun)iGun));
};

static void EchoPierce(CEntity *pen, INDEX iSam, INDEX iUnused) {
  CEntity *pw = player::PropEntity(pen, PROP_WEAPONS);
  if (pw == NULL || player::PropIndex(pw, PW_CURRENT, 0) != iSam || GunFor(iSam) != G_REVOLVER) return;
  ShootPierce(pen, pw);
};

static INDEX _hChargeLight = 0;
// the Piercer's battery full and told of it (its pierceReady): its screen's beep once - a beam fired, FALSE again
static BOOL _bBatteryTold = FALSE;

// The Piercer's ChargeEffect's source (Revolver.Update, every frame): its volume 0.25 + the charge x 0.005, its pitch the
// charge x 0.005 - rising from nothing to 0.5 at a full one, falling with it let go
static void ChargeHeard(void) {
  const FLOAT c = viewmodel::ChargeNow() * 100.0f;
  feel::Tune(feel::SND_PIERCECHARGE, 0.25f + c * 0.005f, c * 0.005f);
};

void OnFrame(void) { ChargeHeard(); };

void NewLevel(void) { _bBatteryTold = FALSE; };

static void ChargeOff(void) {
  lights::Kill(_hChargeLight);
  _hChargeLight = 0;
  // (its sources go with the gun put away - drawn again before its battery's full: no loop, its beep alone as it is)
  feel::Loop(feel::SND_PIERCECHARGE, FALSE);
  feel::Loop(feel::SND_REVOLVERCHARGING, FALSE);
  _ch.bCharging = _ch.bReady = FALSE;
  // (its OnDisable: pierceShotCharge 0)
  _ch.fValue = 0.0f;
};

// --- the shotgun (Core Eject; MECHANICS 3.2): its pellets on the left button (Shotgun.h); its core's throw as the
// right one's let go (its model's only, for now) - by its animator's own times (its ReadyGun events at its states' speeds: Fire's 1.333 s at 1.1, the
// throw's 3.085 s at 1.5)
static FLOAT _tmShotgunReady = 0.0f;
static BOOL _bCoreCharging = FALSE;
static FLOAT _tmCoreFrom = 0.0f;
static ULONG _ctShotgunShots = 0, _ctCores = 0;
static FLOAT _tmShotgunHeat = -1.0f;    // its ReleaseHeat event: Fire's at 0.425 s (the steam, the hiss)
static FLOAT _tmShotgunClick = -1.0f;
FLOAT us_fTestPunchAfterShot = 0.0f;   // tests: the shotgun's next shot followed by a punch this many s on (in game time)
static FLOAT _tmTestPunch = -1.0f;
static FLOAT _tmCoreThrown = -1000.0f;   // its last core thrown (its sinceLastCore from 0)
static FLOAT _tmCoreReady = 0.0f;   // its next core (its sinceLastCore 0.5 s, its resettingCores till the throw's ReadyGun)   // its clip's ClickSound event (the reload's click): Fire's at 1.163 s, the throw's 2.562 s

static void Shotgun(CEntity *pen, BOOL bFire, BOOL bAlt, FLOAT fNow) {
  if (_tmShotgunReady > fNow + 5.0f) _tmShotgunReady = _tmShotgunClick = _tmShotgunHeat = 0.0f;
  if (_tmShotgunHeat > 0.0f && fNow >= _tmShotgunHeat) {
    FLOAT3D vEyes, vDir;
    Eyes(pen, vEyes, vDir);
    shotgun::ReleaseHeat(vEyes, vDir);
    _tmShotgunHeat = -1.0f;
  }
  if (_tmTestPunch > 0.0f && fNow >= _tmTestPunch - 0.001f) {
    fist::us_iTestPunch = 2;
    _tmTestPunch = -1.0f;
  }
  if (_tmShotgunClick > 0.0f && fNow >= _tmShotgunClick) {
    feel::Play(feel::SND_SHOTGUNCLICK);
    _tmShotgunClick = -1.0f;
  }
  // (the time gone back - a save loaded: its wait is never longer than 2.06 s, so more than that ahead is a past one's)
  if (_tmCoreReady > gametime::After(fNow, 2.1f)) _tmCoreReady = 0.0f;
  // its screen's meter (its chargeSlider, 0..60): full in the variant's blue, held - as full as the core's force, its
  // colour from the blue to (1, 0.25, 0.25) with it
  viewmodel::SetMeter(1.0f, 64, 231, 255);
  // (its core may be held while its pellets' reload goes on - ULTRAKILL's: not while its last core's throw is)
  if (bAlt && !_bCoreCharging && fNow >= _tmCoreReady) {
    _bCoreCharging = TRUE;
    _tmCoreFrom = fNow;
  }
  if (_bCoreCharging) {
    // held: its force up 60 a second to 60, the gun shaking +-force/3000 u, its charge's hum rising (pitch force/60)
    const FLOAT fForce = Min(gametime::Since(fNow, _tmCoreFrom) * 60.0f, 60.0f);
    viewmodel::SetShake(fForce / 3000.0f);
    const FLOAT f = fForce / 60.0f;
    if (fForce > 0.0f) viewmodel::SetMeter(f, (UBYTE)(64 + (255 - 64) * f), (UBYTE)(231 + (64 - 231) * f), (UBYTE)(255 + (64 - 255) * f));
    feel::Loop(feel::SND_SHOTGUNCHARGE, TRUE);
    feel::Tune(feel::SND_SHOTGUNCHARGE, 1.0f, Max(fForce / 60.0f, 0.05f));
    if (!bAlt) {
      _bCoreCharging = FALSE;
      viewmodel::SetShake(0.0f);
      feel::Loop(feel::SND_SHOTGUNCHARGE, FALSE);
      FLOAT3D vEyes, vDir;
      Eyes(pen, vEyes, vDir);
      shotgun::ThrowCore(pen, vEyes, vDir, fForce);
      dualwield::Echo(EchoCore, (INDEX)(fForce * 1000.0f), GunNow(pen));
      _tmCoreReady = gametime::After(fNow, Max(3.085f / 1.5f, 0.5f));
      _tmCoreThrown = fNow;
      viewmodel::Play("FireWithThrowReload", 0.0f, 1.5f);
      _tmShotgunReady = gametime::After(fNow, 3.085f / 1.5f);
      _tmShotgunClick = gametime::After(fNow, 2.562f / 1.5f);
      // (the core takes the sinks: no heat left on them)
      viewmodel::SetHeat(0.0f, 0.0f);
      _tmShotgunHeat = -1.0f;
      _ctCores++;
      return;
    }
    // (its pellets still fire while it charges: ULTRAKILL's Update checks Fire1 first - only gunReady -, the core's charge
    // isn't gated by it; the force goes on rising)
  }
  if (bFire && fNow >= _tmShotgunReady) {
    FLOAT3D vEyes, vDir;
    Eyes(pen, vEyes, vDir);
    shotgun::Fire(pen, vEyes, vDir, viewmodel::GunClip() == "Equip");
    dualwield::Echo(EchoShotgun, -1, GunNow(pen));
    if (us_fTestPunchAfterShot > 0.0f) {
      _tmTestPunch = gametime::After(fNow, us_fTestPunchAfterShot);
      us_fTestPunchAfterShot = 0.0f;
    }
    viewmodel::Play("FireWithReload", 0.0f, 1.1f);
    _tmShotgunReady = gametime::After(fNow, 1.333f / 1.1f);
    _tmShotgunClick = gametime::After(fNow, 1.163f / 1.1f);
    // its heat sinks red hot from the shot, let go at the clip's ReleaseHeat
    _tmShotgunHeat = gametime::After(fNow, 0.425f / 1.1f);
    viewmodel::SetHeat(fNow, _tmShotgunHeat);
    _ctShotgunShots++;
  }
};

// --- Pump Charge (MECHANICS 3.2; Shotgun, variation 1 - D-024): the right button held pumps it each time it's ready (its
// Pump state: the Pump2 clip at 1.65 - ready at its ReadyGun, 0.64 s of it), its charge up to 3; the left button its shot
// by the charge - 10/16/24 pellets, their spread x1/1.5, x1, x2 - or at 3 the overpump: no pellets, an explosion at its
// muzzle that hurts the player too (the rocket jump); its PumpFire state after (FireWithPump at 1.1, ready at 0.99 s of it)
static INDEX _iPumps = 0;
static FLOAT _fBeep = 0.0f;   // its timeToBeep: at a charge of 3 a warning beep each time it's 0 (down 5 a second)
static FLOAT _tmPump1 = -1.0f, _tmPump2 = -1.0f;   // its clip's Pump1Sound, Pump2Sound events due
static ULONG _ctPumps = 0, _ctOverpumps = 0;

static void PumpOff(void) {
  _iPumps = 0;
  _fBeep = 0.0f;
  _tmPump1 = _tmPump2 = -1.0f;
};

static FLOAT Rnd(FLOAT f0, FLOAT f1) { return f0 + (f1 - f0) * (rand() / (FLOAT)RAND_MAX); };

static void Pump(CEntity *pen, BOOL bFire, BOOL bAlt, FLOAT fNow) {
  if (_tmShotgunReady > fNow + 5.0f) _tmShotgunReady = 0.0f;
  // (its clip's sound events: the pump's two, the first with its charge's whine - pitch 1 + charge / 5)
  if (_tmPump1 > 0.0f && fNow >= _tmPump1 - 0.001f) {
    feel::PlayAt(feel::SND_PUMP1, 1.0f, Rnd(0.95f, 1.05f));
    feel::PlayAt(feel::SND_PUMPCHARGE, 1.0f, 1.0f + _iPumps / 5.0f);
    _tmPump1 = -1.0f;
  }
  if (_tmPump2 > 0.0f && fNow >= _tmPump2 - 0.001f) {
    feel::PlayAt(feel::SND_PUMP2, 1.0f, Rnd(0.95f, 1.05f));
    _tmPump2 = -1.0f;
  }
  // its screen's meter: charge x 20 of 60, from the variant's green to (1, 0.25, 0.25) by charge / 2; at 3 (overpumped)
  // full, a warning beep every 0.2 s, red then black (its UpdateMeter)
  _fBeep = Max(_fBeep - _pTimer->TickQuantum * 5.0f, 0.0f);
  if (_iPumps >= 3) {
    if (_fBeep <= 0.0f) {
      _fBeep = 1.0f;
      feel::Play(feel::SND_PUMPBEEP);
    }
    if (_fBeep < 0.5f) viewmodel::SetMeter(1.0f, 0, 0, 0);
    else viewmodel::SetMeter(1.0f, 255, 0, 0);
  } else {
    const FLOAT f = Min(_iPumps / 2.0f, 1.0f);
    // (as its slider shows the charge on the gun's screen - its fill's own padding a part of the bar at 0: of the bar
    // 0.215, 0.523, 0.781 for 0, 1, 2 pumps - measured by tools/ukprobe, 2026-10-20; ours was 0, 1/3, 2/3)
    static const FLOAT afShown[3] = { 0.215f, 0.523f, 0.781f };
    viewmodel::SetMeter(afShown[Clamp(_iPumps, (INDEX)0, (INDEX)2)], (UBYTE)(68 + (255 - 68) * f), (UBYTE)(255 + (64 - 255) * f),
      (UBYTE)(69 + (64 - 69) * f));
  }
  const BOOL bReady = fNow + 0.001f >= _tmShotgunReady;
  // (the shot before the pump: ULTRAKILL's Update checks Fire1 first - both held, it fires each time it's ready and pumps
  // only with the left button up)
  if (bAlt && bReady && !bFire) {
    if (_iPumps < 3) _iPumps++;
    viewmodel::Play("Pump2", 0.0f, 1.65f);
    _tmShotgunReady = gametime::After(fNow, 0.64052284f / 1.65f);
    _tmPump1 = gametime::After(fNow, 0.10065359f / 1.65f);
    _tmPump2 = gametime::After(fNow, 0.50326794f / 1.65f);
    _ctPumps++;
    US_LOG(SB_TAG " pump: charge %d\n", _iPumps);
    return;
  }
  if (!bFire || !bReady) return;
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  const BOOL bQuick = viewmodel::GunClip() == "Equip";
  const INDEX i = Clamp(_iPumps, (INDEX)0, (INDEX)3);
  shotgun::Fire(pen, vEyes, vDir, bQuick, PUMP_PELLETS[i], PUMP_SPREAD[i], PUMP_PITCH[i][0], PUMP_PITCH[i][1]);
  // (Dual Wield's copies: its pellets again - or, overpumped, each copy's own blast too)
  dualwield::Echo(EchoShotgun, i, GunNow(pen));
  if (i == 3) {
    blast::Start(shotgun::Muzzle(pen, vEyes, vDir), blast::PUMP);
    _ctOverpumps++;
    US_LOG(SB_TAG " pump: overpumped - its blast at the muzzle\n");
  }
  viewmodel::Play("FireWithPump", 0.0f, 1.1f);
  _tmShotgunReady = gametime::After(fNow, 0.99346405f / 1.1f);
  _tmPump1 = gametime::After(fNow, 0.4420915f / 1.1f);
  _tmPump2 = gametime::After(fNow, 0.74509805f / 1.1f);
  _iPumps = 0;
  _ctShotgunShots++;
};

// --- every action the tracked player applies (before Player.es does)
// Sam's number for a gun's group (his selection: the colts 2 - again, the other colt; the cannon 8)
// (the railcannon: his laser's number while he has it, else his sniper's - Slots sets which)
static INDEX _iRailGroup = LASER_GROUP;
static INDEX GroupOf(Gun g) {
  return IsColt(g) ? 2 : IsShotgun(g) ? 3 : IsNail(g) ? 4 : g == G_CANNON ? 8 : g == G_ROCKET ? 5 :
    g == G_FLAMER ? 6 : IsRail(g) ? _iRailGroup : 0;
};

// slot 4's (D-033): Sam's guns of ours - the rocket launcher, the cannon, the flamer - in the shop's order
// (us_iRocketsOrder), as the other slots: its key from another gun its first, again its next (the owner, 2026-10-21:
// "4 drew the last one used, not the first in the list - and put them in the shop")
static const Gun _agRocketVariants[3] = { G_ROCKET, G_CANNON, G_FLAMER };
static Gun _agRockets[3] = { G_ROCKET, G_CANNON, G_FLAMER };
static BOOL IsRockets(Gun g) { return g == G_ROCKET || g == G_CANNON || g == G_FLAMER; };
// Sam has it (picked up)
static BOOL Has(CEntity *pw, Gun g) {
  const INDEX iAvail = player::PropIndex(pw, PW_AVAILABLE_, 0);
  if (IsNail(g)) return (iAvail & ((1 << (W_TOMMYGUN - 1)) | (1 << (W_MINIGUN - 1)))) != 0;
  if (IsRail(g)) return (iAvail & (1 << (W_LASER - 1))) != 0 || (W_SNIPER > 0 && (iAvail & (1 << (W_SNIPER - 1))) != 0);
  const INDEX iW = g == G_ROCKET ? W_ROCKETLAUNCHER : g == G_CANNON ? W_IRONCANNON : g == G_FLAMER ? W_FLAMER : -1;
  return iW > 0 && (iAvail & (1 << (iW - 1))) != 0;
};

// The slots: 1 the revolvers, 3 the shotgun - their variants in the order the shop sets (us_iRevolverOrder,
// us_iShotgunOrder; the owner's, 2026-10-21: green, blue, red and blue, green, red). A slot's key from another gun:
// always its first, whatever was held last ("a strict order"); again, or Q: its next one at once. An unequipped one
// (us_iGunsOff) is left out.
static const Gun _agRevVariants[3] = { G_REVOLVER, G_MARKSMAN, G_SHARP };
static const Gun _agShotVariants[3] = { G_SHOTGUN, G_PUMP, G_SAW };
static Gun _agColts[3] = { G_MARKSMAN, G_REVOLVER, G_SHARP };
static Gun _agShotguns[3] = { G_SHOTGUN, G_PUMP, G_SAW };
static const Gun _agNailVariants[3] = { G_NAILMAG, G_NAILHEAT, G_NAILZAP };
static Gun _agNails[3] = { G_NAILMAG, G_NAILHEAT, G_NAILZAP };
static const Gun _agRailVariants[3] = { G_RAILE, G_RAILS, G_RAILM };
static Gun _agRails[3] = { G_RAILE, G_RAILS, G_RAILM };

static INDEX &OrderOf(INDEX iSlot) {
  return iSlot == 0 ? us_iRevolverOrder : iSlot == 1 ? us_iShotgunOrder : iSlot == 2 ? us_iNailgunOrder :
    iSlot == 3 ? us_iRailOrder : us_iRocketsOrder;
};
static INDEX Digit(INDEX iOrder, INDEX v) { return (iOrder / (v == 0 ? 100 : v == 1 ? 10 : 1)) % 10; };

// (a slot's order a permutation of 1, 2, 3 - else its default)
static void CheckOrder(INDEX iSlot) {
  INDEX &iOrder = OrderOf(iSlot);
  const INDEX a = Digit(iOrder, 0), b = Digit(iOrder, 1), c = Digit(iOrder, 2);
  const BOOL bOk = iOrder >= 123 && iOrder <= 321 && a >= 1 && a <= 3 && b >= 1 && b <= 3 && c >= 1 && c <= 3 &&
    a != b && b != c && a != c;
  if (!bOk) iOrder = iSlot == 0 ? 213 : 123;
};

INDEX VariantPlace(INDEX iSlot, INDEX iVariant) {
  CheckOrder(iSlot);
  return Digit(OrderOf(iSlot), Clamp(iVariant, 0L, 2L));
};

void MoveVariant(INDEX iSlot, INDEX iVariant, INDEX iBy) {
  CheckOrder(iSlot);
  INDEX aiPlace[3];
  for (INDEX v = 0; v < 3; v++) aiPlace[v] = Digit(OrderOf(iSlot), v);
  const INDEX iNew = aiPlace[iVariant] + iBy;
  if (iNew < 1 || iNew > 3) return;
  for (INDEX v = 0; v < 3; v++) if (aiPlace[v] == iNew) aiPlace[v] = aiPlace[iVariant];
  aiPlace[iVariant] = iNew;
  OrderOf(iSlot) = aiPlace[0] * 100 + aiPlace[1] * 10 + aiPlace[2];
};

// (the slots' guns in their order now)
static void OrderSlots(void) {
  for (INDEX s = 0; s < 5; s++) {
    const Gun *agV = s == 0 ? _agRevVariants : s == 1 ? _agShotVariants : s == 2 ? _agNailVariants : s == 3 ?
      _agRailVariants : _agRocketVariants;
    Gun *agTo = s == 0 ? _agColts : s == 1 ? _agShotguns : s == 2 ? _agNails : s == 3 ? _agRails : _agRockets;
    for (INDEX v = 0; v < 3; v++) agTo[VariantPlace(s, v) - 1] = agV[v];
  }
};

static BOOL VariantOn(CEntity *pw, Gun g) {
  // (unequipped in the shop)
  for (INDEX v = 0; v < 3; v++) {
    if (g == _agRevVariants[v] && (us_iGunsOff & (1 << v))) return FALSE;
    if (g == _agShotVariants[v] && (us_iGunsOff & (8 << v))) return FALSE;
    if (g == _agNailVariants[v] && (us_iGunsOff & (64 << v))) return FALSE;
    if (g == _agRailVariants[v] && (us_iGunsOff & (512 << v))) return FALSE;
    if (g == _agRocketVariants[v] && (us_iGunsOff & (4096 << v))) return FALSE;
  }
  if (IsNail(g) || IsRail(g) || IsRockets(g)) return Has(pw, g);
  if (g == G_MARKSMAN) return (player::PropIndex(pw, PW_AVAILABLE_, 0) & (1 << (W_DOUBLECOLT - 1))) != 0;
  if (g == G_SHARP) return sharp::us_bSharp;
  if (g == G_SAW) return saw::us_bSaw;
  return TRUE;
};

// (its first one there; the one after g, round)
static Gun FirstOf(CEntity *pw, const Gun *ag) {
  for (INDEX i = 0; i < 3; i++) if (VariantOn(pw, ag[i])) return ag[i];
  return G_NONE;
};
static Gun NextOf(CEntity *pw, const Gun *ag, Gun g) {
  INDEX iAt = 0;
  for (INDEX i = 0; i < 3; i++) if (ag[i] == g) iAt = i;
  for (INDEX k = 1; k <= 3; k++) {
    const Gun gNext = ag[(iAt + k) % 3];
    if (VariantOn(pw, gNext)) return gNext;
  }
  return g;
};

// One plane (the owner, 2026-10-21: "move it all into one plane, without Sam's slots" - the switch's delay was his
// put-down and bring-up after a press of his number): the gun put in his hand at once - his weapon set straight and
// his own model set and idle played; his weapon only the pass (what's picked up) and slot 4's model. Only while he's
// idle with his own (no fire, reload or change of his going): else his number, as before.
INDEX us_bInstantSwitch = TRUE;
static const ULONG PW_FIRING = (402UL << 8) | 2, PW_PREVIOUS = (402UL << 8) | 6, PW_CHANGING = (402UL << 8) | 12,
  PW_RELOADING = (402UL << 8) | 13, PW_FLAME = (402UL << 8) | 240;
static ULONG _ctInstant = 0;
static FLOAT _tmDrawOver = -1.0f;   // his gun's draw (its Activate) over then - its idle due (DrawOver)
static INDEX _iDrawAnim = -1, _iDrawWeapon = -1;
static ULONG _ctSamFiring = 0;   // ticks his own weapon fired with the flamer in hand (tests: his flames after a switch)

// (his weapon for a gun of ours: the one of its group he has - the double one first)
static INDEX SamWeaponFor(CEntity *pw, Gun g) {
  const INDEX iAvail = player::PropIndex(pw, PW_AVAILABLE_, 0);
  #define HAS_W(w) ((w) > 0 && (iAvail & (1 << ((w) - 1))) != 0)
  INDEX iW = -1;
  if (IsColt(g)) iW = HAS_W(W_DOUBLECOLT) ? W_DOUBLECOLT : W_COLT;
  else if (IsShotgun(g)) iW = HAS_W(W_DOUBLESHOTGUN) ? W_DOUBLESHOTGUN : W_SINGLESHOTGUN;
  else if (IsNail(g)) iW = HAS_W(W_MINIGUN) ? W_MINIGUN : W_TOMMYGUN;
  else if (IsRail(g)) iW = HAS_W(W_LASER) ? W_LASER : W_SNIPER;
  else if (g == G_ROCKET) iW = W_ROCKETLAUNCHER;
  else if (g == G_CANNON) iW = W_IRONCANNON;
  else if (g == G_FLAMER) iW = W_FLAMER;
  const BOOL bHas = HAS_W(iW);
  #undef HAS_W
  return bHas ? iW : -1;
};

// (his gun's own draw - its Activate, as his BringUp plays it, sped up as his switch is (us_fSwitchAnim) - the look
// only, it fires at once; its idle after it (DrawOver). The one plane had lost it: the owner, 2026-10-21, "Sam's guns
// come up with no animation - bring them back, but no wait before a shot")
static void PlayDraw(CEntity *pw, INDEX iW);

static BOOL SwitchNow(CEntity *pw, INDEX iW) {
  if (!us_bInstantSwitch || iW <= 0 || _pSetWeaponModel == NULL) return FALSE;
  INDEX *piCurrent = (INDEX *)player::Prop(pw, PW_CURRENT), *piWanted = (INDEX *)player::Prop(pw, PW_WANTED);
  INDEX *piPrevious = (INDEX *)player::Prop(pw, PW_PREVIOUS);
  if (piCurrent == NULL || piWanted == NULL || piPrevious == NULL) return FALSE;
  if (player::PropIndex(pw, PW_FIRING, 1) || player::PropIndex(pw, PW_RELOADING, 1) ||
    player::PropIndex(pw, PW_CHANGING, 1) || *piCurrent != *piWanted) return FALSE;
  if (*piCurrent != iW) *piPrevious = *piCurrent;
  *piCurrent = *piWanted = iW;
  (pw->*_pSetWeaponModel)();
  if (_pPlayDefaultAnim != NULL) (pw->*_pPlayDefaultAnim)();
  PlayDraw(pw, iW);
  _ctInstant++;
  return TRUE;
};

static void PlayDraw(CEntity *pw, INDEX iW) {
  CModelObject *pmo = (CModelObject *)player::Prop(pw, PW_MODEL);
  _tmDrawOver = -1.0f;
  if (pmo != NULL && pmo->GetData() != NULL) {
    for (INDEX i = 0; i < pmo->GetAnimsCt(); i++) {
      CAnimInfo ai;
      pmo->GetAnimInfo(i, ai);
      if (stricmp(ai.ai_AnimName, "Activate") != 0) continue;
      pmo->PlayAnim(i, 0);
      _iDrawAnim = i;
      _iDrawWeapon = iW;
      _tmDrawOver = _pTimer->CurrentTick() + pmo->GetAnimLength(i);
      break;
    }
  }
};

// (its draw played out - still the same gun, nothing else played on it since: its idle)
static void DrawOver(CEntity *pw) {
  if (_tmDrawOver < 0.0f || _pTimer->CurrentTick() + 0.001f < _tmDrawOver) return;
  _tmDrawOver = -1.0f;
  CModelObject *pmo = (CModelObject *)player::Prop(pw, PW_MODEL);
  if (pmo == NULL || pmo->GetData() == NULL || pmo->GetAnim() != _iDrawAnim) return;
  if (player::PropIndex(pw, PW_CURRENT, 0) != _iDrawWeapon) return;
  if (_pPlayDefaultAnim != NULL) (pw->*_pPlayDefaultAnim)();
};

static void Slots(CEntity *pw, CPlayerAction &pa) {
  const INDEX iShift = game::PLACT_SELECT_WEAPON_SHIFT;
  const ULONG ulMask = 0x1FUL << iShift;
  const INDEX iWanted = player::PropIndex(pw, PW_WANTED, 0);
  OrderSlots();
  // (Sam's own colt key: the colt the Piercer, the double colt the Marksman - as before)
  if (iWanted != _iWantedWas && (iWanted == W_COLT || iWanted == W_DOUBLECOLT) && _gAsked == G_NONE && _iWantedWas >= 0) {
    _gColt = iWanted == W_DOUBLECOLT ? G_MARKSMAN : G_REVOLVER;
  }
  _iWantedWas = iWanted;
  const Gun gWanted = GunFor(iWanted);
  if (IsColt(gWanted)) _gLastRevolver = gWanted;
  if (gWanted != G_NONE) _gLastOurs = gWanted;
  // Sam's own selection out - every number of his (the owner, 2026-10-21: 1 tapped fast drew Sam's knife - a press between
  // our frames' looks got through; 2026-10-26: "forbid drawing Sam's guns in any case" - a missed key, his 5, drew his
  // grenade launcher: only his 1 to 4 were kept out, and 5 is no key of ours since the cannon left it, D-033)
  const INDEX iSamAsks = (INDEX)((pa.pa_ulButtons & ulMask) >> iShift);
  if (_bTestSelect) _bTestSelect = FALSE;   // (a test's selection of Sam's own number: let through)
  else if (keys::SlotKeyDown() || iSamAsks >= 1) pa.pa_ulButtons &= ~ulMask;
  // (one of his own that's no gun of ours wanted all the same - his knife, his grenade launcher, his chainsaw: by his
  // wheel, his last-weapon key, a pick-up's choice - back to the last of ours in his hand)
  const BOOL bForeign = iWanted == W_KNIFE || iWanted == W_GRENADELAUNCHER || (W_CHAINSAW > 0 && iWanted == W_CHAINSAW);
  if (bForeign && _gAsked == G_NONE) {
    const Gun gBack = _gLastOurs != G_NONE ? _gLastOurs : FirstOf(pw, _agColts);
    if (gBack != G_NONE) {
      _gAsked = gBack;
      _tmSwitchAsked = _pTimer->CurrentTick();
      _ctAsked = 0;
      _strSlot = CTString(0, "%s asked back (his own weapon %d wanted)", _astrGun[gBack], iWanted);
    }
  }
  // a key: the gun it asks for (a test's held back us_iTestSlotWait ticks - a sequence inside the dev hook's quarter of a
  // second, its poll)
  const INDEX iTestSlot = us_iTestSlotWait > 0 ? 0 : us_iTestSlot;
  const BOOL b1 = keys::TakeSlot(keys::SLOT_REVOLVER) || iTestSlot == 1;
  const BOOL b3 = keys::TakeSlot(keys::SLOT_SHOTGUN) || iTestSlot == 3;
  const BOOL b2 = keys::TakeSlot(keys::SLOT_NAILGUN) || iTestSlot == 2;
  const BOOL b4 = keys::TakeSlot(keys::SLOT_ROCKETS) || iTestSlot == 4;
  const BOOL bX = keys::TakeSlot(keys::SLOT_RAIL) || iTestSlot == 5;
  // (the railcannon by his laser while he has it, else his sniper)
  _iRailGroup = (player::PropIndex(pw, PW_AVAILABLE_, 0) & (1 << (W_LASER - 1))) != 0 || SNIPER_GROUP == 0 ? LASER_GROUP :
    SNIPER_GROUP;
  BOOL bQ = keys::TakeSlot(keys::SLOT_VARIANT) || iTestSlot == 9;
  // (the variant keys - ULTRAKILL's Variation Slot 1-3; a test's 11, 12, 13: all three taken, its one a frame)
  const BOOL bV1 = keys::TakeSlot(keys::SLOT_VAR1) || iTestSlot == 11;
  const BOOL bV2 = keys::TakeSlot(keys::SLOT_VAR2) || iTestSlot == 12;
  const BOOL bV3 = keys::TakeSlot(keys::SLOT_VAR3) || iTestSlot == 13;
  const INDEX iVar = bV1 ? 0 : bV2 ? 1 : bV3 ? 2 : -1;
  if (us_iTestSlotWait > 0) us_iTestSlotWait--;
  else us_iTestSlot = 0;
  Gun gAsk = G_NONE;
  // (a variant key, no other this tick - its SelectVariant1-3 come after the slot keys and the variation keys: its
  // SwitchWeapon(currentSlotIndex, n) - the slot in hand's n-th equipped one in the shop's order, round past the last (its
  // loop: the third with two - the first); the one in hand drawn again (Redraw)
  if (iVar >= 0 && !b1 && !b2 && !b3 && !b4 && !bX && !bQ && gWanted != G_NONE) {
    const Gun *ag = IsColt(gWanted) ? _agColts : IsShotgun(gWanted) ? _agShotguns : IsNail(gWanted) ? _agNails :
      IsRail(gWanted) ? _agRails : IsRockets(gWanted) ? _agRockets : NULL;
    Gun agOn[3];
    INDEX ctOn = 0;
    for (INDEX i = 0; ag != NULL && i < 3; i++) if (VariantOn(pw, ag[i])) agOn[ctOn++] = ag[i];
    const Gun gTo = ctOn > 0 ? agOn[iVar % ctOn] : G_NONE;
    if (gTo == G_NONE) {
      _strSlot = CTString(0, "variant key %d: none of its slot's equipped", iVar + 1);
    } else if (gTo == gWanted) {
      // (only with it in hand - on its way already, it's drawn anyway)
      if (GunFor(player::PropIndex(pw, PW_CURRENT, 0)) == gWanted) {
        _bRedraw = TRUE;
        _strSlot = CTString(0, "%s drawn again (variant key %d)", _astrGun[gTo], iVar + 1);
      }
    } else if (IsRockets(gTo)) {
      // (slot 4's: Sam's own weapons - his change, as its key's)
      gAsk = gTo;
    } else {
      // (the others: at once, as Q's)
      if (IsColt(gTo)) _gColt = _gLastRevolver = gTo;
      if (IsShotgun(gTo)) _gShotgun = gTo;
      if (IsNail(gTo)) _gNail = gTo;
      if (IsRail(gTo)) _gRail = gTo;
      _strSlot = CTString(0, "%s at once (variant key %d)", _astrGun[gTo], iVar + 1);
      feel::Play(feel::SND_WEAPONSWITCH);
    }
  }
  // (1 with a revolver in hand, 3 with the shotgun: its next one, as Q; from another gun: its first)
  if (b1 && IsColt(gWanted)) bQ = TRUE;
  else if (b1) {
    // (set now: the draw shows it, not the last one; every one unequipped - nothing)
    gAsk = FirstOf(pw, _agColts);
    if (gAsk != G_NONE) _gColt = gAsk;
    else _strSlot = "slot 1: every revolver unequipped";
  }
  // (2 with a nailgun in hand: its next one, as Q; from another gun: its first - Sam's tommygun or minigun picked up)
  if (b2 && IsNail(gWanted)) bQ = TRUE;
  else if (b2) {
    gAsk = FirstOf(pw, _agNails);
    if (gAsk != G_NONE) _gNail = gAsk;
    else _strSlot = "slot 2: no nailgun (Sam's tommygun or minigun) or every one unequipped";
  }
  // (X with a railcannon in hand: its next one, as Q; from another gun: its first - Sam's laser or sniper picked up)
  if (bX && IsRail(gWanted)) bQ = TRUE;
  else if (bX) {
    gAsk = FirstOf(pw, _agRails);
    if (gAsk != G_NONE) _gRail = gAsk;
    else _strSlot = "slot X: no railcannon (Sam's laser or sniper) or every one unequipped";
  }
  if (b3 && IsShotgun(gWanted)) bQ = TRUE;
  else if (b3) {
    gAsk = FirstOf(pw, _agShotguns);
    if (gAsk != G_NONE) _gShotgun = gAsk;
    else _strSlot = "slot 3: every shotgun unequipped";
  }
  // (4 with one of them in hand: its next one, as Q; from another gun: its first in the shop's order)
  if (b4 && IsRockets(gWanted)) bQ = TRUE;
  else if (b4) {
    gAsk = FirstOf(pw, _agRockets);
    if (gAsk == G_NONE) _strSlot = "slot 4: none of its guns picked up, or every one unequipped";
  }
  // (Q with one of them in hand: the next of them Sam has - his own weapon change)
  if (bQ && IsRockets(gWanted)) {
    const Gun gNext = NextOf(pw, _agRockets, gWanted);
    if (gNext != gWanted) gAsk = gNext;
  }
  if (bQ && IsRail(gWanted)) {
    _gRail = NextOf(pw, _agRails, gWanted);
    if (_gRail != gWanted) {
      _strSlot = CTString(0, "%s at once (Q)", _astrGun[_gRail]);
      feel::Play(feel::SND_WEAPONSWITCH);
    }
  }
  if (bQ && IsNail(gWanted)) {
    _gNail = NextOf(pw, _agNails, gWanted);
    if (_gNail != gWanted) {
      _strSlot = CTString(0, "%s at once (Q)", _astrGun[_gNail]);
      feel::Play(feel::SND_WEAPONSWITCH);
    }
  }
  if (bQ) {
    // (the variants of the gun in hand, at once - the revolver's: the Piercer, the Marksman once the double colt's
    // picked up, the Sharpshooter; the cannon has one)
    // (in the owner's order: green, blue, red)
    if (IsColt(gWanted)) _gColt = NextOf(pw, _agColts, gWanted);
    // (the shotgun's: blue, green, red - the next at once)
    if (IsShotgun(gWanted)) {
      _gShotgun = NextOf(pw, _agShotguns, gWanted);
      _strSlot = CTString(0, "%s at once (Q)", _astrGun[_gShotgun]);
      feel::Play(feel::SND_WEAPONSWITCH);
    }
    if (IsColt(gWanted) && _gColt != gWanted) {
      _gLastRevolver = _gColt;
      _strSlot = CTString(0, "%s at once (Q)", _astrGun[_gColt]);
      feel::Play(feel::SND_WEAPONSWITCH);   // (its GunControl's click, as on any swap)
    }
  }
  if (gAsk != G_NONE) {
    _gAsked = gAsk;
    _tmSwitchAsked = _pTimer->CurrentTick();
    _ctAsked = 0;
    _strSlot = CTString(0, "%s asked (%s)", _astrGun[gAsk], b1 ? "1" : b2 ? "2" : b3 ? "3" : b4 ? "4" : bX ? "X" :
      bQ ? "Q" : "a variant key");
  }
  if (_gAsked == G_NONE) return;
  // (his group's other weapon - the grenade launcher on 5, the sniper on 6 - isn't ours: his number again)
  const BOOL bSameGroup = GroupOf(gWanted) == GroupOf(_gAsked);
  // (the railcannon on his sniper: its group the flamer's too - his sniper itself wanted)
  if (bSameGroup && (gWanted == _gAsked || (IsRail(_gAsked) ? IsRail(gWanted) : !IsRockets(_gAsked)))) {
    // (a colt in his hand: the variant asked for, ours - a shotgun the same)
    if (IsColt(_gAsked)) _gColt = _gAsked;
    if (IsShotgun(_gAsked)) _gShotgun = _gAsked;
    if (IsNail(_gAsked)) _gNail = _gAsked;
    if (IsRail(_gAsked)) _gRail = _gAsked;
    _strSlot = CTString(0, "%s taken", _astrGun[_gAsked]);
    _gAsked = G_NONE;
    _bSlotSent = FALSE;
    return;
  }
  // (not his to give - not picked up, no ammo: given up after a few tries)
  if (++_ctAsked > 8) {
    _strSlot = CTString(0, "%s not available", _astrGun[_gAsked]);
    _gAsked = G_NONE;
    _bSlotSent = FALSE;
    return;
  }
  // (one plane - the owner's: put in his hand at once, while he's idle with his own)
  if (SwitchNow(pw, SamWeaponFor(pw, _gAsked))) {
    if (IsColt(_gAsked)) _gColt = _gAsked;
    if (IsShotgun(_gAsked)) _gShotgun = _gAsked;
    if (IsNail(_gAsked)) _gNail = _gAsked;
    if (IsRail(_gAsked)) _gRail = _gAsked;
    // (his colt and double colt are our variants' - his wanted one's change isn't his own colt key's)
    _iWantedWas = player::PropIndex(pw, PW_WANTED, 0);
    _strSlot = CTString(0, "%s taken at once", _astrGun[_gAsked]);
    _gAsked = G_NONE;
    _bSlotSent = FALSE;
    return;
  }
  // every other tick: a new press of his group's number
  if (!_bSlotSent) pa.pa_ulButtons = (pa.pa_ulButtons & ~ulMask) | ((ULONG)GroupOf(_gAsked) << iShift);
  _bSlotSent = !_bSlotSent;
};

// our gun in hand for Sam's: the viewmodel's (the cannon: Sam's own model, drawn by us where he holds it - ULTRAKILL's bob)
static Gun _gShown = G_NONE;
static void ShowGun(CEntity *pw, Gun g) {
  // (an alternative revolver drawn again before its cocking: its slow pick-up, cocked 0.8985 s in)
  const BOOL bSlow = Alt(g) && AltVariant(g) >= 0 && _afAltPickup[AltVariant(g)] > 0.0f;
  if (g != _gShown && bSlow) {
    _tmAltClick = gametime::After(_pTimer->CurrentTick(), 0.8985f);
    _iAltClick = AltVariant(g);
  } else if (g != _gShown && (!Alt(g) || AltVariant(g) != _iAltClick)) {
    // (put away before its cocking: none)
    _tmAltClick = -1.0f;
  }
  _gShown = g;
  viewmodel::SetSlowPickup(bSlow);
  viewmodel::SetInHand(g == G_REVOLVER ? (Alt(g) ? 8 : 1) : g == G_MARKSMAN ? (Alt(g) ? 9 : 2) :
    g == G_SHOTGUN ? (ShotAlt(g) ? 14 : 4) : g == G_SHARP ? (Alt(g) ? 10 : 5) : g == G_PUMP ? (ShotAlt(g) ? 15 : 6) :
    g == G_SAW ? (ShotAlt(g) ? 16 : 7) : g == G_NAILMAG ? (NailAlt(g) ? 17 : 11) : g == G_NAILHEAT ? (NailAlt(g) ? 18 : 12) :
    g == G_NAILZAP ? (NailAlt(g) ? 19 : 13) : g == G_RAILE ? 20 : g == G_RAILS ? 21 : g == G_RAILM ? 22 : 0);
  // (Sam's own models of slot 4 - the cannon, the rocket launcher, the flamer: drawn by us where he holds them, D-033)
  const INDEX iSamGun = g == G_CANNON ? 1 : g == G_ROCKET ? 2 : g == G_FLAMER ? 3 : 0;
  viewmodel::SetCannon(iSamGun > 0 ? pw->en_ulID : 0, iSamGun);
};

// (a variant key on the gun in hand - ULTRAKILL's SwitchWeapon to the variant it holds: its GameObject's SetActive off and
// on, OnDisable then OnEnable - what a swap off it and back leaves, in no time: its charges let go (the Piercer's, the
// Sharpshooter's, the saw, the railcannon's, the cannon's), its draw (PickUp; Sam's Activate on slot 4), the switch's
// click and its wait before a shot (the action's swap - _gHeldWas), the Marksman's throw ready at once - the speedrunners'
// coin spam)
static void Redraw(CEntity *pw, Gun g, INDEX iSam) {
  _bRedraw = FALSE;
  if (g == G_NONE) return;
  ChargeOff();
  sharp::Away();
  saw::Away();
  rail::Away();
  cannon::Away();
  _gShown = G_NONE;
  viewmodel::Redraw();
  ShowGun(pw, g);
  PlayDraw(pw, iSam);
  _gHeldWas = G_NONE;
  feel::Play(feel::SND_WEAPONSWITCH);
  _ctRedraws++;
  US_LOG(SB_TAG " %s drawn again (a variant key)\n", _astrGun[g]);
};

// Each frame before the view's drawn: Sam's gun as it is now - his weapon changes inside a tick, the filter sees it only
// at the next one (up to 50 ms of his own model drawn: his colt after a load, his shotgun after the cannon - the owner)
INDEX us_bViewSync = TRUE;

static CEntity *ViewWeapons(CEntity *pen) {
  if (!_bReady || !us_bWeapons || pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) return NULL;
  if (player::PropEntity(pen, player::PROP_CAMERA) != NULL) return NULL;
  return player::PropEntity(pen, PROP_WEAPONS);
};

void SyncView(CEntity *pen) {
  CEntity *pw = us_bViewSync ? ViewWeapons(pen) : NULL;
  if (pw != NULL) ShowGun(pw, GunFor(player::PropIndex(pw, PW_CURRENT, 0)));
};

INDEX ViewNow(CEntity *pen) {
  CEntity *pw = ViewWeapons(pen);
  if (pw == NULL) return -1;
  const Gun g = GunFor(player::PropIndex(pw, PW_CURRENT, 0));
  if (IsShotgun(g) && ShotAlt(g)) return g == G_SHOTGUN ? 14 : g == G_PUMP ? 15 : 16;
  if (IsNail(g) && NailAlt(g)) return g == G_NAILMAG ? 17 : g == G_NAILHEAT ? 18 : 19;
  return g == G_REVOLVER ? 1 : g == G_MARKSMAN ? 2 : g == G_SHOTGUN ? 4 : g == G_SHARP ? 5 : g == G_PUMP ? 6 :
    g == G_SAW ? 7 : g == G_NAILMAG ? 11 : g == G_NAILHEAT ? 12 : g == G_NAILZAP ? 13 : g == G_RAILE ? 20 :
    g == G_RAILS ? 21 : g == G_RAILM ? 22 : g == G_CANNON ? 100 :
    g == G_ROCKET ? 101 : g == G_FLAMER ? 102 : 0;
};

// --- Sam's sniper zoom never on (TSE): the railcannon on his sniper (Rail.h) has none - ULTRAKILL's has no zoom. His USE
// key and "USE or Netricsa" (the right mouse button often - V1's alternate fire) send Sam PLACT_SNIPER_USE as well, and
// his sniper in hand Sam's UsePressed zoomed in when there was nothing to use: its FOV in place of ours, his mouse slowed
// by its m_fSniperFOV / m_fSniperMaxFOV, the mouse wheel its zoom - and kept to the next time his sniper came (the owner,
// 2026-12-01: "it breaks the FOV and is remembered across a swap... Sam's own sniper zoom must go too"). Its keys taken
// out, his USE with the sniper in hand too when nothing's there to use (switches.UsableAhead); on all the same - a save
// from before, a message read already ahead of him - off at once (Player.es's own: EWeaponChanged's), its sound silenced.
INDEX us_bNoSniperZoom = TRUE;
#if SE1_GAME != SS_TFE
static const ULONG PLACT_SNIPER_ZOOMIN = 1UL << 10, PLACT_SNIPER_ZOOMOUT = 1UL << 11, PLACT_SNIPER_USE = 1UL << 12;
static const ULONG PL_FLAGS = (401UL << 8) | 7;              // CPlayer.m_ulFlags
static const ULONG PL_SNIPERZOOMSOUND = (401UL << 8) | 79;   // its m_soSniperZoom
static const ULONG PLF_ISZOOMING = 1UL << 10;
static const ULONG PW_SNIPERFOV = (402UL << 8) | 24, PW_SNIPERFOVLAST = (402UL << 8) | 28;
static const ULONG PW_SNIPERMAXFOV = (402UL << 8) | 233, PW_SNIPING = (402UL << 8) | 236;
#endif
static ULONG _ctZoomKeys = 0, _ctZoomUses = 0, _ctZoomsUndone = 0;
static ULONG _ulZoomKeysOld = 0;

static void NoSniperZoom(CEntity *pen, CEntity *pw, CPlayerAction &pa) {
#if SE1_GAME != SS_TFE
  if (!us_bNoSniperZoom) return;
  const ULONG ulKeys = pa.pa_ulButtons & (PLACT_SNIPER_ZOOMIN | PLACT_SNIPER_ZOOMOUT | PLACT_SNIPER_USE);
  if (ulKeys & ~_ulZoomKeysOld) _ctZoomKeys++;
  _ulZoomKeysOld = ulKeys;
  pa.pa_ulButtons &= ~(PLACT_SNIPER_ZOOMIN | PLACT_SNIPER_ZOOMOUT | PLACT_SNIPER_USE);
  if ((pa.pa_ulButtons & PLACT_USE) && player::PropIndex(pw, PW_CURRENT, 0) == W_SNIPER && !switches::UsableAhead(pen)) {
    pa.pa_ulButtons &= ~PLACT_USE;
    _ctZoomUses++;
  }
  BOOL *pbSniping = (BOOL *)player::Prop(pw, PW_SNIPING);
  ULONG *pulFlags = (ULONG *)player::Prop(pen, PL_FLAGS);
  if (!((pbSniping != NULL && *pbSniping) || (pulFlags != NULL && (*pulFlags & PLF_ISZOOMING)))) return;
  if (pbSniping != NULL) *pbSniping = FALSE;
  if (pulFlags != NULL) *pulFlags &= ~PLF_ISZOOMING;
  const FLOAT fMax = player::PropFloat(pw, PW_SNIPERMAXFOV, 90.0f);
  FLOAT *pfFov = (FLOAT *)player::Prop(pw, PW_SNIPERFOV), *pfFovLast = (FLOAT *)player::Prop(pw, PW_SNIPERFOVLAST);
  if (pfFov != NULL) *pfFov = fMax;
  if (pfFovLast != NULL) *pfFovLast = fMax;
  CSoundObject *pso = (CSoundObject *)player::Prop(pen, PL_SNIPERZOOMSOUND);
  if (pso != NULL) pso->Stop();
  _ctZoomsUndone++;
  US_LOG(SB_TAG " weapons: Sam's sniper zoom found on - off again\n");
#endif
};

static CTString ZoomStatus(void) {
#if SE1_GAME != SS_TFE
  CEntity *pen = player::Local();
  CEntity *pw = pen != NULL ? player::PropEntity(pen, PROP_WEAPONS) : NULL;
  return CTString(0, "sniper zoom %s: %u presses of its keys taken out, %u USEs with nothing to use, %u times found on; "
    "Sam's sniping %d, zooming %d, its FOV %.1f", us_bNoSniperZoom ? "kept off" : "Sam's", _ctZoomKeys, _ctZoomUses,
    _ctZoomsUndone, pw != NULL ? player::PropIndex(pw, PW_SNIPING, -1) : -1,
    pen != NULL ? (player::PropIndex(pen, PL_FLAGS, 0) & PLF_ISZOOMING) != 0 : -1,
    pw != NULL ? player::PropFloat(pw, PW_SNIPERFOV, -1.0f) : -1.0f);
#else
  return "sniper zoom: none (TFE)";
#endif
};

static void Filter(CEntity *pen, CPlayerAction &pa) {
  if (!_bReady || !us_bWeapons || !(pen->GetFlags() & ENF_ALIVE)) {
    viewmodel::SetInHand(0);
    viewmodel::SetCannon(0);
    return;
  }
  CEntity *pw = player::PropEntity(pen, PROP_WEAPONS);
  if (pw == NULL) return;
  NoSniperZoom(pen, pw, pa);
  AltCocking();
  // (his weapon change's animations sped up: his models' put-down and bring-up - m_moWeapon, m_moWeaponSecond)
  SpeedUpSwitch((CModelObject *)player::Prop(pw, (402UL << 8) | 25));
  SpeedUpSwitch((CModelObject *)player::Prop(pw, (402UL << 8) | 26));
  // (a level's cutscene - his camera on: fire is Sam's, to skip it - the owner couldn't, our revolver took it)
  if (player::PropEntity(pen, player::PROP_CAMERA) != NULL) return;
  const INDEX iSam = player::PropIndex(pw, PW_CURRENT, 0);
  const Gun g = GunFor(iSam);
  ShowGun(pw, g);
  if (g != G_SHARP) sharp::Away();
  if (g != G_SAW) saw::Away();
  if (!IsRail(g)) rail::Away((pa.pa_ulButtons & PLACT_FIRE) != 0);
  Slots(pw, pa);
  if (_bRedraw) Redraw(pw, g, iSam);
  DrawOver(pw);
  // (the shop's screen under the crosshair: fire its click, not the gun's - Shop.h)
  shop::OnAction(pen, pa);
  // ULTRAKILL's switch: a click as the gun in hand changes (its GunControl's sound)
  const INDEX iWanted = player::PropIndex(pw, PW_WANTED, 0);
  if (iWanted != _iLastWanted) {
    if (_iLastWanted >= 0) feel::Play(feel::SND_WEAPONSWITCH);
    _iLastWanted = iWanted;
  }
  // the alternate fire's key: V1's (Keys.h - in front, playing; tests ignore the real one), or the test hook
  // (in the shop's zone the gun's put away - its GunControl.NoWeapon: nothing of it fires, nothing of it charges)
  // (a tap since the last tick counts as held in this one: quicker than a tick, or in a time stop - Keys.h)
  const BOOL bShopping = shop::InZone();
  keys::WatchAlt(us_iKeyAlt);
  FLOAT atmAlt[keys::ALT_PRESSES];
  INDEX ctAlt = 0;
  const BOOL bAltTap = keys::TakeAltPress(atmAlt, &ctAlt);
  const BOOL bAlt = !bShopping && (us_iTestAlt > 0 || keys::Down(us_iKeyAlt) || bAltTap);
  if (us_iTestAlt > 0) us_iTestAlt--;
  const BOOL bAltPress = bAlt && !_bAltOld;
  _bAltOld = bAlt;
  // (slot 4's flamethrower - D-033: its fire Sam's own; its alternate fire ours, ULTRAKILL's gasoline - Gasoline.h)
  if (g == G_FLAMER && gasoline::us_bGasoline) {
    if (bAlt) pa.pa_ulButtons &= ~(PLACT_USE | PLACT_COMPUTER);
    FLOAT3D vEyes, vDir;
    Eyes(pen, vEyes, vDir);
    // (slot 4's one cooldown, ULTRAKILL's three rocket launchers': the napalm only while it's under 0.5 s - a rocket or a
    // cannonball fired half a second before at least. D-074: the owner's "do as you think" for slot 4)
    const BOOL bCool = _tmRocketReady - _pTimer->CurrentTick() < 0.5f ||
      _tmRocketReady > _pTimer->CurrentTick() + ROCKET_RATE + 0.05f;
    gasoline::Spray(pen, vEyes, vDir, bAlt && bCool && iSam == player::PropIndex(pw, PW_WANTED, 0));
  }
  // (its overheating - 2 s of its flames, the Jackhammer's 7 s cooldown: Flamer.h. Its flames seen by his weapons' last
  // flame - PlayerWeapons.es m_penFlame)
  if (g == G_FLAMER) flamer::OnAction(pen, pa, player::PropEntity(pw, PW_FLAME));
  if (g == G_FLAMER && player::PropIndex(pw, PW_FIRING, 0)) {
    _ctSamFiring++;
    dualwield::Echo(EchoFlame);
  }
  if (g == G_NONE || g == G_FLAMER || bShopping) {
    if (bShopping) {
      pa.pa_ulButtons &= ~(PLACT_FIRE | PLACT_RELOAD);
      sharp::Away();
      saw::Away();
    }
    // (a shotgun put away for it: its core's charge let go, its pumps gone - as the draw below does)
    if (IsShotgun(_gHeldWas) && !ShotAlt(_gHeldWas)) {
      PumpOff();
      _bCoreCharging = FALSE;
      viewmodel::SetShake(0.0f);
      feel::Loop(feel::SND_SHOTGUNCHARGE, FALSE);
    }
    // (the gun back from the flamer, or out of the shop's zone - drawn: its OnEnable, its draw's readiness. Ours kept the
    // last gun's state through both - the audit's item 3)
    _gHeldWas = bShopping ? G_NONE : g;
    _iLastSam = iSam;
    ChargeOff();
    return;
  }
  // Sam's own firing and reloading are out; the right mouse button doesn't use or open Netricsa
  // (the time gone back - a save loaded: no wait left from before it. Past the longest wait there is - an alternative
  // revolver's slow pick-up, 1.15 s: at 1 s this took that one off the tick after it was set)
  if (_tmFireReady > _pTimer->CurrentTick() + 1.5f) _tmFireReady = 0.0f;
  if (_tmGunReady > _pTimer->CurrentTick() + 1.5f) _tmGunReady = 0.0f;
  // another gun in hand - drawn. ULTRAKILL's SwitchWeapon has no wait of its own: each gun is ready by its own draw clip
  // (D-074, "all pauses as ULTRAKILL, no exceptions"; the audit's item 3): the revolvers' PickUp, the shotguns' Equip
  // (0.4379 s - their core not gated), the nailguns' CanShoot (Nailgun.cpp), the rocket launcher's cooldown no less than
  // 0.25 s; the Jackhammer its own pull-out (Hammer.cpp), the railcannon and the cannon none (the owner, 2026-10-26: "the
  // railgun must fire the moment it's drawn"). The last gun's waits go with it
  if (g != _gHeldWas) {
    const FLOAT fDrawn = _pTimer->CurrentTick();
    _tmFireReady = _tmGunReady = 0.0f;
    _tmDrawn = fDrawn;
    dualwield::TestDrawn(_astrGun[g]);
    _bAltThroughDraw = bAlt;
    _bFireThroughDraw = (pa.pa_ulButtons & PLACT_FIRE) != 0;
    if (IsColt(g)) {
      _tmGunReady = gametime::After(fDrawn, Alt(g) ? ALT_DRAW_READY : REV_DRAW_READY);
      // (its shootReady back at once - OnEnable's shootCharge 100: the last shot's 0.514 s gone with the swap)
      _atr[g].fNext = 0.0f;
    }
    // (the Marksman drawn: its throw ready at once - its OnEnable; ours kept the last throw's 0.21 s through a swap)
    if (g == G_MARKSMAN) coins::Drawn();
    // (an alternative revolver drawn again before its cocking - its slow pick-up (ShowGun): not ready till its ReadyGun.
    // Ours fired 0.3 s on: three of them swapped round shot each the moment it came - the tester's "spammed, an enormous
    // damage", 2026-11-04)
    if (Alt(g) && AltVariant(g) >= 0 && _afAltPickup[AltVariant(g)] > 0.0f) {
      _tmGunReady = gametime::After(fDrawn, ALT_SLOW_READY);
      _ctSlowPickups++;
    }
    // (the rocket launcher: its cooldown carried - falling while it was away - no less than 0.25 s, its OnEnable)
    if (g == G_ROCKET) _tmRocketReady = Max(_tmRocketReady, gametime::After(fDrawn, 0.25f));
    // (the shotgun swap: drawn again, its reload left behind - its Equip's ReadyGun 0.4379 s for the left button, the pump
    // and the saw (the Jackhammers their own); a core held let go)
    if (IsShotgun(g) || IsShotgun(_gHeldWas)) {
      _tmShotgunReady = IsShotgun(g) && !ShotAlt(g) ? gametime::After(fDrawn, 0.4379f) : 0.0f;
      _tmShotgunClick = _tmShotgunHeat = 0.0f;
      PumpOff();
      _bCoreCharging = FALSE;
      // (its resettingCores off - Shotgun.OnEnable: the next core 0.5 s after the last one's throw, not its clip's
      // ReadyGun; its sinceLastCore counts on while it's put away)
      const FLOAT tmCoreSoonest = gametime::After(_tmCoreThrown, 0.5f);
      if (_tmCoreReady > tmCoreSoonest) _tmCoreReady = tmCoreSoonest;
      viewmodel::SetShake(0.0f);
      feel::Loop(feel::SND_SHOTGUNCHARGE, FALSE);
    }
    // (how long the switch took, from the key - the owner: "slow after the alternate fire")
    if (_tmSwitchAsked > 0.0f) {
      US_LOG(SB_TAG " switch: %s in hand %.2f s after its key\n", _astrGun[g], _pTimer->CurrentTick() - _tmSwitchAsked);
      _tmSwitchAsked = -1.0f;
    }
    _gHeldWas = g;
  }
  const BOOL bFireHeld = (pa.pa_ulButtons & PLACT_FIRE) != 0;
  const BOOL bFire = bFireHeld && _pTimer->CurrentTick() >= _tmFireReady;
  pa.pa_ulButtons &= ~(PLACT_FIRE | PLACT_RELOAD);
  if (bAlt) pa.pa_ulButtons &= ~(PLACT_USE | PLACT_COMPUTER);
  // switching: the new gun is drawn first
  if (iSam != player::PropIndex(pw, PW_WANTED, 0)) {
    ChargeOff();
    sharp::Away();
    return;
  }
  _iLastSam = iSam;
  const FLOAT fNow = _pTimer->CurrentTick();
  if (g == G_CANNON) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    // (its button held from before the draw waits 0.25 s - the S.R.S.'s; a ball fired: slot 4's one cooldown a second,
    // the rockets after it wait that out - RocketLauncher.ShootCannonball's cooldown = rateOfFire. D-074)
    if (cannon::OnFire(pen, pw, bFire && !HeldThroughDraw(_bFireThroughDraw, bFire, fNow))) {
      _tmRocketReady = Max(_tmRocketReady, gametime::After(fNow, ROCKET_RATE));
    }
    return;
  }
  // a shotgun's Jackhammer (Hammer.h): its swing on fire, its alternate fire held
  if (IsShotgun(g) && ShotAlt(g)) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    FLOAT3D vEyes, vDir;
    Eyes(pen, vEyes, vDir);
    hammer::Tick(pen, g == G_SHOTGUN ? 0 : g == G_PUMP ? 1 : 2, bFire, bAlt, vEyes, vDir);
    return;
  }
  // (Core Eject's core and Sawed-On's saw: a right button held from before the draw waits 0.25 s - the audit's B5)
  if (g == G_SHOTGUN) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    Shotgun(pen, bFire, bAlt && !HeldThroughDraw(_bAltThroughDraw, bAlt, fNow), fNow);
    return;
  }
  if (g == G_PUMP) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    Pump(pen, bFire, bAlt, fNow);
    return;
  }
  // Sawed-On (Saw.h): its right button the saw - sawing, thrown as it's let go; its left Core Eject's pellets (not while
  // it saws)
  if (g == G_SAW) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    if (_tmShotgunReady > fNow + 5.0f) _tmShotgunReady = 0.0f;
    BOOL bThrown = FALSE;
    const BOOL bSawing = saw::OnHold(pen, bAlt && !HeldThroughDraw(_bAltThroughDraw, bAlt, fNow),
      fNow + 0.001f >= _tmShotgunReady, &bThrown);
    if (bThrown) {
      // (its FireNoReload: the gun ready again at once - ULTRAKILL's ShootSaw sets it so)
      _tmShotgunReady = fNow;
    }
    // (its pellets fire while it saws too - ULTRAKILL's Update checks Fire1 first; the saw goes on, its force waiting for
    // the gun - the Fire clip's ReadyGun)
    (void)bSawing;
    Shotgun(pen, bFire && !bThrown, FALSE, fNow);
    saw::Meter();
    return;
  }
  // the railcannon (Rail.h): its fire's press (full only), its alternate fire held - the zoom
  if (IsRail(g)) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    FLOAT3D vEyes, vDir;
    Eyes(pen, vEyes, vDir);
    rail::Tick(pen, g == G_RAILE ? rail::V_ELECTRIC : g == G_RAILS ? rail::V_SCREW : rail::V_MALICE, bFire, bAlt, vEyes,
      vDir);
    return;
  }
  // the nailgun (Nailgun.h): its fire held, its alternate fire's press
  if (IsNail(g)) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    FLOAT3D vEyes, vDir;
    Eyes(pen, vEyes, vDir);
    nailgun::Tick(pen, g == G_NAILMAG ? nailgun::V_MAGNET : g == G_NAILHEAT ? nailgun::V_HEAT : nailgun::V_ZAP, NailAlt(g),
      bFire, bAltPress, vEyes, vDir);
    return;
  }
  if (g == G_ROCKET) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    // (its alternate fire on each press: its rockets frozen or let go - Freezeframe)
    if (bAltPress) rockets::ToggleFreeze();
    // (the time gone back - a save loaded: further off than its rateOfFire, the longest it waits)
    if (_tmRocketReady > fNow + ROCKET_RATE + 0.05f) _tmRocketReady = 0.0f;
    if (bFire && fNow >= _tmRocketReady) {
      FLOAT3D vEyes, vDir;
      Eyes(pen, vEyes, vDir);
      rockets::Fire(pen, vEyes, vDir);
      dualwield::Echo(EchoRocket);
      // (its rateOfFire: one a second; Sam's model's fire animation)
      _tmRocketReady = gametime::After(fNow, ROCKET_RATE);
      CModelObject *pmo = (CModelObject *)player::Prop(pw, (402UL << 8) | 25);
      if (pmo != NULL && pmo->GetData() != NULL) pmo->PlayAnim(ROCKETLAUNCHER_ANIM_FIRE, 0);
    }
    return;
  }
  // the Sharpshooter (Sharp.h): its twirl on the right button, its sharp beam let go charged (or on the left button);
  // the left button else the revolver's plain shot - not while it twirls
  // (the revolvers' gunReady: drawn - its PickUp's ReadyGun; after a charged or sharp beam - its ChargeShoot's)
  const BOOL bGunReady = fNow + 0.001f >= _tmGunReady;
  if (g == G_SHARP) {
    ChargeOff();
    BOOL bShot = FALSE;
    const BOOL bReady = bGunReady && fNow >= _tmFireReady && fNow + 0.001f >= _atr[g].fNext;
    sharp::SetAlt(Alt(G_SHARP));
    const BOOL bTook = sharp::OnHold(pen, pw, bFireHeld, bAlt, bGunReady, bReady, &bShot);
    // (its screen: its three charges - rev2charge, 100 a charge)
    viewmodel::SetCoins(sharp::Reserve() / 100.0f);
    if (bShot) {
      // (as the Piercer's charged beam: the trigger back 0.5 s on, the gun ready at its ChargeShoot's ReadyGun; the
      // alternative's plain shot its own Shoot's 1.19 s; Sam's flare and recoil)
      FireNotBefore(gametime::After(fNow, 0.5f));
      _tmGunReady = Max(_tmGunReady, gametime::After(fNow, REV_BEAM_READY));
      _atr[g].fNext = gametime::After(fNow, Alt(g) ? RevolverRules(g).fCooldown : 0.5f);
      if (_pSetFlare != NULL) (pw->*_pSetFlare)(0, FLARE_ADD);
      if (_pDoRecoil != NULL) (pw->*_pDoRecoil)();
      if (_pSpawnRangeSound != NULL) (pw->*_pSpawnRangeSound)(50.0f);
    }
    if (!bTook && !sharp::Twirling() && gunrules::Pull(_atr[g], RevolverRules(g), bFire && bGunReady, fNow)) {
      Shoot(pen, pw, iSam, RevolverRules(g));
      dualwield::Echo(EchoShoot, iSam, g);
    }
    return;
  }
  // (the Piercer's plain shot not while its alternate fire charges - its !chargingPierce, as of the last tick: let go
  // early, the next tick's shot fires; ULTRAKILL's 0.25 s wait of ours gone - D-074)
  if (gunrules::Pull(_atr[g], RevolverRules(g), bFire && bGunReady && !(g == G_REVOLVER && _ch.bCharging), fNow)) {
    Shoot(pen, pw, iSam, RevolverRules(g));
    dualwield::Echo(EchoShoot, iSam, g);
  }
  // the Marksman's alternate fire: a coin on each press (Coins.h: 4 charges, one back every 4 s)
  if (g == G_MARKSMAN) {
    ChargeOff();
    viewmodel::SetCharge(-1.0f, 0);
    viewmodel::SetCoins(coins::Charges());
    // (each press since the last tick at its own moment, as ULTRAKILL's frame takes it: the first one ready by then
    // throws; a test's press - now. The arm's CoinFlip as it goes, unless it's punching - ULTRAKILL's punch.CoinFlip -
    // or Dual Wield's on: its forceNoHold keeps the arm out of it (a third arm flipped the coins beside the two guns -
    // the tester, 2026-11-04; a punch still brings it, as ULTRAKILL's)
    BOOL bThrown = FALSE;
    if (!bShopping && ctAlt > 0) {
      for (INDEX i = 0; i < ctAlt && !bThrown; i++) bThrown = coins::Throw(pen, atmAlt[i]);
    } else if (bAltPress) {
      bThrown = coins::Throw(pen, _pTimer->CurrentTick());
    }
    if (bThrown && fist::Ready() && dualwield::Copies() == 0) viewmodel::PlayFist("CoinFlip");
    return;
  }
  // the Piercer's alternate fire (Revolver.Update, gunVariation 0): charging only with the gun and its trigger ready, up
  // 175 a second, down as fast let go - a hold again goes on from what's left; full - let go or the left button, the
  // charged beam
  const BOOL bPierceReady = bGunReady && fNow >= _tmFireReady && fNow + 0.001f >= _atr[g].fNext;
  const gunrules::ChargeEvent eCharge = gunrules::Hold(_ch, PiercerRules(), bAlt, bFire, bPierceReady, fNow,
    _pTimer->TickQuantum);
  {
    // (on the gun: the glow by its charge - charging or falling; the battery low after a beam, mid halfway through the
    // cooldown, full)
    const FLOAT fLeft = Max(_ch.fNext - fNow, 0.0f) / PiercerRules().fCooldown;
    viewmodel::SetCharge(_ch.bCharging || _ch.fValue > 0.0f ? Min(_ch.fValue / 100.0f, 1.0f) : -1.0f,
      fLeft > 0.5f ? 2 : fLeft > 0.0f ? 1 : 0);
    // (its ChargeEffect's light at the muzzle: blue, its range the charge x 0.01 - 1 u at a full one - on while there's any
    // charge, falling too (Revolver.Update). Ours stood 5 u, the prefab's own, which the code sets over each frame, and
    // was out as soon as it was let go - 2026-12-02)
    if (_ch.fValue > 0.0f) {
      const FLOAT fRange = Max(_ch.fValue * 0.01f, 0.05f);
      if (_hChargeLight == 0) {
        _hChargeLight = lights::Flash(beams::Muzzle(pen), 0.0f, 0.628f, 1.0f, fRange, 20.0f, lights::F_NONE, 0.0f, 10.0f);
      } else {
        lights::Move(_hChargeLight, beams::Muzzle(pen));
        lights::SetRange(_hChargeLight, fRange);
      }
    } else if (_hChargeLight != 0) {
      lights::Kill(_hChargeLight);
      _hChargeLight = 0;
    }
  }
  // (its sounds, as Revolver.Update has them. The charge's loop rises with it and falls with it let go (ChargeHeard). Its
  // screen's: a beam fired, its battery filling - the chargingSound, a loop, the alternative's at pitch 0.5; full - the
  // chargedSound once, also as it's drawn with it filled while it was away, and drawn first in a level (its Start).
  // Nothing at the hold's start, nothing as the hold is full. Ours had them by their names alone till 2026-12-02: the
  // charging one at the hold's start, the charged one at a full hold, the charge's loop flat)
  feel::Loop(feel::SND_PIERCECHARGE, _ch.fValue > 0.0f);
  ChargeHeard();
  if (fNow + 0.001f < _ch.fNext) {
    _bBatteryTold = FALSE;
  } else if (!_bBatteryTold) {
    _bBatteryTold = TRUE;
    feel::Loop(feel::SND_REVOLVERCHARGING, FALSE);
    feel::PlayAt(feel::SND_REVOLVERCHARGED, 1.0f, 1.0f + 0.1f * rand() / RAND_MAX);
  }
  switch (eCharge) {
    case gunrules::CH_CANCEL:
      // (let go early: nothing fires, nothing waits - the plain shot the tick after; its charge kept, falling. Ours waited
      // 0.25 s (the owner, 2026-10-19: "charge, let go, and a plain shot at once") - ULTRAKILL's none, D-074)
      _ctCancelled++;
      US_LOG(SB_TAG " piercer: let go before it charged (%.0f left)\n", _ch.fValue);
      break;
    case gunrules::CH_FIRE:
      feel::Loop(feel::SND_REVOLVERCHARGING, TRUE);
      feel::Tune(feel::SND_REVOLVERCHARGING, 1.0f, Alt(G_REVOLVER) ? 0.5f : 1.0f);
      ShootPierce(pen, pw);
      dualwield::Echo(EchoPierce, iSam);
      // (ULTRAKILL's: its trigger's charge from 0 at 200 a second - a plain shot 0.5 s on; the gun ready at its
      // ChargeShoot's ReadyGun)
      FireNotBefore(gametime::After(fNow, 0.5f));
      _tmGunReady = Max(_tmGunReady, gametime::After(fNow, REV_BEAM_READY));
      break;
    default: break;
  }
};

template<class Type> static BOOL Find(Type &pfn, const char *strSymbol) {
  StructPtr ptr(ClassicsCore_GetEntitiesSymbol(strSymbol));
  if (ptr.iAddress == NULL) return FALSE;
  pfn = ptr(Type());
  return TRUE;
};

BOOL Init(void) {
  _bReady = Find(_pFireMachineBullet, "?FireMachineBullet@CPlayerWeapons@@QAEXMMMMMM@Z");
  Find(_pDoRecoil, "?DoRecoil@CPlayerWeapons@@QAEXXZ");
  Find(_pSpawnRangeSound, "?SpawnRangeSound@CPlayerWeapons@@QAEXM@Z");
  Find(_pSetFlare, "?SetFlare@CPlayerWeapons@@QAEXJJ@Z");
  Find(_pSetWeaponModel, "?SetCurrentWeaponModel@CPlayerWeapons@@QAEXXZ");
  Find(_pPlayDefaultAnim, "?PlayDefaultAnim@CPlayerWeapons@@QAEXXZ");
  Reset();
  if (_bReady) movement::SetActionFilter(&Filter);
  else CPrintF(SB_TAG " Sam's weapon functions aren't in the Entities library: Sam's guns stay\n");
  return _bReady;
};

void Reset(void) {
  for (INDEX i = 0; i < G_COUNT; i++) _atr[i].fNext = 0.0f;
  _abm.clear();
  _tmBeamsLast = -1.0f;
  sharp::Reset();
  saw::Reset();
  PumpOff();
  _tmFireReady = _tmGunReady = 0.0f;
  // (and the rocket launcher's and the core's: a save loaded takes the game's time back, these waited "in the future" -
  // 02.12: a rocket fired 2 s before a load, the launcher dead for 3 s after it; a checkpoint's restart the same)
  _tmRocketReady = _tmCoreReady = _tmShotgunReady = 0.0f;
  _tmShotgunClick = _tmShotgunHeat = -1.0f;
  _tmCoreThrown = -1000.0f;
  _tmDrawn = -1000.0f;
  _bAltThroughDraw = _bFireThroughDraw = FALSE;
  _gHeldWas = G_NONE;
  ChargeOff();
  _ch.fNext = 0.0f;
  _iLastSam = -1;
};

INDEX Owned(CEntity *pen) {
  // (ULTRAKILL's gc's weapons, every variant a weapon: Sam's colt the Piercer and the Sharpshooter, his double colt the
  // Marksman; either shotgun the three shotguns; slot 4's each its own)
  if (!_bReady || !us_bWeapons || pen == NULL) return 0;
  CEntity *pw = player::PropEntity(pen, PROP_WEAPONS);
  if (pw == NULL) return 0;
  const INDEX iAvail = player::PropIndex(pw, PW_AVAILABLE_, 0);
  INDEX ct = 0;
  if (iAvail & (1 << (W_COLT - 1))) ct += sharp::us_bSharp ? 2 : 1;
  if (iAvail & (1 << (W_DOUBLECOLT - 1))) ct++;
  if (us_bShotgun && (iAvail & ((1 << (W_SINGLESHOTGUN - 1)) | (1 << (W_DOUBLESHOTGUN - 1))))) ct += 3;
  if (nailgun::us_bNailgun && (iAvail & ((1 << (W_TOMMYGUN - 1)) | (1 << (W_MINIGUN - 1))))) ct += 3;
  if (rail::us_bRail && Has(pw, G_RAILE)) ct += 3;
  for (INDEX g = G_CANNON; g <= G_FLAMER; g++) {
    if (g == G_CANNON || g == G_ROCKET || g == G_FLAMER) ct += Has(pw, (Gun)g) ? 1 : 0;
  }
  return ct;
};

BOOL HasRail(CEntity *pen) {
  if (!_bReady || !us_bWeapons || !rail::us_bRail || pen == NULL) return FALSE;
  CEntity *pw = player::PropEntity(pen, PROP_WEAPONS);
  return pw != NULL && Has(pw, G_RAILE);
};

BOOL InHandAlt(void) { return _bReady && us_bWeapons && Alt(GunFor(_iLastSam)); };

CTString InHandName(void) {
  if (!_bReady || !us_bWeapons) return "-";
  const Gun g = GunFor(_iLastSam);
  if (g == G_NONE) return "sam's";
  const BOOL bAlt = (IsShotgun(g) && ShotAlt(g)) || (IsNail(g) && NailAlt(g));
  return CTString(0, "%s%s", g == G_REVOLVER ? "piercer" : _astrGun[g], bAlt ? " alt" : "");
};

INDEX InHand(void) {
  if (!_bReady || !us_bWeapons) return 0;
  const Gun g = GunFor(_iLastSam);
  if (IsShotgun(g) && ShotAlt(g)) return g == G_SHOTGUN ? 13 : g == G_PUMP ? 14 : 15;
  if (IsNail(g) && NailAlt(g)) return g == G_NAILMAG ? 16 : g == G_NAILHEAT ? 17 : 18;
  return g == G_REVOLVER ? 1 : g == G_MARKSMAN ? 2 : g == G_CANNON ? 3 : g == G_SHOTGUN ? 4 : g == G_ROCKET ? 5 :
    g == G_FLAMER ? 6 : g == G_SHARP ? 7 : g == G_PUMP ? 8 : g == G_SAW ? 9 : g == G_NAILMAG ? 10 : g == G_NAILHEAT ? 11 :
    g == G_NAILZAP ? 12 : g == G_RAILE ? 19 : g == G_RAILS ? 20 : g == G_RAILM ? 21 : 0;
};

CTString SamStatus(void) {
  // (his weapon in hand, his napalm - the flamer's fire is his own; our switches put in his hand at once)
  CEntity *pen = player::Local();
  CEntity *pw = pen != NULL ? player::PropEntity(pen, PROP_WEAPONS) : NULL;
  return CTString(0, "sam: weapon %d, napalm %d; %u instant switches; firing %u ticks; %s",
    pw != NULL ? player::PropIndex(pw, PW_CURRENT, 0) : -1, pw != NULL ? player::PropIndex(pw, (402UL << 8) | 48, 0) : -1,
    _ctInstant, _ctSamFiring, ZoomStatus().str_String);
};

CTString Status(void) {
  const FLOAT fCool = Max(_ch.fNext - _pTimer->CurrentTick(), 0.0f);
  return CTString(0, "weapons %s, %s in hand; slots: %s; %u drawn again; %u shots, %u headshots, %u piercer beams (%u let go early), piercer %s; beams %u fired, %u frames drawn; pump charge %d, %u pumps, %u overpumps; alternative %d (%u on through to a second, %u twice on one, %u cockings, %u instant, %u slow pick-ups held, pick-ups %.1f %.1f %.1f); last: %s",
    !_bReady ? "unavailable" : us_bWeapons ? "ULTRAKILL's (the Piercer on the colt, the Marksman on the double colt)" : "Sam's",
    _astrGun[GunFor(_iLastSam)], _strSlot.str_String, _ctRedraws, _ctShots, _ctHeads,
    _ctPierces, _ctCancelled, _ch.bReady ? "charged" : _ch.bCharging ? "charging" : fCool > 0.0f ?
    CTString(0, "cooling %.2f s", fCool).str_String : "ready", beams::Count(), beams::Drawn(), _iPumps, _ctPumps, _ctOverpumps, us_iRevolverAlt, _ctAltPierced, _ctAltTwice, _ctAltClicks, _ctInstaClicks, _ctSlowPickups, _afAltPickup[0], _afAltPickup[1], _afAltPickup[2], _strLast.str_String);
};

void AimAt(CEntity *pen, const char *strArgs) {
  ULONG ulID = 0;
  char strWhere[16] = "body";
  if (pen == NULL) return;
  FLOAT3D vTo;
  CEntity *penT = NULL;
  // (up: ahead and 60 degrees up - tests throw coins high, so they're long in the air)
  // (down: 60 degrees down - a cannonball onto the floor; ahead: level)
  if (strncmp(strArgs, "up", 2) == 0 || strncmp(strArgs, "down", 4) == 0 || strncmp(strArgs, "ahead", 5) == 0) {
    FLOAT3D vEyes0, vDir0;
    Eyes(pen, vEyes0, vDir0);
    FLOAT3D vFlat(vDir0(1), 0.0f, vDir0(3));
    if (vFlat.Length() < 0.01f) vFlat = FLOAT3D(0, 0, -1);
    vFlat.SafeNormalize();
    const FLOAT fUp = strArgs[0] == 'u' ? 1.732f : strArgs[0] == 'd' ? -1.732f : 0.0f;
    vTo = vEyes0 + vFlat + FLOAT3D(0, fUp, 0);
    strcpy(strWhere, strArgs[0] == 'u' ? "up" : strArgs[0] == 'd' ? "down" : "ahead");
  } else if (strncmp(strArgs, "dir ", 4) == 0) {
    // (dir <heading> <pitch>: that way, as us_Where prints them)
    FLOAT fH = 0.0f, fP = 0.0f;
    sscanf(strArgs + 4, "%f %f", &fH, &fP);
    FLOAT3D vEyes0, vDir0, vWay;
    Eyes(pen, vEyes0, vDir0);
    AnglesToDirectionVector(ANGLE3D(fH, fP, 0.0f), vWay);
    vTo = vEyes0 + vWay;
    strcpy(strWhere, "dir");
  } else if (strncmp(strArgs, "coin", 4) == 0) {
    if (!coins::Newest(vTo)) {
      US_LOG(SB_TAG " aim: no coin\n");
      return;
    }
    strcpy(strWhere, "coin");
  } else if (strncmp(strArgs, "core", 4) == 0) {
    if (!shotgun::NewestCore(vTo)) {
      US_LOG(SB_TAG " aim: no core\n");
      return;
    }
    strcpy(strWhere, "core");
  } else if (strncmp(strArgs, "rocket", 6) == 0) {
    if (!rockets::Newest(vTo)) {
      US_LOG(SB_TAG " aim: no rocket\n");
      return;
    }
    strcpy(strWhere, "rocket");
  } else {
    if (sscanf(strArgs, "%lu %15s", &ulID, strWhere) < 1) return;
    penT = physics::FindEntity(ulID);
    if (penT == NULL) {
      US_LOG(SB_TAG " aim: no entity %lu\n", ulID);
      return;
    }
    FLOATaabbox3D box;
    penT->GetBoundingBox(box);
    vTo = box.Center();
    FLOAT fRadius = 0.0f;
    if (strcmp(strWhere, "head") == 0) crit::Point(penT, vTo, fRadius);
    if (strcmp(strWhere, "body") == 0) {
      // (its body: its box's middle - unless the line there passes by its head (a head ahead of its body, as the big
      // scorpion's facing us): then lower or aside, a line clear of its head by half its radius, above its legs)
      FLOAT3D vEyes0, vDir0, vCrit;
      Eyes(pen, vEyes0, vDir0);
      crit::Point(penT, vCrit, fRadius);
      FLOAT3D vSide = (box.Center() - vEyes0) * FLOAT3D(0, 1, 0);
      vSide(2) = 0.0f;
      if (vSide.Length() > 0.001f) vSide.SafeNormalize();
      const FLOAT fHalf = Max(box.Size()(1), box.Size()(3)) * 0.5f;
      // (lower and wider ones tried 02.12 aimed at a Kleer's legs: lines into the floor before the coins behind him)
      static const FLOAT afUp[] = { 0.5f, 0.45f, 0.6f, 0.4f };
      static const FLOAT afAside[] = { 0.0f, 0.3f, -0.3f, 0.45f, -0.45f };
      BOOL bFound = FALSE;
      for (INDEX a = 0; a < 5 && !bFound; a++) {
        for (INDEX u = 0; u < 4 && !bFound; u++) {
          const FLOAT3D vAt = FLOAT3D(box.Center()(1), box.Min()(2) + box.Size()(2) * afUp[u], box.Center()(3))
            + vSide * (fHalf * afAside[a]);
          FLOAT3D vLine = vAt - vEyes0;
          vLine.SafeNormalize();
          const FLOAT3D vC = vCrit - vEyes0;
          // (clear of it by half its radius - and the thickest revolver beam's sphere, 0.6 u: D-074)
          if ((vC - vLine * (vC % vLine)).Length() > fRadius * 1.5f + PIERCE_RADIUS * BEAM_U) {
            vTo = vAt;
            bFound = TRUE;
            if (a > 0 || u > 0) strcpy(strWhere, "body-off-head");
          }
        }
      }
    }
  }
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  const FLOAT3D v = vTo - vEyes;
  // Sam's heading h looks along (-sin h, 0, -cos h); the pitch up
  const FLOAT fHeading = ATan2(-v(1), -v(3));
  const FLOAT fPitch = ATan2(v(2), Sqrt(v(1) * v(1) + v(3) * v(3)));
  const FLOAT3D vStill(0, 0, 0);
  physics::PlaceNow(pen, CPlacement3D(pen->GetPlacement().pl_PositionVector, ANGLE3D(fHeading, 0, 0)), &vStill);
  ((CPlayerEntity *)pen)->en_plViewpoint.pl_OrientationAngle = ANGLE3D(0, fPitch, 0);
  US_LOG(SB_TAG " aim: %s of %s (%lu) - heading %.2f pitch %.2f, %.2f m\n", strWhere, ClassName(penT), ulID, fHeading,
    fPitch, v.Length());
};

}; // namespace
