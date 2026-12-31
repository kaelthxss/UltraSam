/* UltraSam - Sawed-On. See Saw.h; MECHANICS 3.2 tells the why of each part. */
#include "StdH.h"
#include "GameTime.h"
#include "Aim.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Saw.h"
#include "UsWeapons.h"
#include "Viewmodel.h"
#include "VmDraw.h"
#include "Usmd.h"
#include "Tga.h"
#include "Feel.h"
#include "Style.h"
#include "Physics.h"
#include "Particles.h"
#include "Sweep.h"
#include "TimeStop.h"
#include "Fist.h"
#include "SBridge.h"
#include "DualWield.h"
#include "Nailgun.h"

#include <vector>

namespace saw {

INDEX us_bSaw = TRUE;
// its TrailRenderer drawn (0: ULTRAKILL's isn't to be seen in its frames - the audit, 2026-10-20; ours showed a pale wedge)
INDEX us_bSawTrail = FALSE;
INDEX us_bTestPunchBack = FALSE;   // tests: the punch pressed as a saw's back in the player (once)

static const FLOAT U = 1.9f / 2.9f;        // m in a unit (D-013)
static const FLOAT CHARGE_BACK = 0.25f, CHARGE_BACK_OUT = 0.125f;   // a second (WeaponCharges.shoSawCharge)
static const FLOAT FORCE_RATE = 60.0f, FORCE_MAX = 60.0f;            // its grenadeForce
static const FLOAT ZONE_EVERY = 0.05f, ZONE_DAMAGE = 0.25f;           // its SawTrigger: hurtCooldown, enemyDamageOverride
// (the SawTrigger's capsule in the gun camera's space, u: right, up, ahead - its centre, its half axis; its radius)
static const FLOAT3D ZONE_AT(0.38f, 0.05f, 1.07f), ZONE_HALF(-1.88f, 0.68f, 0.0f);
static const FLOAT ZONE_R = 1.07f;
static const FLOAT SAW_DAMAGE = 1.5f;     // ChainsawProjectile.damage
static const INDEX SAW_HITS = 3;          // ...hitAmount
static const FLOAT SAW_R = 1.0f;          // u: its sweep's sphere [check: its colliders]
static const FLOAT STEP = 0.02f;          // s: its FixedUpdate
static const FLOAT LIFE = 15.0f;          // s at most (a safety: ULTRAKILL's is drawn back always)

struct Saw {
  FLOAT3D vPos, vPrev, vVel;    // m, m/s
  FLOAT3D vOrigVel;             // its way as it stopped in an enemy
  FLOAT tmBorn;
  FLOAT fIgnorePlayer;          // s since a throw or a bounce (it can't be back to the player before 0.66)
  FLOAT fBlocked;               // s its chain's been through a wall
  BOOL bStopped, bInPlayer;
  FLOAT fInPlayer;              // s back in him (gone at 0.25)
  ULONG ulEnemy;                // the enemy it's in (its hits)
  INDEX ctHitsLeft;
  FLOAT fHitWait;               // s to its next hit there
  ULONG ulSameEnemy;            // the one it just left (not again for 0.25 s)
  FLOAT fSameWait;
  FLOATmatrix3D mSpin;          // its random turn at the throw
  FLOAT fSpin;                  // its flash's spin (degrees; its New Sprite's Spin: 3600 a second)
  BOOL bPunched;                // punched on by the player (its hits ULTRAKILL's "chainsawbounce")
  // its TrailRenderer's points: where it was drawn, when (0.5 s kept)
  FLOAT3D avTrail[24];
  DOUBLE atmTrail[24];   // (as drawn - gametime::Drawn)
  INDEX ctTrail;
  particles::RibbonTrail trUk;   // ...by its way (us_iUkLooks)
};
static std::vector<Saw> _asw;

static FLOAT _fCharge = 1.0f;
static BOOL _bSawing = FALSE;
static FLOAT _fForce = 0.0f;
static FLOAT _tmZoneNext = 0.0f;
static INDEX _ctZoneHits = 0;          // the zone's hits on enemies that lived (its chainsawNonlethalHits)
// (its chainsawBroken: past 40 such hits - the camera shaken, its motor's pitch wandering 0.67..1.33 at 2 a second;
// the hits kept between sawings till 3 s without sawing pass - its shoSawResetTimer; ours began each sawing at 0 and
// had no broken saw: the owner's "something with the saw's sounds")
static BOOL _bBroken = FALSE;
static FLOAT _fResetTimer = 0.0f, _fPitch = 0.5f, _fPitchTarget = 1.0f;
static BOOL _bShownWas = FALSE;
static FLOAT _tmLast = -1.0f;
static ULONG _ctThrown = 0, _ctZone = 0, _ctSawHits = 0, _ctBounces = 0, _ctBack = 0, _ctSnapped = 0, _ctPunched = 0;
static ULONG _ctKnuckled = 0;   // its chain snapped by the Knuckleblaster (a sawblade of its own)
static CTString _strLast = "none";
static FLOAT3D _vMiddleLast(0, 0, 0);   // the player's middle at the last step (the status' distance)

static FLOAT Now(void) { return _pTimer->CurrentTick(); };
static FLOAT Rnd(FLOAT f0, FLOAT f1) { return f0 + (f1 - f0) * (rand() / (FLOAT)RAND_MAX); };

static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && (pen->GetFlags() & ENF_ALIVE) && UsBody(pen)
    && UsEnemy(pen);
};

static void View(CEntity *pen, FLOAT3D &vEyes, FLOAT3D &vFwd, FLOAT3D &vRight, FLOAT3D &vUp) {
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  vEyes = plView.pl_PositionVector;
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  vRight = FLOAT3D(m(1, 1), m(2, 1), m(3, 1));
  vUp = FLOAT3D(m(1, 2), m(2, 2), m(3, 2));
  vFwd = -FLOAT3D(m(1, 3), m(2, 3), m(3, 3));
};

static const char *_strChain = "none";   // where the chain last hung from (the status')

// Where the chain hangs from (its lineStartTransform): its gun in hand - where the saw sits on it, as the gun's clips move it
// (its ChainSawAttachPoint - viewmodel::CableStart), its rest where the gun's file has no node (made before 2026-12-03); put
// away - the player himself (its OnDisable gives it NewMovement's transform, 1.4 u under the eyes). Ours hung 0.3 u right,
// 0.35 down and 1.6 ahead of the eyes whatever the gun did: ULTRAKILL's frames beside ours, 2026-12-03 - a grey stub out in
// the air beside the kicked gun
static FLOAT3D Anchor(const CPlacement3D &plView) {
  // (by the frame's own view: by the tick's, V1 running aside, it was off by up to half a metre)
  const FLOAT3D &vEyes = plView.pl_PositionVector;
  const INDEX iHand = weapons::InHand();
  _strChain = "the player";
  if (iHand != 9 && iHand != 15) return vEyes - FLOAT3D(0, 1.4f * U, 0);
  FLOAT3D v;
  const BOOL bNode = viewmodel::CableStart(v);
  _strChain = bNode ? "the gun's node" : "its rest";
  if (!bNode) v = iHand == 9 ? FLOAT3D(0.462f, -1.036f, -2.2535f) : FLOAT3D(1.014f, -0.871f, -1.0f);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  return vEyes + v * U * m;
};

// The player's middle (what it's drawn back to - its PlayerTracker's target)
static FLOAT3D Middle(CEntity *pen) {
  FLOATaabbox3D box;
  pen->GetBoundingBox(box);
  return box.Center();
};

// (its hitter for the style: 17 its zone - ULTRAKILL's "chainsawzone", 15 the thrown saw - "chainsawprojectile", 16
// punched on - "chainsawbounce")
static void Hurt(CEntity *pen, CEntity *penE, FLOAT fUk, const FLOAT3D &vAt, const FLOAT3D &vDir, INDEX iHitter) {
  style::SetHitter(iHitter);
  // (its knockback: the thrown saw's and the punched one's 3000 - its zone's none, a HurtZone's zero force)
  hitlog::From from(iHitter == 17 ? "saw zone" : iHitter == 16 ? "saw punched" : "saw thrown");
  knockback::Next kb(iHitter == 17 ? 0.0f : 3000.0f);
  pen->InflictDirectDamage(penE, pen, DMT_BULLET, fUk * weapons::us_fDamageScale, vAt, vDir);
  style::SetHitter(0);
};

// --- sawing: the zone across the gun's front
static void Zone(CEntity *pen) {
  FLOAT3D vEyes, vFwd, vRight, vUp;
  View(pen, vEyes, vFwd, vRight, vUp);
  const FLOAT3D vC = vEyes + (vRight * ZONE_AT(1) + vUp * ZONE_AT(2) + vFwd * ZONE_AT(3)) * U;
  const FLOAT3D vH = (vRight * ZONE_HALF(1) + vUp * ZONE_HALF(2) + vFwd * ZONE_HALF(3)) * U;
  const FLOAT3D vA = vC - vH, vB = vC + vH;
  CWorld *pwo = pen->GetWorld();
  INDEX ct = 0;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!IsMonster(penE)) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    // (its box near the capsule's axis: the axis' point nearest its middle, the box's point nearest that)
    const FLOAT3D vM = box.Center();
    const FLOAT3D vAB = vB - vA;
    const FLOAT fT = Clamp(((vM - vA) % vAB) / Max(vAB % vAB, 1e-6f), 0.0f, 1.0f);
    const FLOAT3D vOn = vA + vAB * fT;
    const FLOAT3D vNear(Clamp(vOn(1), box.Min()(1), box.Max()(1)), Clamp(vOn(2), box.Min()(2), box.Max()(2)),
      Clamp(vOn(3), box.Min()(3), box.Max()(3)));
    if ((vNear - vOn).Length() > ZONE_R * U) continue;
    const ULONG ulID = penE->en_ulID;
    Hurt(pen, penE, ZONE_DAMAGE, vNear, vFwd, 17);
    // (each enemy its zone hurts shakes it 0.2 - its HurtZone.DamageEnemy, a chainsaw's)
    feel::ShakeUk(0.2f);
    CEntity *penAfter = physics::FindEntity(ulID);
    if (penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE)) _ctZoneHits++;
    ct++;
    _ctZone++;
  }
};

// (at a wall within 3 u: its sparks' loop, the camera shaken 0.1 - each frame there, its Update: each tick here, held,
// not each zone's hit)
static void WallSparks(CEntity *pen) {
  FLOAT3D vEyes, vFwd, vRight, vUp;
  View(pen, vEyes, vFwd, vRight, vUp);
  CCastRay cr(pen, vEyes, vEyes + vFwd * (3.0f * U));
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitTranslucentPortals = FALSE;
  pen->GetWorld()->CastRay(cr);
  feel::Loop(feel::SND_SAWSPARKS, cr.cr_penHit != NULL);
  if (cr.cr_penHit != NULL) feel::ShakeHold(0.1f);
};

static void StopSawing(void) {
  // (its zone off: hits counted - 3 s to their reset)
  if (_bSawing && _ctZoneHits > 0) _fResetTimer = 3.0f;
  _bSawing = FALSE;
  _fForce = 0.0f;
  feel::Loop(feel::SND_SAWCHARGE, FALSE);
  feel::Loop(feel::SND_SAWSPARKS, FALSE);
  viewmodel::SetShake(0.0f);
};

// --- the throw (its force; a Dual Wield copy's: its own, the gun's force)
static void Throw(CEntity *pen, FLOAT fForce) {
  FLOAT3D vEyes, vFwd, vRight, vUp;
  View(pen, vEyes, vFwd, vRight, vUp);
  // (half a unit ahead of the eyes - nearer a wall there)
  FLOAT fAhead = 0.5f * U;
  CCastRay cr(pen, vEyes, vEyes + vFwd * fAhead);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitTranslucentPortals = FALSE;
  pen->GetWorld()->CastRay(cr);
  if (cr.cr_penHit != NULL) fAhead = 0.0f;
  Saw s;
  s.vPos = s.vPrev = vEyes + vFwd * fAhead;
  s.vVel = vFwd * ((fForce + 10.0f) * 1.5f * U);
  s.vOrigVel = s.vVel;
  s.tmBorn = Now();
  s.fIgnorePlayer = 0.0f;
  s.fBlocked = 0.0f;
  s.bStopped = s.bInPlayer = FALSE;
  s.fInPlayer = 0.0f;
  s.ulEnemy = s.ulSameEnemy = 0;
  s.ctHitsLeft = 0;
  s.fHitWait = s.fSameWait = 0.0f;
  MakeRotationMatrixFast(s.mSpin, ANGLE3D(Rnd(0, 360), Rnd(-90, 90), Rnd(0, 360)));
  s.fSpin = 0.0f;
  s.ctTrail = 0;
  s.bPunched = FALSE;
  _asw.push_back(s);
  // (its sounds: the shot's - 0.45 x max(0.5, force / 60), pitch 0.75..0.85; the throw's bubble the quieter the harder)
  feel::PlayAt(feel::SND_SHOTGUNSHOT, Max(0.5f, fForce / FORCE_MAX), Rnd(0.75f, 0.85f));
  const FLOAT f = fForce / FORCE_MAX;
  feel::PlayAt(feel::SND_SHOTGUNTHROW, Sqrt(Max(1.0f - f * f, 0.0f)), 1.0f);
  feel::ShakeUk(1.0f);
  _ctThrown++;
  _strLast.PrintF("thrown%s at %.0f u/s (force %.0f)", dualwield::CopyNow() >= 0 ? " by a copy" : "", (fForce + 10.0f) * 1.5f,
    fForce);
  US_LOG(SB_TAG " saw: %s\n", _strLast.str_String);
};

// (a copy's saw: the gun still in hand)
static void EchoSaw(CEntity *pen, INDEX iForce, INDEX iGun) {
  if (pen == NULL || !us_bSaw || weapons::InHand() != iGun) return;
  Throw(pen, iForce / 1000.0f);
};

BOOL OnHold(CEntity *pen, BOOL bAlt, BOOL bReady, BOOL *pbThrown) {
  *pbThrown = FALSE;
  if (!us_bSaw) return FALSE;
  const FLOAT dt = _pTimer->TickQuantum;
  // (the saw on the gun: shown while the charge is full - its idle start and its idle hum)
  const BOOL bShown = _fCharge >= 1.0f;
  viewmodel::SetSawShown(bShown);
  if (bShown && !_bShownWas) feel::Play(feel::SND_SAWIDLESTART);
  _bShownWas = bShown;
  feel::Loop(feel::SND_SAWIDLE, bShown && !_bSawing);
  if (!_bSawing && bAlt && bReady && _fCharge >= 1.0f) {
    _bSawing = TRUE;
    _fForce = 0.0f;
    _tmZoneNext = Now();
    if (_fResetTimer <= 0.0f) _ctZoneHits = 0;
    _fPitch = 0.5f;
    viewmodel::Play("IdleSawing", 0.0f, 5.0f);
  }
  if (!_bSawing) return FALSE;
  if (bAlt) {
    _fForce = Min(_fForce + FORCE_RATE * dt, FORCE_MAX);
    viewmodel::SetShake(_fForce / 12000.0f);
    feel::Loop(feel::SND_SAWCHARGE, TRUE);
    if (_bBroken) {
      // (broken: its pitch on to a target at 2 a second, then a new one 1 +- 0.33)
      _fPitch = _fPitch < _fPitchTarget ? Min(_fPitch + 2.0f * dt, _fPitchTarget) : Max(_fPitch - 2.0f * dt, _fPitchTarget);
      if (_fPitch == _fPitchTarget) _fPitchTarget = 1.0f + Rnd(-0.33f, 0.33f);
    } else {
      _fPitch = (_fForce / 2.0f + 30.0f) / 60.0f;
    }
    feel::Tune(feel::SND_SAWCHARGE, 1.0f, _fPitch);
    WallSparks(pen);
    if (Now() + 0.001f >= _tmZoneNext) {
      Zone(pen);
      _tmZoneNext = Now() + ZONE_EVERY;
    }
    if (_ctZoneHits > 40 && _ctZoneHits <= 60 && !_bBroken) {
      _bBroken = TRUE;
      _fPitchTarget = 1.0f;
      feel::ShakeUk(1.0f);
      feel::Play(feel::SND_SAWBREAK);
      _strLast = "broken by sawing what lives on";
      US_LOG(SB_TAG " saw: %s\n", _strLast.str_String);
    }
    // (its saw worn by sawing what lives on: past 60 such hits it's thrown out of it, no throw)
    if (_ctZoneHits > 60) {
      _bBroken = FALSE;
      _fCharge = 0.0f;
      StopSawing();
      viewmodel::Play("FireNoReload");
      feel::Play(feel::SND_SAWBREAK);
      _strLast = "worn out sawing - gone without a throw";
      US_LOG(SB_TAG " saw: %s\n", _strLast.str_String);
      return FALSE;
    }
    return TRUE;
  }
  // let go: thrown (a broken one mended - its ShootSaw); Dual Wield's copies each their own, free (its ShootSaw Invoked
  // their delay on, the charge taken once)
  _fCharge = 0.0f;
  _bBroken = FALSE;
  Throw(pen, _fForce);
  dualwield::Echo(EchoSaw, (INDEX)(_fForce * 1000.0f), weapons::InHand());
  StopSawing();
  viewmodel::SetSawShown(FALSE);
  _bShownWas = FALSE;
  viewmodel::Play("FireNoReload");
  *pbThrown = TRUE;
  return FALSE;
};

// (a punch's - bHammer: the Jackhammer's impact, its ray 8 u along the view, no hit stop; bSnap: the Knuckleblaster's -
// its chain snapped, the saw a sawblade of its own, on to where he looks)
static BOOL PunchOn(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead, BOOL bHammer, BOOL bJustLook = FALSE,
  BOOL bSnap = FALSE) {
  if (pen == NULL || _asw.empty()) return FALSE;
  FLOAT3D vE, vFwd, vRight, vUp;
  View(pen, vE, vFwd, vRight, vUp);
  // the last one in reach (its routine punches them from the last on)
  INDEX iSaw = -1;
  for (INDEX i = 0; i < (INDEX)_asw.size(); i++) {
    const Saw &s = _asw[i];
    const FLOAT3D vRel = s.vPos - vEyes;
    const FLOAT fAhead = (vRel % vFwd) / U, fSide = Abs(vRel % vRight) / U, fUp = (vRel % vUp) / U;
    if (bHammer) {
      // (its OverlapSphere at the eyes - one back in him; its ray - the saw's own trigger round it, its ParryHelper's:
      // 1.5 u [check by eye] - the owner, 2026-10-21: "the hammer doesn't hit the saw" at a unit, none back in him)
      const FLOAT fAlong = (vRel % vAhead) / U;
      if (s.bInPlayer || (fAlong >= -1.0f && fAlong <= 8.0f && (vRel - vAhead * (vRel % vAhead)).Length() / U <= 1.5f)) iSaw = i;
      continue;
    }
    if (s.bInPlayer || (fAhead >= -1.0f && fAhead <= 6.0f && fSide <= 1.5f && fUp <= 1.5f && fUp >= -2.5f)) iSaw = i;
  }
  if (iSaw < 0 && bHammer) return FALSE;
  if (bJustLook) return TRUE;
  if (iSaw < 0) {
    const FLOAT3D vRel = _asw[0].vPos - vEyes;
    US_LOG(SB_TAG " saw: punched at, not in reach (%.1f u ahead, %.1f to a side, %.1f up)\n", (vRel % vFwd) / U,
      (vRel % vRight) / U, (vRel % vUp) / U);
    return FALSE;
  }
  Saw &s = _asw[iSaw];
  // where he looks (its GetParryLookTarget - fist::ParryLookTarget: the enemy the view's ray meets, a wall doesn't stop
  // it; none - 1000 u on. Ours took the first thing the view met, a wall too - 2026-12-01)
  const FLOAT3D vLook = fist::ParryLookTarget(pen, vEyes, vAhead);
  if (bSnap) {
    // (the Knuckleblaster's: its TurnIntoSawblade - a unit before the eyes, on at 105 u/s; its rope snapped, its
    // ropeSnapSound - CableSnap, RopeSnap - at half its volume)
    const FLOAT3D vAt = vEyes + vAhead * U;
    FLOAT3D vWay = vLook - vAt;
    if (vWay.Length() < 1e-4f) vWay = vAhead;
    nailgun::ChainsawBlade(pen, vAt, vWay.SafeNormalize() * (105.0f * U));
    _asw.erase(_asw.begin() + iSaw);
    if (_asw.empty()) feel::Loop(feel::SND_SAWLOOP, FALSE);
    feel::PlayAt(feel::SND_ZAPSNAP, 0.5f, 1.0f);
    _ctKnuckled++;
    _strLast = "its chain snapped by the Knuckleblaster: a sawblade on at 105 u/s";
    US_LOG(SB_TAG " saw: %s\n", _strLast.str_String);
    return TRUE;
  }
  // its GetPunched; a unit before the eyes, on at 105 u/s
  s.bPunched = TRUE;
  s.bInPlayer = s.bStopped = FALSE;
  s.fInPlayer = 0.0f;
  s.fIgnorePlayer = 0.0f;
  s.fSameWait = 0.0f;
  s.ulSameEnemy = 0;
  s.fBlocked = 0.0f;
  s.vPos = s.vPrev = vEyes + vAhead * U;
  FLOAT3D vWay = vLook - s.vPos;
  if (vWay.Length() < 1e-4f) vWay = vAhead;
  s.vVel = vWay.SafeNormalize() * (105.0f * U);
  s.vOrigVel = s.vVel;
  if (!bHammer) timestop::HitStop(0.1f);
  _ctPunched++;
  _strLast.PrintF("%s on at 105 u/s", bHammer ? "hammered" : "punched");
  US_LOG(SB_TAG " saw: %s\n", _strLast.str_String);
  return TRUE;
};

BOOL Punch(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) { return PunchOn(pen, vEyes, vAhead, FALSE); };
BOOL HeavyPunch(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  return PunchOn(pen, vEyes, vAhead, FALSE, FALSE, TRUE);
};
BOOL Hammer(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir) { return PunchOn(pen, vEyes, vDir, TRUE); };
BOOL InHammerReach(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  return PunchOn(pen, vEyes, vDir, TRUE, TRUE);
};

void Away(void) {
  if (_bSawing) StopSawing();
  feel::Loop(feel::SND_SAWIDLE, FALSE);
  _bShownWas = FALSE;
};

// --- a thrown saw's step (its FixedUpdate)
static BOOL Step(CEntity *pen, Saw &s, FLOAT dt) {
  const FLOAT3D vAnchor = Middle(pen);
  s.fIgnorePlayer += dt;
  if (s.fSameWait > 0.0f) {
    s.fSameWait = Max(s.fSameWait - dt, 0.0f);
    if (s.fSameWait <= 0.0f) s.ulSameEnemy = 0;
  }
  if (s.bInPlayer) {
    s.vPos = vAnchor;
    s.fInPlayer += dt;
    return s.fInPlayer < 0.25f;
  }
  if (s.bStopped) {
    // in an enemy: its hits, 0.05 s apart, while it lives - then on its way
    CEntity *penE = physics::FindEntity(s.ulEnemy);
    s.fHitWait -= dt;
    if (penE != NULL && (penE->GetFlags() & ENF_ALIVE) && s.ctHitsLeft > 0 && s.fHitWait <= 0.0f) {
      s.ctHitsLeft--;
      FLOAT3D vWay = s.vOrigVel;
      Hurt(pen, penE, SAW_DAMAGE, s.vPos, vWay.SafeNormalize(), s.bPunched ? 16 : 15);
      feel::PlayAt(feel::SND_SAWBREAK, 1.0f, 1.0f);
      _ctSawHits++;
      s.fHitWait = 0.05f;
    }
    penE = physics::FindEntity(s.ulEnemy);
    if (penE == NULL || !(penE->GetFlags() & ENF_ALIVE) || s.ctHitsLeft <= 0) {
      s.bStopped = FALSE;
      const FLOAT fSpeed = Max(s.vOrigVel.Length(), 35.0f * U);
      FLOAT3D vWay = s.vOrigVel;
      if (vWay.Length() < 1e-4f) vWay = (vAnchor - s.vPos);
      s.vVel = vWay.SafeNormalize() * fSpeed;
      s.ulSameEnemy = s.ulEnemy;
      s.fSameWait = 0.25f;
    }
    return TRUE;
  }
  // drawn back to the player: away from him - turned towards him at its distance x 10 a second; coming back - up to 100
  const FLOAT3D vToHim = vAnchor - s.vPos;
  const FLOAT fDist = vToHim.Length() / U;
  const FLOAT3D vN = fDist > 1e-4f ? vToHim / (fDist * U) : FLOAT3D(0, 1, 0);
  const FLOAT fSpeed = s.vVel.Length();
  const BOOL bBack = fSpeed > 1e-4f && ((s.vVel / fSpeed) % vN) >= 0.5f;
  if (!bBack) {
    const FLOAT3D vWant = vN * (100.0f * U);
    FLOAT3D vD = vWant - s.vVel;
    const FLOAT fMax = dt * fDist * 10.0f * U;
    if (vD.Length() > fMax) vD = vD.SafeNormalize() * fMax;
    s.vVel += vD;
  } else {
    // (its speed MoveTowards 100 by its distance x 10 a second, 10 at least; 100 at most)
    const FLOAT fNow = fSpeed / U;
    const FLOAT fStep = dt * Max(10.0f, fDist) * 10.0f;
    const FLOAT fTo = Min(100.0f, fNow < 100.0f ? Min(fNow + fStep, 100.0f) : Max(fNow - fStep, 100.0f));
    s.vVel = vN * (fTo * U);
  }
  // back to him
  if (s.fIgnorePlayer > 0.66f && fDist < 1.0f) {
    s.bInPlayer = TRUE;
    s.fInPlayer = 0.0f;
    _ctBack++;
    return TRUE;
  }
  // its chain through a wall 0.25 s: snapped - the saw a sawblade of its own, on its way at 105 u/s (its
  // TurnIntoSawblade: the way it flew, the way it went in if stopped, else away from him - its forward); its rope's
  // snap at half its volume. Ours went out
  {
    CCastRay cr(sweep::CastFrom(s.vPos), s.vPos, vAnchor);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    cr.cr_bPhysical = TRUE;
    pen->GetWorld()->CastRay(cr);
    s.fBlocked = cr.cr_penHit != NULL ? s.fBlocked + dt : 0.0f;
    if (s.fBlocked >= 0.25f) {
      FLOAT3D vWay = s.bStopped ? s.vOrigVel : s.vVel;
      if (vWay.Length() < 1e-4f) vWay = s.vPos - Middle(pen);
      if (vWay.Length() < 1e-4f) vWay = FLOAT3D(0, 0, -1);
      nailgun::ChainsawBlade(pen, s.vPos, vWay.SafeNormalize() * (105.0f * U));
      const FLOAT fFar = (s.vPos - Middle(pen)).Length() / U;
      feel::PlayAt(feel::SND_ZAPSNAP, 0.5f * Clamp(1.0f - fFar / 80.0f, 0.1f, 1.0f), 1.0f);
      _ctSnapped++;
      _strLast = "its chain blocked by a wall: snapped, the saw on as a sawblade";
      US_LOG(SB_TAG " saw: %s\n", _strLast.str_String);
      return FALSE;
    }
  }
  // on: what it meets on the way - an enemy (it stops in it), a wall (off it at half its speed)
  const FLOAT3D vTo = s.vPos + s.vVel * dt;
  const sweep::Hit h = sweep::Sphere(pen, s.vPos, vTo, SAW_R * U);
  if (h.pen != NULL && !h.bWorld && IsMonster(h.pen) && h.pen->en_ulID != s.ulSameEnemy) {
    s.bStopped = TRUE;
    s.ulEnemy = h.pen->en_ulID;
    s.ctHitsLeft = SAW_HITS;
    s.fHitWait = 0.0f;
    s.vOrigVel = s.vVel;
    s.vPos = s.vPos + (vTo - s.vPos).SafeNormalize() * h.fDist;
    _strLast.PrintF("in %s (%u)", h.pen->GetClass()->ec_pdecDLLClass->dec_strName, h.pen->en_ulID);
    US_LOG(SB_TAG " saw: %s\n", _strLast.str_String);
    return TRUE;
  }
  if (h.pen != NULL && h.bWorld) {
    FLOAT3D vNrm = -s.vVel;
    if (h.pbpo != NULL) vNrm = FLOAT3D(h.pbpo->bpo_pbplPlane->bpl_plAbsolute);
    vNrm.SafeNormalize();
    if ((vNrm % s.vVel) > 0.0f) vNrm = -vNrm;
    const FLOAT fV = s.vVel.Length();
    FLOAT3D vR = s.vVel / Max(fV, 1e-4f);
    vR = vR - vNrm * (2.0f * (vR % vNrm));
    s.vPos = s.vPos + (vTo - s.vPos).SafeNormalize() * h.fDist + vNrm * 0.02f;
    s.vVel = vR * (fV / 2.0f);
    s.fIgnorePlayer = 1.0f;
    feel::PlayAt(feel::SND_COINHIT, 0.25f / 0.35f, 1.0f / 0.65f);   // (its sparks' Ricochet, 0.25)
    particles::Spawn("BulletSpark", h.vHit, vNrm, FLOAT3D(0, 1, 0));
    _ctBounces++;
    return TRUE;
  }
  s.vPos = vTo;
  return TRUE;
};

void OnStep(CEntity *pen) {
  const FLOAT tmNow = Now();
  if (_tmLast > tmNow + 0.001f) _asw.clear();   // (the time gone back: a save loaded)
  const FLOAT dt = _tmLast < 0.0f ? 0.0f : Clamp(tmNow - _tmLast, 0.0f, 0.5f);
  _tmLast = tmNow;
  _fCharge = Min(_fCharge + dt * (_asw.empty() ? CHARGE_BACK : CHARGE_BACK_OUT), 1.0f);
  // (its shoSawResetTimer down; out - a broken saw mended)
  _fResetTimer = Max(_fResetTimer - dt, 0.0f);
  if (_bBroken && _fResetTimer <= 0.0f) _bBroken = FALSE;
  if (pen == NULL) return;
  _vMiddleLast = Middle(pen);
  // (tests: the punch the moment one's back in him - ULTRAKILL's chainsaw punch, its timing exact)
  if (us_bTestPunchBack) {
    for (size_t i = 0; i < _asw.size(); i++) {
      if (_asw[i].bInPlayer) {
        fist::us_iTestPunch = 2;
        us_bTestPunchBack = FALSE;
        break;
      }
    }
  }
  for (size_t i = 0; i < _asw.size();) {
    Saw &s = _asw[i];
    s.vPrev = s.vPos;
    BOOL bOn = gametime::Since(tmNow, s.tmBorn) < LIFE;
    for (FLOAT t = 0.0f; bOn && t < dt - 0.0001f; t += STEP) bOn = Step(pen, s, Min(STEP, dt - t));
    if (bOn) s.fSpin = fmodf(s.fSpin + 3600.0f * dt, 360.0f);
    if (!bOn) {
      _asw.erase(_asw.begin() + i);
      continue;
    }
    i++;
  }
  // its loop (the nearest one's): flying 0.5 at 0.85, in an enemy 0.75 at 1.1, back in him 0.75 at 0.5 - fainter away
  if (_asw.empty()) {
    feel::Loop(feel::SND_SAWLOOP, FALSE);
  } else {
    const Saw &s = _asw[0];
    const FLOAT fFar = (s.vPos - Middle(pen)).Length() / U;
    const FLOAT fFade = Clamp(1.0f - fFar / 80.0f, 0.1f, 1.0f);
    feel::Loop(feel::SND_SAWLOOP, TRUE);
    if (s.bInPlayer) feel::Tune(feel::SND_SAWLOOP, 1.0f * fFade, 0.5f);
    else if (s.bStopped) feel::Tune(feel::SND_SAWLOOP, 1.0f * fFade, 1.1f);
    else feel::Tune(feel::SND_SAWLOOP, 0.5f / 0.75f * fFade, 0.85f);
  }
};

// --- the picture: each saw (its body, its blade) facing away from the player, and its chain to the gun
static usmd::Model _amdl[2];
static ULONG _ctDrawn = 0;

// (its flash's picture: Models/SawFlash.tga - tools/convert_projectile.py's, its New Sprite's muzzleflashnailgun)
static unsigned int FlashTexture(void) {
  static BOOL bTried = FALSE, bOk = FALSE;
  static INDEX w = 0, h = 0;
  static std::vector<UBYTE> aub;
  static unsigned int uGL = 0;
  static ULONG ulGen = 0;
  if (!bTried) {
    bTried = TRUE;
    bOk = tga::Read(_fnmApplicationPath + CTString("Mods\\UltraSam\\Models\\SawFlash.tga"), w, h, aub);
  }
  if (!bOk) return 0;
  if (uGL == 0 || ulGen != vmdraw::Generation()) {
    uGL = vmdraw::MakeTexture(w, h, &aub[0], false);
    ulGen = vmdraw::Generation();
  }
  return uGL;
};

// its chain's picture (its LineRenderer's material, Gradient): grey across it, 16 steps straight up from its edges to its
// middle - a dark round cable to the eye; made from those numbers
static unsigned int ChainTexture(void) {
  static unsigned int uGL = 0;
  static ULONG ulGen = 0;
  if (uGL == 0 || ulGen != vmdraw::Generation()) {
    UBYTE aub[16 * 4];
    for (INDEX i = 0; i < 16; i++) {
      aub[i * 4] = aub[i * 4 + 1] = aub[i * 4 + 2] = (UBYTE)(27.7f + 30.35f * Min(i, (INDEX)15 - i));
      aub[i * 4 + 3] = 255;
    }
    uGL = vmdraw::MakeTexture(1, 16, aub, true);
    ulGen = vmdraw::Generation();
  }
  return uGL;
};

void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (_asw.empty() || penViewer == NULL || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL ||
    _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  for (INDEX m = 0; m < 2; m++) if (!_amdl[m].bTried) usmd::Load(_amdl[m], m == 0 ? "Chainsaw.usmd" : "ChainsawBlade.usmd", "saw");
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  const FLOAT3D vAnchor = Anchor(apr->pr_ViewerPlacement);
  const FLOAT3D vMiddle = Middle(penViewer);
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  std::vector<float> afC, afCUV;
  std::vector<UBYTE> aubC;
  std::vector<unsigned int> auC;
  const DOUBLE tmNow = gametime::Drawn();
  const unsigned int uFlash = FlashTexture();
  for (size_t i = 0; i < _asw.size(); i++) {
    Saw &s = _asw[i];
    if (s.bInPlayer) continue;
    const FLOAT3D vAt = Lerp(s.vPrev, s.vPos, fLerp);
    // (its trail's points: one each 1/50 s it's drawn, 0.5 s kept - its TrailRenderer's time)
    if (s.ctTrail == 0 || tmNow - s.atmTrail[0] >= 0.02 || tmNow < s.atmTrail[0]) {
      for (INDEX k = Min(s.ctTrail, (INDEX)23); k > 0; k--) { s.avTrail[k] = s.avTrail[k - 1]; s.atmTrail[k] = s.atmTrail[k - 1]; }
      s.avTrail[0] = vAt;
      s.atmTrail[0] = tmNow;
      s.ctTrail = Min(s.ctTrail + 1, (INDEX)24);
    }
    while (s.ctTrail > 0 && (tmNow - s.atmTrail[s.ctTrail - 1] > 0.5 || tmNow < s.atmTrail[s.ctTrail - 1])) s.ctTrail--;
    // (its way: away from the player - its LookAt; its body still on it - its blade's own picture blurred spins, not
    // the model: ULTRAKILL's projectile's Chainsaw has no Spin - the audit, 2026-10-20)
    FLOAT3D vAway = vAt - vMiddle;
    if (vAway.Length() < 1e-4f) vAway = FLOAT3D(0, 0, -1);
    ANGLE3D a;
    DirectionVectorToAngles(vAway.SafeNormalize(), a);
    FLOATmatrix3D mRot;
    MakeRotationMatrixFast(mRot, a);
    for (INDEX m = 0; m < 2; m++) {
      usmd::Model &md = _amdl[m];
      if (!md.bOk) continue;
      const INDEX ctV = (INDEX)md.afPos.size() / 3;
      std::vector<float> afV(ctV * 3);
      std::vector<UBYTE> aubCol(ctV * 4, 255);
      for (INDEX v = 0; v < ctV; v++) {
        // (its model's length along Unity's z - Sam's -z after the converter's flip: its nose ahead on its way, scaled
        // to its throw's size [check by eye: ULTRAKILL's projectile root's scale])
        const FLOAT3D vLocal(md.afPos[v * 3], md.afPos[v * 3 + 1], md.afPos[v * 3 + 2]);
        FLOAT3D vView;
        aprC->PreClip(vAt + (vLocal * (0.5f * U)) * mRot, vView);
        afV[v * 3] = vView(1); afV[v * 3 + 1] = vView(2); afV[v * 3 + 2] = vView(3);
      }
      vmdraw::DrawWorld(afProj, afRange, usmd::Texture(md), &afV[0], &md.afUV[0], &aubCol[0], ctV, &md.auIdx[0], (int)md.auIdx.size());
    }
    _ctDrawn++;
    // its flash: its New Sprite (muzzleflashnailgun, 3.2 u across, 0.25 u over it) facing the eye, spun 3600 deg a second
    FLOAT3D vC;
    aprC->PreClip(vAt, vC);
    if (uFlash != 0 && vC(3) < -0.01f) {
      vC(2) += 0.25f * U;
      const FLOAT h = 1.6f * U, ca = cosf(s.fSpin * (3.14159265f / 180.0f)) * h, sa = sinf(s.fSpin * (3.14159265f / 180.0f)) * h;
      const float afF[12] = { vC(1) - ca + sa, vC(2) - sa - ca, vC(3),  vC(1) + ca + sa, vC(2) + sa - ca, vC(3),
        vC(1) - ca - sa, vC(2) - sa + ca, vC(3),  vC(1) + ca - sa, vC(2) + sa + ca, vC(3) };
      const float afFUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
      const UBYTE aubF[16] = { 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };
      const unsigned int auF[6] = { 0, 1, 2, 2, 1, 3 };
      vmdraw::DrawWorld(afProj, afRange, uFlash, afF, afFUV, aubF, 4, auF, 6, 2);
    }
    // its trail: a ribbon through its last 0.5 s, 2 u wide at it to none, its variant's red (0.49) to clear white -
    // added (its Additive material's tint 0.25, doubled)
    // (us_iUkLooks: along its way, by its shader - seen from aside alone, ULTRAKILL's frames 2026-12-03; from behind the thrower
    // looks along it and it has no width on the screen: the audit of 2026-10-20 took that for none)
    if (particles::us_iUkLooks) {
      static const FLOAT afHead[4] = { 1.0f, 0.2353f, 0.2353f, 0.4902f }, afTail[4] = { 1.0f, 1.0f, 1.0f, 0.0f };
      s.trUk.Draw(aprC, afProj, afRange, vAt, tmNow, 0.5f, 2.0f, FALSE, afHead, afTail);
    } else if (us_bSawTrail && s.ctTrail >= 2) {
      std::vector<float> afT, afTUV;
      std::vector<UBYTE> aubT;
      std::vector<unsigned int> auT;
      for (INDEX k = 0; k < s.ctTrail; k++) {
        FLOAT3D vP, vN;
        aprC->PreClip(s.avTrail[k], vP);
        aprC->PreClip(s.avTrail[k == s.ctTrail - 1 ? k - 1 : k + 1], vN);
        if (vP(3) > -0.01f) vP(3) = -0.01f;
        FLOAT3D vDir = k == s.ctTrail - 1 ? vP - vN : vN - vP;
        FLOAT3D vSide = vDir * vP;
        if (vSide.Length() < 1e-6f) vSide = FLOAT3D(1, 0, 0);
        vSide.SafeNormalize();
        const FLOAT f = Clamp((FLOAT)((tmNow - s.atmTrail[k]) / 0.5), 0.0f, 1.0f);
        vSide *= (1.0f - f) * 1.0f * U;
        const FLOAT3D av[2] = { vP - vSide, vP + vSide };
        const UBYTE r = 128, g = (UBYTE)((0.235f + 0.765f * f) * 128.0f), b = g, al = (UBYTE)((1.0f - f) * 0.49f * 255.0f);
        for (INDEX j = 0; j < 2; j++) {
          afT.push_back(av[j](1)); afT.push_back(av[j](2)); afT.push_back(av[j](3));
          afTUV.push_back(0.0f); afTUV.push_back(0.0f);
          aubT.push_back(r); aubT.push_back(g); aubT.push_back(b); aubT.push_back(al);
        }
        if (k > 0) {
          const unsigned int n = (unsigned int)(k * 2);
          auT.push_back(n - 2); auT.push_back(n); auT.push_back(n - 1);
          auT.push_back(n - 1); auT.push_back(n); auT.push_back(n + 1);
        }
      }
      if (!auT.empty()) vmdraw::DrawWorld(afProj, afRange, 0, &afT[0], &afTUV[0], &aubT[0], (int)afT.size() / 3, &auT[0], (int)auT.size(), 1);
    }
    // its chain: its LineRenderer - 0.1 u wide, its picture times grey 0.66 - from the gun to it
    FLOAT3D v0, v1;
    aprC->PreClip(vAnchor, v0);
    aprC->PreClip(vAt, v1);
    FLOAT3D vSide = (v1 - v0) * v0;
    if (vSide.Length() > 1e-6f && v0(3) < -0.01f && v1(3) < -0.01f) {
      vSide.SafeNormalize();
      vSide *= 0.05f * U;
      const unsigned int n = (unsigned int)(afC.size() / 3);
      const FLOAT3D av[4] = { v0 - vSide, v0 + vSide, v1 - vSide, v1 + vSide };
      for (INDEX k = 0; k < 4; k++) {
        afC.push_back(av[k](1)); afC.push_back(av[k](2)); afC.push_back(av[k](3));
        afCUV.push_back(0.5f); afCUV.push_back(k & 1 ? 1.0f : 0.0f);
        aubC.push_back(168); aubC.push_back(168); aubC.push_back(168); aubC.push_back(255);
      }
      auC.push_back(n); auC.push_back(n + 2); auC.push_back(n + 1);
      auC.push_back(n + 1); auC.push_back(n + 2); auC.push_back(n + 3);
    }
  }
  if (!auC.empty()) vmdraw::DrawWorld(afProj, afRange, ChainTexture(), &afC[0], &afCUV[0], &aubC[0], (int)afC.size() / 3, &auC[0], (int)auC.size());
  vmdraw::End();
};

void Meter(void) {
  // its screen: the charge, red full (the variant's), else grey
  if (_fCharge >= 1.0f) viewmodel::SetMeter(1.0f, 255, 60, 60);
  else viewmodel::SetMeter(_fCharge, 128, 128, 128);
};

FLOAT Charge(void) { return _fCharge; };
FLOAT Force(void) { return _fForce; };
INDEX Out(void) { return (INDEX)_asw.size(); };

// (its models read ahead - a world's load, Main's US_OnWorldLoad: their first use read them then, a hitch)
void Preload(void) {
  for (INDEX m = 0; m < 2; m++) if (!_amdl[m].bTried) usmd::Load(_amdl[m], m == 0 ? "Chainsaw.usmd" : "ChainsawBlade.usmd", "saw");
};

void Reset(void) {
  Away();
  _asw.clear();
  _fCharge = 1.0f;
  _tmLast = -1.0f;
  _ctZoneHits = 0;
  _bBroken = FALSE;
  _fResetTimer = 0.0f;
  feel::Loop(feel::SND_SAWLOOP, FALSE);
};

CTString Status(void) {
  const CTString strFirst = _asw.empty() ? CTString("") : CTString(0, " (the first %.1f u off, %s)",
    (_asw[0].vPos - _vMiddleLast).Length() / U, _asw[0].bInPlayer ? "back in him" : _asw[0].bStopped ? "stopped" : "flying");
  return CTString(0, "saw %s: charge %.2f, %s (force %.0f), %d out%s; %u thrown, %u zone hits, %u saw hits, %u bounces, "
    "%u back, %u snapped, %u punched (%u by the Knuckleblaster: sawblades), %u drawn, the chain last from %s; last: %s",
    us_bSaw ? "on" : "off", _fCharge, _bSawing ? "sawing" : "still", _fForce, (INDEX)_asw.size(), strFirst.str_String, _ctThrown, _ctZone,
    _ctSawHits, _ctBounces, _ctBack, _ctSnapped, _ctPunched, _ctKnuckled, _ctDrawn, _strChain, _strLast.str_String);
};

}; // namespace
