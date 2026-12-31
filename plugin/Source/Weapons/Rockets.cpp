/* UltraSam - ULTRAKILL's rocket launcher on Sam's own. See Rockets.h. */
#include "StdH.h"
#include "Rockets.h"
#include "DualWield.h"
#include "UsMove.h"
#include "Feel.h"
#include "TimeStop.h"
#include "Blast.h"
#include "Beams.h"
#include "Nailgun.h"
#include "Fist.h"
#include "Lights.h"
#include "VmDraw.h"
#include "Usmd.h"
#include "Tga.h"
#include "SBridge.h"
#include "Sweep.h"
#include "Player.h"
#include "Style.h"
#include "Physics.h"
#include "Breakables.h"
#include "GameTime.h"
#include "Gasoline.h"
#include "Coins.h"
#include <vector>

namespace rockets {

INDEX us_bRockets = TRUE;
INDEX us_bTestHitchhike = FALSE;
INDEX us_bRideDebug = FALSE;
INDEX us_bTestRideHome = FALSE;
// (its look: Sam's own rocket - his rocket launcher's, the Biomech's: the owner, 2026-10-21 - at this size, a quarter
// bigger than his own, the Biomech's too: "both 25% bigger"; 0 ULTRAKILL's)
INDEX us_bSamRocket = TRUE;
INDEX us_bSamRocketShot = TRUE;
FLOAT us_fRocketScale = 1.25f;
FLOAT us_fEnemyRocketScale = 1.25f;

// its numbers (Grenade on the Rocket prefab, RocketLauncher, WeaponCharges - D-024)
static const FLOAT SPEED = 100.0f;      // u/s: its rocketSpeed
static const FLOAT RADIUS = 0.35f;      // u: its capsule's radius (1 at its scale 0.35)
static const FLOAT LENGTH = 2.1f;       // u: its body from its tail (where it was shot from) to its nose
static const FLOAT LIFE = 30.0f;        // s: its RemoveOnTime
static const FLOAT FREEZE_MAX = 5.0f;   // s: its rocketFreezeTime
static const FLOAT LEVEL_UP = 1.0f;     // s frozen: levelled up - a super explosion at an enemy
static const FLOAT BEAM_R = 1.5f;       // u: the Jackhammer's swing's sphere for it (made human, as the core's); a beam's
                                        // meets its trigger sphere (TRIGGER_R), its own sphere on it - D-074 (ours a flat
                                        // 1.5 for every beam till 2026-12-02)
static const FLOAT HEAR = 40.0f;        // u: its loop heard to (its source's max distance; whole from 1 u, straight down)
static const INDEX TRAIL_TICKS = 5;     // its trail's points: this tick's and the four before - its 0.15 s, between two

struct Rocket {
  ULONG ulId;
  FLOAT3D vNose, vPrev, vDir;   // m: its nose (its capsule's front) now and at the tick's start; its way (its forward)
  FLOAT3D vShot;                // m: where it was shot from - its tail then (the eyes)
  BOOL bOut;                    // its body out of the gun; FALSE: something nearer than its length as it was shot - it
                                // blows up where it was shot from (its tail never left)
  FLOAT tmBorn, fFrozen;        // s frozen so far
  BOOL bLevelled;
  FLOAT tmLevel;                // when it levelled up: its LevelUpEffect from then (one time)
  BOOL bRideable;               // frozen once: one to ride (its rideable)
  BOOL bRidden;                 // ridden once (a super explosion at an enemy)
  FLOAT fDownpull;              // ridden: how far its way has turned down
  INDEX iLight;
  BOOL bHooked;                 // caught by the Whiplash: where its hook is, no flight of its own (its hooked)
  FLOAT3D avWas[TRAIL_TICKS], avWay[TRAIL_TICKS];   // its nose and its way at the last ticks' ends, the newest first (its trail)
};
// the ride (Grenade's playerRiding): the rocket ridden (its id; 0 none); he's been in reach and not out of it since
// (its playerInRidingRange); rides so far this life (its rocketRides: from the 4th, each starts pulled down more)
static ULONG _ulRide = 0, _ulNextId = 1;
static BOOL _bInRange = FALSE;
static INDEX _ctRides = 0;
static ULONG _ctMounts = 0;
static const FLOAT RIDE_SPEED = 0.65f;  // x its speed ridden
static const FLOAT RIDE_TURN = 165.0f;  // degrees a second the keys turn it
static const FLOAT RIDE_REACH = 2.25f;  // u: its middle-ish (1 u past its tail) from his feet to mount
static std::vector<Rocket> _ar;
static BOOL _bFrozen = FALSE;
static FLOAT _fFreeze = FREEZE_MAX;
static FLOAT _fLoopVol = 0.0f, _fLoopPitch = 1.0f;   // the nearest's loop as it sounds (times its own volume and pitch)
static BOOL _bCanAutoUnfreeze = FALSE;
static FLOAT _tmIdleFrozen = 0.0f;   // when the last rocket went (or the freeze began)
static ULONG _ctFired = 0, _ctBlasts = 0, _ctSuper = 0, _ctShot = 0, _ctFreezes = 0;
static CTString _strLast = "none";

static FLOAT U(void) { return usmove::_settings.fUnit; };
static FLOAT Now(void) { return _pTimer->CurrentTick(); };
static FLOAT Rnd(FLOAT f0, FLOAT f1) { return f0 + (f1 - f0) * (rand() / (FLOAT)RAND_MAX); };

static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && UsBody(pen) && UsEnemy(pen);
};
static BOOL IsWorld(CEntity *pen) {
  return pen != NULL && (pen->GetRenderType() == CEntity::RT_BRUSH || pen->GetRenderType() == CEntity::RT_FIELDBRUSH
    || pen->GetRenderType() == CEntity::RT_TERRAIN);
};

static void Gone(INDEX i) {
  if (_ar[i].ulId == _ulRide) _ulRide = 0;
  if (_ar[i].iLight != 0) lights::Kill(_ar[i].iLight);
  _ar.erase(_ar.begin() + i);
  _tmIdleFrozen = Now();
};

// Where it blows up - its transform, Grenade.Explode's transform.position: its tail, the capsule's back LENGTH behind its
// nose - not its nose. Shot at the floor it blew up 2.1 u over it, at his middle's height, so a rocket jump threw him the
// way he went; ours blew up on the floor at his feet and threw him up, his speed gone (the probe, 2026-11-26: the
// owner's 83 rocket jumps in ULTRAKILL)
static FLOAT3D Tail(const Rocket &r) { return r.bOut ? r.vNose - r.vDir * (LENGTH * U()) : r.vShot; };
// (this tick's flight's share it met what it blows up on at - its flight's, set just before; -1: not its flight's)
static FLOAT _fMetAt = -1.0f;
static const FLOAT UK_STEP = 0.008f;   // s: ULTRAKILL's physics step (its Time.fixedDeltaTime - the probe's ticks)

// Its explosion where its tail is (Grenade.Explode): the super one, or the usual; half again as big if it's frozen or
// was shot (its big); into the world - not an enemy - its harmlessExplosion (Explosion Rocket Harmless: none hurt, its
// push a rocket jump - Blast.h HARMLESS; ours was the usual one, its 35 on him - the owner, 2026-11-20: "a rocket under
// yourself doesn't hurt in ULTRAKILL"), unless there's gasoline there (its TryIgniteAt first: lit - the usual one)
static void Explode(INDEX i, BOOL bSuper, BOOL bBig, const char *strWhy, BOOL bWorld = FALSE, FLOAT fSizeAsked = 0.0f,
  INDEX iFlags = blast::F_NONE) {
  Rocket &r = _ar[i];
  const FLOAT fSize = fSizeAsked > 0.0f ? fSizeAsked : bBig || _bFrozen ? 1.5f : 1.0f;
  BOOL bHarmless = bWorld && !bSuper;
  const FLOAT3D vAt = Tail(r);
  if (bHarmless && gasoline::IgniteAt(vAt, blast::NORMAL.fMax * fSize * U())) bHarmless = FALSE;
  blast::Start(vAt, bSuper ? blast::SUPER : bHarmless ? blast::HARMLESS : blast::NORMAL, fSize,
    (bHarmless ? blast::F_ROCKETJUMP : blast::F_NONE) | iFlags);
  // (him met by it as ULTRAKILL's physics meets him: it meets what it hits in a physics step - at the earliest the one
  // after its shot - and its explosion meets him in the next, the shot taken from its camera a part of a step behind
  // him; so him two steps after it met it, not at this tick's end, a whole tick on. The probe, 2026-11-26: the owner's
  // rocket jumps, 0.019-0.028 s from the shot to the touch, 0.023 on average. Its flight this tick covered the tick
  // just gone - it was shot in its actions, after this step - and he's moved through it)
  if (_fMetAt >= 0.0f) {
    const FLOAT dt = _pTimer->TickQuantum;
    const FLOAT tmMet = Max(Now() - dt + _fMetAt * dt, r.tmBorn + UK_STEP);
    blast::BackLast(Clamp(Now() - (tmMet + 2.0f * UK_STEP), 0.0f, dt));
  }
  _ctBlasts++;
  if (bSuper) _ctSuper++;
  _strLast.PrintF("a rocket %s: %s explosion%s", strWhy, bSuper ? "its super" : bHarmless ? "its harmless" :
    bWorld ? "its (gasoline there) usual" : "its", fSize > 1.0f ? " x1.5" : "");
  US_LOG(SB_TAG " rocket: %s\n", _strLast.str_String);
  Gone(i);
};

// (a live enemy met - flown into, or walked into it frozen: a hit stop; its super explosion if it was levelled up -
// frozen a second - or ridden, or the enemy is in the air (its flag2: not a flier, off the ground - its airshot; his
// magnets worn 2 then). The rocket gone)
static void IntoEnemy(INDEX i, CEntity *penE, const char *strHow) {
  const Rocket &r = _ar[i];
  timestop::HitStop(0.05f);
  // (ridden NOW - its flag2's playerRiding; ours kept "ridden once" for good: a rocket jumped off blew super)
  const BOOL bRiddenNow = r.ulId == _ulRide;
  const BOOL bSuperHit = r.bLevelled || bRiddenNow || style::IsAirborne(penE);
  nailgun::WearMagnets(penE, bSuperHit ? 2.0f : 1.0f);
  CTString strWhy;
  strWhy.PrintF("%s%s", bSuperHit && !r.bLevelled && !bRiddenNow ? "into an enemy in the air" : "into an enemy", strHow);
  Explode(i, bSuperHit, FALSE, strWhy.str_String);
};

// (a frozen one's trigger - its SphereCollider, 5 x its scale 0.35: 1.75 u round its body's middle, where its capsule's
// centre is - on what comes into it that isn't a trigger: a live enemy's box)
static const FLOAT TRIGGER_R = 1.75f;   // u
static const FLOAT COIN_HALF = 0.1f;    // u: a coin's BoxCollider, 0.2 across
static FLOAT3D Middle(const Rocket &r) { return r.vNose - r.vDir * (LENGTH * 0.5f * U()); };
static CEntity *TouchingEnemy(CEntity *pen, const Rocket &r) {
  const FLOAT u = U();
  const FLOAT3D vMid = Middle(r);
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!IsMonster(penE) || !(penE->GetFlags() & ENF_ALIVE)) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    FLOAT3D vNear;
    for (INDEX a = 1; a <= 3; a++) vNear(a) = Clamp(vMid(a), box.Min()(a), box.Max()(a));
    if ((vNear - vMid).Length() <= TRIGGER_R * u) return penE;
  }
  return NULL;
};

void Fire(CEntity *pen, const FLOAT3D &vEyesNow, const FLOAT3D &vDir) {
  // (a Dual Wield copy's rocket: from its side of the view - the gun's from the middle; DualWield.h)
  FLOAT3D vEyes = vEyesNow;
  if (dualwield::CopyNow() >= 0) {
    FLOAT3D vRight = vDir * FLOAT3D(0, 1, 0);
    if (vRight.Length() > 0.01f) vEyes += vRight.SafeNormalize() * (dualwield::Right(0.5f) * U());
  }
  Rocket r;
  r.vDir = vDir;
  r.tmBorn = Now();
  r.fFrozen = 0.0f;
  r.bLevelled = FALSE;
  r.tmLevel = -1000.0f;
  r.bRideable = FALSE;
  r.bRidden = FALSE;
  r.fDownpull = -0.5f;   // (its downpull's start: 2.25 s of a level ride before it turns down - ours was 0)
  r.ulId = _ulNextId++;
  r.bHooked = FALSE;
  // (shot from the camera: its body there and ahead - its capsule from its tail where it's shot from to its tip LENGTH
  // on, its spheres' centres RADIUS within them; something closer takes it at once - its collision in the physics step
  // after its shot, its tail still where it was shot from: blown up there)
  CCastRay cr(pen, vEyes + vDir * (RADIUS * U()), vEyes + vDir * ((LENGTH - RADIUS) * U()));
  cr.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
  cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_fTestR = RADIUS * U();
  sweep::Cast(pen->GetWorld(), cr);
  const BOOL bAtOnce = cr.cr_penHit != NULL && (IsWorld(cr.cr_penHit) || IsMonster(cr.cr_penHit) ||
    breakables::IsModel(cr.cr_penHit));
  r.vShot = vEyes;
  r.bOut = !bAtOnce;
  r.vNose = r.vPrev = bAtOnce ? cr.cr_vHit : vEyes + vDir * (LENGTH * U());
  for (INDEX k = 0; k < TRAIL_TICKS; k++) {
    r.avWas[k] = r.vNose;
    r.avWay[k] = r.vDir;
  }
  // (its Point Light: 1, 0.24, 0, 10 u, intensity 10, 0.16 u ahead of its tail - ours was the core's, 6 u, till 2026-12-02)
  r.iLight = lights::Flash(r.vNose - r.vDir * ((LENGTH - 0.16f) * U()), 1.0f, 0.24f, 0.0f, 10.0f, 10.0f, lights::F_NONE, 0.0f, 0.5f);
  if (_ar.size() >= 32) Gone(0);
  _ar.push_back(r);
  // (its shot: Sam's own rocket launcher's - his file, volume 1, no pitch of chance, as he plays it - or ULTRAKILL's, its
  // pitch 0.9..1.1)
  if (us_bSamRocketShot && feel::Has(feel::SND_ROCKETFIRESAM)) feel::Play(feel::SND_ROCKETFIRESAM);
  else feel::PlayAt(feel::SND_ROCKETFIRE, 1.0f, Rnd(0.9f, 1.1f));
  if (dualwield::CopyNow() < 0) feel::ShakeUk(0.75f);
  _ctFired++;
  _strLast = "a rocket fired";
  // (at once on what's right before it)
  if (cr.cr_penHit != NULL && IsMonster(cr.cr_penHit) && (cr.cr_penHit->GetFlags() & ENF_ALIVE)) {
    timestop::HitStop(0.05f);
    Explode((INDEX)_ar.size() - 1, FALSE, FALSE, "point-blank into an enemy");
  } else if (cr.cr_penHit != NULL && IsWorld(cr.cr_penHit)) {
    Explode((INDEX)_ar.size() - 1, FALSE, FALSE, "point-blank into the world", TRUE);
  } else if (breakables::IsModel(cr.cr_penHit)) {
    Explode((INDEX)_ar.size() - 1, FALSE, FALSE,
      breakables::IsStatue(cr.cr_penHit) ? "point-blank into a statue" : "point-blank into a battery");
  }
};

static void Freeze(BOOL bOn) {
  if (bOn == _bFrozen) return;
  _bFrozen = bOn;
  if (bOn) {
    _tmIdleFrozen = Now();
    _bCanAutoUnfreeze = FALSE;
    _ctFreezes++;
    feel::Play(feel::SND_ROCKETFREEZE);
    feel::Loop(feel::SND_ROCKETTICK, TRUE);
  } else {
    feel::Play(feel::SND_ROCKETUNFREEZE);
    feel::Loop(feel::SND_ROCKETTICK, FALSE);
  }
};

void ToggleFreeze(void) {
  if (_fFreeze <= 0.0f) return;
  Freeze(!_bFrozen);
};

BOOL Frozen(void) { return _bFrozen; };
FLOAT FreezeLeft(void) { return _fFreeze; };

// (one on the line before fMax: how far along - its middle, anywhere on its way this tick: it's seen between where it
// was and where it is, 5 u apart)
static BOOL OnBeam(INDEX i, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAlong, FLOAT fR) {
  BOOL bOn = FALSE;
  fAlong = fMax;
  for (INDEX k = 0; k <= 4; k++) {
    const FLOAT3D vTo = Lerp(_ar[i].vPrev, _ar[i].vNose, k / 4.0f) - _ar[i].vDir * (LENGTH * 0.5f * U()) - vFrom;
    const FLOAT f = vTo % vDir;
    if (f < 0.0f || f > fAlong || (vTo - vDir * f).Length() > fR * U()) continue;
    fAlong = f;
    bOn = TRUE;
  }
  return bOn;
};

INDEX BeamHit(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAlong, FLOAT fBeamRadius) {
  INDEX iBest = -1;
  fAlong = fMax;
  for (INDEX i = 0; i < (INDEX)_ar.size(); i++) {
    FLOAT f;
    if (!OnBeam(i, vFrom, vDir, fAlong, f, TRIGGER_R + Max(fBeamRadius, 0.0f))) continue;
    fAlong = f;
    iBest = i;
  }
  return iBest;
};

void BeamHits(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, std::vector<ULONG> &aulIds, std::vector<FLOAT> &afAlong) {
  for (INDEX i = 0; i < (INDEX)_ar.size(); i++) {
    FLOAT f;
    if (!OnBeam(i, vFrom, vDir, fMax, f, BEAM_R)) continue;
    aulIds.push_back(_ar[i].ulId);
    afAlong.push_back(f);
  }
};

void ShotByBeam(INDEX i, BOOL bFlash) {
  if (i < 0 || i >= (INDEX)_ar.size()) return;
  if (bFlash) fist::ParryFlash(FALSE);
  _ctShot++;
  Explode(i, FALSE, TRUE, "shot by a beam");
};

static INDEX ById(ULONG ulId);

BOOL There(ULONG ulId) { return ById(ulId) >= 0; };

BOOL Hammered(ULONG ulId, const FLOAT3D &vTo, BOOL *pbCoin) {
  const INDEX i = ById(ulId);
  if (i < 0) return FALSE;
  const Rocket &r = _ar[i];
  // (its Grenade Beam, as a core's (Shotgun's BeamCore): a coin on its way takes it, its copy on from the coin; else its
  // hitParticle where it goes - Explosion Big, its superExplosion if levelled up. Ours: the usual one, coins passed by)
  const FLOAT3D vFrom = r.vNose;
  const FLOAT fLen = (vTo - vFrom).Length();
  FLOAT fAt = 0.0f;
  const INDEX iCoin = fLen > 0.01f ? coins::HitTest(vFrom, (vTo - vFrom) / fLen, fLen, fAt, 0.4f) : -1;
  if (iCoin >= 0) {
    const FLOAT3D vHit = vFrom + (vTo - vFrom) / fLen * fAt;
    beams::FireFrom(vFrom, vHit, TRUE);
    coins::ShootNade(iCoin, vHit, r.bLevelled);
    if (pbCoin != NULL) *pbCoin = TRUE;
    _strLast = "a rocket hammered: its beam into a coin - its copy on from it";
  } else {
    beams::FireFrom(vFrom, vTo, TRUE);
    blast::Start(vTo, r.bLevelled ? blast::SUPER : blast::BIG);
    _ctBlasts++;
    _strLast = "a rocket hammered: its beam, its big explosion where it went";
  }
  _ctShot++;
  US_LOG(SB_TAG " rocket: %s\n", _strLast.str_String);
  Gone(i);
  return TRUE;
};

void TestBlowRidden(const char *strHow) {
  INDEX i = -1;
  for (INDEX k = 0; k < (INDEX)_ar.size(); k++) if (_ar[k].ulId == _ulRide) i = k;
  if (i < 0) {
    US_LOG(SB_TAG " rocket: none ridden to blow up\n");
    return;
  }
  if (strcmp(strHow, "rail") == 0) {
    FLOAT3D vAt;
    ShotByRail(i, vAt);
  } else {
    ShotByBeam(i, TRUE);
  }
};

BOOL NoseOf(ULONG ulId, FLOAT3D &vNose) {
  const INDEX i = ById(ulId);
  if (i < 0) return FALSE;
  vNose = _ar[i].vNose;
  return TRUE;
};

BOOL ShotByBeamId(ULONG ulId, BOOL bFlash) {
  const INDEX i = ById(ulId);
  if (i < 0) return FALSE;
  ShotByBeam(i, bFlash);
  return TRUE;
};

void ShotByRail(INDEX i, FLOAT3D &vAt) {
  if (i < 0 || i >= (INDEX)_ar.size()) return;
  vAt = _ar[i].vNose;
  fist::ParryFlash(FALSE);
  _ctShot++;
  // (Grenade.Explode(big - a rocket's, size 2): half again as big, then twice - 3)
  Explode(i, FALSE, TRUE, "shot by the malicious railcannon", FALSE, 3.0f, blast::F_ULTRABOOST);
};

static void StepFreezeTime(void) {
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT fWas = _fFreeze;
  // (frozen: down a second a second; else back at half that - WeaponCharges)
  _fFreeze = _bFrozen ? Max(_fFreeze - dt, 0.0f) : Min(_fFreeze + dt * 0.5f, FREEZE_MAX);
  if (_bFrozen) {
    feel::Tune(feel::SND_ROCKETTICK, 1.0f, 0.75f + 0.25f * _fFreeze / FREEZE_MAX);
    if (!_ar.empty()) _bCanAutoUnfreeze = TRUE;
    // (none left a moment after they've been there: let go by itself)
    if (_bCanAutoUnfreeze && _ar.empty() && Now() - _tmIdleFrozen > 0.5f) Freeze(FALSE);
    if (_fFreeze <= 0.0f) Freeze(FALSE);
  } else {
    // (its clock wound back past a quarter: its windup, higher each quarter)
    for (INDEX q = 4; q > 0; q--) {
      if (_fFreeze / FREEZE_MAX >= q / 4.0f && fWas / FREEZE_MAX < q / 4.0f) {
        feel::PlayAt(feel::SND_ROCKETWIND, 1.0f, 0.6f + q * 0.1f);
        break;
      }
    }
  }
};

// The ride: mounted when his feet come within 2.25 u of a rideable one's (1 u past its tail), falling, in the air (its
// FixedUpdate); out of reach (3 u), on the ground or going up - free to mount again. His feet's whole way since the last
// tick (a slam falls 5 u a tick: past it between two looks - the owner's "sometimes it takes, sometimes not")
static FLOAT3D _vFeetLast(0, 0, 0);
static BOOL _bFeetLast = FALSE;

// (the nearest his feet and a rocket come over a tick, both on their ways at once - from a and b to their ends)
static FLOAT NearestOnWays(const FLOAT3D &vFeet0, const FLOAT3D &vFeet1, const FLOAT3D &vAt0, const FLOAT3D &vAt1) {
  const FLOAT3D d0 = vFeet0 - vAt0;
  const FLOAT3D dd = (vFeet1 - vFeet0) - (vAt1 - vAt0);
  const FLOAT fT = (dd % dd) > 1e-8f ? Clamp(-(d0 % dd) / (dd % dd), 0.0f, 1.0f) : 1.0f;
  return (d0 + dd * fT).Length();
};

static void Mount(CEntity *pen) {
  const FLOAT3D vFeetNow = pen->GetPlacement().pl_PositionVector;
  // (a step over 20 u - a teleport, a load - isn't a way)
  const FLOAT3D vFeetWas = _bFeetLast && (vFeetNow - _vFeetLast).Length() < 20.0f * U() ? _vFeetLast : vFeetNow;
  _vFeetLast = vFeetNow;
  _bFeetLast = TRUE;
  if (_ulRide != 0 || !(pen->GetFlags() & ENF_ALIVE)) return;
  const FLOAT u = U();
  const BOOL bFalling = (usmove::Velocity() % FLOAT3D(0, 1, 0)) < 0.0f;
  for (size_t i = 0; i < _ar.size(); i++) {
    Rocket &r = _ar[i];
    const FLOAT3D vAt = r.vNose - r.vDir * ((LENGTH - 1.0f) * u);
    // (the nearest his feet came to it on their way this tick)
    const FLOAT3D vWay = vFeetNow - vFeetWas;
    const FLOAT fT = vWay.Length() > 1e-4f ? Clamp(((vAt - vFeetWas) % vWay) / (vWay % vWay), 0.0f, 1.0f) : 1.0f;
    const FLOAT3D vFeet = vFeetWas + vWay * fT;
    const FLOAT fDist = (vFeet - vAt).Length() / u;
    if (fDist < RIDE_REACH && bFalling && !usmove::Ground() && r.bRideable) {
      if (!_bInRange) {
        _ulRide = r.ulId;
        _bInRange = TRUE;
        r.bRidden = TRUE;
        _ctRides++;
        _ctMounts++;
        // (from the 4th ride a life: pulled down from the start, a quarter more each)
        if (_ctRides > 3) r.fDownpull += 0.25f * (_ctRides - 3);
        feel::Play(feel::SND_ROCKETRIDE);
        _strLast = "a rocket mounted";
        US_LOG(SB_TAG " rocket: mounted (ride %d)\n", _ctRides);
      }
      return;
    }
    if (_bInRange && (fDist > 3.0f || usmove::Ground() || !bFalling)) _bInRange = FALSE;
  }
  if (_ar.empty()) _bInRange = FALSE;
};

// HITCHHIKER (ours - the owner's list, 2026-10-21): an enemy's rocket ridden as V1's own - a Biomech's (WalkerRocket), a
// Zumb'ul's (Guffy), Ugh-Zan's, a Rocketeer's: mounted as ours (his feet within 2.25 u of it, falling, in the air), it
// becomes his (its launcher him: it passes through him, its blast his; its homing off; 30 s more of flight), steered by
// his keys as ours at its own speed; off by Space or Ctrl - it hits what it meets then, him only half a second on.
// Rockets only, as ULTRAKILL's: not the Rocketman's - Sam calls it a rocket, it's a purple ball (the owner, 2026-10-21).
// FIRST CLASS DELIVERY (ours - the owner's, 2026-10-21: "ride it into the same Biomech who fired it - it's just awesome"): the
// ridden rocket's blast at its sender
static const ULONG PRJ_LAUNCHER = (501UL << 8) | 1, PRJ_TYPE = (501UL << 8) | 2, PRJ_TARGET = (501UL << 8) | 5;
static const ULONG PRJ_IGNORE = (501UL << 8) | 11, PRJ_FLYTIME = (501UL << 8) | 12;
static ULONG _ulRideEnemy = 0, _ctHitchhikes = 0, _ctStretched = 0, _ctRoundTrips = 0;
static FLOAT3D _vFeetLastE(0, 0, 0);
static BOOL _bFeetLastE = FALSE, _bInRangeE = FALSE;
static ULONG _ulTrip = 0;              // the ridden rocket, till it's gone
static CEntityPointer _penSender;      // who fired it
static FLOAT3D _vTripLast(0, 0, 0);    // where it was last seen
static FLOATaabbox3D _boxSender;       // where its sender was last seen (a Bomberman's gone as it dies)
static BOOL _bSenderSeen = FALSE;
static FLOAT _tmTrip = -1.0f;

static BOOL EnemyRocket(CEntity *pen) {
  if (pen == NULL || !IsOfClass(pen, "Projectile") || (pen->GetFlags() & ENF_DELETED)) return FALSE;
  const INDEX iType = player::PropIndex(pen, PRJ_TYPE, -1);
  return iType == 4 || iType == 56 || iType == 61;   // walker, devil, Guffy
};

static CEntity *ById(CEntity *pen, ULONG ulID) {
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    if (iten->en_ulID == ulID) return &*iten;
  }
  return NULL;
};

// (the ridden rocket gone: its last place in its sender's box as last seen, 3 u around - back where it came from)
static void StepRoundTrip(CEntity *pen) {
  if (_ulTrip == 0) return;
  CEntity *penS = _penSender;
  if (penS != NULL && !(penS->GetFlags() & ENF_DELETED)) {
    penS->GetBoundingBox(_boxSender);
    _bSenderSeen = TRUE;
  }
  CEntity *penR = ById(pen, _ulTrip);
  if (penR != NULL && !(penR->GetFlags() & ENF_DELETED) && Now() - _tmTrip < 60.0f) {
    _vTripLast = penR->GetPlacement().pl_PositionVector;
    return;
  }
  _ulTrip = 0;
  _penSender = NULL;
  if (penR != NULL && !(penR->GetFlags() & ENF_DELETED)) return;
  if (!_bSenderSeen) return;
  FLOATaabbox3D box = _boxSender;
  box.Expand(3.0f * U());
  if (!box.HasContactWith(_vTripLast)) {
    const FLOAT3D vC = box.Center();
    _strLast.PrintF("an enemy's rocket gone %.1f m off its sender", (vC - _vTripLast).Length());
    US_LOG(SB_TAG " rocket: %s (at %.1f %.1f %.1f, its sender %.1f %.1f %.1f)\n", _strLast.str_String,
      _vTripLast(1), _vTripLast(2), _vTripLast(3), vC(1), vC(2), vC(3));
    return;
  }
  _ctRoundTrips++;
  style::AddPoints(150, "firstclass");
  _strLast = "an enemy's rocket ridden back into its sender";
  US_LOG(SB_TAG " rocket: %s\n", _strLast.str_String);
};

static void MountEnemy(CEntity *pen) {
  const FLOAT3D vFeetNow = pen->GetPlacement().pl_PositionVector;
  const FLOAT3D vFeetWas = _bFeetLastE && (vFeetNow - _vFeetLastE).Length() < 20.0f * U() ? _vFeetLastE : vFeetNow;
  _vFeetLastE = vFeetNow;
  _bFeetLastE = TRUE;
  if (_ulRide != 0 || _ulRideEnemy != 0 || !(pen->GetFlags() & ENF_ALIVE)) return;
  const BOOL bFalling = (usmove::Velocity() % FLOAT3D(0, 1, 0)) < 0.0f;
  if (!bFalling || usmove::Ground()) {
    _bInRangeE = FALSE;
    return;
  }
  const FLOAT u = U();
  BOOL bNear = FALSE;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penR = iten;
    if (!EnemyRocket(penR) || player::PropEntity(penR, PRJ_LAUNCHER) == pen) continue;
    // (the nearest they came this tick, both moving - a Biomech's rocket goes 2 or 3 m a tick, its reach 1.5 m: looked at
    // where it stood it passed under his feet between two looks; and the next tick's as both go on - else it bursts on
    // him before the next look. Ours took his way alone: the owner, 2026-10-26, "it very rarely takes")
    CMovableEntity *pmR = (CMovableEntity *)penR;
    const FLOAT3D vAt = penR->GetPlacement().pl_PositionVector;
    FLOAT3D vAtWas = pmR->en_plLastPlacement.pl_PositionVector;
    if ((vAt - vAtWas).Length() > 50.0f * u) vAtWas = vAt;
    const FLOAT dt = _pTimer->TickQuantum;
    const FLOAT fPast = NearestOnWays(vFeetWas, vFeetNow, vAtWas, vAt);
    const FLOAT fNext = NearestOnWays(vFeetNow, vFeetNow + usmove::Velocity() * dt, vAt,
      vAt + pmR->en_vCurrentTranslationAbsolute * dt);
    // (and, as before, his way this tick against where it is now)
    const FLOAT3D vWay = vFeetNow - vFeetWas;
    const FLOAT fT = vWay.Length() > 1e-4f ? Clamp(((vAt - vFeetWas) % vWay) / (vWay % vWay), 0.0f, 1.0f) : 1.0f;
    const FLOAT fHis = ((vFeetWas + vWay * fT) - vAt).Length();
    if (Min(Min(fPast, fNext), fHis) / u >= RIDE_REACH) continue;
    bNear = TRUE;
    if (_bInRangeE) break;
    // (his now: through him, its blast his, its homing off, its flight long)
    CEntityPointer *pepL = (CEntityPointer *)player::Prop(penR, PRJ_LAUNCHER);
    _penSender = pepL != NULL ? (CEntity *)*pepL : NULL;
    _bSenderSeen = FALSE;
    _ulTrip = penR->en_ulID;
    _vTripLast = vAt;
    _tmTrip = Now();
    if (pepL != NULL) *pepL = pen;
    CEntityPointer *pepT = (CEntityPointer *)player::Prop(penR, PRJ_TARGET);
    if (pepT != NULL) *pepT = NULL;
    FLOAT *pfFly = (FLOAT *)player::Prop(penR, PRJ_FLYTIME);
    if (pfFly != NULL) *pfFly += 30.0f;
    _ulRideEnemy = penR->en_ulID;
    _bInRangeE = TRUE;
    _ctHitchhikes++;
    _ctMounts++;
    feel::Play(feel::SND_ROCKETRIDE);
    style::AddPoints(100, "hitchhiker");
    _strLast.PrintF("an enemy's rocket mounted (%u, type %d)", penR->en_ulID, player::PropIndex(penR, PRJ_TYPE, -1));
    US_LOG(SB_TAG " rocket: %s\n", _strLast.str_String);
    break;
  }
  if (!bNear) _bInRangeE = FALSE;
};

// (riding an enemy's: as ours - the keys turn it, he on its back; gone - off)
static INDEX RideEnemy(CEntity *pen, FLOAT fForward, FLOAT fSide, BOOL bJumpPress, BOOL bSlidePress, FLOAT3D &vMove) {
  CEntity *penR = NULL;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    if (iten->en_ulID == _ulRideEnemy) {
      penR = &*iten;
      break;
    }
  }
  if (penR == NULL || (penR->GetFlags() & ENF_DELETED) || !(pen->GetFlags() & ENF_ALIVE)) {
    _ulRideEnemy = 0;
    _strLast = "an enemy's rocket gone from under him";
    return usmove::RIDE_LEFT;
  }
  FLOAT *pfIgnore = (FLOAT *)player::Prop(penR, PRJ_IGNORE);
  if (bJumpPress || bSlidePress) {
    if (pfIgnore != NULL) *pfIgnore = Now() + 0.5f;
    _ulRideEnemy = 0;
    _strLast = bJumpPress ? "jumped off an enemy's rocket" : "slid off an enemy's rocket";
    US_LOG(SB_TAG " rocket: %s\n", _strLast.str_String);
    return bJumpPress ? usmove::RIDE_JUMPED : usmove::RIDE_LEFT;
  }
  if (pfIgnore != NULL) *pfIgnore = Now() + 1.0f;
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT u = U();
  CMovableEntity *pm = (CMovableEntity *)penR;
  const FLOAT fSpeed = Max(pm->en_vCurrentTranslationAbsolute.Length(), 20.0f * u);
  ANGLE3D a = penR->GetPlacement().pl_OrientationAngle;
  a(1) -= fSide * RIDE_TURN * dt;
  a(2) = Clamp(a(2) - fForward * RIDE_TURN * dt, -89.0f, 89.0f);
  a(3) = 0.0f;
  CEntity *penHome = _penSender;
  if (us_bTestRideHome && penHome != NULL) {
    FLOATaabbox3D box;
    penHome->GetBoundingBox(box);
    // (its top half: at a Bomberman's middle, a hand over the ground, it met the ground short of him)
    const FLOAT3D vAim = box.Center() + FLOAT3D(0, box.Size()(2) * 0.4f, 0);
    DirectionVectorToAngles((vAim - penR->GetPlacement().pl_PositionVector).SafeNormalize(), a);
    a(3) = 0.0f;
  }
  FLOAT3D vDir;
  AnglesToDirectionVector(a, vDir);
  const FLOAT3D vAt = penR->GetPlacement().pl_PositionVector;
  penR->SetPlacement(CPlacement3D(vAt, a));
  pm->en_vCurrentTranslationAbsolute = vDir * fSpeed;
  if (pm->en_vDesiredTranslationRelative.Length() > 0.01f) pm->en_vDesiredTranslationRelative = FLOAT3D(0, 0, -fSpeed);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, a);
  const FLOAT3D vUp = FLOAT3D(0, 1, 0) * m;
  const FLOAT3D vTo = vAt + vUp * (0.5f * u) - vDir * (0.5f * u);
  const FLOAT3D vFeet = pen->GetPlacement().pl_PositionVector;
  if ((vTo - vFeet).Length() > (5.0f * u + fSpeed * dt)) {
    _ulRideEnemy = 0;
    _strLast = "left an enemy's rocket (held back)";
    return usmove::RIDE_LEFT;
  }
  vMove = (vTo - vFeet) / dt + vDir * fSpeed;
  if (us_bRideDebug) {
    US_LOG(SB_TAG " ride (an enemy's): at %.2f gap %.2f u, it at height %.2f m going %.2f up, its speed %.1f m/s\n",
      _pTimer->CurrentTick(), (vTo - vFeet).Length() / u, vAt(2), vDir(2), fSpeed);
  }
  // (its 0.1 each frame ridden - Grenade.LateUpdate)
  feel::ShakeHold(0.1f);
  return usmove::RIDE_ON;
};

// Each tick, his move (UsMove's ride hook): on it - Space a jump off, Ctrl off; W/S turn its nose down/up, A/D left/right
// (165 degrees a second); he's 2 u over it and 1 u ahead of its tail (ULTRAKILL's: his middle there - his feet a quarter
// of a unit over it here), carried there by his velocity; too far off it (5 u: something held him) - off
void EndRide(void) {
  if (_ulRide == 0 && _ulRideEnemy == 0) return;
  _ulRide = _ulRideEnemy = 0;
  _strLast = "off a rocket (the Whiplash's pull)";
  US_LOG(SB_TAG " rocket: %s\n", _strLast.str_String);
};

static INDEX RideHook(CEntity *pen, FLOAT fForward, FLOAT fSide, BOOL bJumpPress, BOOL bSlidePress, FLOAT3D &vMove) {
  if (_ulRideEnemy != 0) return RideEnemy(pen, fForward, fSide, bJumpPress, bSlidePress, vMove);
  if (_ulRide == 0) return usmove::RIDE_NONE;
  INDEX i = -1;
  for (INDEX k = 0; k < (INDEX)_ar.size(); k++) if (_ar[k].ulId == _ulRide) i = k;
  if (i < 0 || !(pen->GetFlags() & ENF_ALIVE)) {
    _ulRide = 0;
    return usmove::RIDE_LEFT;
  }
  Rocket &r = _ar[i];
  if (bJumpPress || bSlidePress) {
    _ulRide = 0;
    _strLast = bJumpPress ? "jumped off a rocket" : "slid off a rocket";
    US_LOG(SB_TAG " rocket: %s\n", _strLast.str_String);
    return bJumpPress ? usmove::RIDE_JUMPED : usmove::RIDE_LEFT;
  }
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT u = U();
  // (turned: Sam's heading goes left, his pitch up)
  ANGLE3D a;
  DirectionVectorToAngles(r.vDir, a);
  a(1) -= fSide * RIDE_TURN * dt;
  a(2) = Clamp(a(2) - fForward * RIDE_TURN * dt, -89.0f, 89.0f);
  AnglesToDirectionVector(a, r.vDir);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, a);
  const FLOAT3D vUp = FLOAT3D(0, 1, 0) * m;
  const FLOAT3D vTail = r.vNose - r.vDir * (LENGTH * u);
  const FLOAT3D vTo = vTail + vUp * (0.25f * u) + r.vDir * (1.0f * u);
  const FLOAT3D vFeet = pen->GetPlacement().pl_PositionVector;
  if ((vTo - vFeet).Length() > (5.0f + SPEED * dt) * u) {
    _ulRide = 0;
    _strLast = "left a rocket (held back)";
    return usmove::RIDE_LEFT;
  }
  // (and its own way this tick on top, as on an enemy's: it moves after him (OnStep) - aimed at where it was, he rode a
  // tick behind it, 3.25 u off its tail, it ahead of him - the owner, 2026-10-26: "it drives off somewhere ahead")
  const FLOAT3D vRocketVel = _bFrozen || r.bHooked ? FLOAT3D(0, 0, 0) :
    Lerp(r.vDir * (SPEED * RIDE_SPEED * u), FLOAT3D(0, -100.0f * u, 0), Clamp(r.fDownpull, 0.0f, 1.0f));
  vMove = (vTo - vFeet) / dt + vRocketVel;
  if (us_bRideDebug) {
    US_LOG(SB_TAG " ride: at %.2f gap %.2f u (along %.2f), its speed %.1f u/s\n", _pTimer->CurrentTick(),
      (vTo - vFeet).Length() / u, ((vTo - vFeet) % r.vDir) / u, (r.vNose - r.vPrev).Length() / u / dt);
  }
  // (its 0.1 each frame ridden - Grenade.LateUpdate)
  feel::ShakeHold(0.1f);
  return usmove::RIDE_ON;
};

void OnStep(CEntity *pen) {
  StepFreezeTime();
  // (his rides counted again from the ground, not jumping - or an enemy step: its rocketRides' resets; ours were once
  // a level, every ride from the 4th pulled down at once - the owner: "the ride's too short", 2026-10-20)
  static ULONG ulStepsWas = 0;
  const ULONG ulSteps = usmove::EnemySteps();
  if (pen != NULL && ((usmove::Ground() && Now() - ((CMovableEntity *)pen)->en_tmJumped > 0.1f) || ulSteps != ulStepsWas)) {
    if (_ulRide == 0) _ctRides = 0;
  }
  ulStepsWas = ulSteps;
  // (tests: kept over an enemy's rocket coming - a tick along its way, falling - till the mount's own rules take it, a
  // second at most)
  static FLOAT tmHitchFrom = -1.0f;
  if (!us_bTestHitchhike || _ulRideEnemy != 0) {
    us_bTestHitchhike = FALSE;
    tmHitchFrom = -1.0f;
  } else if (pen != NULL) {
    FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, itenT) {
      CEntity *penR = itenT;
      if (!EnemyRocket(penR) || (tmHitchFrom < 0.0f &&
        (penR->GetPlacement().pl_PositionVector - pen->GetPlacement().pl_PositionVector).Length() > 10.0f)) continue;
      if (us_bTestHitchhike == 2) {
        // (2: once, as a jump onto it would - a quarter second ahead on its way, a metre over it, falling; the rest his own
        // fall and the mount's own rules)
        const FLOAT3D vAhead = penR->GetPlacement().pl_PositionVector +
          ((CMovableEntity *)penR)->en_vCurrentTranslationAbsolute * 0.25f + FLOAT3D(0, 1.0f, 0);
        const FLOAT3D vFall(0, -3.0f, 0);
        physics::PlaceNow(pen, CPlacement3D(vAhead, pen->GetPlacement().pl_OrientationAngle), &vFall);
        us_bTestHitchhike = FALSE;
        US_LOG(SB_TAG " rocket: the player put a quarter second ahead on an enemy's rocket's way, a metre over it\n");
        break;
      }
      if (tmHitchFrom < 0.0f) tmHitchFrom = Now();
      const FLOAT3D vRocketVel = ((CMovableEntity *)penR)->en_vCurrentTranslationAbsolute;
      const FLOAT3D vDown = vRocketVel + FLOAT3D(0, -2.0f, 0);
      physics::PlaceNow(pen, CPlacement3D(penR->GetPlacement().pl_PositionVector + vRocketVel * _pTimer->TickQuantum +
        FLOAT3D(0, 0.6f * U(), 0), pen->GetPlacement().pl_OrientationAngle), &vDown);
      break;
    }
    if (tmHitchFrom >= 0.0f && Now() - tmHitchFrom > 1.0f) us_bTestHitchhike = FALSE;
  }
  // (the Biomech's rockets - Sam's own model, as ours - a quarter bigger: each new one stretched once as it comes; only
  // the entities made since the last look - the world's next number then)
  static ULONG ulSeenUpTo = 0;
  if (pen != NULL && pen->GetWorld() != NULL) {
    CWorld *pwo = pen->GetWorld();
    if (ulSeenUpTo > pwo->wo_ulNextEntityID) ulSeenUpTo = 0;   // (a new world)
    if (pwo->wo_ulNextEntityID > ulSeenUpTo) {
      FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, itenN) {
        CEntity *penN = itenN;
        if (penN->en_ulID < ulSeenUpTo || penN->GetRenderType() != CEntity::RT_MODEL || !IsOfClass(penN, "Projectile")) continue;
        if (player::PropIndex(penN, PRJ_TYPE, -1) != 4 || penN->GetModelObject() == NULL) continue;   // (its WalkerRocket)
        penN->GetModelObject()->StretchModel(FLOAT3D(us_fEnemyRocketScale, us_fEnemyRocketScale, us_fEnemyRocketScale));
        _ctStretched++;
      }
      ulSeenUpTo = pwo->wo_ulNextEntityID;
    }
  }
  if (pen != NULL) MountEnemy(pen);
  if (pen != NULL) StepRoundTrip(pen);
  if (pen == NULL || _ar.empty()) {
    feel::Loop(feel::SND_ROCKETLOOP, FALSE);
    return;
  }
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT tmNow = Now();
  const FLOAT u = U();
  static const INDEX STEPS = 4;
  for (INDEX i = (INDEX)_ar.size() - 1; i >= 0; i--) {
    Rocket &r = _ar[i];
    if (tmNow < r.tmBorn - 0.01f || tmNow - r.tmBorn > LIFE) { Gone(i); continue; }
    r.vPrev = r.vNose;
    if (r.bHooked) continue;
    if (_bFrozen) {
      r.bRideable = TRUE;
      r.fFrozen += dt;
      if (r.fFrozen >= LEVEL_UP && !r.bLevelled) {
        r.bLevelled = TRUE;
        r.tmLevel = Now();
        // (its LevelUpEffect: its sound - scifi_glit_fx_007, 0.33, pitch 3 - and its stars and rings, drawn by OnRenderView)
        feel::Play(feel::SND_ROCKETLEVEL);
        US_LOG(SB_TAG " rocket: levelled up (frozen %.1f s)\n", r.fFrozen);
      }
      // (an enemy walking into it: Grenade.OnTriggerEnter - a frozen rocket, an enemy's body met: its Collision, as if
      // flown into - the tester, 2026-11-21: "enemies walk through a frozen rocket, it should blow up on them")
      CEntity *penE = TouchingEnemy(pen, r);
      FLOAT3D vCoin;
      if (penE != NULL) IntoEnemy(i, penE, " (frozen, walked into)");
      // (a live coin into it - its BoxCollider on layer 10, the enemies' layer: its Collision's enemy branch - a hit stop
      // and the normal explosion, not the harmless one. The tester, 2026-11-21: "a coin thrown into a frozen rocket
      // should blow it up")
      else if (coins::Touching(Middle(r), Middle(r), (TRIGGER_R + COIN_HALF) * u, vCoin)) {
        timestop::HitStop(0.05f);
        Explode(i, FALSE, FALSE, "into a coin (frozen)");
      }
      continue;
    }
    // (a magnet in an enemy - Grenade's magnets: in its field turned to it 180 degrees a second, else the newest in
    // sight straight at it; not the one ridden)
    if (r.ulId != _ulRide) {
      FLOAT3D vMag;
      BOOL bInField = FALSE;
      if (nailgun::EnemyMagnet(pen, r.vNose, vMag, bInField)) {
        FLOAT3D vTo = vMag - r.vNose;
        if (vTo.Length() > 0.01f) {
          vTo.SafeNormalize();
          if (bInField) {
            const FLOAT fCos = Clamp(r.vDir % vTo, -1.0f, 1.0f);
            const FLOAT fAngle = acosf(fCos) * 180.0f / 3.14159265f, fMax = 180.0f * dt;
            r.vDir = fAngle <= fMax ? vTo : (r.vDir + (vTo - r.vDir) * (fMax / fAngle)).SafeNormalize();
          } else {
            r.vDir = vTo;
          }
        }
      }
    }
    BOOL bGone = FALSE;
    // its velocity: along its way; ridden - 0.65 of it, turning down towards (0, -100, 0) more and more (its downpull:
    // + dt / 4.5 a second, faster heading up)
    FLOAT3D vVel = r.vDir * (SPEED * u);
    if (r.ulId == _ulRide) {
      const FLOAT3D vDown(0, -100.0f * u, 0);
      vVel = Lerp(r.vDir * (SPEED * RIDE_SPEED * u), vDown, Clamp(r.fDownpull, 0.0f, 1.0f));
      const FLOAT3D vN = vVel.Length() > 1e-4f ? vVel / vVel.Length() : FLOAT3D(0, 0, 0);
      r.fDownpull += dt / 4.5f * Max(1.0f, 1.0f + vN(2));
    }
    // (its front sphere's centre: its radius behind its nose, the capsule's tip - ours was at its tip, a radius too far)
    const FLOAT3D vBack = r.vDir * (RADIUS * u);
    for (INDEX s = 0; s < STEPS && !bGone; s++) {
      const FLOAT3D vTo = r.vNose + vVel * (dt / STEPS);
      const FLOAT fStep = (vTo - r.vNose).Length();
      // (a live coin on its way - its capsule on the coin's BoxCollider, layer 10, the enemies': its Collision's enemy
      // branch - a hit stop and the normal explosion (ours was the harmless one, as into the world); not the one he rides)
      FLOAT3D vCoin;
      if (r.ulId != _ulRide && coins::Touching(r.vNose - vBack, vTo - vBack, (RADIUS + COIN_HALF) * u, vCoin)) {
        r.vNose = vCoin + vBack;
        _fMetAt = (s + 0.5f) / STEPS;
        timestop::HitStop(0.05f);
        Explode(i, FALSE, FALSE, "into a coin");
        _fMetAt = -1.0f;
        bGone = TRUE;
        break;
      }
      CEntity *penFrom = pen;
      const FLOAT3D vStart = r.vNose - vBack, vEnd = vTo - vBack;
      FLOAT3D vFrom = vStart;
      for (INDEX k = 0; k < 4; k++) {
        const sweep::Hit hit = sweep::Sphere(penFrom, vFrom, vEnd, RADIUS * u);
        if (hit.pen == NULL) break;
        // (its front sphere's centre as it met it - its nose a radius on; when, in this tick's flight)
        FLOAT3D vWay = vEnd - vFrom;
        if (vWay.Length() > 1e-6f) vWay.SafeNormalize();
        const FLOAT3D vMet = vFrom + vWay * hit.fDist;
        const FLOAT fMet = (s + (fStep > 1e-6f ? Clamp((vMet - vStart).Length() / fStep, 0.0f, 1.0f) : 0.0f)) / STEPS;
        if (IsWorld(hit.pen)) {
          r.vNose = vMet + vBack;
          _fMetAt = fMet;
          Explode(i, FALSE, FALSE, "into the world", TRUE);
          _fMetAt = -1.0f;
          bGone = TRUE;
          break;
        }
        // (the Larva's wall battery, Sam's statue: no enemy, a thing that breaks - into it; its blast breaks it, as a
        // wall - Breakables.h)
        if (breakables::IsModel(hit.pen)) {
          r.vNose = vMet + vBack;
          // (no enemy either: its harmless explosion - its push sphere breaks it as the usual one's did)
          _fMetAt = fMet;
          Explode(i, FALSE, FALSE, breakables::IsStatue(hit.pen) ? "into a statue" : "into a battery", TRUE);
          _fMetAt = -1.0f;
          bGone = TRUE;
          break;
        }
        if (IsMonster(hit.pen) && (hit.pen->GetFlags() & ENF_ALIVE)) {
          r.vNose = vMet + vBack;
          _fMetAt = fMet;
          IntoEnemy(i, hit.pen, "");
          _fMetAt = -1.0f;
          bGone = TRUE;
          break;
        }
        // (a corpse, an item, the player: on through it)
        penFrom = hit.pen;
        vFrom = hit.vHit;
      }
      if (!bGone) r.vNose = vTo;
      // (its tail out of the gun once its nose is its length from where it was shot)
      if (!bGone && !r.bOut && (r.vNose - r.vShot).Length() >= LENGTH * u - 0.001f) r.bOut = TRUE;
    }
    if (!bGone && r.iLight != 0) lights::Move(r.iLight, r.vNose - r.vDir * ((LENGTH - 0.16f) * u));
  }
  Mount(pen);
  for (size_t i = 0; i < _ar.size(); i++) {
    Rocket &r = _ar[i];
    for (INDEX k = TRAIL_TICKS - 1; k > 0; k--) {
      r.avWas[k] = r.avWas[k - 1];
      r.avWay[k] = r.avWay[k - 1];
    }
    r.avWas[0] = r.vNose;
    r.avWay[0] = r.vDir;
  }
  // their loop: the nearest's, as loud as it's near (its source's straight rolloff: whole at 1 u, none at 40 u) - frozen
  // too: ULTRAKILL's Grenade leaves its sound alone (ours fell silent till 2026-12-02); levelled up its pitch goes from 0.5
  // to 1 (its LevelUpEffect's SetPitch)
  FLOAT fNear = 1e9f;
  BOOL bNearLevelled = FALSE;
  const FLOAT3D vMe = pen->GetPlacement().pl_PositionVector;
  for (size_t i = 0; i < _ar.size(); i++) {
    const FLOAT fDist = (_ar[i].vNose - vMe).Length() / u;
    if (fDist >= fNear) continue;
    fNear = fDist;
    bNearLevelled = _ar[i].bLevelled;
  }
  const FLOAT fVol = _ar.empty() ? 0.0f : Clamp((HEAR - fNear) / (HEAR - 1.0f), 0.0f, 1.0f);
  feel::Loop(feel::SND_ROCKETLOOP, fVol > 0.01f);
  feel::Tune(feel::SND_ROCKETLOOP, fVol, bNearLevelled ? 2.0f : 1.0f);
  _fLoopVol = fVol;
  _fLoopPitch = bNearLevelled ? 2.0f : 1.0f;
};

// --- the picture
// Sam's rocket (Projectile.es' MODEL_ROCKET, TEXTURE_ROCKET): its nose - its front, Sam's -z - at ours; its length (m)
static CModelObject *_pmoSam = NULL;
static BOOL _bSamTried = FALSE;
static FLOAT _fSamFront = 0.0f, _fSamLength = 0.0f;

static void LoadSamRocket(void) {
  if (_bSamTried) return;
  _bSamTried = TRUE;
  try {
    _pmoSam = new CModelObject;
    _pmoSam->SetData_t(CTFILENAME("Models\\Weapons\\RocketLauncher\\Projectile\\Rocket.mdl"));
    _pmoSam->mo_toTexture.SetData_t(CTFILENAME("Models\\Weapons\\RocketLauncher\\Projectile\\Rocket.tex"));
    FLOATaabbox3D box;
    _pmoSam->GetCurrentFrameBBox(box);
    _fSamFront = box.Min()(3);
    _fSamLength = box.Size()(3);
    US_LOG(SB_TAG " rocket: Sam's model: %.3f..%.3f, %.3f..%.3f, %.3f..%.3f m\n", box.Min()(1), box.Max()(1),
      box.Min()(2), box.Max()(2), box.Min()(3), box.Max()(3));
  } catch (char *strError) {
    CPrintF(SB_TAG " rocket: Sam's model: %s\n", strError);
    delete _pmoSam;
    _pmoSam = NULL;
  }
};

static usmd::Model _amdl[2];   // its body (Projectile's orange) and its red parts (tools/convert_projectile.py)

// --- its own pictures (the Rocket prefab's sprites and particles, by its numbers; ours a glow picture over it, blue while
// it's frozen - a white square on bright water - till 2026-12-02: the owner's "the rocket's time stop differs VERY much"):
//   its flame - muzzleflash: the white eight-pointed star muzzleflashshotgun 1, 0.32 u x 0.5 x 24 x 0.35 = 1.344 u across,
//   facing the eye, added, orange (1, 0.5, 0) under its additive material's tint 0.25 (its shader's x 2: a half of it; its
//   alpha's x 2 too, up to 1) - on the owner's shot it adds 118 60 0 over a dark house, a wall and the grass alike: plain
//   adding (ULTRAKILL's colour space is gamma: its PlayerSettings);
//   its SpriteController blinking - its alpha down by 50 a second to 0 and back up to 1, over and over; always on it;
//   its trail - the last 0.15 s of its tail's way, 1 u wide to nothing, orange (1, 0.5, 0) to red, its alpha 0.392 to 0, the
//   same material; frozen - gone in those 0.15 s (ours was 0.7 u, blended, till 2026-12-02);
//   frozen - FreezeEffect: RageEffectWhite, its mesh's 0.54 u x 5 x 3 x 0.35 = 2.835 u across (not its rect's 0.64: the mesh
//   is drawn, the picture's 54 x 54), its alpha 0.75, the variant's blue, and its four spokes (verticalgradient: clear at
//   their inner ends, whole at the outer; 0.105 u wide, 0.806 u long, their middles 0.8925 u out), all turning 60 degrees a
//   second, facing the eye, 0.7 u ahead of its tail;
//   levelled up (frozen a second) - LevelUpEffect, once: ten four-pointed stars (muzzleflashwhite, 0.45 u, blended by alpha)
//   thrown from a 0.45 u ball at 6.75 u a second x (1 - t)^2 over their 1 s, red to blue in a quarter of it, fading out,
//   turning a turn a second x (1 - t)^2, a trail 0.2 s behind each, 0.09 u wide to nothing, on Default-Line: its shader's
//   colour x alpha added over what's behind x (1 - alpha^2) - the same on his shot; five rings (RageEffectWhite - the whole
//   64 x 64 of it, our picture its middle 54 - blended by alpha: its shader's blending, whatever its material's floats say),
//   one each 0.05 s, each 0 to 5 u in 0.25 s, red to blue at half, clear past three quarters; its red parts light blue from
//   then on (ChangeMaterials: Projectile 2), its loop's pitch 1
struct Pic {
  const char *strFile;
  unsigned int u;
  unsigned long ulGen;
  BOOL bTried;
};
static Pic _picFlame = { "Particles\\sprite_muzzleflashshotgun_1.tga", 0, 0, FALSE };
static Pic _picStar = { "Particles\\sprite_muzzleflashwhite.tga", 0, 0, FALSE };
static Pic _picRing = { "Particles\\sprite_RageEffectWhite.tga", 0, 0, FALSE };
static Pic _picLevelled = { "Models\\Rocket_skull2_compressed_2.tga", 0, 0, FALSE };   // (tools/convert_projectile.py)

static unsigned int PicOf(Pic &p) {
  if (p.ulGen == vmdraw::Generation() && p.bTried) return p.u;
  p.bTried = TRUE;
  p.ulGen = vmdraw::Generation();
  INDEX w = 0, h = 0;
  std::vector<UBYTE> aub;
  CTString strPath = _fnmApplicationPath + "Mods\\UltraSam\\";
  strPath += p.strFile;
  p.u = tga::Read(strPath, w, h, aub) ? vmdraw::MakeTexture(w, h, &aub[0], true) : 0;
  if (p.u == 0) CPrintF(SB_TAG " rocket: no picture %s\n", p.strFile);
  return p.u;
};

// quads in the view's space, four corners each: lower left, lower right, upper left, upper right
struct Quads {
  std::vector<float> afPos, afUV;
  std::vector<UBYTE> aubCol;
  std::vector<unsigned int> auIdx;
  void Add(const FLOAT3D *av, const UBYTE *aubFour) {
    static const float afU[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
    const unsigned int n = (unsigned int)(afPos.size() / 3);
    for (INDEX k = 0; k < 4; k++) {
      afPos.push_back(av[k](1)); afPos.push_back(av[k](2)); afPos.push_back(av[k](3));
      afUV.push_back(afU[k * 2]); afUV.push_back(afU[k * 2 + 1]);
      for (INDEX c = 0; c < 4; c++) aubCol.push_back(aubFour[k * 4 + c]);
    }
    auIdx.push_back(n); auIdx.push_back(n + 1); auIdx.push_back(n + 2);
    auIdx.push_back(n + 2); auIdx.push_back(n + 1); auIdx.push_back(n + 3);
  };
  // a square round c, its half-sides ax and ay
  void AddSquare(const FLOAT3D &c, const FLOAT3D &ax, const FLOAT3D &ay, UBYTE r, UBYTE g, UBYTE b, UBYTE a) {
    const FLOAT3D av[4] = { c - ax - ay, c + ax - ay, c - ax + ay, c + ax + ay };
    UBYTE aub[16];
    for (INDEX k = 0; k < 4; k++) { aub[k * 4] = r; aub[k * 4 + 1] = g; aub[k * 4 + 2] = b; aub[k * 4 + 3] = a; }
    Add(av, aub);
  };
  // (ppic NULL: plain colours; its picture not there - an install older than it - nothing, not a bare square)
  void Draw(const float *afProj, const float *afRange, Pic *ppic, int iBlend) {
    if (auIdx.empty()) return;
    const unsigned int u = ppic != NULL ? PicOf(*ppic) : 0;
    if (ppic != NULL && u == 0) return;
    vmdraw::DrawWorld(afProj, afRange, u, &afPos[0], &afUV[0], &aubCol[0], (int)afPos.size() / 3, &auIdx[0], (int)auIdx.size(), iBlend);
  };
};

// a plane facing the eye (its AlwaysLookAtCamera) at vC in the view's space: its right and up
static void Facing(const FLOAT3D &vC, FLOAT3D &ex, FLOAT3D &ey) {
  FLOAT3D n = -vC;
  n.SafeNormalize();
  ex = FLOAT3D(0, 1, 0) * n;
  if (ex.Length() < 1e-3f) ex = FLOAT3D(1, 0, 0);
  ex.SafeNormalize();
  ey = n * ex;
};

// how far a levelled up rocket's star has come by t of its 1 s, x its speed at first: that speed x (1 - t)^2
static FLOAT WayOf(FLOAT t) {
  const FLOAT f = 1.0f - Clamp(t, 0.0f, 1.0f);
  return (1.0f - f * f * f) / 3.0f;
};

// a number 0..1 out of two, the same each frame (a levelled up rocket's stars)
static FLOAT Chance(ULONG a, ULONG b) {
  ULONG h = a * 2654435761UL ^ (b + 1) * 40503UL;
  h ^= h >> 15;
  h *= 2246822519UL;
  h ^= h >> 13;
  return (h & 0xFFFFFF) / 16777216.0f;
};

static ULONG _ctDrawn = 0, _ctRings = 0, _ctFlames = 0, _ctStars = 0, _ctPulses = 0, _ctTrails = 0;

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (_ar.empty() || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  for (INDEX m = 0; m < 2; m++) if (!_amdl[m].bTried) usmd::Load(_amdl[m], m == 0 ? "Rocket_0.usmd" : "Rocket_1.usmd", "rocket");
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  // (the depth as the world's: Sam draws it in the buffer's first 0.9, a sky or not)
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT u = U();
  const FLOAT fLerp = _bFrozen ? 1.0f : Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  const DOUBLE tmNow = gametime::Drawn();
  // (Sam's model: drawn by his own model rendering, before our pass - its nose at ours, along its way, its size; lit as
  // by its own engine, frozen too - ULTRAKILL's rocket keeps its colours: ours had a blue cast of its own)
  if (us_bSamRocket) LoadSamRocket();
  const BOOL bSam = us_bSamRocket && _pmoSam != NULL;
  const FLOAT fScale = Clamp(us_fRocketScale, 0.1f, 10.0f);
  if (bSam) {
    _pmoSam->StretchModel(FLOAT3D(fScale, fScale, fScale));
    for (size_t i = 0; i < _ar.size(); i++) {
      const Rocket &r = _ar[i];
      const FLOAT3D vNose = Lerp(r.vPrev, r.vNose, fLerp);
      FLOAT3D vC;
      aprC->PreClip(vNose, vC);
      if (vC(3) > 3.0f * u) continue;
      ANGLE3D a;
      DirectionVectorToAngles(r.vDir, a);
      BeginModelRenderingView(aprC, pdp);
      CRenderModel rm;
      rm.SetObjectPlacement(CPlacement3D(vNose + r.vDir * (_fSamFront * fScale), a));
      rm.rm_colLight = RGBToColor(210, 210, 210);
      rm.rm_colAmbient = RGBToColor(130, 130, 130);
      rm.rm_vLightDirection = FLOAT3D(0.3f, -1.0f, 0.4f).SafeNormalize();
      _pmoSam->SetupModelRendering(rm);
      _pmoSam->RenderModel(rm);
      EndModelRenderingView();
    }
  }
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  std::vector<float> afT, afTUV;
  std::vector<UBYTE> aubT;
  std::vector<unsigned int> auT;
  Quads qFlame, qRing, qSpoke, qStar, qTrail, qPulse;
  for (size_t i = 0; i < _ar.size(); i++) {
    const Rocket &r = _ar[i];
    const FLOAT3D vNose = Lerp(r.vPrev, r.vNose, fLerp);
    // (its tail as seen: Sam's model's, or ULTRAKILL's 2.1 u)
    const FLOAT3D vTail = vNose - r.vDir * (bSam ? _fSamLength * fScale : LENGTH * u);
    FLOAT3D vC;
    aprC->PreClip(vTail, vC);
    if (vC(3) > 3.0f * u) continue;
    // its body: its mesh turned along its way (its own forward - Sam's -z - onto it), shining by itself (its own light)
    ANGLE3D a;
    DirectionVectorToAngles(r.vDir, a);
    FLOATmatrix3D mRot;
    MakeRotationMatrixFast(mRot, a);
    for (INDEX m = 0; m < 2 && !bSam; m++) {
      usmd::Model &md = _amdl[m];
      if (!md.bOk) continue;
      const INDEX ctV = (INDEX)md.afPos.size() / 3;
      std::vector<float> afV(ctV * 3);
      std::vector<UBYTE> aubC(ctV * 4, 255);
      for (INDEX v = 0; v < ctV; v++) {
        const FLOAT3D vLocal(md.afPos[v * 3], md.afPos[v * 3 + 1], md.afPos[v * 3 + 2]);
        FLOAT3D vView;
        aprC->PreClip(vTail + (vLocal * u) * mRot, vView);
        afV[v * 3] = vView(1); afV[v * 3 + 1] = vView(2); afV[v * 3 + 2] = vView(3);
      }
      unsigned int uTex = usmd::Texture(md);
      if (m == 1 && r.bLevelled) {
        const unsigned int uBlue = PicOf(_picLevelled);
        if (uBlue != 0) uTex = uBlue;
      }
      vmdraw::DrawWorld(afProj, afRange, uTex, &afV[0], &md.afUV[0], &aubC[0], ctV, &md.auIdx[0], (int)md.auIdx.size());
    }
    _ctDrawn++;
    // its trail: back along its tail's way over its last 0.15 s - between this tick's end and the last's where it's drawn,
    // then three ticks back, its end between the third's and the fourth's
    const FLOAT fBody = bSam ? _fSamLength * fScale : LENGTH * u;
    const FLOAT fTick = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
    FLOAT3D avT[TRAIL_TICKS], av[TRAIL_TICKS];
    avT[0] = vTail;
    for (INDEX k = 1; k < TRAIL_TICKS; k++) avT[k] = r.avWas[k] - r.avWay[k] * fBody;
    avT[TRAIL_TICKS - 1] = Lerp(avT[TRAIL_TICKS - 2], avT[TRAIL_TICKS - 1], 1.0f - fTick);
    FLOAT afAlong[TRAIL_TICKS];
    afAlong[0] = 0.0f;
    INDEX ctT = 1;
    for (INDEX k = 1; k < TRAIL_TICKS; k++) {
      const FLOAT fStep = (avT[k] - avT[ctT - 1]).Length();
      if (fStep < 0.005f) continue;
      avT[ctT] = avT[k];
      afAlong[ctT] = afAlong[ctT - 1] + fStep;
      ctT++;
    }
    // (only what's before the eye: a ribbon faces it)
    INDEX ctV = 0;
    for (; ctV < ctT; ctV++) {
      aprC->PreClip(avT[ctV], av[ctV]);
      if (av[ctV](3) > -0.05f) break;
    }
    if (ctV >= 2) {
      const unsigned int n = (unsigned int)(afT.size() / 3);
      for (INDEX k = 0; k < ctV; k++) {
        const FLOAT f = afAlong[k] / afAlong[ctT - 1];
        FLOAT3D vSide = (av[Min(k + 1, ctV - 1)] - av[Max(k - 1, (INDEX)0)]) * av[k];
        if (vSide.Length() < 1e-6f) vSide = FLOAT3D(0, 0, 0);
        else vSide.SafeNormalize();
        vSide *= 0.5f * u * (1.0f - f);
        for (INDEX e = 0; e < 2; e++) {
          const FLOAT3D v = e == 0 ? av[k] - vSide : av[k] + vSide;
          afT.push_back(v(1)); afT.push_back(v(2)); afT.push_back(v(3));
          afTUV.push_back(0.0f); afTUV.push_back(0.0f);
          aubT.push_back(128); aubT.push_back((UBYTE)(64.0f * (1.0f - f))); aubT.push_back(0);
          aubT.push_back((UBYTE)(200.0f * (1.0f - f)));
        }
        if (k == 0) continue;
        const unsigned int q = n + (unsigned int)(k - 1) * 2;
        auT.push_back(q); auT.push_back(q + 1); auT.push_back(q + 2);
        auT.push_back(q + 2); auT.push_back(q + 1); auT.push_back(q + 3);
      }
      _ctTrails++;
    }
    FLOAT3D v0;
    aprC->PreClip(vTail - r.vDir * (0.084f * u), v0);
    // its flame: at its tail, facing the eye, blinking - 0.084 u behind it (its muzzleflash's -0.01 under the scales 24 and
    // 0.35): over its back seen from behind, all of it. In the tail's own plane one of its back's two triangles took it, the
    // other didn't (the owner's ULTRAKILL shot of 2026-12-02: its back yellow, 255 180 0 - ours orange, half of it)
    FLOAT3D ex, ey;
    if (v0(3) < -0.05f) {
      Facing(v0, ex, ey);
      const FLOAT fPhase = fmodf(Max((FLOAT)(tmNow - r.tmBorn), 0.0f) * 50.0f, 2.0f);
      const UBYTE ubA = (UBYTE)Clamp(Abs(1.0f - fPhase) * 2.0f * 255.0f, 0.0f, 255.0f);
      const FLOAT fHalf = 0.672f * u;
      qFlame.AddSquare(v0, ex * fHalf, ey * fHalf, 128, 64, 0, ubA);
    }
    // the ring: frozen; its middle a third along its body from its tail - ULTRAKILL's 0.7 of its 2.1 u
    const FLOAT3D vRing = vTail + r.vDir * ((vNose - vTail).Length() / 3.0f);
    FLOAT3D vMid;
    aprC->PreClip(vRing, vMid);
    const BOOL bSeen = vMid(3) < -0.05f;
    if (_bFrozen && bSeen) {
      Facing(vMid, ex, ey);
      const FLOAT fTurn = fmodf((FLOAT)fmod(tmNow, 6.0) * 60.0f, 360.0f) * (3.14159265f / 180.0f);
      const FLOAT3D ax = ex * cos(fTurn) + ey * sin(fTurn), ay = ey * cos(fTurn) - ex * sin(fTurn);
      const FLOAT fHalf = 1.4175f * u;
      qRing.AddSquare(vMid, ax * fHalf, ay * fHalf, 64, 231, 255, 191);
      for (INDEX k = 0; k < 4; k++) {
        const FLOAT f = k * 1.5707963f;
        const FLOAT3D d = ax * cos(f) + ay * sin(f), p = ay * cos(f) - ax * sin(f);
        const FLOAT3D vIn = vMid + d * (0.4893f * u), vOut = vMid + d * (1.2957f * u), vHalf = p * (0.0525f * u);
        const FLOAT3D av[4] = { vIn - vHalf, vIn + vHalf, vOut - vHalf, vOut + vHalf };
        const UBYTE aub[16] = { 64, 231, 255, 0, 64, 231, 255, 0, 64, 231, 255, 255, 64, 231, 255, 255 };
        qSpoke.Add(av, aub);
      }
      _ctRings++;
    }
    // levelled up: its stars and its rings, once
    const FLOAT t = (FLOAT)(tmNow - r.tmLevel);
    if (r.bLevelled && bSeen && t >= 0.0f && t < 1.0f) {
      const FLOAT fWay = WayOf(t);
      for (INDEX k = 0; k < 10; k++) {
        const FLOAT fZ = Chance(r.ulId, k * 4) * 2.0f - 1.0f, fA = Chance(r.ulId, k * 4 + 1) * 6.2831853f;
        const FLOAT fXY = Sqrt(Max(1.0f - fZ * fZ, 0.0f));
        const FLOAT3D vDir(fXY * cos(fA), fXY * sin(fA), fZ);
        const FLOAT fFrom = 0.45f * pow(Max(Chance(r.ulId, k * 4 + 2), 0.0f), 1.0f / 3.0f);
        const FLOAT3D vStar = vRing + vDir * ((fFrom + 6.75f * fWay) * u);
        FLOAT3D vS, vS1;
        aprC->PreClip(vStar, vS);
        if (vS(3) > -0.05f) continue;
        const FLOAT fBlue = Min(t / 0.25f, 1.0f);
        const UBYTE ubR = (UBYTE)(255.0f * (1.0f - fBlue)), ubG = (UBYTE)(171.6f * fBlue), ubB = (UBYTE)(255.0f * fBlue);
        const UBYTE ubA = (UBYTE)Clamp((1.0f - t) * 255.0f, 0.0f, 255.0f);
        const FLOAT fRot = Chance(r.ulId, k * 4 + 3) * 6.2831853f + 6.2831853f * fWay;
        const FLOAT3D ax = FLOAT3D(cos(fRot), sin(fRot), 0) * (0.225f * u), ay = FLOAT3D(-sin(fRot), cos(fRot), 0) * (0.225f * u);
        qStar.AddSquare(vS, ax, ay, ubR, ubG, ubB, ubA);
        // (its trail: where it was 0.2 s before)
        aprC->PreClip(vRing + vDir * ((fFrom + 6.75f * WayOf(Max(t - 0.2f, 0.0f))) * u), vS1);
        FLOAT3D vAlong = vS1 - vS;
        const FLOAT3D vSide = vAlong * vS;
        if (vAlong.Length() > 1e-4f && vSide.Length() > 1e-6f && vS1(3) < -0.05f) {
          FLOAT3D vWide = vSide;
          vWide.SafeNormalize();
          vWide *= 0.045f * u;
          const FLOAT3D av[4] = { vS - vWide, vS + vWide, vS1, vS1 };
          UBYTE aub[16];
          // (its Default-Line material: the colour by the alpha, the alpha by itself - added over what's behind it less that)
          const FLOAT fA = ubA / 255.0f;
          for (INDEX c = 0; c < 4; c++) {
            aub[c * 4] = (UBYTE)(ubR * fA);
            aub[c * 4 + 1] = (UBYTE)(ubG * fA);
            aub[c * 4 + 2] = (UBYTE)(ubB * fA);
            aub[c * 4 + 3] = (UBYTE)(ubA * fA);
          }
          qTrail.Add(av, aub);
        }
        _ctStars++;
      }
      // (the rings: facing the eye, as the frozen one)
      Facing(vMid, ex, ey);
      for (INDEX k = 0; k < 5; k++) {
        const FLOAT fAge = (t - 0.05f * (k + 1)) / 0.25f;
        if (fAge < 0.0f || fAge >= 1.0f) continue;
        const FLOAT fHalf = 2.5f * (54.0f / 64.0f) * fAge * u, fBlue = Min(fAge / 0.5f, 1.0f);
        const FLOAT fAlpha = fAge < 0.75f ? 1.0f : (1.0f - fAge) / 0.25f;
        qPulse.AddSquare(vMid, ex * fHalf, ey * fHalf, (UBYTE)(255.0f * (1.0f - fBlue)), (UBYTE)(191.0f * fBlue),
          (UBYTE)(255.0f * fBlue), (UBYTE)(255.0f * fAlpha));
        _ctPulses++;
      }
    }
  }
  if (!auT.empty()) vmdraw::DrawWorld(afProj, afRange, 0, &afT[0], &afTUV[0], &aubT[0], (int)afT.size() / 3, &auT[0], (int)auT.size(), 1);
  _ctFlames += (ULONG)qFlame.auIdx.size() / 6;
  qFlame.Draw(afProj, afRange, &_picFlame, 1);
  qRing.Draw(afProj, afRange, &_picRing, 2);
  qSpoke.Draw(afProj, afRange, NULL, 2);
  qTrail.Draw(afProj, afRange, NULL, 3);
  qStar.Draw(afProj, afRange, &_picStar, 2);
  qPulse.Draw(afProj, afRange, &_picRing, 2);
  vmdraw::End();
};

// (its models read ahead - a world's load, Main's US_OnWorldLoad: their first use read them then, a hitch)
void Preload(void) {
  for (INDEX m = 0; m < 2; m++) if (!_amdl[m].bTried) usmd::Load(_amdl[m], m == 0 ? "Rocket_0.usmd" : "Rocket_1.usmd", "rocket");
};

void Reset(void) {
  _bFeetLast = FALSE;
  for (size_t i = 0; i < _ar.size(); i++) if (_ar[i].iLight != 0) lights::Kill(_ar[i].iLight);
  _ar.clear();
  usmove::SetRideHook(&RideHook);
  _ulRide = 0;
  _bInRange = FALSE;
  _ctRides = 0;
  _ulTrip = 0;
  _penSender = NULL;
  if (_bFrozen) feel::Loop(feel::SND_ROCKETTICK, FALSE);
  _bFrozen = FALSE;
  _fFreeze = FREEZE_MAX;
  _bCanAutoUnfreeze = FALSE;
  feel::Loop(feel::SND_ROCKETLOOP, FALSE);
};

ULONG Count(void) { return (ULONG)_ar.size(); };

static INDEX ById(ULONG ulId) {
  for (INDEX i = 0; i < (INDEX)_ar.size(); i++) if (_ar[i].ulId == ulId) return i;
  return -1;
};

ULONG HookRocket(const FLOAT3D &a, const FLOAT3D &b, FLOAT fR) {
  const FLOAT3D vD = b - a;
  const FLOAT fLen2 = Max(vD % vD, 1e-6f);
  for (INDEX i = 0; i < (INDEX)_ar.size(); i++) {
    if (_ar[i].bHooked || _ar[i].ulId == _ulRide) continue;
    const FLOAT3D vMid = _ar[i].vNose - _ar[i].vDir * (LENGTH * 0.5f * U());
    const FLOAT t = Clamp(((vMid - a) % vD) / fLen2, 0.0f, 1.0f);
    if ((vMid - (a + vD * t)).Length() > fR + RADIUS * U()) continue;
    _ar[i].bHooked = TRUE;
    return _ar[i].ulId;
  }
  return 0;
};

BOOL RideStart(ULONG ulId, const FLOAT3D &vFeet) {
  const INDEX i = ById(ulId);
  if (i < 0 || _ulRide != 0 || _ulRideEnemy != 0) return FALSE;
  Rocket &r = _ar[i];
  // (its transform where he is: its riding place - 1 u past its tail - at his feet; its own way kept)
  r.bHooked = FALSE;
  r.bRideable = TRUE;
  r.vNose = r.vPrev = vFeet + r.vDir * ((LENGTH - 1.0f) * U());
  r.bOut = TRUE;
  _ulRide = r.ulId;
  _bInRange = TRUE;
  r.bRidden = TRUE;
  _ctRides++;
  _ctMounts++;
  if (_ctRides > 3) r.fDownpull += 0.25f * (_ctRides - 3);
  feel::Play(feel::SND_ROCKETRIDE);
  _strLast = "a rocket mounted off the Whiplash";
  US_LOG(SB_TAG " rocket: mounted off the Whiplash (ride %d)\n", _ctRides);
  return TRUE;
};

BOOL HoldRocket(ULONG ulId, const FLOAT3D &vAt) {
  const INDEX i = ById(ulId);
  if (i < 0) return FALSE;
  _ar[i].vNose = vAt + _ar[i].vDir * (LENGTH * 0.5f * U());
  _ar[i].bOut = TRUE;
  return TRUE;
};

BOOL HoldRocketTail(ULONG ulId, const FLOAT3D &vAt) {
  const INDEX i = ById(ulId);
  if (i < 0) return FALSE;
  _ar[i].vNose = vAt + _ar[i].vDir * (LENGTH * U());
  _ar[i].bOut = TRUE;
  return TRUE;
};

void ExplodeRocketId(ULONG ulId, INDEX iFlags, BOOL bSuper) {
  const INDEX i = ById(ulId);
  if (i < 0) return;
  Explode(i, bSuper, FALSE, bSuper ? "caught by the Whiplash, back to him in the air" : "caught by the Whiplash", FALSE,
    0.0f, iFlags);
};

INDEX Nearest(const FLOAT3D &vFrom, FLOAT fMax, FLOAT3D &vAt, const FLOAT3D *pvNear, FLOAT fNear) {
  INDEX iBest = -1;
  for (INDEX i = 0; i < (INDEX)_ar.size(); i++) {
    if (_ar[i].ulId == _ulRide) continue;
    const FLOAT3D vMid = _ar[i].vNose - _ar[i].vDir * (LENGTH * 0.5f * U());
    const FLOAT f = (vMid - vFrom).Length();
    if (f > fMax) continue;
    if (pvNear != NULL && (vMid - *pvNear).Length() >= fNear) continue;
    fMax = f;
    iBest = i;
    vAt = vMid;
  }
  return iBest;
};

void TestOver(CEntity *pen) {
  if (pen == NULL || _ar.empty()) {
    US_LOG(SB_TAG " rocket: none to stand over\n");
    return;
  }
  const Rocket &r = _ar.back();
  const FLOAT u = U();
  const FLOAT3D vAt = r.vNose - r.vDir * ((LENGTH - 1.0f) * u) + FLOAT3D(0, 1.0f * u, 0);
  CPlacement3D pl = pen->GetPlacement();
  pl.pl_PositionVector = vAt;
  pen->Teleport(pl, FALSE);
  US_LOG(SB_TAG " rocket: the player put 1 u over the newest\n");
};

BOOL Newest(FLOAT3D &vAt) {
  if (_ar.empty()) return FALSE;
  vAt = _ar.back().vNose - _ar.back().vDir * (LENGTH * 0.5f * U());
  return TRUE;
};

CTString Status(void) {
  return CTString(0, "rockets %s: %u fired, %u flying%s, freeze %.2f s left, %u freezes; %u blown up (%u super), %u shot by a "
    "beam; %u rides%s, %u on enemies' rockets%s, %u back to their senders; drawn %u (%s, x%.2f; %u Biomech's x%.2f)%s; "
    "pictures: %u trails, %u flames, %u rings, %u stars, %u pulses; their loop %.2f, pitch x%.0f; last: %s", us_bRockets ? "ULTRAKILL's" : "Sam's",
    _ctFired, (ULONG)_ar.size(),
    _bFrozen ? " (frozen)" : "", _fFreeze, _ctFreezes, _ctBlasts, _ctSuper, _ctShot, _ctMounts, _ulRide != 0 ? " (riding)" : "",
    _ctHitchhikes, _ulRideEnemy != 0 ? " (riding one)" : "", _ctRoundTrips,
    _ctDrawn, us_bSamRocket && _pmoSam != NULL ? "Sam's model" : "ULTRAKILL's model", us_fRocketScale, _ctStretched,
    us_fEnemyRocketScale,
    _ar.empty() ? "" : CTString(0, "; newest's nose at %.2f %.2f %.2f", _ar.back().vNose(1), _ar.back().vNose(2),
    _ar.back().vNose(3)).str_String, _ctTrails, _ctFlames, _ctRings, _ctStars, _ctPulses,
    _ar.empty() ? 0.0f : _fLoopVol, _ar.empty() ? 0.0f : _fLoopPitch, _strLast.str_String);
};

}
