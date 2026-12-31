/* UltraSam - V1's punch. See Fist.h; MECHANICS 2.2 tells the why of each part. */
#include "StdH.h"
#include <Engine/Entities/EntityCollision.h>
#include "GameTime.h"
#include "Aim.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Fist.h"
#include "Drill.h"
#include "Switches.h"
#include "UsWeapons.h"
#include "Coins.h"
#include "Viewmodel.h"
#include "VmDraw.h"
#include "Feel.h"
#include "TimeStop.h"
#include "Damage.h"
#include "Style.h"
#include "Keys.h"
#include "UsMove.h"
#include "Player.h"
#include "Physics.h"
#include "SBridge.h"
#include "Particles.h"
#include "Cannon.h"
#include "Shotgun.h"
#include "Saw.h"
#include "Nailgun.h"
#include "Shop.h"
#include "Blast.h"
#include "Blood.h"
#include "Breakables.h"
#include "Hook.h"
#include "EnemyShots.h"
#include "Sweep.h"
#include <vector>

namespace fist {

INDEX us_bFist = TRUE;
INDEX us_iArm = 0;
INDEX us_bKnuckleblaster = TRUE;
INDEX us_iKeyArm = 'G';
INDEX us_iTestArm = 0;
INDEX us_iTestArmKey = 0;
INDEX us_iKeyPunch = 'F';
INDEX us_iKeyFeedbacker = 0;
INDEX us_iKeyKnuckleblaster = 0;
INDEX us_iTestPunch = 0;
FLOAT us_fParryWindow = 0.15f;
INDEX us_bTestPunchOnSwing = FALSE;
INDEX us_bTestPunchOnCharge = FALSE;
INDEX us_bTestPunchOnShot = FALSE;
FLOAT us_fTestShotOnSwing = 0.0f;
static FLOAT _tmShotAt = -1.0f;

static const FLOAT U = 1.9f / 2.9f;          // m in a unit (D-013)
static const FLOAT REACH = 4.0f;             // u ahead a punch reaches
static const FLOAT ACTIVE = 6 * 0.008f;      // s of its active frames (6 physics steps)
static const FLOAT READY_AFTER = 0.33f;      // s: its clip's ReadyToPunch
// (the Feedbacker's clip restarted by what it met: an enemy hit - PunchSuccess's Jab / Jab2 from 0.075; a parry, a coin, a
// saw, a drill, a cannonball, a pellet - its Hook from 0.065 (ReadyToPunch at 0.329): ready that long after the moment,
// sooner than a whiff's 0.33 after the press. The audit, 2026-12-01)
static const FLOAT READY_JAB = 0.33f - 0.075f, READY_HOOK = 0.329f - 0.065f;
// the Knuckleblaster (Punch, FistType.Heavy; Arm Red's Punch clip's events): 2.5 a hit, its cooldown 3 x 0.25 and half
// of that off the punches (1.5); active from 0.038 s; the key still held at 0.416 s (BlastCheck) - its blast wave and its
// PunchBlast, ready 1.391 s into it; else ready at 0.748 s. No parry (a Standard fist's alone), no coin, no drill
static const FLOAT HEAVY_DAMAGE = 2.5f, HEAVY_COOLDOWN = 0.75f, HEAVY_COST = 1.5f;
static const FLOAT HEAVY_ACTIVE_AT = 0.0376f, HEAVY_BLAST_AT = 0.416f, HEAVY_READY = 0.748f;
static const FLOAT HEAVY_BLAST_READY = 0.416f + 1.391f;
// (its reload after the blast: PunchBlast's Eject event 0.783 s in - its ShellEjector's fistReload, the shells out;
// ours played none, the owner heard it missing, 2026-10-22)
static const FLOAT HEAVY_EJECT_AT = 0.416f + 0.783f;
static const ULONG PROJECTILE_LAUNCHER = (501UL << 8) | 1;   // Sam's CProjectile.m_penLauncher
static const ULONG PROJECTILE_IGNORETIME = (501UL << 8) | 11; // its m_fIgnoreTime: till then it passes through its launcher
static const ULONG PROJECTILE_TARGET = (501UL << 8) | 5;      // its m_penTarget: a guided one's (the Reptiloid's - Beast's)
static const ULONG PROJECTILE_MOVE = (501UL << 8) | 3;        // its m_pmtMove
static const ULONG PROJECTILE_FLYTIME = (501UL << 8) | 12;    // its m_fFlyTime: from its m_fStartTime, then it bursts
static const ULONG PROJECTILE_STARTTIME = (501UL << 8) | 13;
static const ULONG PROJECTILE_DAMAGE = (501UL << 8) | 14;      // its m_fDamageAmount: on what it hits
static const ULONG PROJECTILE_RANGEDAMAGE = (501UL << 8) | 15; // its m_fRangeDamageAmount: its blast's
static const ULONG PROJECTILE_EXPLODE = (501UL << 8) | 19;     // its m_bExplode: it bursts (its blast) when it hits
static const ULONG ENEMY_ENEMY = (310UL << 8) | 3;            // CEnemyBase.m_penEnemy: whom it fights (tests)
static const INDEX MOVE_GUIDED_FAST = 3;                      // Sam's ProjectileMovingType
// (the others thrown at the player: the cannons' balls, the Exotech Larva's offspring - their launcher and ignore time)
static const ULONG CANNONBALL_LAUNCHER = (506UL << 8) | 1, CANNONBALL_IGNORETIME = (506UL << 8) | 10;
static const ULONG LARVA_LAUNCHER = (353UL << 8) | 1, LARVA_IGNORETIME = (353UL << 8) | 11;

// Something thrown that a punch sends back: its launcher's and ignore time's properties. FALSE: not one.
static BOOL Thrown(CEntity *penP, ULONG &ulLauncher, ULONG &ulIgnore) {
  if (IsOfClass(penP, "Projectile")) { ulLauncher = PROJECTILE_LAUNCHER; ulIgnore = PROJECTILE_IGNORETIME; return TRUE; }
  if (IsOfClass(penP, "Cannon ball")) { ulLauncher = CANNONBALL_LAUNCHER; ulIgnore = CANNONBALL_IGNORETIME; return TRUE; }
  if (IsOfClass(penP, "LarvaOffspring")) { ulLauncher = LARVA_LAUNCHER; ulIgnore = LARVA_IGNORETIME; return TRUE; }
  return FALSE;
};
// Sam's debris - the bits a Reptiloid's fireball or an afterburner breaks into: Projectiles with no damage of their own nor
// their blast's (Projectile.es: BeastDebris, BeastBigDebris, AfterburnerDebris) - no shot, nothing for a punch to parry
// (ULTRAKILL throws none such). Its parried explosion went off at the player's face: the punch had found a fireball's
// bit, the fireball itself already burst on him (the parry tests, 2026-11-28)
static BOOL Debris(CEntity *penP) {
  const FLOAT *pfDirect = (const FLOAT *)player::Prop(penP, PROJECTILE_DAMAGE);
  const FLOAT *pfRange = (const FLOAT *)player::Prop(penP, PROJECTILE_RANGEDAMAGE);
  return pfDirect != NULL && pfRange != NULL && *pfDirect <= 0.0f && *pfRange <= 0.0f;
};

static BOOL _bKeyOld = FALSE;
static BOOL _bKeyFrame = FALSE, _bPressFrame = FALSE;   // the key every frame: a press between two ticks not lost
// (the arms' own punch keys - us_iKeyFeedbacker, us_iKeyKnuckleblaster: each its press kept between ticks as well)
static BOOL _abArmKeyOld[2] = { FALSE, FALSE }, _abArmKeyFrame[2] = { FALSE, FALSE };
static BOOL _abArmPressFrame[2] = { FALSE, FALSE };
static ULONG _ctArmPunches = 0;   // punches by an arm's own key
static INDEX _iHeldKey = 0;        // the punch's key: 0 the punch's, 1 the Feedbacker's own, 2 the Knuckleblaster's
static BOOL ArmKeyDown(INDEX iArm) {
  const INDEX iKey = iArm == 0 ? us_iKeyFeedbacker : us_iKeyKnuckleblaster;
  return iKey != 0 && keys::Down(iKey);
};
static FLOAT _fCooldown = 0.0f;   // its FistControl's: 0.5 a punch, down 2 a second
static FLOAT _fStamina = 2.0f;    // punches: 2, back 1.25 a second
static FLOAT _tmPunch = -1000.0f;
static FLOAT _tmReadyEarly = -1.0f;   // (its clip restarted: ready then - READY_JAB / READY_HOOK; -1 none)
static ULONG _ctReadyEarly = 0;
static BOOL _bHit = FALSE, _bParried = FALSE, _bCoin = FALSE, _bWall = FALSE;
static ULONG _ctWallHits = 0;
static DOUBLE _tmFlash = -1000.0;   // (as drawn - gametime::Drawn)
// the parry's white screen, how strong (ULTRAKILL's: it covers the screen while the time stands; the owner: "too sharp and
// bright, I can't see the time stop - make it more transparent")
FLOAT us_fParryFlash = 0.5f;
INDEX us_bParryStagger = TRUE;
static ULONG _ctPunches = 0, _ctHits = 0, _ctParries = 0;
// the punch under way: by which arm (0 the Feedbacker, 1 the Knuckleblaster); its blast looked for, made
static INDEX _iPunchArm = 0;
static BOOL _bBlastChecked = FALSE, _bBlasted = FALSE, _bEjected = FALSE, _bArmKeyOld = FALSE;
static ULONG _ctSwitches = 0, _ctBlasts = 0, _ctHeavyHits = 0;

// the enemies' shots he parried, followed till a second after they're gone: where they were last (FRIENDLY FIRE - their
// hits on enemies; ULTRAKILL's parried Projectile hits as "projectile", its blast as "ffexplosion")
// (fBlast: ULTRAKILL's damage of its parried explosion where it ends - 0 none)
struct Sent { ULONG ulID; FLOAT3D vLast; FLOAT tmGone; FLOAT fBlast; };
static std::vector<Sent> _asent;
static ULONG _ctParriedBlasts = 0;

static void Track(CEntity *penP, FLOAT fBlast = 0.0f) {
  if (penP == NULL) return;
  if (_asent.size() >= 32) _asent.erase(_asent.begin());
  Sent s = { penP->en_ulID, penP->GetPlacement().pl_PositionVector, -1.0f, fBlast };
  _asent.push_back(s);
};

static void FollowSent(void) {
  for (INDEX i = (INDEX)_asent.size() - 1; i >= 0; i--) {
    Sent &s = _asent[i];
    CEntity *penP = s.tmGone < 0.0f ? physics::FindEntity(s.ulID) : NULL;
    if (penP != NULL && !(penP->GetFlags() & ENF_DELETED)) {
      s.vLast = penP->GetPlacement().pl_PositionVector;
    } else if (s.tmGone < 0.0f) {
      s.tmGone = _pTimer->CurrentTick();
      // (it ended - on an enemy, a wall: its parried explosion there, as ULTRAKILL's parried Projectile's own)
      if (s.fBlast > 0.0f) {
        blast::StartParried(s.vLast, s.fBlast);
        _ctParriedBlasts++;
        s.fBlast = 0.0f;
      }
    } else if (_pTimer->CurrentTick() - s.tmGone > 1.0f || _pTimer->CurrentTick() < s.tmGone) {
      _asent.erase(_asent.begin() + i);
    }
  }
};

// --- Homing no more: a guided one of Sam's sent back - by a punch (a parry) or an explosion (Blast.h) - steers at no one,
// as ULTRAKILL's parried Projectile (Punch.ParryProjectile: its homingType None): on straight along its new heading at
// its speed, its turning stopped. Sam's: Projectile.es's PMT_GUIDED* - the Reptiloids' fireballs, the Devil's, the
// Demon's, the Exotech Larva's tail -, LarvaOffspring.es's offspring (its target the player: ours flew it back at him);
// with no target none of them steers. But the big Reptiloid's of TSE (PMT_GUIDED_FAST) reads its target's distance every
// 0.1 s unchecked (DistanceTo) - none there is Sam's crash: its target an anchor of ours instead - a navigation marker,
// in no sector (no enemy's path finding meets it), kept on its line ahead of it each tick (FollowAnchors) as far as its
// steering takes it on at this speed (straight at it, its speed m_fGuidedMaxSpeedFactor x the distance / 100).
static const ULONG PROJECTILE_TYPE = (501UL << 8) | 2;         // CProjectile.m_prtType
static const ULONG PROJECTILE_GUIDEDSPEED = (501UL << 8) | 35; // its m_fGuidedMaxSpeedFactor
static const ULONG LARVA_TARGET = (353UL << 8) | 5;            // LarvaOffspring.m_penTarget: the launcher's enemy
static const ULONG MARKER_NAME = (704UL << 8) | 1;             // CNavigationMarker.m_strName
static const INDEX PRT_BEAST_BIG_PROJECTILE = 52;
static const char *const ANCHOR_NAME = "UltraSam's anchor of a sent-back shot";
struct Anchor { ULONG ulShot, ulMarker; FLOAT3D vFrom, vDir; FLOAT fAhead, tmStart, fFlown; };
static std::vector<Anchor> _aan;
static ULONG _ctStraight = 0, _ctAnchored = 0;
static FLOAT _fAnchorFlown = 0.0f, _fAnchorFlight = 0.0f;   // (the last anchored one's way along its line, m, and its time)

static CEntity *NewAnchor(CWorld *pwo, const FLOAT3D &vAt) {
  CEntity *penM = NULL;
  // (made far over the world - in no sector -, then no spatial range: as it's moved FindSectorsAroundEntity skips it, in
  // no sector still)
  try {
    penM = pwo->CreateEntity_t(CPlacement3D(FLOAT3D(0, 1e6f, 0), ANGLE3D(0, 0, 0)), CTString("Classes\\NavigationMarker.ecl"));
  } catch (char *strError) {
    US_LOG_PROBLEM(TRUE, SB_TAG " punch: no anchor - %s\n", strError);
    return NULL;
  }
  CTString *pstrName = (CTString *)player::Prop(penM, MARKER_NAME);
  if (pstrName != NULL) *pstrName = ANCHOR_NAME;
  penM->Initialize();
  penM->en_fSpatialClassificationRadius = -1.0f;
  penM->SetPlacement(CPlacement3D(vAt, ANGLE3D(0, 0, 0)));
  return penM;
};

static void StopHoming(CEntity *penP, const FLOAT3D &vDir, FLOAT fSpeed) {
  const BOOL bProjectile = IsOfClass(penP, "Projectile");
  CEntityPointer *pepTarget = (CEntityPointer *)player::Prop(penP, bProjectile ? PROJECTILE_TARGET : LARVA_TARGET);
  if (pepTarget == NULL || (CEntity *)*pepTarget == NULL) return;
  CMovableEntity *pmen = (CMovableEntity *)penP;
  pmen->en_aDesiredRotationRelative = ANGLE3D(0, 0, 0);
  pmen->en_aCurrentRotationAbsolute = ANGLE3D(0, 0, 0);
  if (bProjectile && player::PropIndex(penP, PROJECTILE_MOVE, -1) == MOVE_GUIDED_FAST &&
    player::PropIndex(penP, PROJECTILE_TYPE, -1) == PRT_BEAST_BIG_PROJECTILE) {
    const FLOAT fFactor = Max(player::PropFloat(penP, PROJECTILE_GUIDEDSPEED, 90.0f), 1.0f);
    const FLOAT fAhead = Max(100.0f * fSpeed / fFactor, 100.0f);
    const FLOAT3D vFrom = penP->GetPlacement().pl_PositionVector;
    CEntity *penM = NewAnchor(penP->GetWorld(), vFrom + vDir * fAhead);
    if (penM != NULL) {
      *pepTarget = penM;
      const Anchor an = { penP->en_ulID, penM->en_ulID, vFrom, vDir, fAhead, _pTimer->CurrentTick(), 0.0f };
      _aan.push_back(an);
      _ctAnchored++;
      return;
    }
    // (no anchor made: its flight ended instead - it bursts where it is, as ours did before)
    FLOAT *pfFlyTime = (FLOAT *)player::Prop(penP, PROJECTILE_FLYTIME);
    const FLOAT *pfStart = (const FLOAT *)player::Prop(penP, PROJECTILE_STARTTIME);
    if (pfFlyTime != NULL && pfStart != NULL) *pfFlyTime = _pTimer->CurrentTick() - *pfStart;
    return;
  }
  *pepTarget = NULL;
  _ctStraight++;
};

// (each tick: an anchor fAhead past the point of its line nearest its shot - its shot gone, it's gone)
static void FollowAnchors(void) {
  for (INDEX i = (INDEX)_aan.size() - 1; i >= 0; i--) {
    Anchor &an = _aan[i];
    CEntity *penP = physics::FindEntity(an.ulShot);
    CEntity *penM = physics::FindEntity(an.ulMarker);
    const BOOL bShot = penP != NULL && !(penP->GetFlags() & ENF_DELETED);
    if (!bShot || penM == NULL || (penM->GetFlags() & ENF_DELETED)) {
      if (penM != NULL && !(penM->GetFlags() & ENF_DELETED)) penM->Destroy();
      _fAnchorFlown = an.fFlown;
      _fAnchorFlight = _pTimer->CurrentTick() - an.tmStart;
      _aan.erase(_aan.begin() + i);
      continue;
    }
    const FLOAT fAlong = (penP->GetPlacement().pl_PositionVector - an.vFrom) % an.vDir;
    an.fFlown = fAlong;
    penM->SetPlacement(CPlacement3D(an.vFrom + an.vDir * (fAlong + an.fAhead), ANGLE3D(0, 0, 0)));
  }
};

// (a world loaded: the anchors of a save made while one flew - our list doesn't know them - gone)
static void ClearAnchors(void) {
  _aan.clear();
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL) return;
  std::vector<CEntity *> apen;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    if (!IsOfClass(iten, "NavigationMarker")) continue;
    const CTString *pstr = (const CTString *)player::Prop(iten, MARKER_NAME);
    if (pstr != NULL && *pstr == ANCHOR_NAME) apen.push_back(iten);
  }
  for (size_t i = 0; i < apen.size(); i++) apen[i]->Destroy();
};

BOOL SentNear(const FLOAT3D &vAt, FLOAT fRadius) {
  for (size_t i = 0; i < _asent.size(); i++) {
    // (alive now: where it is; gone: where it burst, this tick or the last)
    CEntity *penP = _asent[i].tmGone < 0.0f ? physics::FindEntity(_asent[i].ulID) : NULL;
    const FLOAT3D v = penP != NULL ? penP->GetPlacement().pl_PositionVector : _asent[i].vLast;
    if (_asent[i].tmGone >= 0.0f && _pTimer->CurrentTick() - _asent[i].tmGone > _pTimer->TickQuantum * 1.5f) continue;
    if ((v - vAt).Length() <= fRadius) return TRUE;
  }
  // (and the scorpions' shots of ours he parried - EnemyShots.h)
  return enemyshots::ParriedNear(vAt, fRadius);
};

// (Sam's Walker's Character - Walker.es, class 324: 0 its soldier, the blue one)
static const ULONG WALKER_CHARACTER = (324UL << 8) | 1;

BOOL ParryUnmoved(CEntity *penE) {
  if (penE == NULL) return FALSE;
  if (IsOfClass(penE, "Scorpman")) return TRUE;
  return IsOfClass(penE, "Walker") && player::PropIndex(penE, WALKER_CHARACTER, -1) == 0;
};

// s from a punch's start till the next may come (its clip's ReadyToPunch)
static FLOAT ReadyAfter(void) {
  if (_iPunchArm != 1) return READY_AFTER;
  return _bBlasted ? HEAVY_BLAST_READY : HEAVY_READY;
};
// (the Feedbacker's punch that met something: its clip restarted - ready fAfter on, if sooner)
static void ReadyEarly(FLOAT fAfter) {
  if (_iPunchArm != 0) return;
  _tmReadyEarly = _pTimer->CurrentTick() + fAfter;
  _ctReadyEarly++;
};
static BOOL ReadyNow(FLOAT tmNow) {
  return gametime::Since(tmNow, _tmPunch) >= ReadyAfter() || (_tmReadyEarly >= 0.0f && tmNow >= _tmReadyEarly - 0.001f);
};
static void HookFist(void) {
  viewmodel::PlayFist("Hook");
  ReadyEarly(READY_HOOK);
};
static CTString _strLast = "none";

static FLOAT Now(void) { return _pTimer->CurrentTick(); };
ULONG Launcher(ULONG ulProjectile);

static void View(CEntity *pen, FLOAT3D &vEyes, FLOAT3D &vAhead, FLOATmatrix3D &m) {
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  vEyes = plView.pl_PositionVector;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  vAhead = FLOAT3D(0, 0, -1) * m;
};

// The nearest living enemy along the view, fRange m ahead, its box no more than fOff m off the line, no wall before it
// (vAt: its box's point nearest the line; fAlong: how far along).
static CEntity *EnemyAhead(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead, FLOAT fRange, FLOAT fOff,
  FLOAT3D &vAt, FLOAT &fAlongBest) {
  CEntity *penBest = NULL;
  fAlongBest = 1e9f;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!(penE->GetFlags() & ENF_ALIVE) || !UsBody(penE)) continue;
    if (!UsEnemy(penE)) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    // the box's point nearest the line ahead, how far along and how far off it
    const FLOAT3D vC = box.Center();
    const FLOAT fAlong = Clamp((vC - vEyes) % vAhead, 0.0f, fRange);
    const FLOAT3D vOn = vEyes + vAhead * fAlong;
    FLOAT3D vNear;
    for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(vOn(k), box.Min()(k), box.Max()(k));
    if ((vNear - vOn).Length() > fOff || fAlong >= fAlongBest) continue;
    // (a wall between: not this one)
    CCastRay cr(pen, vEyes, vNear);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    cr.cr_bPhysical = TRUE;
    pen->GetWorld()->CastRay(cr);
    if (cr.cr_penHit != NULL) continue;
    fAlongBest = fAlong;
    penBest = penE;
    vAt = vNear;
  }
  return penBest;
};

static FLOAT3D Middle(CEntity *pen) {
  FLOATaabbox3D box;
  pen->GetBoundingBox(box);
  return box.Center();
};

// (the ray from vFrom along vDir entering the box ahead of it: how far - none if it misses, or starts inside: a ray from
// within a collider doesn't meet it, Unity's)
static BOOL RayEnters(const FLOAT3D &vFrom, const FLOAT3D &vDir, const FLOATaabbox3D &box, FLOAT &fIn) {
  FLOAT tIn = -1e9f, tOut = 1e9f;
  for (INDEX k = 1; k <= 3; k++) {
    if (Abs(vDir(k)) < 1e-6f) {
      if (vFrom(k) < box.Min()(k) || vFrom(k) > box.Max()(k)) return FALSE;
      continue;
    }
    FLOAT ta = (box.Min()(k) - vFrom(k)) / vDir(k), tb = (box.Max()(k) - vFrom(k)) / vDir(k);
    if (ta > tb) {
      const FLOAT t = ta;
      ta = tb;
      tb = t;
    }
    tIn = Max(tIn, ta);
    tOut = Min(tOut, tb);
  }
  if (tIn > tOut || tIn <= 0.0f) return FALSE;
  fIn = tIn;
  return TRUE;
};

// (the ray from vFrom along vDir meeting an enemy's body - its collision spheres, what Sam's collisions are made of (none:
// its box): how far ahead; none if it misses, or starts in it - a ray from within a collider doesn't meet it, Unity's.
// Its box - the spheres' first and last, boxed - took the big Reptiloid as under a view 60 degrees over him: 23 m on)
static BOOL RayMeets(CEntity *penE, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT &fIn) {
  const CCollisionInfo *pci = penE->en_pciCollisionInfo;
  if (pci == NULL || pci->ci_absSpheres.Count() == 0) {
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    return RayEnters(vFrom, vDir, box, fIn);
  }
  const FLOAT3D vPos = penE->GetPlacement().pl_PositionVector;
  const FLOATmatrix3D &m = penE->en_mRotation;
  BOOL bMet = FALSE;
  fIn = 1e9f;
  for (INDEX i = 0; i < pci->ci_absSpheres.Count(); i++) {
    const CMovingSphere &ms = pci->ci_absSpheres[i];
    const FLOAT3D vOC = vFrom - (vPos + ms.ms_vCenter * m);
    const FLOAT fB = vOC % vDir;
    const FLOAT fC = vOC % vOC - ms.ms_fR * ms.ms_fR;
    if (fC <= 0.0f) return FALSE;   // (the eyes in it)
    const FLOAT fD = fB * fB - fC;
    if (fD < 0.0f) continue;
    const FLOAT t = -fB - Sqrt(fD);
    if (t > 0.0f && t < fIn) {
      fIn = t;
      bMet = TRUE;
    }
  }
  return bMet;
};

// Where a parried projectile goes - ULTRAKILL's (Punch.GetParryLookTarget, D-067, D-070; the owner, 2026-12-01: "in
// ULTRAKILL parried projectiles don't fly at the enemy who shot them on their own, they just fly where we look - check it
// in its code, make ours as there"): the ray from the eyes along the view - the first enemy it meets, the point it meets
// him at (its mask the enemies alone: a wall on the way doesn't stop it); none - the point 1000 u along it. Then straight
// there, homing at no one (StopHoming). Ours sent it at the middle of the enemy under the crosshair, else back at its
// sender (leading him), else to the first wall the view met - and the punched saws, sawblades and cannonballs to the
// first thing the view met, 1000 m on with none.
FLOAT3D ParryLookTarget(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead, CTString *pstrTo) {
  CEntity *penBest = NULL;
  FLOAT fBest = 1e9f;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!(penE->GetFlags() & ENF_ALIVE) || !UsBody(penE) || !UsEnemy(penE)) continue;
    FLOAT fIn;
    if (!RayMeets(penE, vEyes, vAhead, fIn) || fIn >= fBest) continue;
    fBest = fIn;
    penBest = penE;
  }
  if (penBest != NULL) {
    if (pstrTo != NULL) pstrTo->PrintF("the enemy under the crosshair (%u, %.1f m on)", penBest->en_ulID, fBest);
    return vEyes + vAhead * fBest;
  }
  if (pstrTo != NULL) *pstrTo = "where the player looks";
  return vEyes + vAhead * (1000.0f * U);
};

// The parry: the player healed to full, his stamina full, the screen white a moment (ULTRAKILL's NewMovement.Parry and
// TimeController.ParryFlash: the game still 0.25 s)
static FLOAT _fHealthBefore = 0.0f;

// The blue Biomech's lasers parried in a chain (the owner's idea, 2026-10-20 - ours, past ULTRAKILL: "from its barrage
// back into it, bam bam bam bam"): Sam's Walker soldier fires 8 (PRT_CYBORG_LASER) 0.1 s apart - one parried, the chain's
// open CHAIN_GAP s from the last: a punch in it ready at once (no ReadyToPunch, cooldown or stamina), its window
// parrying every laser that comes into it, not the first alone, the game not stilled (the first one's 0.25 s only)
static const INDEX PRT_CYBORG_LASER = 44;
static const FLOAT CHAIN_GAP = 0.6f;
static const FLOAT CHAIN_WINDOW = 0.25f;   // s a punch parries for in a chain
// LASER SHOW's count: lasers parried one after another, whichever Biomech fired them (the owner, 2026-10-21: a second
// one's laser in it broke it) - a laser parried within COUNT_GAP s of the last counts on, each 8 its LASER SHOW
static const FLOAT COUNT_GAP = 2.5f;
static FLOAT _tmChain = -1000.0f;     // the last laser parried
static BOOL _bChainParry = FALSE;     // the parry just made: a chained laser (no stop; the window stays open)
static ULONG _ctChained = 0, _ctChainBest = 0, _ctChainNow = 0;
static ULONG _ctUngravitied = 0;   // parried shots whose gravity we took off

static BOOL InChain(void) { return Now() - _tmChain <= CHAIN_GAP && Now() >= _tmChain; };

// (bHook: its arm's Hook played - a projectile's parry; an enemy's swing parried isn't: their Parry(hook: false) - the
// punch plays on - the statues' alone hook: true)
static void Parried(CEntity *pen, BOOL bHook = TRUE) {
  CLiveEntity *plen = (CLiveEntity *)pen;
  _fHealthBefore = plen->en_fHealth;
  // (ULTRAKILL's GetHealth(999): to the hard damage's line)
  damage::Heal(pen, 999.0f);
  style::AddPoints(100, "parry");
  usmove::SetStamina(3.0f);
  // (NewMovement.Parry's exploded = false: an explosion may launch him again at once)
  blast::ClearExploded();
  _tmFlash = gametime::Drawn();
  _ctParries++;
  feel::PlayAt(feel::SND_PUNCH, 1.0f, 0.7f + (rand() % 1000) * 0.0001f);
  feel::Play(feel::SND_PARRY);
  feel::Play(feel::SND_PARRYHIT);
  feel::ShakeUk(0.5f);
  if (bHook) HookFist();
  if (!_bChainParry) timestop::TrueStop(0.25f);
};

void ParryFlash(BOOL bPunch) {
  _tmFlash = gametime::Drawn();
  if (bPunch) feel::PlayAt(feel::SND_PUNCH, 1.0f, 0.7f + (rand() % 1000) * 0.0001f);
  // (its parryLight's two sources - Ricochet and punch_projectile - as a parry's: ours played the first alone, a beam into
  // a rocket or a core had no ring of its own - the tester, 2026-11-21: "no ding as the rail meets a rocket, a grenade")
  feel::Play(feel::SND_PARRY);
  feel::Play(feel::SND_PARRYHIT);
  feel::ShakeUk(0.5f);
  if (bPunch) HookFist();
  timestop::TrueStop(0.25f);
};

// An enemy's projectile in reach: ahead within 4 u (a ray, 0.3 u wide), or in the zone before the view (3 u wide, from the
// eyes to 6 u ahead; 1.5 u up and - made human, Sam's enemies aim at the body - 2.5 u down), now or anywhere on its way
// in the coming tick (Sam's projectiles go 1.5 m a tick) - twice as fast (at least 100 u/s) at ParryTarget, his own now.
static BOOL InReach(const FLOAT3D &vP, const FLOAT3D &vEyes, const FLOATmatrix3D &m, FLOAT &fAhead) {
  // in the view's own axes: x right, y up, ahead along -z
  const FLOAT3D vRel = (vP - vEyes) * !m;
  fAhead = -vRel(3) / U;
  const FLOAT fSide = Abs(vRel(1)) / U, fUp = vRel(2) / U;
  const BOOL bRay = fAhead >= 0.0f && fAhead <= REACH && fSide <= 0.3f + 0.5f && Abs(fUp) <= 0.3f + 0.5f;
  const BOOL bZone = fAhead >= 0.0f && fAhead <= 6.0f && fSide <= 1.5f && fUp <= 1.5f && fUp >= -2.5f;
  return bRay || bZone;
};

// A scorpion's shot of ours parried (EnemyShots.h - D-068): as Sam's projectiles are - twice as fast (at least 100 u/s) at
// ParryTarget, the player's now; ULTRAKILL's parried Projectile's damage (Punch.ParryProjectile: on a hit its damage / 4;
// its parried explosion where it ends - 35, or its damage if more); chained as the blue Biomech's lasers are (its stream
// 5 a second: one parried, those after it in the chain without the game stilled; each 8 a LASER SHOW)
static BOOL ParryShot(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead, INDEX iShot, FLOAT fAheadU) {
  FLOAT3D vFrom, vStep;
  if (!enemyshots::Flying(iShot, vFrom, vStep)) return FALSE;
  const FLOAT fSpeed = Max(enemyshots::Speed(iShot) * 2.0f, 100.0f * U);
  CEntity *penSender = enemyshots::Sender(iShot);
  CTString strTo;
  const FLOAT3D vDir = (ParryLookTarget(pen, vEyes, vAhead, &strTo) - vFrom).SafeNormalize();
  const FLOAT fUk = enemyshots::Damage(iShot);
  const FLOAT fDirect = fUk / 4.0f * weapons::us_fDamageScale;
  const FLOAT fBlast = Max(35.0f, fUk);
  const ULONG ulShot = enemyshots::Id(iShot);
  const FLOAT fGunOff = enemyshots::Parry(iShot, vDir * fSpeed, fDirect, fBlast, vEyes);
  const FLOAT fChainGap = Now() - _tmChain;
  _bChainParry = InChain();
  _ctChainNow = fChainGap <= COUNT_GAP ? _ctChainNow + 1 : 1;
  if (_bChainParry) _ctChained++;
  _ctChainBest = Max(_ctChainBest, _ctChainNow);
  _tmChain = Now();
  Parried(pen);
  const BOOL bChained = _bChainParry;
  _bChainParry = FALSE;
  if (bChained) style::AddPoints(50, "returntosender");
  if (_ctChainNow % 8 == 0) style::AddPoints(300, "lasershow");
  _strLast.PrintF("parried a scorpion's shot (#%u) from %u (its gun %.1f m off), %.2f u ahead, %.2f s into the punch: "
    "at %s, %.1f m/s, now the player's - a hit %.1f on Sam's health, its explosion %.0f; health %.0f -> %.0f (hard damage "
    "%.0f); a laser, %s (%u in the chain; %.2f s since the last)", ulShot, penSender != NULL ? penSender->en_ulID : 0, fGunOff, fAheadU,
    Now() - _tmPunch, strTo.str_String, fSpeed, fDirect, fBlast, _fHealthBefore, ((CLiveEntity *)pen)->en_fHealth,
    damage::HardDamage(), bChained ? "chained" : "the chain opened", _ctChainNow, fChainGap);
  US_LOG(SB_TAG " punch: %s\n", _strLast.str_String);
  return TRUE;
};

static BOOL TryParry(CEntity *pen, const FLOAT3D &vEyes, const FLOATmatrix3D &m, const FLOAT3D &vAhead) {
  CEntity *penBest = NULL;
  FLOAT fBest = 1e9f;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penP = iten;
    ULONG ulL, ulI;
    if ((penP->GetFlags() & ENF_DELETED) || !Thrown(penP, ulL, ulI)) continue;
    if (player::PropEntity(penP, ulL) == pen) continue;
    if (ulL == PROJECTILE_LAUNCHER && Debris(penP)) continue;
    const FLOAT3D vP = penP->GetPlacement().pl_PositionVector;
    const FLOAT3D vStep = ((CMovableEntity *)penP)->en_vCurrentTranslationAbsolute * _pTimer->TickQuantum;
    FLOAT fAhead = 1e9f;
    BOOL bIn = FALSE;
    for (INDEX k = 0; k <= 4 && !bIn; k++) bIn = InReach(vP + vStep * (k / 4.0f), vEyes, m, fAhead);
    if (bIn && fAhead < fBest) {
      fBest = fAhead;
      penBest = penP;
    }
  }
  // (the scorpions' shots of ours - in reach as Sam's are; the nearest of all parried)
  INDEX iShot = -1;
  for (INDEX i = 0; i < enemyshots::Count(); i++) {
    FLOAT3D vP, vStep;
    if (!enemyshots::Flying(i, vP, vStep)) continue;
    FLOAT fAhead = 1e9f;
    BOOL bIn = FALSE;
    for (INDEX k = 0; k <= 4 && !bIn; k++) bIn = InReach(vP + vStep * (k / 4.0f), vEyes, m, fAhead);
    if (bIn && fAhead < fBest) {
      fBest = fAhead;
      iShot = i;
    }
  }
  if (iShot >= 0) return ParryShot(pen, vEyes, vAhead, iShot, fBest);
  if (penBest == NULL) return FALSE;
  ULONG ulLauncher = PROJECTILE_LAUNCHER, ulIgnoreTime = PROJECTILE_IGNORETIME;
  Thrown(penBest, ulLauncher, ulIgnoreTime);
  CMovableEntity *pmen = (CMovableEntity *)penBest;
  const FLOAT3D vFrom = penBest->GetPlacement().pl_PositionVector;
  const FLOAT fSpeed = Max(pmen->en_vCurrentTranslationAbsolute.Length() * 2.0f, 100.0f * U);
  CEntity *penSender = player::PropEntity(penBest, ulLauncher);
  const ULONG ulSender = penSender != NULL ? penSender->en_ulID : 0;
  CTString strTo;
  const FLOAT3D vDir = (ParryLookTarget(pen, vEyes, vAhead, &strTo) - vFrom).SafeNormalize();
  ANGLE3D a;
  DirectionVectorToAngles(vDir, a);
  penBest->SetPlacement(CPlacement3D(vFrom, a));
  pmen->en_vCurrentTranslationAbsolute = vDir * fSpeed;
  // (its gravity off - Punch.ParryProjectile's SetGravityMode(false): a bomb or a lava ball flies straight where he looks,
  // not falling under it as ours did)
  if (pmen->GetPhysicsFlags() & EPF_TRANSLATEDBYGRAVITY) {
    pmen->SetPhysicsFlags(pmen->GetPhysicsFlags() & ~EPF_TRANSLATEDBYGRAVITY);
    _ctUngravitied++;
  }
  // (one flying by its own thrust keeps on along its new heading)
  if (pmen->en_vDesiredTranslationRelative.Length() > 0.01f) pmen->en_vDesiredTranslationRelative = FLOAT3D(0, 0, -fSpeed);
  CEntityPointer *pepLauncher = (CEntityPointer *)player::Prop(penBest, ulLauncher);
  if (pepLauncher != NULL) *pepLauncher = pen;
  // (a guided one - the Reptiloids', the Larva's offspring: it steered on at its target, the player, round and into him a
  // second on (the owner, 2026-10-20: "they make a circle back into me"); ours sent it at an enemy after that - now at no
  // one, ULTRAKILL's homingType None)
  StopHoming(penBest, vDir, fSpeed);
  // (it passes through the player a second: it starts at his face)
  FLOAT *pfIgnore = (FLOAT *)player::Prop(penBest, ulIgnoreTime);
  if (pfIgnore != NULL) *pfIgnore = gametime::After(_pTimer->CurrentTick(), 1.0f);
  // (a blue Biomech's laser: the chain - the first one opens it, as any parry; the ones after it in the chain without
  // the game stilled)
  const BOOL bLaser = ulLauncher == PROJECTILE_LAUNCHER && player::PropIndex(penBest, PROJECTILE_TYPE, -1) == PRT_CYBORG_LASER;
  const FLOAT fChainGap = Now() - _tmChain;
  _bChainParry = bLaser && InChain();
  if (bLaser) {
    _ctChainNow = fChainGap <= COUNT_GAP ? _ctChainNow + 1 : 1;
    if (_bChainParry) _ctChained++;
    _ctChainBest = Max(_ctChainBest, _ctChainNow);
    _tmChain = Now();
  }
  Parried(pen);
  // (its damage as ULTRAKILL's parried Projectile's (Punch.ParryProjectile: friendly, its explosive cleared - every one,
  // an explosive one too): on an enemy it hits its damage / 4, and its parried explosion where it ends - 35, or its damage
  // if more (Projectile.Collided, CreateExplosionEffect). Its damage: what it does to the player on a hit - Sam's direct
  // one and his blast's (the owner, 2026-11-28: "the sum"). Ours kept Sam's own numbers on Sam's health - a blue laser
  // parried did 5 (the owner: "laughable"); ULTRAKILL's points x us_fDamageScale now, as every weapon of ours. Until
  // 2026-12-01 an explosive one hit for nothing and blew up with its damage alone - a misread of ParryProjectile)
  FLOAT fBlast = 0.0f;
  if (ulLauncher == PROJECTILE_LAUNCHER) {
    FLOAT *pfDirect = (FLOAT *)player::Prop(penBest, PROJECTILE_DAMAGE);
    FLOAT *pfRange = (FLOAT *)player::Prop(penBest, PROJECTILE_RANGEDAMAGE);
    const INDEX *pbExplode = (const INDEX *)player::Prop(penBest, PROJECTILE_EXPLODE);
    if (pfDirect != NULL && pfRange != NULL && pbExplode != NULL) {
      const BOOL bExplosive = *pbExplode != 0;
      const FLOAT fUk = *pfDirect + (bExplosive ? *pfRange : 0.0f);
      *pfDirect = fUk / 4.0f * weapons::us_fDamageScale;
      *pfRange = 0.0f;
      fBlast = Max(35.0f, fUk);
      US_LOG(SB_TAG " shot sent back: ULTRAKILL's damage %.1f (%s) - a hit %.1f on Sam's health, its explosion %.0f\n", fUk,
        bExplosive ? "explosive" : "plain", *pfDirect, fBlast);
    }
  }
  Track(penBest, fBlast);
  const BOOL bChained = _bChainParry;
  _bChainParry = FALSE;
  // (its style, ours - the owner's: each chained one, and the whole barrage of 8)
  if (bChained) style::AddPoints(50, "returntosender");
  if (bLaser && _ctChainNow % 8 == 0) style::AddPoints(300, "lasershow");
  _strLast.PrintF("parried a %s (%u) from %u, %.2f u ahead, %.2f s into the punch: at %s (its way heading %.1f pitch "
    "%.1f), %.1f m/s, now the player's (%u); health %.0f -> %.0f (hard damage %.0f)",
    penBest->GetClass()->ec_pdecDLLClass->dec_strName, penBest->en_ulID, ulSender, fBest, Now() - _tmPunch,
    strTo.str_String, a(1), a(2), fSpeed, Launcher(penBest->en_ulID), _fHealthBefore, ((CLiveEntity *)pen)->en_fHealth,
    damage::HardDamage());
  if (bLaser) _strLast += CTString(0, "; a laser, %s (%u in the chain; %.2f s since the last)", bChained ? "chained" : "the chain opened",
    _ctChainNow, fChainGap);
  US_LOG(SB_TAG " punch: %s\n", _strLast.str_String);
  return TRUE;
};

// The nearest enemy 4 u ahead: a ray, else a sphere of 1 u along it; a wall before it - none.
static BOOL TryHit(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead, BOOL bHeavy) {
  FLOAT3D vAt(0, 0, 0);
  FLOAT fBest;
  CEntity *penBest = EnemyAhead(pen, vEyes, vAhead, REACH * U, 1.0f * U, vAt, fBest);
  if (penBest == NULL) return FALSE;
  // (a drill in him: punched on first - Punch's drillers, its Hook and parry flash; not by the Knuckleblaster)
  if (!bHeavy && drill::Punch(pen, penBest, vEyes, vAhead)) {
    HookFist();
    ParryFlash();
  } else if (!bHeavy) {
    // (PunchSuccess: its Jab from 0.075 - ready 0.255 s on)
    ReadyEarly(READY_JAB);
  }
  if (!(penBest->GetFlags() & ENF_ALIVE)) return TRUE;
  const FLOAT fBefore = ((CLiveEntity *)penBest)->en_fHealth;
  const FLOAT fDamage = (bHeavy ? HEAVY_DAMAGE : 1.0f) * weapons::us_fDamageScale;
  hitlog::From from(bHeavy ? "knuckleblaster punch" : "feedbacker punch");
  knockback::Next kb(bHeavy ? 100000.0f : 25000.0f, bHeavy ? knockback::KF_NOBRAKES : 0, vAhead);
  {
    // (the Knuckleblaster's: its hitter "heavypunch" - the head's gore wherever it lands, Enemy.HandleBloodSelection)
    blood::HeadGore *phg = bHeavy ? new blood::HeadGore() : NULL;
    pen->InflictDirectDamage(penBest, pen, DMT_CLOSERANGE, fDamage, vAt, vAhead);
    delete phg;
  }
  _ctHits++;
  if (bHeavy) _ctHeavyHits++;
  // (its heavyHit: the Feedbacker's PunchHeavy, the Knuckleblaster's PunchVeryHeavy)
  feel::Play(bHeavy ? feel::SND_PUNCHVERYHEAVY : feel::SND_PUNCHHIT);
  // (its shake x its screenShakeMultiplier: 1, the Knuckleblaster's 2)
  feel::ShakeUk(bHeavy ? 1.0f : 0.5f);
  // (ULTRAKILL's HitStop: the game still 0.1 s)
  timestop::HitStop(0.1f);
  CEntity *penAfter = physics::FindEntity(penBest->en_ulID);
  const FLOAT fAfter = penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE) ? ((CLiveEntity *)penAfter)->en_fHealth : 0.0f;
  _strLast.PrintF("%shit %s (%u) %.2f u ahead, damage %.2f (ULTRAKILL's %s), health %.2f -> %.2f",
    bHeavy ? "the Knuckleblaster's " : "", penBest->GetClass()->ec_pdecDLLClass->dec_strName, penBest->en_ulID,
    fBest / U, fDamage, bHeavy ? "2.5" : "1", fBefore, fAfter);
  US_LOG(SB_TAG " punch: %s\n", _strLast.str_String);
  return TRUE;
};

// ---- An enemy's blow parried (ULTRAKILL's Machine.parryable: from its swing's start to its blow; a punch then - its
// health -5, the player's parry; a punch up to its active frames before - -4 as it comes, parryFramesLeft). Sam's
// enemies: in the swing while their AI is inside its close attack - CEnemyBase::FireOrHit's "autocall Hit()" (EnemyBase.es):
// that call's own continuation state on its AI's stack, something above it (the class's Hit, or what it jumped to:
// HitWithBones, JumpOnEnemy...). The state names are stripped from the game's Entities: the codes, from the TSE Entities
// (Classics Patch 1.9.4) - checked once against CEnemyBase::Hit's (the classes' overrides point at it), else no swings.
// The hint ULTRAKILL draws on a parryable swing (its enemies' animations, not its code - its GeneralAttackFlash, warm
// white): a flash on the enemy as the swing starts.
static const SLONG STATE_BASE_HIT = 0x01360042;    // CEnemyBase::Hit
static const SLONG STATE_AFTER_HIT = 0x0136003a;   // CEnemyBase::FireOrHit, after its "autocall Hit() EReturn"
static const FLOAT MELEE_NEAR = 15.0f;   // m: enemies looked at for a swing
static const FLOAT HINT_TIME = 0.35f;    // s the hint shows
static const FLOAT IMMUNE_AFTER = 1.0f;  // s a parried swing's own blow doesn't land
static FLOAT _tmKicksOff = -1000.0f;   // kicks on the player off till then (a parry)
struct Swing {
  ULONG ulID;
  BOOL bIn;              // in a close-attack procedure (the tick before)
  FLOAT tmStart;         // the swing's start (the hint)
  FLOAT tmImmune;        // its blows don't land till then (parried)
  FLOAT tmStagger;       // staggered till then: a new swing in it broken off again for its wound
  CTString strState;
};
static std::vector<Swing> _asw;
static BOOL _bSwingsPrimed = FALSE;   // swings looked at once since the last reset (a load restores enemies mid-blow)

// CEnemyBase's EForceWound (EnemyBase.es: class 310, its third event)
struct ForceWound : public CEntityEvent {
  ForceWound() : CEntityEvent(0x01360002) {};
  CEntityEvent *MakeCopy(void) { return new ForceWound(*this); };
};
static ULONG _ctStaggers = 0;
static ULONG _ctSwings = 0, _ctMeleeParries = 0;

// A state's name in its class's table (or a base's)
static const char *StateName(CEntity *pen, SLONG slState) {
  for (CDLLEntityClass *pdec = pen->GetClass()->ec_pdecDLLClass; pdec != NULL; pdec = pdec->dec_pdecBase) {
    for (INDEX i = 0; i < pdec->dec_ctHandlers; i++) {
      if (pdec->dec_aeheHandlers[i].ehe_slState == slState) {
        const char *str = pdec->dec_aeheHandlers[i].ehe_strName;
        return str != NULL ? str : "";
      }
    }
  }
  return "";
};

// The codes as this game's Entities have them: CEnemyBase's table has both, and an override points at its Hit
// (-1 not checked yet, 0 no, 1 yes)
static INDEX _iCodesOk = -1;

static BOOL CodesOk(CEntity *penE) {
  if (_iCodesOk >= 0) return _iCodesOk;
  BOOL bHit = FALSE, bAfter = FALSE;
  for (CDLLEntityClass *pdec = penE->GetClass()->ec_pdecDLLClass; pdec != NULL; pdec = pdec->dec_pdecBase) {
    if (strcmp(pdec->dec_strName, "Enemy Base") != 0) continue;
    for (INDEX i = 0; i < pdec->dec_ctHandlers; i++) {
      bHit |= pdec->dec_aeheHandlers[i].ehe_slState == STATE_BASE_HIT;
      bAfter |= pdec->dec_aeheHandlers[i].ehe_slState == STATE_AFTER_HIT;
    }
  }
  _iCodesOk = bHit && bAfter ? 1 : 0;
  US_LOG_PROBLEM(!_iCodesOk,
    SB_TAG " fist: enemies' swings %s (CEnemyBase's Hit %08x %s, FireOrHit after it %08x %s)\n",
    _iCodesOk ? "seen" : "NOT seen - another Entities build", STATE_BASE_HIT, bHit ? "found" : "missing", STATE_AFTER_HIT,
    bAfter ? "found" : "missing");
  return _iCodesOk;
};

// In a close attack: FireOrHit's state after "autocall Hit()" on its AI's stack, something above it (strState: what)
static BOOL InSwing(CEntity *penE, CTString &strState) {
  if (!UsEnemy(penE) || !CodesOk(penE)) return FALSE;
  CRationalEntity *pre = (CRationalEntity *)penE;
  const INDEX ct = pre->en_stslStateStack.Count();
  for (INDEX i = ct - 2; i >= 0; i--) {
    if (pre->en_stslStateStack[i] == STATE_AFTER_HIT) {
      strState.PrintF("its Hit (state %08x)", pre->en_stslStateStack[ct - 1]);
      return TRUE;
    }
  }
  return FALSE;
};

static Swing *SwingOf(ULONG ulID, BOOL bMake) {
  for (size_t i = 0; i < _asw.size(); i++) if (_asw[i].ulID == ulID) return &_asw[i];
  if (!bMake) return NULL;
  Swing sw;
  sw.ulID = ulID;
  sw.bIn = FALSE;
  sw.tmStart = sw.tmImmune = sw.tmStagger = -1000.0f;
  _asw.push_back(sw);
  return &_asw.back();
};

// Every tick: the enemies near and their swings (a new one: the hint)
static void WatchSwings(CEntity *pen) {
  const FLOAT tmNow = Now();
  const FLOAT3D vMe = pen->GetPlacement().pl_PositionVector;
  // (the time gone back - a save loaded, a respawn: those from before it gone; they waited "in the future" and showed
  // when the time came again, on whatever had that id then - the owner, a huge star stuck on him after a respawn)
  for (size_t i = 0; i < _asw.size();) {
    if (_asw[i].tmStart > Now() + 0.1f) _asw.erase(_asw.begin() + i);
    else i++;
  }
  for (size_t i = 0; i < _asw.size(); i++) _asw[i].bIn = _asw[i].bIn ? 2 : 0;   // (2: not seen this tick yet)
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    // (seen ones only: a spawner's templates are hidden enemies - "alive", drawn as editor models)
    if (!UsBody(penE) && penE->GetRenderType() != CEntity::RT_SKAMODEL) continue;
    if ((penE->GetPlacement().pl_PositionVector - vMe).Length() > MELEE_NEAR) continue;
    CTString strState;
    const BOOL bIn = InSwing(penE, strState);
    Swing *psw = SwingOf(penE->en_ulID, bIn);
    if (psw == NULL) continue;
    // (staggered: a swing it starts again while that lasts - its wound short, a Kleer's or a Reptiloid's under 0.2 s -
    // broken off for another, so a parried one reels for its second instead of swinging straight back)
    if (bIn && tmNow < psw->tmStagger) {
      penE->SendEvent(ForceWound());
      _ctStaggers++;
      psw->bIn = FALSE;
      continue;
    }
    if (bIn && psw->bIn != 2 && !_bSwingsPrimed) {
      // (in a blow already as the world came - a save's: noted, no hint - the owner's "ghost" star after a load)
      US_LOG(SB_TAG " fist: %s (%u) already mid-blow at the load - no hint\n", penE->GetClass()->ec_pdecDLLClass->dec_strName,
        penE->en_ulID);
    } else if (bIn && psw->bIn != 2) {
      psw->tmStart = tmNow;
      US_LOG(SB_TAG " fist: a swing - %s (%u) %.1f m off\n", penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID,
        (penE->GetPlacement().pl_PositionVector - vMe).Length());
      // (tests: a punch pressed as a swing starts)
      if (us_fTestShotOnSwing > 0.0f) {
        _tmShotAt = gametime::After(tmNow, us_fTestShotOnSwing);
        us_fTestShotOnSwing = 0.0f;
      }
      if (us_bTestPunchOnSwing) {
        us_bTestPunchOnSwing = FALSE;
        us_iTestPunch = 2;
      }
      _ctSwings++;
    }
    psw->bIn = bIn;
    psw->strState = strState;
  }
  _bSwingsPrimed = TRUE;
  // (those not near any more, or gone: done with - unless still immune a moment)
  for (size_t i = 0; i < _asw.size();) {
    if (_asw[i].bIn == 2) _asw[i].bIn = FALSE;
    if (!_asw[i].bIn && tmNow > _asw[i].tmImmune && tmNow - _asw[i].tmStart > HINT_TIME) {
      _asw.erase(_asw.begin() + i);
    } else {
      i++;
    }
  }
};

// The swing parried: its health -5 (-4 for a punch before it - ULTRAKILL's), the player's parry, its blow not landing,
// it staggered. bByPunch: parried by the Feedbacker's punch - its Hook played, left to right (the owner's, 2026-10-22:
// "always so, but only by the blue arm's press" - ULTRAKILL's enemies' Parry(hook: false) left the jab on); a gun's
// point-blank parry plays no arm
static void ParrySwing(CEntity *pen, CEntity *penE, BOOL bEarly, const char *strHow, BOOL bByPunch, FLOAT fUkAsked = 0.0f) {
  Swing *psw = SwingOf(penE->en_ulID, TRUE);
  psw->tmImmune = Now() + IMMUNE_AFTER;
  if (us_bParryStagger) psw->tmStagger = Now() + IMMUNE_AFTER;
  _tmKicksOff = Now() + IMMUNE_AFTER;
  const CTString strState = psw->strState;
  const FLOAT fBefore = ((CLiveEntity *)penE)->en_fHealth;
  // (its GetHurt: health - 4 (parried in the punch's frames) or 5, then the punch's own 1 as any hit - 5 or 6; ours lost
  // the 1)
  const FLOAT fUk = fUkAsked > 0.0f ? fUkAsked : (bEarly ? 4.0f : 5.0f) + 1.0f;
  const ULONG ulID = penE->en_ulID;
  const CTString strClass = penE->GetClass()->ec_pdecDLLClass->dec_strName;
  hitlog::From from("parry");
  knockback::Next kb(25000.0f);
  pen->InflictDirectDamage(penE, pen, DMT_CLOSERANGE, fUk * weapons::us_fDamageScale, penE->GetPlacement().pl_PositionVector,
    (penE->GetPlacement().pl_PositionVector - pen->GetPlacement().pl_PositionVector).SafeNormalize());
  _ctMeleeParries++;
  _bParried = _bHit = TRUE;
  Parried(pen, bByPunch);
  CEntity *penAfter = physics::FindEntity(ulID);
  const BOOL bAlive = UsAlive(penAfter);
  const FLOAT fAfter = bAlive ? ((CLiveEntity *)penAfter)->en_fHealth : 0.0f;
  // staggered: its swing broken off for its wound (the owner: "a parried Reptiloid going on with its blow looks odd") -
  // CEnemyBase's own EForceWound, its main loop's: the swing's procedure left, its wounding animation played
  if (bAlive && us_bParryStagger) {
    penAfter->SendEvent(ForceWound());
    _ctStaggers++;
  }
  _strLast.PrintF("parried the swing of %s (%u) in %s, %s: ULTRAKILL's %.0f, health %.1f -> %.1f%s; health %.0f -> %.0f; "
    "the arm's clip %s", strClass.str_String, ulID, strState.str_String, strHow, fUk, fBefore, fAfter,
    bAlive && us_bParryStagger ? ", staggered" : "", _fHealthBefore, ((CLiveEntity *)pen)->en_fHealth,
    viewmodel::FistClip().str_String);
  US_LOG(SB_TAG " punch: %s\n", _strLast.str_String);
};

// A punch's: the enemy before it in its swing - parried
// Charging at the player - Sam's attacks with no swing of their own (ULTRAKILL parries an enemy's lunge, its tackle): a
// Werebull's or a Chainsaw Freak's run (Enemy Run Into), a Marsh Hopper's leap, a Kamikaze's run - coming this way at
// 2 m/s or more
static BOOL Charging(CEntity *pen, CEntity *penE) {
  if (!(penE->GetPhysicsFlags() & EPF_MOVABLE)) return FALSE;
  const char *str = penE->GetClass()->ec_pdecDLLClass->dec_strName;
  BOOL bKind = IsDerivedFromClass(penE, "Enemy Run Into") || strcmp(str, "Gizmo") == 0;
  if (!bKind && strcmp(str, "Headman") == 0) {
    // (its type: a Kamikaze, 3)
    CEntityProperty *pep = penE->PropertyForName("Type");
    bKind = pep != NULL && ENTITYPROPERTY(penE, pep->ep_slOffset, INDEX) == 3;
  }
  if (!bKind) return FALSE;
  const FLOAT3D vTo = (pen->GetPlacement().pl_PositionVector - penE->GetPlacement().pl_PositionVector).SafeNormalize();
  return (((CMovableEntity *)penE)->en_vCurrentTranslationAbsolute % vTo) >= 2.0f;
};

// SPECIAL DELIVERY (ours - the owner's list and his rules, 2026-10-21): a Kamikaze punched in its run is a bomb of the
// player's (Damage.h: its blast spares him, its kills his). An enemy in sight - it flies straight at the nearest at
// 100 u/s (a new one if he dies first) and goes off on meeting him; none - off along the view, going off as it lands or
// meets a wall. Never running on to anyone: at most 3 s. (Its speed a parried projectile's least - ULTRAKILL's
// ParryProjectile: its speed x 2, 100 u/s at least; ours flew 25 m/s, 38 u/s - the owner, 2026-10-26: "faster".)
static const FLOAT DELIVERY_SPEED = 100.0f * U, DELIVERY_LIFE = 3.0f;
struct Delivery { ULONG ulID, ulTarget; FLOAT tmLaunch; };
static std::vector<Delivery> _adl;
static ULONG _ctDelivered = 0, _ctDeliveredAimed = 0, _ctDeliveredHits = 0, _ctDeliveredLanded = 0;

static BOOL IsKamikaze(CEntity *penE) {
  if (strcmp(penE->GetClass()->ec_pdecDLLClass->dec_strName, "Headman") != 0) return FALSE;
  CEntityProperty *pep = penE->PropertyForName("Type");
  return pep != NULL && ENTITYPROPERTY(penE, pep->ep_slOffset, INDEX) == 3;
};

// (the nearest live enemy but it, the world not between - 0: none)
static ULONG NearestInSight(CEntity *penK) {
  const FLOAT3D vFrom = Middle(penK);
  CEntity *penBest = NULL;
  FLOAT fBest = 150.0f;
  FOREACHINDYNAMICCONTAINER(penK->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (penE == penK || !(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    const FLOAT3D vTo = Middle(penE);
    const FLOAT f = (vTo - vFrom).Length();
    if (f >= fBest) continue;
    CCastRay cr(penK, vFrom, vTo);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitTranslucentPortals = FALSE;
    penK->GetWorld()->CastRay(cr);
    if (cr.cr_penHit != NULL) continue;
    fBest = f;
    penBest = penE;
  }
  return penBest != NULL ? penBest->en_ulID : 0;
};

static void PunchBack(CEntity *pen, CEntity *penK, const FLOAT3D &vAhead) {
  damage::MarkDelivered(penK);
  _ctMeleeParries++;
  _bParried = _bHit = TRUE;
  // (thrown back as a parried projectile is: its Hook)
  Parried(pen);
  Delivery d = { penK->en_ulID, NearestInSight(penK), Now() };
  if (d.ulTarget != 0) _ctDeliveredAimed++;
  if (penK->GetPhysicsFlags() & EPF_MOVABLE) {
    CMovableEntity *pm = (CMovableEntity *)penK;
    CEntity *penT = d.ulTarget != 0 ? physics::FindEntity(d.ulTarget) : NULL;
    pm->en_vCurrentTranslationAbsolute = penT != NULL ? (Middle(penT) - Middle(penK)).SafeNormalize() * DELIVERY_SPEED :
      vAhead * DELIVERY_SPEED + FLOAT3D(0, 3.0f, 0);
    pm->AddToMovers();
  }
  _adl.push_back(d);
  _ctDelivered++;
  _strLast.PrintF("parried the charge of a Kamikaze (%u): punched back at %.0f m/s, %s - a bomb of the player's", penK->en_ulID, DELIVERY_SPEED,
    d.ulTarget != 0 ? CTString(0, "straight at the nearest enemy (%u)", d.ulTarget).str_String : "along the view, no enemy in sight");
  US_LOG(SB_TAG " punch: %s\n", _strLast.str_String);
};

// (the ones punched back, each tick: kept straight at their enemy; meeting one - any - it goes off; with none, as it
// lands; a wall met (slowed under 4 m/s), or its time up - too; all by him)
static void Deliveries(CEntity *pen) {
  for (size_t i = 0; i < _adl.size();) {
    Delivery &d = _adl[i];
    CEntity *penK = physics::FindEntity(d.ulID);
    if (penK == NULL || !(penK->GetFlags() & ENF_ALIVE)) {
      _adl.erase(_adl.begin() + i);
      continue;
    }
    const FLOAT t = Now() - d.tmLaunch;
    CMovableEntity *pm = (penK->GetPhysicsFlags() & EPF_MOVABLE) ? (CMovableEntity *)penK : NULL;
    // (its enemy: still there - straight at him, its own run stilled; gone - the next in sight, or none)
    CEntity *penT = d.ulTarget != 0 ? physics::FindEntity(d.ulTarget) : NULL;
    if (d.ulTarget != 0 && (penT == NULL || !(penT->GetFlags() & ENF_ALIVE))) {
      d.ulTarget = NearestInSight(penK);
      penT = d.ulTarget != 0 ? physics::FindEntity(d.ulTarget) : NULL;
    }
    if (pm != NULL && penT != NULL) {
      pm->en_vCurrentTranslationAbsolute = (Middle(penT) - Middle(penK)).SafeNormalize() * DELIVERY_SPEED;
      pm->en_vDesiredTranslationRelative = FLOAT3D(0, 0, 0);
      pm->AddToMovers();
    }
    FLOATaabbox3D boxK;
    penK->GetBoundingBox(boxK);
    BOOL bMet = FALSE;
    if (t > 0.1f) {
      FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
        CEntity *penE = iten;
        if (penE == penK || !(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
        FLOATaabbox3D box;
        penE->GetBoundingBox(box);
        box.Expand(0.3f);
        if (box.HasContactWith(boxK)) {
          bMet = TRUE;
          break;
        }
      }
    }
    const BOOL bLanded = penT == NULL && t > 0.15f && pm != NULL && pm->en_penReference != NULL;
    const FLOAT fSpeed = pm != NULL ? pm->en_vCurrentTranslationAbsolute.Length() : 0.0f;
    if (bMet || bLanded || (t > 0.15f && fSpeed < 4.0f) || t > DELIVERY_LIFE) {
      if (bMet) _ctDeliveredHits++;
      if (bLanded) _ctDeliveredLanded++;
      _adl.erase(_adl.begin() + i);
      damage::Deliver(pen, penK, 10000.0f);
      continue;
    }
    i++;
  }
};

// A charge punched into as it comes (in reach - its box's half more): parried, and it thrown back the way it came
static BOOL TryParryCharge(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  CEntity *penBest = NULL;
  FLOAT fBest = 1e9f;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    const FLOAT3D vTo = box.Center() - vEyes;
    const FLOAT f = vTo.Length();
    if (f > REACH * U + box.Size().Length() * 0.5f || f >= fBest) continue;
    if ((FLOAT3D(vTo).SafeNormalize() % vAhead) < CosFast(60.0f) || !Charging(pen, penE)) continue;
    fBest = f;
    penBest = penE;
  }
  if (penBest == NULL) return FALSE;
  SwingOf(penBest->en_ulID, TRUE)->strState = "its charge";
  // (a Kamikaze: not hurt where it stands - its bombs would go off in the player's face - but punched back, a bomb of
  // his: SPECIAL DELIVERY)
  if (IsKamikaze(penBest)) {
    PunchBack(pen, penBest, vAhead);
    return TRUE;
  }
  ParrySwing(pen, penBest, FALSE, "punched in its charge", TRUE);
  // (thrown back: 8 m/s away, 4 up - if it lives)
  CEntity *penAfter = physics::FindEntity(penBest->en_ulID);
  if (UsAlive(penAfter) && (penAfter->GetPhysicsFlags() & EPF_MOVABLE)) {
    FLOAT3D vAway = penAfter->GetPlacement().pl_PositionVector - pen->GetPlacement().pl_PositionVector;
    vAway(2) = 0.0f;
    vAway.SafeNormalize();
    CMovableEntity *pm = (CMovableEntity *)penAfter;
    pm->en_vCurrentTranslationAbsolute = vAway * 8.0f + FLOAT3D(0, 4.0f, 0);
    pm->AddToMovers();
  }
  return TRUE;
};

static BOOL TryParrySwing(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  FLOAT3D vAt;
  FLOAT fAlong;
  CEntity *penE = EnemyAhead(pen, vEyes, vAhead, REACH * U, 1.0f * U, vAt, fAlong);
  if (penE == NULL) return FALSE;
  CTString strState;
  if (!InSwing(penE, strState)) return FALSE;
  SwingOf(penE->en_ulID, TRUE)->strState = strState;
  ParrySwing(pen, penE, FALSE, "punched in its swing", TRUE);
  return TRUE;
};



BOOL ZoneParry(CEntity *pen, CEntity *penE, FLOAT fUk) {
  if (!us_bFist || pen == NULL || penE == NULL || !UsEnemy(penE)) return FALSE;
  CTString strState;
  if (!InSwing(penE, strState) && !Charging(pen, penE)) return FALSE;
  SwingOf(penE->en_ulID, TRUE)->strState = strState != "" ? strState : CTString("its charge");
  ParrySwing(pen, penE, FALSE, "a point-blank shot's parry", FALSE, fUk);
  return TRUE;
};

BOOL Immune(CEntity *penFrom) {
  if (!us_bFist || penFrom == NULL) return FALSE;
  Swing *psw = SwingOf(penFrom->en_ulID, FALSE);
  return psw != NULL && Now() <= psw->tmImmune;
};

BOOL KicksOff(void) {
  return us_bFist && Now() <= _tmKicksOff;
};

BOOL OnMeleeDamage(CEntity *pen, CEntity *penFrom) {
  if (!us_bFist || pen == NULL || penFrom == NULL || !UsEnemy(penFrom)) return FALSE;
  const FLOAT tmNow = Now();
  Swing *psw = SwingOf(penFrom->en_ulID, FALSE);
  // (a parried swing's own blow)
  if (psw != NULL && tmNow <= psw->tmImmune) return TRUE;
  // a punch just before, the enemy before the player (within 60 deg of the view, 3 m): parried as it comes - by the
  // Feedbacker, as the swing in the punch (the Knuckleblaster parries nothing: its punch at it was a hit; ours parried
  // its blow coming after it, played the red arm's Hook - the owner's small arm flying off in the middle, 2026-10-22)
  if (gametime::Since(tmNow, _tmPunch) > Max(us_fParryWindow, ACTIVE) + 0.001f || _bParried || _iPunchArm == 1) return FALSE;
  FLOAT3D vEyes, vAhead;
  FLOATmatrix3D m;
  View(pen, vEyes, vAhead, m);
  FLOATaabbox3D box;
  penFrom->GetBoundingBox(box);
  const FLOAT3D vTo = box.Center() - vEyes;
  if (vTo.Length() > 3.0f + box.Size().Length() * 0.5f || (FLOAT3D(vTo).SafeNormalize() % vAhead) < CosFast(60.0f)) return FALSE;
  CTString strState;
  InSwing(penFrom, strState);
  SwingOf(penFrom->en_ulID, TRUE)->strState = strState != "" ? strState : CTString("its blow");
  ParrySwing(pen, penFrom, TRUE, "its blow after the punch", TRUE);
  return TRUE;
};

CTString EnemyState(const char *strArgs) {
  ULONG ulID = 0;
  sscanf(strArgs, "%lu", &ulID);
  CEntity *penE = physics::FindEntity(ulID);
  if (penE == NULL || !UsEnemy(penE)) return CTString(0, "enemy state: no enemy %lu", ulID);
  CRationalEntity *pre = (CRationalEntity *)penE;
  CTString str(0, "enemy state of %s (%lu):", penE->GetClass()->ec_pdecDLLClass->dec_strName, ulID);
  for (INDEX i = 0; i < pre->en_stslStateStack.Count(); i++) {
    str += CTString(0, " [%08x %s]", pre->en_stslStateStack[i], StateName(penE, pre->en_stslStateStack[i]));
  }
  CTString strState;
  str += InSwing(penE, strState) ? CTString(0, "; in a swing (%s)", strState.str_String) : CTString("; not in a swing");
  // (its class's overrides: state -> the base's)
  str += "; overrides:";
  for (CDLLEntityClass *pdec = penE->GetClass()->ec_pdecDLLClass; pdec != NULL; pdec = pdec->dec_pdecBase) {
    for (INDEX i = 0; i < pdec->dec_ctHandlers; i++) {
      const CEventHandlerEntry &ehe = pdec->dec_aeheHandlers[i];
      if (ehe.ehe_slBaseState != -1) str += CTString(0, " %s %08x->%08x", pdec->dec_strName, ehe.ehe_slState, ehe.ehe_slBaseState);
    }
  }
  return str;
};

void OnStep(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  FollowSent();
  FollowAnchors();
  _fCooldown = Max(_fCooldown - 2.0f * dt, 0.0f);
  _fStamina = Min(_fStamina + 1.25f * dt, 2.0f);
  viewmodel::SetFist(us_bFist && pen != NULL && (pen->GetFlags() & ENF_ALIVE));
  if (!us_bFist || pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) return;
  WatchSwings(pen);
  Deliveries(pen);
  // (tests: a punch pressed as a charge comes into reach)
  if (us_bTestPunchOnCharge) {
    FLOAT3D vEyesT, vAheadT;
    FLOATmatrix3D mT;
    View(pen, vEyesT, vAheadT, mT);
    FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, itenT) {
      CEntity *penE = itenT;
      if (!(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE) || !Charging(pen, penE)) continue;
      FLOATaabbox3D box;
      penE->GetBoundingBox(box);
      if ((box.Center() - vEyesT).Length() > REACH * U + box.Size().Length() * 0.5f) continue;
      us_bTestPunchOnCharge = FALSE;
      us_iTestPunch = 2;
      break;
    }
  }
  // (tests: a punch pressed as an enemy's projectile comes into reach - a perfect human against a real barrage)
  if (us_bTestPunchOnShot && us_iTestPunch == 0 && !_bKeyOld) {   // (let go a tick between: each a press)
    FLOAT3D vEyesT, vAheadT;
    FLOATmatrix3D mT;
    View(pen, vEyesT, vAheadT, mT);
    FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, itenT) {
      ULONG ulL, ulI;
      if ((itenT->GetFlags() & ENF_DELETED) || !Thrown(itenT, ulL, ulI) || player::PropEntity(itenT, ulL) == pen) continue;
      const FLOAT3D vStep = ((CMovableEntity *)&*itenT)->en_vCurrentTranslationAbsolute * _pTimer->TickQuantum;
      FLOAT fAhead = 1e9f;
      BOOL bIn = FALSE;
      for (INDEX k = 0; k <= 4 && !bIn; k++) bIn = InReach(itenT->GetPlacement().pl_PositionVector + vStep * (k / 4.0f), vEyesT, mT, fAhead);
      if (bIn) {
        us_iTestPunch = 2;
        break;
      }
    }
    // (the scorpions' shots of ours too)
    for (INDEX i = 0; i < enemyshots::Count() && us_iTestPunch == 0; i++) {
      FLOAT3D vP, vStep;
      if (!enemyshots::Flying(i, vP, vStep)) continue;
      FLOAT fAhead = 1e9f;
      BOOL bIn = FALSE;
      for (INDEX k = 0; k <= 4 && !bIn; k++) bIn = InReach(vP + vStep * (k / 4.0f), vEyesT, mT, fAhead);
      if (bIn) us_iTestPunch = 2;
    }
  }
  const FLOAT tmNow = Now();
  // (the time went back: a save loaded)
  if (tmNow < _tmPunch) _tmPunch = -1000.0f;
  if (_tmReadyEarly > tmNow + 1.0f) _tmReadyEarly = -1.0f;
  // (in the shop's zone its finger's up: no punch - its Punch's !shopping)
  const BOOL bKey = !shop::InZone() && (us_iTestPunch > 0 || keys::Down(us_iKeyPunch));
  if (us_iTestPunch > 0) us_iTestPunch--;
  const BOOL bPress = (bKey && !_bKeyOld) || _bPressFrame;
  _bKeyOld = bKey;
  _bPressFrame = FALSE;
  // the arm changed (ULTRAKILL's ChangeFist, G - FistControl.ScrollArm): the other one, the switch's sound; the cooldown
  // down to 0.1 at most (its ArmChange)
  {
    const BOOL bArmKey = !shop::InZone() && (us_iTestArm > 0 || keys::Down(us_iKeyArm));
    if (us_iTestArm > 0) us_iTestArm--;
    if (bArmKey && !_bArmKeyOld && us_bKnuckleblaster) {
      us_iArm = us_iArm == 1 ? 0 : 1;
      _fCooldown = Min(_fCooldown, 0.1f);
      // (the new arm ready at once - its Punch.OnEnable's ReadyToPunch; the old one's frames and its blast gone with it)
      _tmPunch = -1000.0f;
      _bBlastChecked = TRUE;
      feel::Play(feel::SND_ARMSWITCH);
      _ctSwitches++;
      US_LOG(SB_TAG " fist: the %s on\n", us_iArm == 1 ? "Knuckleblaster" : "Feedbacker");
    }
    _bArmKeyOld = bArmKey;
    if (!us_bKnuckleblaster) us_iArm = 0;
    viewmodel::SetArm(us_iArm);
  }
  // the arms' own punches (ULTRAKILL's Punch (Feedbacker), Punch (Knuckleblaster) - none bound at first; the tester,
  // 2026-11-04: "the red on E, the blue on Q"): that arm put on and its punch - when a punch could go now (its
  // fistCooldown out, its stamina: its ForceArm only then, no switch's sound); the Knuckleblaster only if he has it
  INDEX iArmPress = -1;
  for (INDEX a = 0; a < 2; a++) {
    const BOOL bArmKey = !shop::InZone() && ArmKeyDown(a);
    if (((bArmKey && !_abArmKeyOld[a]) || _abArmPressFrame[a]) && (a == 0 || us_bKnuckleblaster)) iArmPress = a;
    _abArmKeyOld[a] = bArmKey;
    _abArmPressFrame[a] = FALSE;
  }
  // (tests: an arm's own key pressed - 1 the Feedbacker's, 2 the Knuckleblaster's)
  if (us_iTestArmKey == 1 || (us_iTestArmKey == 2 && us_bKnuckleblaster)) iArmPress = us_iTestArmKey - 1;
  us_iTestArmKey = 0;
  BOOL bArmPress = FALSE;
  if (iArmPress >= 0 && ((_fCooldown <= 0.0f && _fStamina >= 1.0f) || (iArmPress == 0 && InChain()))) {
    if (us_iArm != iArmPress) {
      us_iArm = iArmPress;
      viewmodel::SetArm(us_iArm);
      // (the new arm ready at once - its Punch.OnEnable's ReadyToPunch)
      _tmPunch = -1000.0f;
      _bBlastChecked = TRUE;
      US_LOG(SB_TAG " fist: the %s on by its key\n", us_iArm == 1 ? "Knuckleblaster" : "Feedbacker");
    }
    bArmPress = TRUE;
  }
  const BOOL bReady = ReadyNow(tmNow);
  // (tests: when it's ready again after a punch - its clip's end, or restarted by what it met)
  static FLOAT _tmReadyLogged = -1.0f;
  if (bReady && _tmPunch > -999.0f && _tmReadyLogged != _tmPunch && _fCooldown <= 0.0f) {
    _tmReadyLogged = _tmPunch;
    US_LOG(SB_TAG " punch: ready again %.2f s after its press (%s)\n", tmNow - _tmPunch,
      _tmReadyEarly >= 0.0f && tmNow >= _tmReadyEarly - 0.001f ? "its clip restarted by what it met" : "its clip's end");
  }
  // (a laser chain open: ready at once, free - the Feedbacker's)
  const BOOL bChain = InChain() && us_iArm == 0;
  if ((bPress || bArmPress) && (bChain || (bReady && _fCooldown <= 0.0f && _fStamina >= 1.0f))) {
    if (bArmPress) _ctArmPunches++;
    // (the key it's held by - its heldAction: the Knuckleblaster's blast asks it at its BlastCheck)
    _iHeldKey = bArmPress ? us_iArm + 1 : 0;
    _tmPunch = tmNow;
    _tmReadyEarly = -1.0f;
    _iPunchArm = us_iArm;
    _bBlastChecked = _bBlasted = _bEjected = FALSE;
    if (_iPunchArm == 1) {
      _fCooldown = HEAVY_COOLDOWN;
      _fStamina -= HEAVY_COST;
    } else if (!bChain) {
      _fCooldown = 0.5f;
      _fStamina -= 1.0f;
    }
    _bHit = _bParried = _bCoin = _bWall = FALSE;
    _ctPunches++;
    // (the Whiplash taken back - Punch.PunchStart's HookArm.Cancel)
    hook::Cancel();
    viewmodel::PlayFist(_iPunchArm == 1 ? "Punch" : rand() % 2 ? "Jab" : "Jab2");
    feel::PlayAt(_iPunchArm == 1 ? feel::SND_PUNCHHEAVY : feel::SND_PUNCH, 1.0f, 0.9f + (rand() % 1000) * 0.0002f);
    _strLast = "punched the air";
    // (a switch in its reach before him: pressed by it - Switches.h)
    FLOAT3D vEyesS, vAheadS;
    FLOATmatrix3D mS;
    View(pen, vEyesS, vAheadS, mS);
    if (switches::Punch(pen, vEyesS, vAheadS, REACH * U)) _strLast = "punched a switch";
  }
  // its active frames: a parry first (in its window - made human: ULTRAKILL's 6 steps are a single tick of Sam's), else
  // a hit
  const FLOAT fAge = tmNow - _tmPunch;
  const BOOL bHeavy = _iPunchArm == 1;
  // (the Knuckleblaster's from its ActiveStart, 0.038 s in: the tick after the press)
  const BOOL bHitWindow = (bHeavy ? fAge >= HEAVY_ACTIVE_AT - 0.03f && fAge <= HEAVY_ACTIVE_AT + ACTIVE + 0.001f :
    fAge <= ACTIVE + 0.001f) && !_bHit;
  // (in a laser chain the window's CHAIN_WINDOW: a press a laser or two - a human's pace through its 0.1 s barrage; the
  // Knuckleblaster parries nothing)
  const BOOL bParryWindow = !bHeavy && fAge <= Max(InChain() ? CHAIN_WINDOW : us_fParryWindow, ACTIVE) + 0.001f && !_bParried;
  // the Knuckleblaster's blast: the key still held at its BlastCheck - its wave 2 u ahead (or at the wall nearer), along the
  // view; its PunchBlast
  if (bHeavy && !_bBlastChecked && fAge >= HEAVY_BLAST_AT - 0.001f) {
    _bBlastChecked = TRUE;
    if (_iHeldKey == 0 ? bKey : ArmKeyDown(_iHeldKey - 1)) {
      _bBlasted = TRUE;
      _ctBlasts++;
      viewmodel::PlayFist("PunchBlast");
      FLOAT3D vEyesB, vAheadB;
      FLOATmatrix3D mB;
      View(pen, vEyesB, vAheadB, mB);
      FLOAT3D vAt = vEyesB + vAheadB * (2.0f * U);
      CCastRay cr(pen, vEyesB, vAt);
      cr.cr_ttHitModels = CCastRay::TT_NONE;
      cr.cr_bHitTranslucentPortals = FALSE;
      cr.cr_bPhysical = TRUE;
      pen->GetWorld()->CastRay(cr);
      if (cr.cr_penHit != NULL) vAt = cr.cr_vHit - vAheadB * (0.1f * U);
      blast::Start(vAt, blast::KNUCKLE, 1.0f, blast::F_NOPLAYER);
      blast::ForceLast(vAheadB);
      _strLast = "the Knuckleblaster's blast wave";
      US_LOG(SB_TAG " punch: the Knuckleblaster's blast wave\n");
    }
  }
  // (its reload after the blast - the arm still the Knuckleblaster)
  if (bHeavy && _bBlasted && !_bEjected && fAge >= HEAVY_EJECT_AT - 0.001f) {
    _bEjected = TRUE;
    if (us_iArm == 1) {
      feel::Play(feel::SND_FISTRELOAD);
      US_LOG(SB_TAG " punch: the Knuckleblaster reloaded, %.3f s after its blast\n", fAge - HEAVY_BLAST_AT);
    }
  }
  if (bHitWindow || bParryWindow) {
    FLOAT3D vEyes, vAhead;
    FLOATmatrix3D m;
    View(pen, vEyes, vAhead, m);
    if (bParryWindow && TryParry(pen, vEyes, m, vAhead)) {
      _bHit = TRUE;
      // (a laser of the chain: its window stays open for the next ones - and more in reach this tick parried now too)
      if (_tmChain == tmNow) {
        for (INDEX k = 0; k < 2 && TryParry(pen, vEyes, m, vAhead); k++) {}
      } else {
        _bParried = TRUE;
      }
    } else if (bParryWindow && fAge <= _pTimer->TickQuantum * 3.0f + 0.001f && shotgun::Boost(pen, vEyes, vAhead)) {
      // (its first moment: one of the shotgun's own pellets boosted - Shotgun.h)
      _bParried = _bHit = TRUE;
      _strLast = "boosted a pellet";
    } else if (bParryWindow && saw::Punch(pen, vEyes, vAhead)) {
      // (Sawed-On's saw punched on where he looks - its punch stamina full again, its Hook)
      _bParried = _bHit = TRUE;
      _fStamina = 2.0f;
      HookFist();
      // (the parry's sound with it - the owner's, 2026-10-21)
      feel::Play(feel::SND_PARRY);
      _strLast = "punched its saw";
    } else if (bHitWindow && bHeavy && saw::HeavyPunch(pen, vEyes, vAhead)) {
      // (the Knuckleblaster on a saw: its chain snapped, the saw a sawblade of its own - ULTRAKILL's heavy punch's
      // TurnIntoSawblade; ours did the Feedbacker's, punched on on its chain - the tester, 2026-11-04. Its punch
      // stamina full, its ParryFlash)
      _bHit = TRUE;
      _fStamina = 2.0f;
      ParryFlash(FALSE);
      _strLast = "snapped its saw's chain";
    } else if (bHitWindow && bHeavy && cannon::HeavyPunch(pen, vEyes, vAhead)) {
      // (the Knuckleblaster on a ball: broken, V1 up off it - Cannon.h)
      _bHit = TRUE;
      _strLast = "broke a cannonball";
    } else if (bHitWindow && !bHeavy && cannon::Punch(pen, vEyes, vAhead)) {
      // (its cannonball punched on - Cannon.h)
      _bHit = TRUE;
      _strLast = "punched a cannonball";
    } else if (bHitWindow && !bHeavy && TryParrySwing(pen, vEyes, vAhead)) {
      // (done: ParrySwing)
    } else if (bHitWindow && !bHeavy && TryParryCharge(pen, vEyes, vAhead)) {
      // (done: ParrySwing, thrown back)
    } else if (bHitWindow) {
      // a coin in reach (past its first window): knocked into the nearest enemy (Coins.h), once a punch
      if (!_bCoin && !bHeavy) {
        const INDEX iCoin = coins::PunchTest(vEyes, vAhead, REACH * U, 1.0f * U);
        if (iCoin >= 0) {
          _bCoin = TRUE;
          HookFist();
          coins::Punch(iCoin, pen, vEyes, vAhead);
        }
      }
      if (TryHit(pen, vEyes, vAhead, bHeavy)) _bHit = TRUE;
      // (the Feedbacker's that met nothing: the nailgun's saws before him sent on where he looks - its specialHit,
      // HitStop 0.1, its Hook from 0.065; the parry's sound with it, as the Sawed-On's saw's - Nailgun.h)
      if (!_bHit && !bHeavy && !_bParried && nailgun::PunchSaws(pen, vEyes, vAhead)) {
        _bHit = _bParried = TRUE;
        timestop::HitStop(0.1f);
        HookFist();
        feel::Play(feel::SND_PARRY);
        _strLast = "punched the nailgun's saws on";
      }
      // nothing hit, the world within reach: its normalHit (the hit sound), its dustParticle on it facing out, a shake
      // of 0.2 - once a punch
      if (!_bHit && !_bWall) {
        _bWall = TRUE;
        CCastRay cr(pen, vEyes, vEyes + vAhead * (REACH * U));
        cr.cr_ttHitModels = CCastRay::TT_NONE;
        cr.cr_bHitTranslucentPortals = FALSE;
        cr.cr_bPhysical = TRUE;
        pen->GetWorld()->CastRay(cr);
        // (the Larva's wall battery before the wall: punched as the wall would be - the Knuckleblaster's breaks it at
        // once; a model, the world's ray doesn't meet it - Breakables.h)
        const FLOAT fWall = cr.cr_penHit != NULL && cr.cr_pbpoBrushPolygon != NULL ? cr.cr_fHitDistance : REACH * U;
        FLOAT fBattery = -1.0f;
        CEntity *penBattery = breakables::BatteriesAlong(pen, vEyes, vAhead, fWall, 1.0f * U, 0.0f, FALSE, "", &fBattery);
        if (penBattery != NULL) {
          const FLOAT3D vAt = vEyes + vAhead * fBattery;
          feel::PlayAt(feel::SND_PUNCHHIT, 1.0f, 1.0f);
          particles::Spawn("PunchDust", vAt, -vAhead, FLOAT3D(0, 1, 0));
          feel::ShakeUk(bHeavy ? 0.4f : 0.2f);
          _ctWallHits++;
          _strLast = "punched a battery";
          if (bHeavy && breakables::Hit(pen, penBattery, vAt, vAhead, breakables::OUTRIGHT, "Knuckleblaster")) {
            _strLast = "punched a battery down";
          }
        } else if (cr.cr_penHit != NULL && cr.cr_pbpoBrushPolygon != NULL) {
          FLOAT3D vN = FLOAT3D(cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute);
          vN.SafeNormalize();
          if ((vN % vAhead) > 0.0f) vN = -vN;
          feel::PlayAt(feel::SND_PUNCHHIT, 1.0f, 1.0f);
          particles::Spawn("PunchDust", cr.cr_vHit, vN, FLOAT3D(0, 1, 0));
          feel::ShakeUk(bHeavy ? 0.4f : 0.2f);
          _ctWallHits++;
          _strLast = "punched the wall";
          // (the Knuckleblaster's: a wall of Sam's that breaks broken at once - its Break(999999); Breakables.h)
          if (bHeavy && breakables::Hit(pen, cr.cr_penHit, cr.cr_vHit, vAhead, breakables::OUTRIGHT, "Knuckleblaster")) {
            _strLast = "punched the wall down";
          }
        }
      }
    }
  }
};

void OnFrame(void) {
  // (a press between two ticks: kept for the next)
  const BOOL bKey = us_bFist && keys::Down(us_iKeyPunch);
  if (bKey && !_bKeyFrame && !_bKeyOld) _bPressFrame = TRUE;
  _bKeyFrame = bKey;
  for (INDEX a = 0; a < 2; a++) {
    const BOOL bArmKey = us_bFist && ArmKeyDown(a);
    if (bArmKey && !_abArmKeyFrame[a] && !_abArmKeyOld[a]) _abArmPressFrame[a] = TRUE;
    _abArmKeyFrame[a] = bArmKey;
  }
  // (tests: the screen shot a moment into a swing)
  if (_tmShotAt > 0.0f && gametime::Drawn() >= _tmShotAt) {
    _tmShotAt = -1.0f;
  }
};

// The hints: a warm white flash on each enemy whose swing just started, where it's nearest, shrinking (shining by itself:
// D-025's glows aren't lit)
static ULONG _ctHintsDrawn = 0;

static void DrawHints(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  const DOUBLE tmNow = gametime::Drawn();
  BOOL bAny = FALSE;
  for (size_t i = 0; i < _asw.size() && !bAny; i++) bAny = tmNow - _asw[i].tmStart < HINT_TIME;
  if (!bAny || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  const unsigned int uGlow = viewmodel::TextureGL("muzzleflash.tga");
  if (uGlow == 0) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  // (the depth as the world's: Sam draws it in the buffer's first 0.9 with a sky or without - measured 2026-10-19 in Sand
  // Canyon and the Tomb of Ramses, no sky: 0.823 for a floor 2.19 m off - the Tomb's coins and stains were behind it all)
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  vmdraw::Begin();
  for (size_t i = 0; i < _asw.size(); i++) {
    const FLOAT fAge = (FLOAT)((tmNow - _asw[i].tmStart) / HINT_TIME);
    if (fAge < 0.0f || fAge >= 1.0f) continue;
    CEntity *penE = physics::FindEntity(_asw[i].ulID);
    // (only on a live, unhidden enemy - an id may be someone else's now; a template is hidden)
    if (penE == NULL || !(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    if (!UsBody(penE) && penE->GetRenderType() != CEntity::RT_SKAMODEL) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    // (on it where it's nearest the eyes - its side towards the player, seen however near; brought towards the view a
    // little not to sink in its model)
    const FLOAT3D vEyes = apr->pr_ViewerPlacement.pl_PositionVector;
    FLOAT3D vHead;
    for (INDEX k = 1; k <= 3; k++) vHead(k) = Clamp(vEyes(k), box.Min()(k), box.Max()(k));
    // (one on the player - its box over the eyes, a Kleer or a Gnaar leapt on him: that point the eyes themselves, the star
    // stuck before them through every blow - the owner: "the parry star flew after me"; at its middle then, none if the
    // eyes are there too)
    if ((vHead - vEyes).Length() < 1.0f) {
      vHead = box.Center();
      if ((vHead - vEyes).Length() < 1.0f) continue;
    }
    // (seen from the eyes: no wall between - its box's near side may be this side of a wall it's behind)
    {
      CCastRay cr(player::Local(), vEyes, vHead);
      cr.cr_ttHitModels = CCastRay::TT_NONE;
      cr.cr_bHitTranslucentPortals = FALSE;
      wo.CastRay(cr);
      if (cr.cr_penHit != NULL && cr.cr_fHitDistance < (vHead - vEyes).Length() - 0.3f) continue;
    }
    FLOAT3D vC;
    aprC->PreClip(vHead, vC);
    const FLOAT fLen = FLOAT3D(vC).Length();
    if (fLen > 0.01f) vC -= vC / fLen * Min(0.3f, fLen * 0.2f);
    // (the same size on the screen however near: about 8 deg across, shrinking as it fades)
    const FLOAT fSize = Clamp(0.07f * fLen, 0.15f, 0.6f) * (0.7f + 0.3f * (1.0f - fAge));
    const float afG[12] = { vC(1) - fSize, vC(2) - fSize, vC(3),  vC(1) + fSize, vC(2) - fSize, vC(3),
      vC(1) - fSize, vC(2) + fSize, vC(3),  vC(1) + fSize, vC(2) + fSize, vC(3) };
    const float afGUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
    const UBYTE a = (UBYTE)(255.0f * (1.0f - fAge * fAge));
    // (its GeneralAttackFlash's light: 1, 0.94, 0.67)
    const UBYTE aubG[16] = { 255, 239, 170, a,  255, 239, 170, a,  255, 239, 170, a,  255, 239, 170, a };
    const unsigned int auG[6] = { 0, 1, 2, 2, 1, 3 };
    vmdraw::DrawWorld(afProj, afRange, uGlow, afG, afGUV, aubG, 4, auG, 6, 1);
    _ctHintsDrawn++;
  }
  vmdraw::End();
};

void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (us_bFist) DrawHints(wo, apr, pdp);
  // the parry's white screen: 0.1 s
  const FLOAT fAge = gametime::Age(_tmFlash);
  if (fAge < 0.0f || fAge > 0.1f || pdp == NULL || !vmdraw::Ready()) return;
  vmdraw::Begin();
  int aiVp[4];
  vmdraw::GetViewport(aiVp);
  const float w = (float)aiVp[2], h = (float)aiVp[3];
  const float afOrtho[16] = { 2.0f / w, 0, 0, 0,  0, 2.0f / h, 0, 0,  0, 0, -1, 0,  -1, -1, 0, 1 };
  const float afPos[12] = { 0, 0, 0,  w, 0, 0,  0, h, 0,  w, h, 0 };
  const float afUV[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
  // (as strong as us_fParryFlash while the time stands - its age doesn't go on then; fading over its 0.1 s after)
  const UBYTE a = (UBYTE)Clamp(us_fParryFlash * (1.0f - fAge / 0.1f) * 255.0f, 0.0f, 255.0f);
  const unsigned char aub[16] = { 255, 255, 255, a,  255, 255, 255, a,  255, 255, 255, a,  255, 255, 255, a };
  const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
  vmdraw::Draw(afOrtho, 0, afPos, afUV, aub, 4, auIdx, 6, 3);
  vmdraw::End();
};

// Tests: one of Sam's enemy projectiles (Projectile.es ELaunchProjectile: event 501 << 16) <dist> m ahead of the eyes,
// flying at them, launched by that enemy
struct LaunchProjectile : public CEntityEvent {
  CEntityPointer penLauncher;
  INDEX prtType;
  FLOAT fSpeed, fStretch;
  LaunchProjectile() : CEntityEvent(0x01f50000), prtType(12), fSpeed(0.0f), fStretch(1.0f) {};
};
// (a cannon's ball - CannonBall.es ELaunchCannonBall, event 506 << 16; the Exotech Larva's offspring - LarvaOffspring.es
// ELaunchLarvaOffspring, event 353 << 16)
struct LaunchCannonBall : public CEntityEvent {
  CEntityPointer penLauncher;
  INDEX cbtType;
  FLOAT fLaunchPower, fSize;
  LaunchCannonBall() : CEntityEvent(0x01fa0000), cbtType(0), fLaunchPower(30.0f), fSize(1.0f) {};
};
struct LaunchLarvaOffspring : public CEntityEvent {
  CEntityPointer penLauncher;
  LaunchLarvaOffspring() : CEntityEvent(0x01610000) {};
};

void TestProjectile(CEntity *pen, const char *strArgs) {
  ULONG ulLauncher = 0;
  FLOAT fDist = 3.0f;
  INDEX iType = 12;   // PRT_HEADMAN_ROCKETMAN
  if (pen == NULL || sscanf(strArgs, "%lu %f %d", &ulLauncher, &fDist, &iType) < 1) return;
  CEntity *penL = physics::FindEntity(ulLauncher);
  if (penL == NULL) {
    US_LOG(SB_TAG " test projectile: no launcher %lu\n", ulLauncher);
    return;
  }
  FLOAT3D vEyes, vAhead;
  FLOATmatrix3D m;
  View(pen, vEyes, vAhead, m);
  const FLOAT3D vAt = vEyes + vAhead * fDist;
  ANGLE3D a;
  DirectionVectorToAngles(-vAhead, a);
  // (type -1: a cannon's ball; -2: the Exotech Larva's offspring; else a Projectile of that type)
  const char *strClass = iType == -1 ? "Classes\\CannonBall.ecl" : iType == -2 ? "Classes\\LarvaOffspring.ecl" :
    "Classes\\Projectile.ecl";
  CEntity *penP = NULL;
  try {
    penP = pen->GetWorld()->CreateEntity_t(CPlacement3D(vAt, a), CTString(strClass));
  } catch (char *strError) {
    CPrintF(SB_TAG " test projectile: %s\n", strError);
    return;
  }
  // ("... home": a guided one's target the player - its launcher's enemy him as it's launched, as in a fight (a blind
  // one's none: the big Reptiloid's flight is Sam's crash without one; the Larva's offspring flies on unguided); back to
  // none after, not to start it fighting)
  const BOOL bHome = strstr(strArgs, "home") != NULL && UsEnemy(penL) && iType != -1;
  CEntityPointer *pepEnemy = bHome ? (CEntityPointer *)player::Prop(penL, ENEMY_ENEMY) : NULL;
  CEntity *penWas = pepEnemy != NULL ? (CEntity *)*pepEnemy : NULL;
  if (pepEnemy != NULL) *pepEnemy = pen;
  if (iType == -1) {
    LaunchCannonBall e;
    e.penLauncher = penL;
    penP->Initialize(e);
  } else if (iType == -2) {
    LaunchLarvaOffspring e;
    e.penLauncher = penL;
    penP->Initialize(e);
  } else {
    LaunchProjectile e;
    e.penLauncher = penL;
    e.prtType = iType;
    penP->Initialize(e);
  }
  if (pepEnemy != NULL) *pepEnemy = penWas;
  US_LOG(SB_TAG " test projectile: %u, type %d, %.1f m ahead\n", penP->en_ulID, iType, fDist);
};

BOOL IsThrown(CEntity *pen) {
  ULONG ulL, ulI;
  return pen != NULL && !(pen->GetFlags() & ENF_DELETED) && Thrown(pen, ulL, ulI);
};

BOOL Deflect(CEntity *pen, CEntity *penP, const FLOAT3D &vDir, FLOAT fMinSpeed) {
  ULONG ulLauncher, ulIgnoreTime;
  if (pen == NULL || penP == NULL || (penP->GetFlags() & ENF_DELETED) || !Thrown(penP, ulLauncher, ulIgnoreTime)) return FALSE;
  if (player::PropEntity(penP, ulLauncher) == pen) return FALSE;
  CMovableEntity *pmen = (CMovableEntity *)penP;
  const FLOAT fSpeed = Max(pmen->en_vCurrentTranslationAbsolute.Length(), fMinSpeed);
  const FLOAT3D vFrom = penP->GetPlacement().pl_PositionVector;
  ANGLE3D a;
  DirectionVectorToAngles(vDir, a);
  penP->SetPlacement(CPlacement3D(vFrom, a));
  pmen->en_vCurrentTranslationAbsolute = vDir * fSpeed;
  if (pmen->en_vDesiredTranslationRelative.Length() > 0.01f) pmen->en_vDesiredTranslationRelative = FLOAT3D(0, 0, -fSpeed);
  CEntityPointer *pepLauncher = (CEntityPointer *)player::Prop(penP, ulLauncher);
  if (pepLauncher != NULL) *pepLauncher = pen;
  // (homing no more: as a parried one's - StopHoming; the big Reptiloid's of TSE burst where it was, now it flies on)
  StopHoming(penP, vDir, fSpeed);
  FLOAT *pfIgnore = (FLOAT *)player::Prop(penP, ulIgnoreTime);
  if (pfIgnore != NULL) *pfIgnore = gametime::After(_pTimer->CurrentTick(), 0.5f);
  return TRUE;
};

ULONG Launcher(ULONG ulProjectile) {
  CEntity *penP = physics::FindEntity(ulProjectile);
  ULONG ulL = PROJECTILE_LAUNCHER, ulI = PROJECTILE_IGNORETIME;
  CEntity *penL = penP != NULL && Thrown(penP, ulL, ulI) ? player::PropEntity(penP, ulL) : NULL;
  return penL != NULL ? penL->en_ulID : 0;
};

void Reset(void) {
  _asent.clear();
  _fCooldown = 0.0f;
  _fStamina = 2.0f;
  _tmPunch = -1000.0f;
  _tmFlash = -1000.0f;
  _tmChain = -1000.0f;
  _ctChainNow = 0;
  _bKeyOld = _bKeyFrame = _bPressFrame = FALSE;
  for (INDEX a = 0; a < 2; a++) _abArmKeyOld[a] = _abArmKeyFrame[a] = _abArmPressFrame[a] = FALSE;
  _asw.clear();
  _bSwingsPrimed = FALSE;
  _adl.clear();
  ClearAnchors();
};

BOOL Ready(void) { return ReadyNow(Now()); };

void OnHookThrown(void) { _fCooldown = Min(_fCooldown, 0.1f); };
FLOAT PunchStamina(void) { return _fStamina; };

CTString Status(void) {
  return CTString(0, "fist %s: arm %s, %.2f punches, cooldown %.2f; the %s (%u switches, %u punches by an arm's own key; %u Knuckleblaster hits, %u blast waves); %u punches, %u hits, %u wall hits, %u parries (%u swings of %u "
    "seen, hints drawn %u), %u staggered; laser chains: %u chained, best %u; %u kamikazes punched back (%u at an enemy, "
    "%u met one, %u landed), %u bomb kills; guided ones sent back: %u homing no more, %u on an anchor (%d flying; the "
    "last one on %.1f m of its line in %.2f s), %u falling ones straight (no gravity), %u readied early by a hit; last: %s",
    us_bFist ? "on" : "off",
    viewmodel::FistClip().str_String, _fStamina, _fCooldown,
    us_iArm == 1 ? "Knuckleblaster" : "Feedbacker", _ctSwitches, _ctArmPunches, _ctHeavyHits, _ctBlasts,
    _ctPunches, _ctHits, _ctWallHits, _ctParries, _ctMeleeParries, _ctSwings, _ctHintsDrawn, _ctStaggers,
    _ctChained, _ctChainBest, _ctDelivered, _ctDeliveredAimed, _ctDeliveredHits, _ctDeliveredLanded, damage::BombKills(),
    _ctStraight, _ctAnchored, (INDEX)_aan.size(), _fAnchorFlown, _fAnchorFlight, _ctUngravitied, _ctReadyEarly, _strLast.str_String);
};

}; // namespace
