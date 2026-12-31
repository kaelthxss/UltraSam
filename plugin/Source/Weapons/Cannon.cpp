/* UltraSam - Sam's SBC Cannon by ULTRAKILL's cannonball's rules. See Cannon.h. */
#include "StdH.h"
#include "Sweep.h"
#include "Aim.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Cannon.h"
#include "DualWield.h"
#include "Blast.h"
#include "Breakables.h"
#include "UsWeapons.h"
#include "UsMove.h"
#include "Fist.h"
#include "Feel.h"
#include "Style.h"
#include "Particles.h"
#include "Lights.h"
#include "Player.h"
#include "Physics.h"
#include "SBridge.h"
#include "Chunks.h"
#include "VmDraw.h"
#include "GameTime.h"
#include <vector>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace cannon {

INDEX us_bCannon = TRUE;

// Sam's
static const ULONG PW_MODEL = (402UL << 8) | 25;          // CPlayerWeapons.m_moWeapon
static const ULONG PW_AVAILABLE = (402UL << 8) | 11;      // m_iAvailableWeapons
static const ULONG PW_IRONBALLS = (402UL << 8) | 52;      // m_iIronBalls
static const ULONG SND_CANNON = (402UL << 8) | 174;       // its SOUND_CANNON (Fire.wav)
static const ULONG SND_CANNON_PREPARE = (402UL << 8) | 175;
static const ULONG PROP_SOUND0 = (401UL << 8) | 60;       // CPlayer.m_soWeapon0 (the prepare's)
static const ULONG PROP_SOUND2 = (401UL << 8) | 62;       // m_soWeapon2 (the shot's)
static const INDEX ANIM_FIRE = 1;                         // CANNON_ANIM_FIRE
#if SE1_GAME == SS_TFE
static const INDEX W_CANNON = 16;
#else
static const INDEX W_CANNON = 14;
#endif

// ULTRAKILL's
static const FLOAT GRAVITY = 40.0f;        // u/s2
static const FLOAT RADIUS = 1.0f;          // u: its SphereCollider
static const FLOAT BEAM_R = 2.0f;          // u: what beams hit - its InterruptHelper, a trigger r 0.5 x scale 4
static const FLOAT LAUNCH_SPEED = 150.0f;  // u/s: a punched ball's (its speed)
static const FLOAT DAMAGE = 5.0f;          // ULTRAKILL's: its damage
// D-033 (the owner: "a bit stronger, near Sam's damage but not that much - it doesn't kill even a common weakling"):
// its hit x this over the usual scale - 250 at most (Sam's own ball: 750), ~110 the slowest
FLOAT us_fCannonDamage = 5.0f;
static const FLOAT REGEN = 0.125f;         // the ball's charge back a second (WeaponCharges)
static const FLOAT REACH = 4.0f, HELPER = 2.0f, PUNCH_WIDTH = 1.0f;   // u: the punch, the ball's ParryHelper

static FLOAT U(void) { return usmove::_settings.fUnit; };
static FLOAT Now(void) { return _pTimer->CurrentTick(); };

struct Ball {
  FLOAT3D vPos, vPosLast, vVel;   // m, m/s
  FLOAT3D vFwd;                   // launched: its way
  BOOL bLaunched, bLaunchable, bHasBounced;
  BOOL bStill;                    // tests: it hangs where it is till punched or shot
  particles::LightCache lc;       // its light (D-025), read when stale
  INDEX ctBounces, iDurability;
  FLOAT fDamage;
  FLOAT tmBorn, tmBounce;
  std::vector<ULONG> aulHit;
  ULONG ulId;                     // (the Whiplash's hold on it)
  BOOL bHooked;                   // carried by the Whiplash: where its hook is, not by its own flight
  particles::RibbonTrail tr;      // its Trail's points (us_iUkLooks)
  BOOL bMaxSpeed;                 // its forceMaxSpeed: its hits at its whole damage, 1000 along its way
};
static std::vector<Ball> _ab;
static ULONG _ulBallNext = 1;
static ULONG _ctHooked = 0;


static FLOAT _fReady = 1.0f;      // the ball's charge (1: ready)
static FLOAT _fCharge = 0.0f;     // held: its force 0..1
static BOOL _bHolding = FALSE;
static ULONG _ctShots = 0, _ctHits = 0, _ctPunched = 0, _ctBounces = 0, _ctBroken = 0, _ctBlasts = 0, _ctWaves = 0;
static CTString _strLast = "none";

static void Eyes(CEntity *pen, FLOAT3D &vEyes, FLOAT3D &vDir) {
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  vEyes = plView.pl_PositionVector;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
};

static const char *ClassName(CEntity *pen) {
  return pen != NULL ? pen->GetClass()->ec_pdecDLLClass->dec_strName : "nothing";
};

FLOAT Holding(void) { return _bHolding ? _fCharge : -1.0f; };
FLOAT Ready(void) { return _fReady; };

// --- the shot
static void Shoot(CEntity *pen, CEntity *pw, FLOAT fCharge) {
  const BOOL bCopy = dualwield::CopyNow() >= 0;
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  const FLOAT u = U();
  Ball b;
  // (out of the eyes 1 u ahead: its ShootCannonball's position + forward - out of the eyes at a wall nearer: Muzzle; the player's speed
  // in it as the force is low; a Dual Wield copy's from its side - DualWield.h)
  b.vPos = b.vPosLast = sweep::Muzzle(pen, vEyes, vDir, u, 0.0f);
  if (bCopy) {
    FLOAT3D vRight = vDir * FLOAT3D(0, 1, 0);
    if (vRight.Length() > 0.01f) b.vPos = b.vPosLast = b.vPos + vRight.SafeNormalize() * (dualwield::Right(0.25f) * u);
  }
  b.vVel = usmove::Velocity() * (1.0f - fCharge) + vDir * (Max(15.0f, fCharge * 150.0f) * u);
  b.vFwd = vDir;
  b.bLaunched = FALSE;
  b.bLaunchable = TRUE;
  b.bHasBounced = FALSE;
  b.bStill = FALSE;
  b.ctBounces = 0;
  b.iDurability = 2;
  b.fDamage = DAMAGE;
  b.tmBorn = Now();
  b.tmBounce = -1000.0f;
  b.ulId = _ulBallNext++;
  b.bHooked = b.bMaxSpeed = FALSE;
  if (_ab.size() >= 16) _ab.erase(_ab.begin());
  _ab.push_back(b);
  // Sam's: its sound (louder by the force, as his), its fire animation; ULTRAKILL's: its RocketLauncherFire, a shake
  CSoundObject *pso = (CSoundObject *)player::Prop(pen, PROP_SOUND2);
  if (pso != NULL) {
    pso->Set3DParameters(150.0f, 30.0f, 2.0f + fCharge, 1.0f);
    pw->PlaySound(*pso, SND_CANNON, SOF_3D | SOF_VOLUMETRIC);
  }
  CModelObject *pmo = (CModelObject *)player::Prop(pw, PW_MODEL);
  if (!bCopy && pmo != NULL && pmo->GetData() != NULL) pmo->PlayAnim(ANIM_FIRE, 0);
  FLOATmatrix3D m;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  particles::Spawn("RocketLauncherFire", vEyes + FLOAT3D(dualwield::Right(0.25f), -0.4f, -1.2f) * m, vDir, FLOAT3D(0, 1, 0));
  if (!bCopy) feel::ShakeUk(0.75f);
  _ctShots++;
  _strLast.PrintF("shot: force %.2f, %.1f u/s", fCharge, b.vVel.Length() / u);
  US_LOG(SB_TAG " cannon %s\n", _strLast.str_String);
};

// (Dual Wield's copies' balls - DualWield.h: the gun's again at the force it was let go at, while it's in hand)
static FLOAT _tmInHand = -1.0f;   // (its OnFire's last tick)

static void EchoBall(CEntity *pen, INDEX iCharge, INDEX iUnused) {
  CEntity *pw = player::PropEntity(pen, (401UL << 8) | 16);
  if (pw == NULL || Now() - _tmInHand > 0.11f) return;
  Shoot(pen, pw, iCharge / 1000.0f);
};

BOOL OnFire(CEntity *pen, CEntity *pw, BOOL bFire) {
  if (pen == NULL || pw == NULL) return FALSE;
  // (drawn again: its charge gone while it was away - RocketLauncher.OnDisable: cbCharge 0, firingCannonball off. Ours
  // kept holding it and let the ball go as it came back, the button up meanwhile - the tester, 2026-11-21: "swap off a
  // charged shot and back - it fires at once, no button held")
  if (_bHolding && (Now() - _tmInHand > _pTimer->TickQuantum * 1.5f || Now() < _tmInHand)) {
    _bHolding = FALSE;
    _fCharge = 0.0f;
  }
  _tmInHand = Now();
  const FLOAT dt = _pTimer->TickQuantum;
  if (bFire && _fReady >= 1.0f) {
    // held: the force to 1 in a second, Sam's prepare
    if (!_bHolding) {
      _bHolding = TRUE;
      _fCharge = 0.0f;
      CSoundObject *pso = (CSoundObject *)player::Prop(pen, PROP_SOUND0);
      if (pso != NULL) {
        pso->Set3DParameters(50.0f, 5.0f, 3.0f, 1.0f);
        pw->PlaySound(*pso, SND_CANNON_PREPARE, SOF_3D | SOF_VOLUMETRIC);
      }
    }
    _fCharge = Min(_fCharge + dt, 1.0f);
  } else if (!bFire && _bHolding) {
    // let go: fired
    CSoundObject *pso = (CSoundObject *)player::Prop(pen, PROP_SOUND0);
    if (pso != NULL) pso->Set3DParameters(50.0f, 5.0f, 0.0f, 1.0f);
    _fCharge = Max(_fCharge, dt);
    Shoot(pen, pw, _fCharge);
    dualwield::Echo(EchoBall, (INDEX)(_fCharge * 1000.0f));
    _fReady = 0.0f;
    _fCharge = 0.0f;
    _bHolding = FALSE;
    return TRUE;
  }
  return FALSE;
};

// --- the ball
// its Break: its breakEffect, BreakParticleBig, where it is - its dust; its sounds (boulder_impact_on_stones_14 at 0.75
// +-0.1 and at 0.5 - 3D, heard 1 to 50 u, falling straight); the camera shaken 0.75, wherever he is (its CameraShake);
// its BreakChunks - eight stone bits flying (Chunks.h). Ours was the dust alone - the owner, 2026-11-20: "in ULTRAKILL
// it makes a sound as it breaks and flies apart in pieces"
static void Break(INDEX i, const char *strWhy) {
  particles::Spawn("BreakParticleBig", _ab[i].vPos, FLOAT3D(0, 0, -1), FLOAT3D(0, 1, 0));
  CEntity *penMe = player::Local();
  if (penMe != NULL) {
    const FLOAT fDist = (penMe->GetPlacement().pl_PositionVector - _ab[i].vPos).Length() / U();
    const FLOAT fVolume = Clamp((50.0f - Max(fDist, 1.0f)) / 49.0f, 0.0f, 1.0f);
    if (fVolume > 0.0f) {
      feel::PlayAt(feel::SND_BOULDER, fVolume, 1.0f + (rand() / (FLOAT)RAND_MAX - 0.5f) * 0.2f / 0.75f);
      feel::PlayAt(feel::SND_BOULDERLOW, fVolume, 1.0f);
    }
    feel::ShakeUk(0.75f);
    chunks::Break(penMe, _ab[i].vPos);
  }
  _ctBroken++;
  _strLast.PrintF("ball broken: %s", strWhy);
  US_LOG(SB_TAG " cannon %s\n", _strLast.str_String);
  _ab.erase(_ab.begin() + i);
};

// its Bounce: up 0.15 x its speed, back 5 u/s, falling; no hits for a second. FALSE: it broke (its one bounce gone)
static BOOL Bounce(Ball &b) {
  if (b.ctBounces >= 1) return FALSE;
  const FLOAT u = U();
  const FLOAT fSpeed = b.vVel.Length();
  FLOAT3D vDir = fSpeed > 0.001f ? b.vVel / fSpeed : b.vFwd;
  b.tmBounce = Now();
  b.ctBounces++;
  b.iDurability = 99;
  b.bHasBounced = TRUE;
  b.bLaunched = FALSE;
  b.bLaunchable = TRUE;
  b.vVel = FLOAT3D(0, 1, 0) * (fSpeed * 0.15f) - vDir * (5.0f * u);
  _ctBounces++;
  // (the camera shaken 1, wherever he is - its Bounce's CameraShake)
  feel::ShakeUk(1.0f);
  return TRUE;
};

// An enemy met (its Collide): FALSE - the ball's gone
static BOOL Collide(CEntity *pen, INDEX i, CEntity *penE) {
  Ball &b = _ab[i];
  for (size_t k = 0; k < b.aulHit.size(); k++) if (b.aulHit[k] == penE->en_ulID) return TRUE;
  // (just bounced: a second it marks them and hurts none - its instaBreakDefence)
  if (Now() - b.tmBounce < 1.0f) {
    b.aulHit.push_back(penE->en_ulID);
    return TRUE;
  }
  const FLOAT u = U();
  const FLOAT fSpeed = b.vVel.Length() / u;
  const BOOL bWasAlive = UsAlive(penE);
  const ULONG ulID = penE->en_ulID;
  const FLOAT fBefore = bWasAlive ? ((CLiveEntity *)penE)->en_fHealth : 0.0f;
  // (its damage: by its speed, at most its own - a launched one's speed is 150)
  // (carried by the Whiplash - its forceMaxSpeed: its whole damage, 1000 along its way)
  const FLOAT fUk = b.bMaxSpeed ? b.fDamage : fSpeed > 10.0f ? Min(b.fDamage, fSpeed * 0.15f) : 0.0f;
  FLOAT3D vDir = b.bMaxSpeed ? b.vFwd : b.vVel;
  vDir.SafeNormalize();
  if (fUk > 0.0f) {
    style::SetHitter(13);
    hitlog::From from(b.bMaxSpeed ? "cannonball on the whiplash" : "cannonball");
    knockback::Next kb(b.bMaxSpeed ? 1000.0f : fSpeed * 1000.0f, b.bMaxSpeed ? 0 : knockback::KF_NOBRAKESAIR);
    pen->InflictDirectDamage(penE, pen, DMT_PROJECTILE, fUk * weapons::us_fDamageScale * us_fCannonDamage, b.vPos, vDir);
    style::SetHitter(0);
  }
  b.aulHit.push_back(ulID);
  _ctHits++;
  CEntity *penAfter = physics::FindEntity(ulID);
  // (killed by it - its eid.dead, at once: by its health, Sam's ENF_ALIVE comes off as its death is handled, after this
  // step (UsAlive). Ours read the flag: a launched ball broke "off a live one" on the one it had just killed - never
  // through one, 2026-12-01)
  const BOOL bAlive = UsAlive(penAfter);
  // launched into a live one: CANNONBOOST, after a bounce DUNKED
  if (b.bLaunched && bWasAlive) style::AddPoints(b.bHasBounced ? 150 : 50, b.bHasBounced ? "cannonballedfrombounce" : "cannonboost");
  const FLOAT fAfter = penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE) ? ((CLiveEntity *)penAfter)->en_fHealth : 0.0f;
  _strLast.PrintF("ball hit %s (%u) at %.0f u/s%s: ULTRAKILL's %.2f (x%.1f), health %.1f -> %.1f, %s", ClassName(penE), ulID,
    fSpeed, b.bLaunched ? " (launched)" : b.bHooked ? " (on the Whiplash)" : "", fUk, us_fCannonDamage, fBefore, fAfter, bAlive ? "it lives" : "killed");
  US_LOG(SB_TAG " cannon %s\n", _strLast.str_String);
  if (!bAlive) {
    if (bWasAlive) {
      b.iDurability--;
      if (b.iDurability <= 0) { Break(i, "worn out"); return FALSE; }
      if (!b.bLaunched && !Bounce(b)) { Break(i, "its bounce gone"); return FALSE; }
      // (launched: on through the one it killed - the kill after the last of its durability breaks it)
      if (b.bLaunched) {
        _strLast.PrintF("ball on through the %s it killed (%u), its durability %d", ClassName(penE), ulID, b.iDurability);
        US_LOG(SB_TAG " cannon %s\n", _strLast.str_String);
      }
    }
    return TRUE;
  }
  if (fSpeed < 15.0f || !Bounce(b)) { Break(i, "off a live one"); return FALSE; }
  return TRUE;
};

// the box's nearest point to v within r (m)
static BOOL Touches(const FLOATaabbox3D &box, const FLOAT3D &v, FLOAT r) {
  FLOAT3D vNear;
  for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(v(k), box.Min()(k), box.Max()(k));
  return (vNear - v).Length() <= r;
};

// The enemies a ball touches moving by vMove (from where it is): FALSE - it's gone
static BOOL TouchEnemies(CEntity *pen, INDEX i, const FLOAT3D &vMove) {
  const FLOAT u = U();
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!UsEnemy(penE) || !UsBody(penE)) continue;
    // (alive by its health too: one just killed is still flagged this step - UsAlive)
    if (!UsAlive(penE)) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    BOOL bTouch = FALSE;
    for (INDEX k = 0; k <= 3 && !bTouch; k++) bTouch = Touches(box, _ab[i].vPos + vMove * (k / 3.0f), RADIUS * u);
    if (!bTouch) continue;
    if (!Collide(pen, i, penE)) return FALSE;
  }
  return TRUE;
};

static void StepBalls(CEntity *pen) {
  const FLOAT u = U(), dt = _pTimer->TickQuantum;
  static const INDEX STEPS = 6;
  const FLOAT dts = dt / STEPS;
  for (INDEX i = (INDEX)_ab.size() - 1; i >= 0; i--) {
    _ab[i].vPosLast = _ab[i].vPos;
    // (on the Whiplash: where its hook puts it - HoldBall)
    if (_ab[i].bHooked) continue;
    BOOL bGone = FALSE;
    for (INDEX s = 0; s < STEPS && !bGone; s++) {
      Ball &b = _ab[i];
      if (b.bLaunched) b.vVel = b.vFwd * (LAUNCH_SPEED * u);
      else if (b.bStill) b.vVel = FLOAT3D(0, 0, 0);
      else b.vVel += FLOAT3D(0, -GRAVITY * u, 0) * dts;
      const FLOAT3D vNew = b.vPos + b.vVel * dts;
      const FLOAT3D vMove = vNew - b.vPos;
      const FLOAT fMove = vMove.Length();
      // (the Larva's wall batteries it passes: broken at once, as Sam's walls - its Collide's Breakable.Break(); on it
      // goes, the battery down - Breakables.h)
      if (fMove > 0.0001f) {
        breakables::BatteriesAlong(pen, b.vPos, vMove / fMove, fMove, RADIUS * u, breakables::OUTRIGHT, TRUE, "cannonball");
      }
      // the world: a ray to where it goes, its radius further
      if (fMove > 0.0001f) {
        const FLOAT3D vDir = vMove / fMove;
        // (from the ball's sectors - Sweep.h; none at all with both its ends out of the world: flown off over the map)
        BOOL bOut = FALSE;
        CEntity *penFrom = sweep::CastFromTo(b.vPos, vNew + vDir * (RADIUS * u), bOut);
        CCastRay cr(penFrom, b.vPos, vNew + vDir * (RADIUS * u));
        cr.cr_ttHitModels = CCastRay::TT_NONE;
        cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
        cr.cr_bPhysical = TRUE;
        cr.cr_penHit = NULL;
        cr.cr_pbpoBrushPolygon = NULL;
        if (!bOut) raygrid::Cast(pen->GetWorld(), cr);
        if (cr.cr_penHit != NULL && cr.cr_pbpoBrushPolygon != NULL) {
          FLOAT3D vN = FLOAT3D(cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute);
          vN.SafeNormalize();
          if ((vN % vDir) > 0.0f) vN = -vN;
          // (a wall of Sam's that breaks: broken at once - its Collide's Breakable.Break(); Breakables.h)
          breakables::Hit(pen, cr.cr_penHit, cr.cr_vHit, vDir, breakables::OUTRIGHT, "cannonball");
          // a floor (under 45 degrees): its shockwave - the slam's, its force 10000 + 80 x its speed
          if ((vN % FLOAT3D(0, 1, 0)) > CosFast(45.0f)) {
            const FLOAT fSpeed = b.vVel.Length() / u;
            const FLOAT fUp = 2.0f * (10000.0f + 80.0f * fSpeed) / 1000.0f;
            usmove::Shockwave(cr.cr_vHit, FLOAT3D(0, 1, 0), fUp);
            particles::Spawn("SlamWave", cr.cr_vHit, FLOAT3D(0, 0, -1), FLOAT3D(0, 1, 0));
            _ctWaves++;
            b.vPos = cr.cr_vHit + vN * (RADIUS * u);
            Break(i, CTString(0, "on a floor, a shockwave throwing up at %.0f u/s", fUp).str_String);
          } else {
            b.vPos = cr.cr_vHit + vN * (RADIUS * u);
            Break(i, "on a wall");
          }
          bGone = TRUE;
          break;
        }
      }
      // the enemies it touches on its way
      if (!TouchEnemies(pen, i, vMove)) { bGone = TRUE; break; }
      _ab[i].vPos = vNew;
      if (Now() - _ab[i].tmBorn > (_ab[i].bStill ? 30.0f : 10.0f)) { Break(i, "too old"); bGone = TRUE; }
    }
  }
};

// --- the punch: its Cannonball.Launch
BOOL Punch(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  if (pen == NULL || _ab.empty()) return FALSE;
  const FLOAT u = U();
  INDEX iBest = -1;
  FLOAT fBest = 1e9f;
  for (INDEX i = 0; i < (INDEX)_ab.size(); i++) {
    if (!_ab[i].bLaunchable) continue;
    const FLOAT3D vTo = _ab[i].vPos - vEyes;
    const FLOAT fAlong = Clamp(vTo % vAhead, 0.0f, REACH * u);
    const FLOAT fOff = (vTo - vAhead * fAlong).Length();
    if (fOff > (HELPER + PUNCH_WIDTH) * u || fAlong >= fBest) continue;
    fBest = fAlong;
    iBest = i;
  }
  if (iBest < 0) return FALSE;
  Ball &b = _ab[iBest];
  // where the player looks (its GetParryLookTarget - fist::ParryLookTarget: the enemy the view's ray meets, a wall doesn't
  // stop it; none - 1000 u on): the ball within 10 u of it - put where the view meets something (an enemy, the world)
  // within 5 u, or 5 u ahead, its way the view's; else turned to look at it. (Ours took the first thing the view met for
  // both, a wall too - 2026-12-01)
  const FLOAT3D vLook = fist::ParryLookTarget(pen, vEyes, vAhead);
  if ((b.vPos - vLook).Length() < 10.0f * u) {
    CCastRay crNear(pen, vEyes, vEyes + vAhead * (5.0f * u));
    crNear.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
    crNear.cr_bHitTranslucentPortals = FALSE;
    sweep::Cast(pen->GetWorld(), crNear);
    const FLOAT fNear = crNear.cr_penHit != NULL ? Min(crNear.cr_fHitDistance, 5.0f * u) : 5.0f * u;
    b.vPos = b.vPosLast = vEyes + vAhead * fNear;
    b.vFwd = vAhead;
  } else {
    b.vFwd = (vLook - b.vPos).SafeNormalize();
  }
  // its Launch
  b.bLaunched = TRUE;
  b.bStill = FALSE;
  b.aulHit.clear();
  b.tmBounce = -1000.0f;
  if (b.ctBounces == 1 && b.bHasBounced) b.fDamage += 2.0f;
  b.ctBounces++;
  b.vVel = b.vFwd * (LAUNCH_SPEED * u);
  fist::ParryFlash();
  _ctPunched++;
  _strLast.PrintF("ball punched: on at 150 u/s%s", b.bHasBounced ? " after its bounce (damage 7)" : "");
  US_LOG(SB_TAG " cannon %s\n", _strLast.str_String);
  return TRUE;
};

BOOL HeavyPunch(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  if (pen == NULL || _ab.empty()) return FALSE;
  const FLOAT u = U();
  INDEX iBest = -1;
  FLOAT fBest = 1e9f;
  for (INDEX i = 0; i < (INDEX)_ab.size(); i++) {
    const FLOAT3D vTo = _ab[i].vPos - vEyes;
    const FLOAT fAlong = Clamp(vTo % vAhead, 0.0f, REACH * u);
    const FLOAT fOff = (vTo - vAhead * fAlong).Length();
    if (fOff > (HELPER + PUNCH_WIDTH) * u || fAlong >= fBest) continue;
    fBest = fAlong;
    iBest = i;
  }
  if (iBest < 0) return FALSE;
  Break(iBest, "broken by the Knuckleblaster");
  fist::ParryFlash();
  {
    const FLOAT3D vWorldUp = -((CMovableEntity *)pen)->en_vGravityDir;
    FLOAT3D vRight = vAhead * vWorldUp;
    if (vRight.Length() < 0.001f) vRight = FLOAT3D(1, 0, 0);
    vRight.SafeNormalize();
    FLOAT3D vViewUp = vRight * vAhead;
    vViewUp.SafeNormalize();
    INDEX ctPushed = 0;
    FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
      CEntity *penE = iten;
      if (!UsEnemy(penE) || !(penE->GetFlags() & ENF_ALIVE)) continue;
      FLOATaabbox3D box;
      penE->GetBoundingBox(box);
      const FLOAT3D vTo = box.Center() - vEyes;
      const FLOAT fHalf = box.Size().Length() * 0.5f;
      const FLOAT fAlong = vTo % vAhead;
      if (Abs(vTo % vRight) > 5.0f * u + fHalf || Abs(vTo % vViewUp) > 1.0f * u + fHalf || fAlong < -1.0f * u - fHalf ||
        fAlong > 21.0f * u + fHalf) continue;
      // (its DeliverDamage of 0: a push alone - Sam's damage of nothing reaches no one)
      knockback::Push(penE, 50000.0f, knockback::KF_NOBRAKES, vAhead);
      ctPushed++;
    }
    if (ctPushed > 0) US_LOG(SB_TAG " cannon: the Knuckleblaster's push - %d enemies along the view at 50 u/s\n", ctPushed);
  }
  // (his velocity up: the view's down x 42 - looking down at it, a jump off it)
  const FLOAT3D vUp = -((CMovableEntity *)pen)->en_vGravityDir;
  FLOAT3D v = usmove::Velocity();
  v = v - vUp * (v % vUp) + vUp * ((-(vAhead % vUp)) * 42.0f * u);
  usmove::SetVelocity(v, FALSE);
  _ctPunched++;
  return TRUE;
};

// --- shot: its Explosion Big
INDEX BeamHit(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAlong, FLOAT fBeamRadius) {
  const FLOAT u = U();
  INDEX iBest = -1;
  fAlong = fMax;
  for (INDEX i = 0; i < (INDEX)_ab.size(); i++) {
    const FLOAT3D vTo = _ab[i].vPos - vFrom;
    const FLOAT f = vTo % vDir;
    if (f < 0.0f || f > fAlong) continue;
    // (its sphere and the beam's own around it - RevolverBeam's SphereCast: 0.4 a beam of one hit, 0.6 a piercing one,
    // 1.2 the rail's)
    if ((vTo - vDir * f).Length() > (fBeamRadius < 0.0f ? RADIUS : BEAM_R + fBeamRadius) * u) continue;
    fAlong = f;
    iBest = i;
  }
  return iBest;
};

static INDEX BallById(ULONG ulId) {
  for (INDEX i = 0; i < (INDEX)_ab.size(); i++) if (_ab[i].ulId == ulId) return i;
  return -1;
};

ULONG HookBall(const FLOAT3D &a, const FLOAT3D &b, FLOAT fR) {
  const FLOAT3D vD = b - a;
  const FLOAT fLen2 = Max(vD % vD, 1e-6f);
  for (INDEX i = 0; i < (INDEX)_ab.size(); i++) {
    Ball &bl = _ab[i];
    if (bl.bHooked) continue;
    const FLOAT t = Clamp(((bl.vPos - a) % vD) / fLen2, 0.0f, 1.0f);
    if ((bl.vPos - (a + vD * t)).Length() > fR + RADIUS * U()) continue;
    // (its Unlaunch - still, launchable again; forceMaxSpeed; InstaBreakDefenceCancel - no grace after a bounce)
    bl.bHooked = bl.bMaxSpeed = TRUE;
    bl.bLaunched = FALSE;
    bl.bLaunchable = TRUE;
    bl.vVel = FLOAT3D(0, 0, 0);
    bl.tmBounce = -1000.0f;
    particles::Spawn("BulletSpark", bl.vPos, -vD, FLOAT3D(0, 1, 0));
    _ctHooked++;
    _strLast = "ball caught by the Whiplash";
    US_LOG(SB_TAG " cannon %s\n", _strLast.str_String);
    return bl.ulId;
  }
  return 0;
};

BOOL HoldBall(CEntity *pen, ULONG ulId, const FLOAT3D &vAt, const FLOAT3D &vDir) {
  const INDEX i = BallById(ulId);
  if (i < 0 || pen == NULL) return FALSE;
  _ab[i].vPosLast = _ab[i].vPos;
  _ab[i].vFwd = vDir;
  _ab[i].vVel = FLOAT3D(0, 0, 0);
  // (its trigger meets what it's dragged through)
  if (!TouchEnemies(pen, i, vAt - _ab[i].vPos)) return FALSE;
  _ab[i].vPos = vAt;
  return TRUE;
};

void ReleaseBall(ULONG ulId, const FLOAT3D &vVel) {
  const INDEX i = BallById(ulId);
  if (i < 0) return;
  // (its hitEnemies cleared, forceMaxSpeed off)
  _ab[i].bHooked = _ab[i].bMaxSpeed = FALSE;
  _ab[i].aulHit.clear();
  _ab[i].vVel = vVel;
};

BOOL BallHit(ULONG ulId, ULONG ulEnemy) {
  const INDEX i = BallById(ulId);
  if (i < 0) return FALSE;
  for (size_t k = 0; k < _ab[i].aulHit.size(); k++) if (_ab[i].aulHit[k] == ulEnemy) return TRUE;
  return FALSE;
};

INDEX Nearest(const FLOAT3D &vFrom, FLOAT fMax, FLOAT3D &vAt, const FLOAT3D *pvNear, FLOAT fNear) {
  INDEX iBest = -1;
  for (INDEX i = 0; i < (INDEX)_ab.size(); i++) {
    const FLOAT f = (_ab[i].vPos - vFrom).Length();
    if (f > fMax) continue;
    if (pvNear != NULL && (_ab[i].vPos - *pvNear).Length() >= fNear) continue;
    fMax = f;
    iBest = i;
    vAt = _ab[i].vPos;
  }
  return iBest;
};

void Explode(CEntity *pen, INDEX iBall, BOOL bFlash) {
  if (iBall < 0 || iBall >= (INDEX)_ab.size()) return;
  // (its Explosion Big - Blast.h)
  blast::Start(_ab[iBall].vPos, blast::BIG);
  _ab.erase(_ab.begin() + iBall);
  if (bFlash) fist::ParryFlash(FALSE);
  _ctBlasts++;
  _strLast = "ball shot: blown up";
  US_LOG(SB_TAG " cannon %s\n", _strLast.str_String);
};

void OnStep(CEntity *pen) {
  if (pen == NULL) return;
  // (the time went back - a save loaded: none)
  static FLOAT _tmLast = -1.0f;
  if (Now() < _tmLast - 0.001f) Reset();
  _tmLast = Now();
  _fReady = Min(_fReady + REGEN * _pTimer->TickQuantum, 1.0f);
  // Sam's pocket: one ball while the cannon is his to pick (his choosing skips it with none)
  CEntity *pw = player::PropEntity(pen, (401UL << 8) | 16);
  if (pw != NULL && us_bCannon) {
    const INDEX iAvail = player::PropIndex(pw, PW_AVAILABLE, 0);
    INDEX *piBalls = (INDEX *)player::Prop(pw, PW_IRONBALLS);
    if ((iAvail & (1 << (W_CANNON - 1))) && piBalls != NULL && *piBalls < 1) *piBalls = 1;
  }
  if (!us_bCannon) return;
  StepBalls(pen);
};

// --- drawing the balls: Sam's model
static CModelObject *_pmoBall = NULL;
static BOOL _bBallTried = FALSE;

static FLOAT3D _vBallCenter(0, 0, 0);   // (its model's middle off its handle - stretched: its handle is at its bottom)

static void LoadBall(void) {
  if (_bBallTried) return;
  _bBallTried = TRUE;
  try {
    _pmoBall = new CModelObject;
    _pmoBall->SetData_t(CTFILENAME("Models\\Weapons\\Cannon\\Projectile\\CannonBall.mdl"));
    _pmoBall->mo_toTexture.SetData_t(CTFILENAME("Models\\Weapons\\Cannon\\Projectile\\IronBall.tex"));
    FLOATaabbox3D box;
    _pmoBall->GetCurrentFrameBBox(box);
    const FLOAT fR = Max(Max(box.Size()(1), box.Size()(2)), box.Size()(3)) * 0.5f;
    const FLOAT s = fR > 0.001f ? RADIUS * U() / fR : 1.0f;
    _pmoBall->StretchModel(FLOAT3D(s, s, s));
    _vBallCenter = box.Center() * s;
    US_LOG(SB_TAG " cannon: the ball model: %.3f..%.3f, %.3f..%.3f, %.3f..%.3f, stretched %.3f\n", box.Min()(1), box.Max()(1),
      box.Min()(2), box.Max()(2), box.Min()(3), box.Max()(3), s);
  } catch (char *strError) {
    CPrintF(SB_TAG " cannon: the ball's model: %s\n", strError);
    delete _pmoBall;
    _pmoBall = NULL;
  }
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (_ab.empty() || pdp == NULL || !apr.IsPerspective()) return;
  LoadBall();
  if (_pmoBall == NULL) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  // (the depth as the world's: Sam draws it in the buffer's first 0.9 with a sky or without - measured 2026-10-19 in Sand
  // Canyon and the Tomb of Ramses, no sky: 0.823 for a floor 2.19 m off - the Tomb's coins and stains were behind it all)
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  const FLOAT fLerp = _pTimer->GetLerpFactor();
  for (size_t i = 0; i < _ab.size(); i++) {
    const FLOAT3D v = Lerp(_ab[i].vPosLast, _ab[i].vPos, fLerp);
    // (just out of the eyes - 1 u ahead, its own size: the screen's near plane through it; drawn once it's off them)
    if ((v - apr->ViewerPlacementR().pl_PositionVector).Length() < RADIUS * U() * 2.0f) continue;
    FLOAT afL[3];
    afL[0] = afL[1] = afL[2] = 1.0f;
    particles::CachedLight(pdp, aprC, v, _ab[i].lc, afL);
    BeginModelRenderingView(aprC, pdp);
    CRenderModel rm;
    const ANGLE3D aSpin((Now() - _ab[i].tmBorn) * 360.0f, 0, 0);
    FLOATmatrix3D mSpin;
    MakeRotationMatrixFast(mSpin, aSpin);
    rm.SetObjectPlacement(CPlacement3D(v - _vBallCenter * mSpin, aSpin));
    rm.rm_colLight = RGBToColor((UBYTE)Clamp(afL[0] * 150.0f, 0.0f, 255.0f), (UBYTE)Clamp(afL[1] * 150.0f, 0.0f, 255.0f),
      (UBYTE)Clamp(afL[2] * 150.0f, 0.0f, 255.0f));
    rm.rm_colAmbient = RGBToColor((UBYTE)Clamp(afL[0] * 90.0f, 0.0f, 255.0f), (UBYTE)Clamp(afL[1] * 90.0f, 0.0f, 255.0f),
      (UBYTE)Clamp(afL[2] * 90.0f, 0.0f, 255.0f));
    rm.rm_vLightDirection = FLOAT3D(0.3f, -1.0f, 0.4f).SafeNormalize();
    _pmoBall->SetupModelRendering(rm);
    _pmoBall->RenderModel(rm);
    EndModelRenderingView();
  }
  // its Trail (its TrailRenderer: 0.25 s, 1.5 u wide at it, straight to nothing; white at 0.49 to 0, the shared Additive)
  if (particles::us_iUkLooks && vmdraw::Ready() && _pGfx != NULL && _pGfx->GetCurrentAPI() == GAT_OGL) {
    static const FLOAT afHead[4] = { 1.0f, 1.0f, 1.0f, 0.4902f }, afTail[4] = { 1.0f, 1.0f, 1.0f, 0.0f };
    float afProj[16], afRange[2];
    BeginModelRenderingView(aprC, pdp);
    vmdraw::ReadProjection(afProj, afRange);
    EndModelRenderingView();
    vmdraw::Begin();
    if (!vmdraw::SameContext()) vmdraw::Forget();
    for (size_t i = 0; i < _ab.size(); i++) {
      _ab[i].tr.Draw(aprC, afProj, afRange, Lerp(_ab[i].vPosLast, _ab[i].vPos, fLerp), gametime::Drawn(), 0.25f, 1.5f, FALSE,
        afHead, afTail);
    }
    vmdraw::End();
  }
};

void Away(void) {
  _bHolding = FALSE;
  _fCharge = 0.0f;
};

void Reset(void) {
  _ab.clear();
  _fReady = 1.0f;
  _fCharge = 0.0f;
  _bHolding = FALSE;
};

CTString Status(void) {
  return CTString(0, "cannon %s: ball %s (%.2f), %s; %d balls, %d blasts; %u shots, %u hits, %u punched, %u bounces, "
    "%u broken, %u blown up, %u floor waves; last: %s", us_bCannon ? "ULTRAKILL's" : "Sam's",
    _fReady >= 1.0f ? "ready" : "coming back", _fReady, _bHolding ? CTString(0, "held at %.2f", _fCharge).str_String :
    "not held", (INDEX)_ab.size(), (INDEX)blast::Count(), _ctShots, _ctHits, _ctPunched, _ctBounces, _ctBroken, _ctBlasts,
    _ctWaves, _strLast.str_String);
};

void TestBall(CEntity *pen, const char *strArgs) {
  if (pen == NULL) return;
  float fAhead = 3.0f, fSpeed = 30.0f;
  char achMode[16] = "";
  sscanf(strArgs, "%f %f %15s", &fAhead, &fSpeed, achMode);
  FLOAT3D vEyes, vDir;
  Eyes(pen, vEyes, vDir);
  const FLOAT u = U();
  Ball b;
  b.vPos = b.vPosLast = vEyes + vDir * (fAhead / 1.0f);
  b.vVel = vDir * (fSpeed * u);
  b.vFwd = vDir;
  b.bLaunched = strcmp(achMode, "launched") == 0;
  b.bStill = strcmp(achMode, "still") == 0;
  b.bLaunchable = TRUE;
  b.bHasBounced = FALSE;
  b.ctBounces = b.bLaunched ? 1 : 0;
  b.iDurability = 2;
  b.fDamage = DAMAGE;
  b.tmBorn = Now();
  b.tmBounce = -1000.0f;
  b.ulId = _ulBallNext++;
  b.bHooked = b.bMaxSpeed = FALSE;
  _ab.push_back(b);
  US_LOG(SB_TAG " test ball: %.1f m ahead, %.0f u/s%s\n", fAhead, fSpeed, b.bLaunched ? ", launched" : "");
};

}; // namespace
