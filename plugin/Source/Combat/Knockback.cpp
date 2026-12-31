/* UltraSam - ULTRAKILL's knockback. See Knockback.h. */
#include "StdH.h"
#include "Knockback.h"
#include "Enemies.h"
#include "Physics.h"
#include "SBridge.h"

#include <math.h>
#include <string.h>
#include <vector>

namespace knockback {

INDEX us_bUkKnockback = TRUE;

static const FLOAT U = 1.9f / 2.9f;      // m in a unit (D-013)
static const FLOAT STEP = 0.008f;        // its physics' step (its Fixed Timestep, D-012)

// (the force named for the hits now - Next's)
static BOOL _bNamed = FALSE, _bDir = FALSE;
static FLOAT _fForce = 0.0f;
static ULONG _ulFlags = 0;
static FLOAT3D _vDir(0, 0, 0);

Next::Next(FLOAT fForce, ULONG ulFlags) : bWasNamed(_bNamed), bWasDir(_bDir), fWasForce(_fForce), ulWasFlags(_ulFlags),
  vWasDir(_vDir) {
  _bNamed = TRUE;
  _bDir = FALSE;
  _fForce = fForce;
  _ulFlags = ulFlags;
};

Next::Next(FLOAT fForce, ULONG ulFlags, const FLOAT3D &vDir) : bWasNamed(_bNamed), bWasDir(_bDir), fWasForce(_fForce),
  ulWasFlags(_ulFlags), vWasDir(_vDir) {
  _bNamed = TRUE;
  _bDir = TRUE;
  _fForce = fForce;
  _ulFlags = ulFlags;
  _vDir = vDir;
};

Next::~Next() {
  _bNamed = bWasNamed;
  _bDir = bWasDir;
  _fForce = fWasForce;
  _ulFlags = ulWasFlags;
  _vDir = vWasDir;
};

// one knocked back: its Enemy's knockBackCharge, brakes and its eid's useBrakes; Sam's control of it taken (bControl) -
// his acceleration and deceleration as they were; hit since the last tick (bFresh: its velocity a hit's, not a tick's
// mean yet)
struct Knocked {
  ULONG ulID;
  FLOAT fCharge, fBrakes;
  BOOL bUseBrakes;
  BOOL bControl;
  FLOAT fAccel, fDecel;
  BOOL bFresh;
};
static std::vector<Knocked> _akn;
static ULONG _ctHits = 0, _ctSpared = 0, _ctOver = 0, _ctHealed = 0;
static CTString _strLast = "none";

static Knocked *Of(ULONG ulID) {
  for (size_t i = 0; i < _akn.size(); i++) if (_akn[i].ulID == ulID) return &_akn[i];
  return NULL;
};

static BOOL OnGround(CMovableEntity *pm) {
  return pm->en_penReference.ep_pen != NULL;
};

// (its NavMeshAgent off while it flies: Sam's control of a walker taken - his acceleration and deceleration 0, his AI
// steering it no more - and given back once it's over. A flier's or a swimmer's not: theirs is their flight.)
static BOOL Walker(CEntity *pen) {
  return !IsDerivedFromClass(pen, "Enemy Fly") && !IsDerivedFromClass(pen, "Enemy Dive") &&
    (pen->GetPhysicsFlags() & EPF_TRANSLATEDBYGRAVITY);
};

// a class's own control (the classes that set it - EntitiesTSE: the Gizmo's deceleration 150, the Fish's 200, the
// Devil's 50 / 50; the rest the engine's 200 / 40)
static void ClassControl(CEntity *pen, FLOAT &fAccel, FLOAT &fDecel) {
  const char *str = pen->GetClass()->ec_pdecDLLClass->dec_strName;
  fAccel = 200.0f;
  fDecel = 40.0f;
  if (strcmp(str, "Gizmo") == 0) fDecel = 150.0f;
  else if (strcmp(str, "Fish") == 0) fDecel = 200.0f;
  else if (strcmp(str, "Devil") == 0) fAccel = fDecel = 50.0f;
};

static void GiveBack(CMovableEntity *pm, const Knocked &k) {
  if (!k.bControl) return;
  pm->en_fAcceleration = k.fAccel;
  pm->en_fDeceleration = k.fDecel;
};

static FLOAT Apply(CEntity *penE, CMovableEntity *pm, const FLOAT3D &vDirection);

FLOAT OnHit(CEntity *penE, const FLOAT3D &vBefore, const FLOAT3D &vDirection) {
  if (!us_bUkKnockback || !_bNamed || penE == NULL || !(penE->GetPhysicsFlags() & EPF_MOVABLE)) return -1.0f;
  CMovableEntity *pm = (CMovableEntity *)penE;
  // Sam's push undone (his ReceiveDamage's, by the damage and the mass - its cancelling of the last one with it)
  pm->GiveImpulseTranslationAbsolute(vBefore - pm->en_vCurrentTranslationAbsolute);
  return Apply(penE, pm, vDirection);
};

void Push(CEntity *penE, FLOAT fForce, ULONG ulFlags, const FLOAT3D &vDir) {
  if (!us_bUkKnockback || penE == NULL || !(penE->GetPhysicsFlags() & EPF_MOVABLE) || !(penE->GetFlags() & ENF_ALIVE)) {
    return;
  }
  Next kb(fForce, ulFlags, vDir);
  Apply(penE, (CMovableEntity *)penE, vDir);
};

// the named force on it: its knockback (the big and the fixed not moved) - its speed, u/s
static FLOAT Apply(CEntity *penE, CMovableEntity *pm, const FLOAT3D &vDirection) {
  _ctHits++;
  const enemies::Weight w = enemies::WeightOf(penE);
  if (_fForce <= 0.0f || w == enemies::W_BIG || enemies::Fixed(penE)) {
    _ctSpared++;
    _strLast.PrintF("%s (%u): none (%s)", penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID,
      _fForce <= 0.0f ? "no force" : enemies::Fixed(penE) ? "fixed" : enemies::WeightName(w));
    if (_fForce > 0.0f) US_LOG(SB_TAG " knockback: %s\n", _strLast.str_String);
    return 0.0f;
  }
  const FLOAT3D vUp = -pm->en_vGravityDir;
  FLOAT3D vDir = _bDir ? _vDir : vDirection;
  if (vDir.Length() < 0.001f) vDir = vUp;
  vDir.SafeNormalize();
  const FLOAT fHitUp = vDir % vUp;
  // (an explosion's - its Collide: up at least half, not made whole again)
  if (_ulFlags & KF_UPHALF) {
    const FLOAT fUp = vDir % vUp;
    if (fUp <= 0.5f) vDir += vUp * 0.5f;
    else if (fUp < 1.0f) vDir += vUp * (1.0f - fUp);
  }
  const FLOAT3D vKick = vDir * (_fForce / 1000.0f);   // u/s
  Knocked *pk = Of(penE->en_ulID);
  const BOOL bGround = OnGround(pm);
  const FLOAT3D v = pm->en_vCurrentTranslationAbsolute;
  const FLOAT fHeight = v % vUp;
  FLOAT3D vAdd = vKick * U;
  // (its first knockback, or falling in the air: its height zeroed; in the air 1 u/s up)
  if (pk == NULL || (!bGround && fHeight < 0.0f)) vAdd -= vUp * fHeight;
  if (!bGround) vAdd += vUp * U;
  pm->GiveImpulseTranslationAbsolute(vAdd);
  // (up off the ground: off it, as Sam's own jump leaves it)
  if (bGround && (vKick % vUp) > 1.0f) {
    pm->en_penReference = NULL;
    pm->en_pbpoStandOn = NULL;
  }
  const FLOAT fAccelWas = pm->en_fAcceleration, fDecelWas = pm->en_fDeceleration;
  if (pk == NULL) {
    Knocked k = { penE->en_ulID, 0.0f, 1.0f, TRUE, FALSE, 0.0f, 0.0f, TRUE };
    _akn.push_back(k);
    pk = &_akn.back();
  }
  if (!pk->bControl && Walker(penE)) {
    pk->bControl = TRUE;
    pk->fAccel = fAccelWas;
    pk->fDecel = fDecelWas;
    // (a game saved while one flew, loaded: his 0 kept - the class's own)
    if (fAccelWas == 0.0f && fDecelWas == 0.0f) ClassControl(penE, pk->fAccel, pk->fDecel);
    pm->en_fAcceleration = pm->en_fDeceleration = 0.0f;
  }
  pk->fCharge = Min(pk->fCharge + vKick.Length() * 10.0f / 1500.0f, 0.35f);
  pk->fBrakes = 1.0f;
  pk->bFresh = TRUE;
  pk->bUseBrakes = !(_ulFlags & KF_NOBRAKES) && !((_ulFlags & KF_NOBRAKESAIR) && !bGround);
  _strLast.PrintF("%s (%u) %s: %.1f u/s (%.1f up; its hit %.2f up)%s%s, charge %.2f; Sam's control %.0f / %.0f m/s2",
    penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID, enemies::WeightName(w), vKick.Length(), vKick % vUp,
    fHitUp, bGround ? " on the ground" : " in the air", pk->bUseBrakes ? "" : ", no brakes", pk->fCharge,
    fAccelWas, fDecelWas);
  US_LOG(SB_TAG " knockback: %s\n", _strLast.str_String);
  return vKick.Length();
};

void OnStep(void) {
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT fSteps = dt / STEP;
  for (INDEX i = (INDEX)_akn.size() - 1; i >= 0; i--) {
    Knocked &k = _akn[i];
    CEntity *pen = physics::FindEntity(k.ulID);
    if (pen == NULL || !(pen->GetFlags() & ENF_ALIVE) || !(pen->GetPhysicsFlags() & EPF_MOVABLE)) {
      _akn.erase(_akn.begin() + i);
      continue;
    }
    CMovableEntity *pm = (CMovableEntity *)pen;
    const BOOL bGround = OnGround(pm);
    const FLOAT3D vUp = -pm->en_vGravityDir;
    const FLOAT3D v = pm->en_vCurrentTranslationAbsolute;
    // (its Update: the charge spent a second a second; its UpdateKnockback: over - spent, slow, on the ground - Sam's
    // control given back; ours turned off: all of them given back)
    k.fCharge = Max(k.fCharge - dt, 0.0f);
    if (!us_bUkKnockback || (k.fCharge <= 0.0f && v.Length() < U && bGround)) {
      GiveBack(pm, k);
      _akn.erase(_akn.begin() + i);
      _ctOver++;
      continue;
    }
    // (its HandleBraking, each of its steps)
    if (bGround) {
      if (k.fCharge <= 0.0f) k.fBrakes *= powf(1.0f - 0.0005f, fSteps);
    } else if (!k.bUseBrakes) {
      k.fBrakes = 1.0f;
    }
    if (k.bUseBrakes || bGround) {
      // (Sam moves it a tick at a time at one velocity, its steps brake it 6 times in that: the tick's mean of them -
      // from a hit's velocity its steps' mean, from one tick's mean to the next's their whole braking)
      const FLOAT q = 0.95f * k.fBrakes;
      const FLOAT fKeep = k.bFresh ? q * (1.0f - powf(q, fSteps)) / ((1.0f - q) * fSteps) : powf(q, fSteps);
      const FLOAT3D vAcross = v - vUp * (v % vUp);
      pm->GiveImpulseTranslationAbsolute(-vAcross * (1.0f - fKeep));
    }
    k.bFresh = FALSE;
  }
};

static ULONG _ctImpactsSpared = 0;
static FLOAT _fImpactSpared = 0.0f;

BOOL SpareImpact(CEntity *penE, FLOAT fDamage) {
  if (!us_bUkKnockback || penE == NULL || Of(penE->en_ulID) == NULL) return FALSE;
  _ctImpactsSpared++;
  _fImpactSpared += fDamage;
  US_LOG(SB_TAG " knockback: %s (%u) met something flying - Sam's impact %.1f spared\n",
    penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID, fDamage);
  return TRUE;
};

void Forget(ULONG ulID) {
  for (size_t i = 0; i < _akn.size(); i++) {
    if (_akn[i].ulID != ulID) continue;
    CEntity *pen = physics::FindEntity(ulID);
    if (pen != NULL && (pen->GetPhysicsFlags() & EPF_MOVABLE)) GiveBack((CMovableEntity *)pen, _akn[i]);
    _akn.erase(_akn.begin() + i);
    return;
  }
};

void Reset(void) {
  // (a new world, or a game loaded: the ones before are gone. One saved flying - Sam's control taken then, his
  // acceleration and deceleration saved 0 - given back its class's)
  _akn.clear();
  _bNamed = FALSE;
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL) return;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *pen = iten;
    if (!UsEnemy(pen) || !(pen->GetPhysicsFlags() & EPF_MOVABLE) || !Walker(pen)) continue;
    CMovableEntity *pm = (CMovableEntity *)pen;
    if (pm->en_fAcceleration != 0.0f || pm->en_fDeceleration != 0.0f) continue;
    ClassControl(pen, pm->en_fAcceleration, pm->en_fDeceleration);
    _ctHealed++;
  }
};

CTString Status(void) {
  return CTString(0, "knockback %s: %u hits (%u not moved), %d flying now, %u over, %u given control back on a load, "
    "%u impacts spared (%.1f); last: %s", us_bUkKnockback ? "ULTRAKILL's" : "Sam's", _ctHits, _ctSpared, (int)_akn.size(),
    _ctOver, _ctHealed, _ctImpactsSpared, _fImpactSpared, _strLast.str_String);
};

}; // namespace
