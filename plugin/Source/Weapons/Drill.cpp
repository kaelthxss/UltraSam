/* UltraSam - the Screwdriver railcannon's drill. See Drill.h. */
#include "StdH.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Drill.h"
#include "UsWeapons.h"
#include "Feel.h"
#include "Style.h"
#include "Particles.h"
#include "Player.h"
#include "Physics.h"
#include "SBridge.h"
#include "Sweep.h"
#include "Fist.h"
#include "UsMove.h"
#include "VmDraw.h"
#include "GameTime.h"
#include "Usmd.h"
#include "Tga.h"
#include <vector>
#include <stdlib.h>

namespace drill {

static const FLOAT SPEED = 250.0f, PUNCH_SPEED = 150.0f;   // u/s: its shot's force, its Punched's
static const FLOAT GRAVITY = 40.0f;                        // u/s^2: ULTRAKILL's (its Rigidbody's)
static const FLOAT TIP = 3.0f, RADIUS = 0.15f;             // u: its trigger box ahead of its back, half its width
static const FLOAT DAMAGE = 3.0f;                          // its damage
static const INDEX DRILL_HITS = 116;                       // its drillHits
static const FLOAT DRILL_DAMAGE = 0.0625f, PUNCH_DAMAGE = 4.0f;
static const FLOAT NOT_HIT = 5.0f, MASTER = 30.0f, ON_CORPSE = 1.0f;   // s: its DestroyIfNotHit, MasterDestroy, ...OnCorpse
static const FLOAT SPIN = 14400.0f;                        // degrees a second drilling
// (its FixedUpdate: a hit, then its drillCooldown 0.05 run down by 0.008 s steps - the next hit the step after it's out:
// one every 8 steps, 0.064 s - 116 of them in 7.36 s. Ours hit every tick, 0.05 s - 5.8 s, 28 % faster. And its
// TimeBomb, 8 s from its first stick (StartCountdown) - a punch doesn't start it again: after a CORKSCREW BLOW the next
// enemy gets what's left of the 8 s. The audit, 2026-12-01)
static const FLOAT DRILL_EVERY = 8 * 0.008f, TIME_BOMB = 8.0f;

struct Drill {
  FLOAT3D vPos, vPrev, vVel, vFwd;   // m: its back (its tip TIP u ahead)
  INDEX iState;                      // 0 flying, 1 drilling, 2 on a corpse
  ULONG ulTarget;                    // the one it's in (or was: a punched one flies on through him)
  FLOAT3D vRel, vFwdRel;             // drilling: its place, its way in his space
  FLOAT fDamageLeft;
  INDEX ctLeft;
  FLOAT tmFlown, tmBorn, tmCorpse;   // shot (or punched) at; made; its target dead at
  FLOAT tmBomb;                      // its first stick (its TimeBomb counting from it; -1 not yet)
  FLOAT fDrillWait;                  // s to its next drill hit (DRILL_EVERY each)
  BOOL bPunched;
  FLOAT fSpin;
  particles::LightCache lc;
  std::vector<FLOAT3D> avTrail;     // its trail: its back's places (a tick apart, the newest last)
  std::vector<FLOAT> afTrail;       // ...and when
};
static std::vector<Drill> _adr;
static usmd::Model _md;
// (no flash at its back: Harpoon Malicious' muzzleflash child is off in its prefab and its code never turns it on - ours
// drew a 1.6 u one always: the owner's "the drill's much too fat", 2026-10-21)
static const FLOAT TRAIL_TIME = 1.0f, TRAIL_WIDTH = 0.5f;   // s, u
static ULONG _ctShot = 0, _ctStuck = 0, _ctDrillHits = 0, _ctPunched = 0, _ctBroken = 0, _ctDrawn = 0;
static CTString _strLast = "none";

static FLOAT U(void) { return usmove::_settings.fUnit; };
static FLOAT Now(void) { return _pTimer->CurrentTick(); };

static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && (pen->GetFlags() & ENF_ALIVE) && UsBody(pen) &&
    UsEnemy(pen);
};

static FLOAT3D RelTo(CEntity *penE, const FLOAT3D &v, BOOL bPoint) {
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, penE->GetPlacement().pl_OrientationAngle);
  return (bPoint ? v - penE->GetPlacement().pl_PositionVector : v) * !m;
};
static FLOAT3D FromRel(CEntity *penE, const FLOAT3D &v, BOOL bPoint) {
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, penE->GetPlacement().pl_OrientationAngle);
  return (bPoint ? penE->GetPlacement().pl_PositionVector : FLOAT3D(0, 0, 0)) + v * m;
};

static void Hurt(CEntity *pen, CEntity *penE, FLOAT fDamage, INDEX iHitter, const FLOAT3D &vAt, const FLOAT3D &vDir) {
  style::SetHitter(iHitter);
  hitlog::From from(iHitter == 11 ? "drill punched" : iHitter == 12 ? "drill first hit" : "drill");
  knockback::Next kb(0.0f);
  pen->InflictDirectDamage(penE, pen, DMT_BULLET, fDamage * weapons::us_fDamageScale, vAt, vDir);
  style::SetHitter(0);
};

static BOOL Dead(ULONG ulID) {
  CEntity *pen = physics::FindEntity(ulID);
  return pen == NULL || !(pen->GetFlags() & ENF_ALIVE) || ((CLiveEntity *)pen)->en_fHealth <= 0.0f;
};

// (its sphere's way with the enemies' thrown things passed through: the Malicious' beam and the flying drill meet no
// projectile in ULTRAKILL - only the world and enemies; ours stopped at a Biomech's rocket or a lava ball - the audit,
// 2026-12-01. fDist from vFrom, as sweep::Sphere's)
static sweep::Hit SweepPastShots(CEntity *penOrigin, const FLOAT3D &vFrom, const FLOAT3D &vTo, FLOAT fR) {
  FLOAT3D vDir = vTo - vFrom;
  const FLOAT fLen = vDir.Length();
  if (fLen > 0.0001f) vDir /= fLen;
  CEntity *penFrom = penOrigin;
  FLOAT fDone = 0.0f;
  sweep::Hit h;
  for (INDEX k = 0; k < 8; k++) {
    h = sweep::Sphere(penFrom, vFrom + vDir * fDone, vTo, fR);
    if (h.pen == NULL || h.bWorld || !fist::IsThrown(h.pen)) break;
    fDone += Max(h.fDist, 0.01f);
    penFrom = h.pen;
    if (fDone >= fLen) { h.pen = NULL; return h; }
  }
  if (h.pen != NULL) h.fDist += fDone;
  return h;
};

void Fire(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  Drill d;
  d.vPos = d.vPrev = vEyes;
  d.vFwd = vDir;
  d.vVel = vDir * (SPEED * U());
  d.iState = 0;
  d.ulTarget = 0;
  d.fDamageLeft = DAMAGE;
  d.ctLeft = DRILL_HITS;
  d.tmFlown = d.tmBorn = Now();
  d.tmCorpse = -1.0f;
  d.tmBomb = -1.0f;
  d.fDrillWait = 0.0f;
  d.bPunched = FALSE;
  d.fSpin = 0.0f;
  if (_adr.size() >= 16) _adr.erase(_adr.begin());
  _adr.push_back(d);
  _ctShot++;
  _strLast = "shot";
};

static void Break(INDEX i, const char *strWhy) {
  Drill &d = _adr[i];
  particles::Spawn("BreakParticleMetalSaw", d.vPos + d.vFwd * (TIP * U()), -d.vFwd, FLOAT3D(0, 1, 0));
  _ctBroken++;
  _strLast.PrintF("broken: %s", strWhy);
  US_LOG(SB_TAG " drill %s\n", _strLast.str_String);
  _adr.erase(_adr.begin() + i);
};

BOOL Punch(CEntity *pen, CEntity *penE, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  if (pen == NULL || penE == NULL) return FALSE;
  // (its drillers' last)
  for (INDEX i = (INDEX)_adr.size() - 1; i >= 0; i--) {
    Drill &d = _adr[i];
    if (d.iState != 1 || d.ulTarget != penE->en_ulID) continue;
    d.vPos = d.vPrev = vEyes;
    d.vFwd = vAhead;
    d.vVel = vAhead * (PUNCH_SPEED * U());
    d.iState = 0;
    d.bPunched = TRUE;
    d.fDamageLeft = DAMAGE;
    d.tmFlown = Now();
    const FLOAT fDamage = PUNCH_DAMAGE + d.ctLeft * DRILL_DAMAGE;
    const FLOAT fBefore = ((CLiveEntity *)penE)->en_fHealth;
    Hurt(pen, penE, fDamage, 11, penE->GetPlacement().pl_PositionVector, vAhead);
    d.ctLeft = DRILL_HITS;
    _ctPunched++;
    _strLast.PrintF("punched on: %.4f to %u (health %.2f -> %.2f)", fDamage, penE->en_ulID, fBefore,
      Dead(penE->en_ulID) ? 0.0f : ((CLiveEntity *)penE)->en_fHealth);
    US_LOG(SB_TAG " drill %s\n", _strLast.str_String);
    return TRUE;
  }
  return FALSE;
};

void OnStep(CEntity *pen) {
  if (pen == NULL) return;
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT u = U();
  INDEX iDrilling = -1;
  for (INDEX i = (INDEX)_adr.size() - 1; i >= 0; i--) {
    Drill &d = _adr[i];
    // (the time gone back - a save loaded: gone)
    if (Now() < d.tmBorn - 0.001f || Now() - d.tmBorn > MASTER) { _adr.erase(_adr.begin() + i); continue; }
    if (d.tmBomb >= 0.0f && Now() - d.tmBomb >= TIME_BOMB - 0.001f) { Break(i, "its time bomb - 8 s from its first stick"); continue; }
    if (d.iState == 2) {
      if (Now() >= d.tmCorpse + ON_CORPSE) Break(i, "on a corpse");
      continue;
    }
    if (d.iState == 1) {
      CEntity *penT = physics::FindEntity(d.ulTarget);
      if (penT == NULL || Dead(d.ulTarget)) {
        // (its target dead: no more drilling, gone a second on)
        d.iState = 2;
        d.tmCorpse = Now();
        continue;
      }
      d.vPrev = d.vPos;
      d.vPos = FromRel(penT, d.vRel, TRUE);
      d.vFwd = FromRel(penT, d.vFwdRel, FALSE).SafeNormalize();
      d.fSpin += SPIN * dt;
      // its hits, one each DRILL_EVERY, its sound rising
      d.fDrillWait -= dt;
      BOOL bOut = FALSE;
      while (d.fDrillWait <= 0.001f && !bOut && !Dead(d.ulTarget)) {
        d.fDrillWait += DRILL_EVERY;
        Hurt(pen, penT, DRILL_DAMAGE, 10, d.vPos + d.vFwd * (TIP * u), d.vFwd);
        _ctDrillHits++;
        bOut = --d.ctLeft <= 0;
      }
      feel::Tune(feel::SND_RAILDRILL, 1.0f, 1.5f - (FLOAT)d.ctLeft / DRILL_HITS / 2.0f);
      if (bOut) { Break(i, "drilled out"); continue; }
      iDrilling = i;
      continue;
    }
    // flying
    if (Now() - d.tmFlown > NOT_HIT) { Break(i, "in no one"); continue; }
    // (its trail emitting while it flies)
    d.avTrail.push_back(d.vPos);
    d.afTrail.push_back(Now());
    while (!d.afTrail.empty() && Now() - d.afTrail.front() > TRAIL_TIME) {
      d.avTrail.erase(d.avTrail.begin());
      d.afTrail.erase(d.afTrail.begin());
    }
    d.vPrev = d.vPos;
    if (!d.bPunched) d.vVel += FLOAT3D(0, -GRAVITY * u, 0) * dt;
    d.vPos += d.vVel * dt;
    if (d.vVel.Length() > 1.0f * u) d.vFwd = FLOAT3D(d.vVel).SafeNormalize();
    // its box's way this tick - from its back where it was to its tip now (its trigger: whatever it overlaps, one already
    // in it as it's shot too); the one it's in - or was - and the player stepped over
    CEntity *penOrigin = d.ulTarget != 0 ? physics::FindEntity(d.ulTarget) : NULL;
    if (penOrigin == NULL) penOrigin = pen;
    const sweep::Hit h = SweepPastShots(penOrigin, d.vPrev, d.vPos + d.vFwd * (TIP * u), RADIUS * u);
    if (h.pen == NULL) continue;
    if (h.bWorld || !IsDerivedFromClass(h.pen, "Enemy Base")) {
      d.vPos = h.vHit - d.vFwd * (TIP * u);
      Break(i, "into the world");
      continue;
    }
    if (!IsMonster(h.pen) || h.pen->en_ulID == d.ulTarget) continue;
    // into a live enemy: its damage, stuck - or, killed by it, on through him with what's left
    CEntity *penE = h.pen;
    const FLOAT fHealth = ((CLiveEntity *)penE)->en_fHealth / weapons::us_fDamageScale;
    Hurt(pen, penE, d.fDamageLeft, 12, h.vHit, d.vFwd);
    feel::PlayAt(feel::SND_DRILLHIT, 1.0f, 0.9f + 0.2f * (rand() / (FLOAT)RAND_MAX));
    d.ulTarget = penE->en_ulID;
    if (Dead(penE->en_ulID)) {
      if (fHealth < d.fDamageLeft) d.fDamageLeft -= fHealth;
      _strLast.PrintF("through %u, killed, %.2f left", penE->en_ulID, d.fDamageLeft);
      US_LOG(SB_TAG " drill %s\n", _strLast.str_String);
      continue;
    }
    d.vPos = h.vHit - d.vFwd * (TIP * u);
    d.vRel = RelTo(penE, d.vPos, TRUE);
    d.vFwdRel = RelTo(penE, d.vFwd, FALSE);
    d.iState = 1;
    d.fDrillWait = 0.0f;
    if (d.tmBomb < 0.0f) d.tmBomb = Now();
    _ctStuck++;
    _strLast.PrintF("stuck in %u, drilling", penE->en_ulID);
    US_LOG(SB_TAG " drill %s\n", _strLast.str_String);
    iDrilling = i;
  }
  // (its drill sound while one drills)
  feel::Loop(feel::SND_RAILDRILL, iDrilling >= 0);
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (_adr.empty() || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL ||
    !apr.IsPerspective()) return;
  if (!_md.bTried) usmd::Load(_md, "Drill.usmd", "drill");
  if (!_md.bOk) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT u = U();
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  // (its light read before our pass: Sam's picture there - D-025)
  std::vector<UBYTE> aubLight(_adr.size() * 3, 255);
  for (size_t i = 0; i < _adr.size(); i++) {
    FLOAT af[3] = { 1, 1, 1 };
    particles::CachedLight(pdp, aprC, Lerp(_adr[i].vPrev, _adr[i].vPos, fLerp), _adr[i].lc, af);
    for (INDEX k = 0; k < 3; k++) aubLight[i * 3 + k] = (UBYTE)Clamp(af[k] * 255.0f, 0.0f, 255.0f);
  }
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  const INDEX ctV = (INDEX)_md.afPos.size() / 3;
  std::vector<float> afV(ctV * 3);
  std::vector<UBYTE> aubC(ctV * 4, 255);
  for (size_t i = 0; i < _adr.size(); i++) {
    const Drill &d = _adr[i];
    const FLOAT3D vAt = Lerp(d.vPrev, d.vPos, fLerp);
    ANGLE3D a;
    DirectionVectorToAngles(d.vFwd, a);
    a(3) = d.fSpin;
    FLOATmatrix3D m;
    MakeRotationMatrixFast(m, a);
    for (INDEX v = 0; v < ctV; v++) {
      const FLOAT3D vLocal(_md.afPos[v * 3], _md.afPos[v * 3 + 1], _md.afPos[v * 3 + 2]);
      FLOAT3D vView;
      aprC->PreClip(vAt + (vLocal * u) * m, vView);
      afV[v * 3] = vView(1); afV[v * 3 + 1] = vView(2); afV[v * 3 + 2] = vView(3);
      for (INDEX k = 0; k < 3; k++) aubC[v * 4 + k] = aubLight[i * 3 + k];
    }
    vmdraw::DrawWorld(afProj, afRange, usmd::Texture(_md), &afV[0], &_md.afUV[0], &aubC[0], ctV, &_md.auIdx[0],
      (int)_md.auIdx.size());
    // its trail: 0.5 u facing the view, green to clear white over its second, half its colour added
    if (d.avTrail.size() >= 2) {
      std::vector<float> afT, afTUV;
      std::vector<UBYTE> aubT;
      std::vector<unsigned int> auT;
      const DOUBLE tmNow = gametime::Drawn();
      std::vector<FLOAT3D> av(d.avTrail);
      std::vector<DOUBLE> af(d.afTrail.begin(), d.afTrail.end());
      if (d.iState == 0) { av.push_back(vAt); af.push_back(tmNow); }
      for (size_t k = 0; k < av.size(); k++) {
        FLOAT3D v, vN;
        aprC->PreClip(av[k], v);
        aprC->PreClip(av[Min(k + 1, av.size() - 1)], vN);
        if (k + 1 == av.size()) { FLOAT3D vB; aprC->PreClip(av[k - 1], vB); vN = v + (v - vB); }
        FLOAT3D vS = (vN - v) * v;
        if (vS.Length() < 1e-6f) vS = FLOAT3D(1, 0, 0);
        vS.SafeNormalize();
        vS *= TRAIL_WIDTH * 0.5f * u;
        const FLOAT t = Clamp((FLOAT)((tmNow - af[k]) / TRAIL_TIME), 0.0f, 1.0f);   // (0 the newest)
        const UBYTE r = (UBYTE)((0.27f + 0.73f * t) * 128.0f), g = 128, b = (UBYTE)((0.27f + 0.73f * t) * 128.0f);
        const UBYTE al = (UBYTE)((1.0f - t) * 255.0f);
        const unsigned int n = (unsigned int)(afT.size() / 3);
        for (INDEX e = 0; e < 2; e++) {
          const FLOAT3D vE = e == 0 ? v + vS : v - vS;
          afT.push_back(vE(1)); afT.push_back(vE(2)); afT.push_back(vE(3));
          afTUV.push_back(0.5f); afTUV.push_back(0.5f);
          aubT.push_back(r); aubT.push_back(g); aubT.push_back(b); aubT.push_back(al);
        }
        if (k > 0) {
          auT.push_back(n - 2); auT.push_back(n - 1); auT.push_back(n);
          auT.push_back(n); auT.push_back(n - 1); auT.push_back(n + 1);
        }
      }
      if (!auT.empty()) vmdraw::DrawWorld(afProj, afRange, 0, &afT[0], &afTUV[0], &aubT[0], (int)afT.size() / 3, &auT[0],
        (int)auT.size(), 1);
    }
    _ctDrawn++;
  }
  vmdraw::End();
};

// (its models read ahead - a world's load, Main's US_OnWorldLoad: their first use read them then, a hitch)
void Preload(void) {
  if (!_md.bTried) usmd::Load(_md, "Drill.usmd", "drill");
};

void Reset(void) {
  _adr.clear();
  feel::Loop(feel::SND_RAILDRILL, FALSE);
};

CTString Status(void) {
  return CTString(0, "drills: %d out, %u shot, %u stuck, %u drill hits, %u punched, %u broken; %u drawn; last: %s",
    (INDEX)_adr.size(), _ctShot, _ctStuck, _ctDrillHits, _ctPunched, _ctBroken, _ctDrawn, _strLast.str_String);
};

}; // namespace
